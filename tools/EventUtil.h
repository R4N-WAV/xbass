// Shared E1 / E7 reproducers (0.5.2): event matrix, event-locked click score, repeated-hit level statistics.
// Used by tools/xevents.cpp (reports) and tests/event_tests.cpp (regressions). See xevents.cpp for the definitions.
#pragma once
#include "RenderUtil.h"
#include <algorithm>

namespace xev
{
using xt::Stereo;
struct Ev { long pos; int kind; int note; float vel; };   // kind 0 off, 1 on, 2 all-notes-off, 3 preset change, 4 pedal down, 5 pedal up, 6 bend
struct Scenario { std::string name; std::vector<Ev> ev; double seconds; bool forcePoly = false, forceMono = false; };

inline std::vector<float> renderEvents (const xe::Patch& p, const xe::Patch* alt, const std::vector<Ev>& evIn, double fs, double seconds, int block)
{
    auto eng = std::make_unique<xe::Engine>(); eng->setPatch (p); eng->prepare (fs);
    auto ev = evIn; std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.pos < b.pos; });
    const long total = (long) (seconds * fs);
    std::vector<float> l ((size_t) total), r ((size_t) total);
    size_t k = 0; long pos = 0;
    while (pos < total)
    {
        long end = std::min (total, pos + block);
        while (k < ev.size() && ev[k].pos <= pos)
        {
            const auto& e = ev[k++];
            switch (e.kind)
            {
                case 0: eng->noteOff (e.note); break;
                case 1: eng->noteOn (e.note, e.vel); break;
                case 2: eng->allNotesOff (false); break;
                case 3: eng->setPatch (alt != nullptr ? *alt : p); break;
                case 4: eng->setSustainPedal (true); break;
                case 5: eng->setSustainPedal (false); break;
                case 6: eng->setPitchBend (e.vel); break;
            }
        }
        if (k < ev.size() && ev[k].pos < end) end = ev[k].pos;
        eng->render (l.data() + pos, r.data() + pos, (int) (end - pos));
        pos = end;
    }
    return l;
}

inline double pct (std::vector<double> v, double q)
{
    if (v.empty()) return 0.0;
    const size_t i = (size_t) std::clamp (q * (double) (v.size() - 1), 0.0, (double) (v.size() - 1));
    std::nth_element (v.begin(), v.begin() + (long) i, v.end());
    return v[i];
}

// returns worst event score (dB) and the event sample position
inline std::pair<double, long> clickScore (const std::vector<float>& y, const std::vector<Ev>& ev, double fs)
{
    const long lat = xe::Engine::latency;
    const long w3 = (long) (0.003 * fs), w20 = (long) (0.020 * fs), w40 = (long) (0.040 * fs), w60 = (long) (0.060 * fs);
    auto d2 = [&] (long n) { return n >= 2 && n < (long) y.size() ? std::abs ((double) y[(size_t) n] - 2.0 * y[(size_t) n - 1] + y[(size_t) n - 2]) : 0.0; };
    double worst = -200; long at = -1;
    for (const auto& e : ev)
    {
        if (e.kind == 6) continue;
        {   // onsets from silence are authored articulation (808 strike, DIGITAL attack frame): not gated here
            double pre = 0; for (long n = e.pos + lat - w20; n < e.pos + lat; ++n) if (n >= 0) pre += (double) y[(size_t) n] * y[(size_t) n];
            if (std::sqrt (pre / (double) w20) < 1.0e-3) continue;   // below -60 dBFS RMS in the 20 ms before the event
        }
        std::vector<double> ref;
        for (long n = e.pos + lat + w20; n < e.pos + lat + w60; ++n) ref.push_back (d2 (n));
        for (long n = e.pos + lat - w40; n < e.pos + lat - 4; ++n) ref.push_back (d2 (n));
        double pk = 0; for (long n = e.pos + lat - 2; n <= e.pos + lat + w3; ++n) pk = std::max (pk, d2 (n));
        const double base = pct (ref, 1.0);   // max of the steady windows: periodic waveform edges are not events
        if (pk < 1e-5) continue;   // inaudible (-100 dBFS second difference)
        const double s = 20.0 * std::log10 (pk / std::max (base, 3.0e-4));   // floor: a -70 dBFS step
        if (s > worst) { worst = s; at = e.pos; }
    }
    return { worst, at };
}

