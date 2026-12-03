// Shared helpers for the offline harness and tests: WAV writer, FFT, phrase rendering, metrics.
#pragma once
#include "Engine.h"
#include "FactoryPresets.h"
#include <complex>
#include <memory>
#include <cstdio>
#include <string>
#include <vector>

namespace xt
{
struct Note { double on, off; int note; float vel; };

inline std::vector<Note> demoPhrase()
{
    // A1, repeated A1, C2, legato slide down to G1 (overlap), long E1
    return { { 0.00, 0.85, 33, 0.9f }, { 1.00, 1.25, 33, 0.7f }, { 1.40, 2.25, 36, 0.85f },
             { 2.15, 3.00, 31, 0.8f }, { 3.20, 4.70, 28, 1.0f } };
}

struct Stereo { std::vector<float> l, r; double fs = 48000; };

// Renders note events with sample-accurate timing, splitting blocks at event positions.
inline Stereo renderPhrase (const xe::Patch& p, const std::vector<Note>& notes, double fs, double seconds, int block = 256)
{
    // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
    auto engineHeap = std::make_unique<xe::Engine>(); xe::Engine& e = *engineHeap; e.setPatch (p); e.prepare (fs);
    struct Ev { long pos; bool on; int note; float vel; };
    std::vector<Ev> ev;
    for (auto& n : notes) { ev.push_back ({ (long) (n.on * fs), true, n.note, n.vel }); ev.push_back ({ (long) (n.off * fs), false, n.note, 0 }); }
    std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.pos < b.pos; });
    Stereo s; s.fs = fs;
    const long total = (long) (seconds * fs);
    s.l.assign ((size_t) total, 0.0f); s.r.assign ((size_t) total, 0.0f);
    size_t k = 0; long pos = 0;
    while (pos < total)
    {
        long end = std::min (total, pos + block);
        while (k < ev.size() && ev[k].pos <= pos) { if (ev[k].on) e.noteOn (ev[k].note, ev[k].vel); else e.noteOff (ev[k].note); ++k; }
        if (k < ev.size() && ev[k].pos < end) end = ev[k].pos;
        e.render (s.l.data() + pos, s.r.data() + pos, (int) (end - pos));
        pos = end;
    }
    return s;
}

inline bool writeWav24 (const std::string& path, const Stereo& s)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) return false;
    const uint32_t n = (uint32_t) s.l.size(), sr = (uint32_t) s.fs, dataBytes = n * 2 * 3;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + dataBytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 (sr); u32 (sr * 6); u16 (6); u16 (24);
    std::fwrite ("data", 1, 4, f); u32 (dataBytes);
    for (uint32_t i = 0; i < n; ++i)
        for (float x : { s.l[i], s.r[i] })
        {
            const int32_t v = (int32_t) std::lround (std::clamp (x, -1.0f, 1.0f) * 8388607.0f);
            const uint8_t b[3] = { (uint8_t) (v & 0xff), (uint8_t) ((v >> 8) & 0xff), (uint8_t) ((v >> 16) & 0xff) };
            std::fwrite (b, 1, 3, f);
        }
    std::fclose (f);
    return true;
}

inline void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * xe::kPi / (double) len;
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1);
            for (size_t j = 0; j < len / 2; ++j) { auto u = a[i + j], v = a[i + j + len / 2] * w; a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl; }
        }
    }
}

struct Metrics { double peakDb, rmsDb, dc, lowSideRatioDb, maxJump, monoLowLossDb; };

inline Metrics measure (const Stereo& s)
{
    Metrics m {};
    double peak = 0, sum = 0, dc = 0, jump = 0;
    // low band (< 120 Hz) via 2-pole Butterworth-ish one-pole cascade on mid and side
    // low band (< 120 Hz): 4th-order one-pole cascade on mid, side and each channel
    struct Lp4 { double z[4] {}; double run (double x, double a) { for (auto& v : z) { v = x + a * (v - x); x = v; } return x; } };
    Lp4 fm, fs_, fl, fr; double lowMid = 0, lowSide = 0, lowL = 0, lowR = 0;
    const double a = std::exp (-2.0 * xe::kPi * 120.0 / s.fs);
    for (size_t i = 0; i < s.l.size(); ++i)
    {
        const double l = s.l[i], r = s.r[i];
        peak = std::max ({ peak, std::abs (l), std::abs (r) });
        sum += 0.5 * (l * l + r * r); dc += 0.5 * (l + r);
        if (i) jump = std::max (jump, (double) std::max (std::abs (s.l[i] - s.l[i - 1]), std::abs (s.r[i] - s.r[i - 1])));
        const double m4 = fm.run (0.5 * (l + r), a), s4 = fs_.run (0.5 * (l - r), a);
        const double l4 = fl.run (l, a), r4 = fr.run (r, a);
        lowMid += m4 * m4; lowSide += s4 * s4; lowL += l4 * l4; lowR += r4 * r4;
    }
    const double n = (double) std::max<size_t> (1, s.l.size());
    m.peakDb = 20 * std::log10 (std::max (1e-9, peak));
    m.rmsDb = 10 * std::log10 (std::max (1e-18, sum / n));
    m.dc = dc / n;
    m.lowSideRatioDb = 10 * std::log10 (std::max (1e-18, lowSide) / std::max (1e-18, lowMid));
    // mono fold-down loss in the low band: energy of (L+R)/2 vs average channel energy
    m.monoLowLossDb = 10 * std::log10 (std::max (1e-18, lowMid) / std::max (1e-18, 0.5 * (lowL + lowR)));
    m.maxJump = jump;
    return m;
}

// Ratio of harmonic energy to everything else between 20 Hz and 20 kHz for a steady tone (dB).
inline double harmonicToAliasDb (const std::vector<float>& x, size_t start, double fs, double f0)
{
    const size_t N = 1 << 16;
    std::vector<std::complex<double>> a (N);
    for (size_t i = 0; i < N; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * xe::kPi * i / (N - 1));   // Hann
        a[i] = w * (start + i < x.size() ? x[start + i] : 0.0f);
    }
    fft (a);
    double harm = 0, rest = 0;
    for (size_t k = 1; k < N / 2; ++k)
    {
        const double f = k * fs / N;
        if (f < 20 || f > 20000) continue;
        const double p = std::norm (a[k]);
        const double h = f / f0, d = std::abs (h - std::round (h)) * f0;
        (d < 6.0 * fs / N ? harm : rest) += p;
    }
    return 10 * std::log10 (harm / std::max (1e-30, rest));
}
} // namespace xt