inline std::vector<Scenario> eventMatrix (double fs, int block)
{
    std::vector<Scenario> sc;
    auto at = [&] (double s) { return (long) std::lround (s * fs); };
    const int notes[3] = { 28, 33, 40 };
    // positions inside a block: 0, 1, block-1, mid
    const long offs[4] = { 0, 1, block - 1, block / 2 };
    for (long off : offs)
    {
        Scenario s; s.name = "staccato+" + std::to_string (off); s.seconds = 3.0;
        for (int i = 0; i < 12; ++i)
        {
            const long on = at (0.2 + 0.2 * i) / block * block + off;
            s.ev.push_back ({ on, 1, notes[i % 3], 0.8f });
            s.ev.push_back ({ on + at (0.12), 0, notes[i % 3], 0 });
        }
        sc.push_back (s);
    }
    { Scenario s; s.name = "repeat-same-overlap"; s.seconds = 3.0;          // re-strike before note-off (same pitch)
      for (int i = 0; i < 12; ++i) { const long on = at (0.2 + 0.2 * i) + 7; s.ev.push_back ({ on, 1, 33, 0.8f }); s.ev.push_back ({ on + at (0.25), 0, 33, 0 }); }
      sc.push_back (s); }
    { Scenario s; s.name = "legato-overlap"; s.seconds = 3.0;
      for (int i = 0; i < 10; ++i) { const long on = at (0.2 + 0.25 * i) + 13; s.ev.push_back ({ on, 1, notes[i % 3], 0.8f }); s.ev.push_back ({ on + at (0.30), 0, notes[i % 3], 0 }); }
      sc.push_back (s); }
    { Scenario s; s.name = "octaves"; s.seconds = 3.0;
      for (int i = 0; i < 16; ++i) { const int n = (i & 1) ? 40 : 28; const long on = at (0.2 + 0.15 * i) + 3; s.ev.push_back ({ on, 1, n, 0.8f }); s.ev.push_back ({ on + at (0.14), 0, n, 0 }); }
      sc.push_back (s); }
    { Scenario s; s.name = "steal-9-poly"; s.seconds = 3.0; s.forcePoly = true;
      for (int i = 0; i < 9; ++i) s.ev.push_back ({ at (0.2 + 0.1 * i) + 5, 1, 28 + 3 * i, 0.8f });
      for (int i = 0; i < 9; ++i) s.ev.push_back ({ at (2.0), 0, 28 + 3 * i, 0 });
      sc.push_back (s); }
    { Scenario s; s.name = "release-tail-steal"; s.seconds = 3.0;
      for (int i = 0; i < 8; ++i) { const long on = at (0.2 + 0.3 * i) + 11; s.ev.push_back ({ on, 1, notes[i % 3], 0.8f }); s.ev.push_back ({ on + at (0.1), 0, notes[i % 3], 0 }); }
      sc.push_back (s); }
    { Scenario s; s.name = "pedal"; s.seconds = 3.0;
      s.ev.push_back ({ at (0.1), 4, 0, 0 });
      for (int i = 0; i < 6; ++i) { const long on = at (0.2 + 0.2 * i) + 9; s.ev.push_back ({ on, 1, notes[i % 3], 0.8f }); s.ev.push_back ({ on + at (0.1), 0, notes[i % 3], 0 }); }
      s.ev.push_back ({ at (1.6), 5, 0, 0 });
      sc.push_back (s); }
    { Scenario s; s.name = "all-notes-off"; s.seconds = 2.0;
      s.ev.push_back ({ at (0.2), 1, 33, 0.8f }); s.ev.push_back ({ at (0.8), 2, 0, 0 });
      s.ev.push_back ({ at (1.2), 1, 28, 0.8f }); s.ev.push_back ({ at (1.5), 0, 28, 0 });
      sc.push_back (s); }
    { Scenario s; s.name = "preset-change"; s.seconds = 2.0;
      s.ev.push_back ({ at (0.2), 1, 33, 0.8f }); s.ev.push_back ({ at (0.7), 3, 0, 0 }); s.ev.push_back ({ at (1.2), 0, 33, 0 });
      sc.push_back (s); }
    { Scenario s; s.name = "bend"; s.seconds = 2.0;
      s.ev.push_back ({ at (0.2), 1, 33, 0.8f });
      for (int i = 0; i < 40; ++i) s.ev.push_back ({ at (0.4 + 0.01 * i), 6, 0, (float) i / 40.0f });
      s.ev.push_back ({ at (1.2), 0, 33, 0 });
      sc.push_back (s); }
    return sc;
}

inline xe::Patch muted (xe::Patch p) { p.sy.clickDb = -60; p.sy.transDb = -60; p.vt.noiseDb = -60; return p; }

struct HitStats { double groupDiff, slope, maxDeficit; std::vector<double> g; };

inline HitStats hitStats (const std::vector<float>& y, const std::vector<long>& ons, double fs, double w0, double w1)
{
    HitStats h {};
    const long lat = xe::Engine::latency;
    std::vector<double> lv;
    for (long on : ons)
    {
        const long a = on + lat + (long) (w0 * fs), b = on + lat + (long) (w1 * fs);
        double s = 0; for (long n = a; n < b && n < (long) y.size(); ++n) s += (double) y[(size_t) n] * y[(size_t) n];
        lv.push_back (std::sqrt (s / std::max (1L, b - a)));
    }
    for (double v : lv) h.g.push_back (20.0 * std::log10 (std::max (v, 1e-12) / std::max (lv[0], 1e-12)));
    auto med = [] (std::vector<double> v) { std::sort (v.begin(), v.end()); return v[v.size() / 2]; };
    const size_t n = h.g.size();
    h.groupDiff = med ({ h.g.end() - 8, h.g.end() }) - med ({ h.g.begin(), h.g.begin() + 8 });
    double sx = 0, sy = 0, sxx = 0, sxy = 0; int m = 0;
    for (size_t i = 4; i < n; ++i) { sx += (double) i; sy += h.g[i]; sxx += (double) i * i; sxy += (double) i * h.g[i]; ++m; }
    h.slope = (m * sxy - sx * sy) / std::max (1e-12, m * sxx - sx * sx);
    h.maxDeficit = 0; for (double v : h.g) h.maxDeficit = std::max (h.maxDeficit, -v);   // relative to hit 1
    return h;
}

} // namespace xev
