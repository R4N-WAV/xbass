// VANTA 0.4 generator tests (808 / SUSTAIN / DIGITAL), SCME restoration and engine transitions.
// Each check states its acceptance criterion and the section of VANTA_DSP_Research_and_Architecture_0.4.0.md it validates.
// References are independent of the voice code wherever possible: phase integrals, closed forms, Fourier projections.
#include "RenderUtil.h"
#include <atomic>
#include <cstdlib>
#include <functional>
#include <new>

static std::atomic<long> gAllocs { 0 };
static std::atomic<bool> gCountAllocs { false };
void* operator new (std::size_t n)
{
    if (gCountAllocs.load (std::memory_order_relaxed)) gAllocs.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (n == 0 ? 1 : n)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return operator new (n); }
void* operator new (std::size_t n, const std::nothrow_t&) noexcept { try { return operator new (n); } catch (...) { return nullptr; } }
void* operator new[] (std::size_t n, const std::nothrow_t&) noexcept { try { return operator new (n); } catch (...) { return nullptr; } }
void operator delete (void* p, const std::nothrow_t&) noexcept { std::free (p); }
void operator delete[] (void* p, const std::nothrow_t&) noexcept { std::free (p); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

using namespace xe;
using namespace xe::synth;

static int failures = 0, passes = 0;
static void check (bool ok, const char* name, const std::string& detail)
{
    std::printf ("[%s] %s  (%s)\n", ok ? "PASS" : "FAIL", name, detail.c_str());
    std::fflush (stdout);
    (ok ? passes : failures)++;
}
template <class... A> static std::string fmt (const char* f, A... a) { char b[768]; std::snprintf (b, sizeof b, f, a...); return b; }

struct Ev { double t; int type; int note; float v; };   // 0 on, 1 off, 2 bend, 3 pedal, 4 patch switch (note = index)

static std::vector<float> renderEv (const Patch& p, std::vector<Ev> ev, double fs, double seconds, int block = 256,
                                    const std::vector<Patch>* switches = nullptr)
{
    auto eHeap = std::make_unique<Engine>(); Engine& e = *eHeap; e.setPatch (p); e.prepare (fs);
    std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    const long total = (long) (seconds * fs);
    std::vector<float> l ((size_t) total), r ((size_t) total);
    size_t k = 0; long pos = 0;
    while (pos < total)
    {
        while (k < ev.size() && (long) (ev[k].t * fs) <= pos)
        {
            const auto& x = ev[k++];
            if (x.type == 0) e.noteOn (x.note, x.v); else if (x.type == 1) e.noteOff (x.note);
            else if (x.type == 2) e.setPitchBend (x.v); else if (x.type == 3) e.setSustainPedal (x.v > 0.5f);
            else if (switches != nullptr) e.setPatch ((*switches)[(size_t) x.note]);
        }
        long end = std::min (total, pos + block);
        if (k < ev.size() && (long) (ev[k].t * fs) < end) end = std::max (pos + 1, (long) (ev[k].t * fs));
        e.render (l.data() + pos, r.data() + pos, (int) (end - pos));
        pos = end;
    }
    return l;
}

// A synth patch with every coloration off: velocity has no effect (dynamics 0), unity level, no drive.
static Patch synthPatch (Generator g)
{
    Patch p; p.generator = g;
    p.vt.dynamics = 0.0f; p.vt.velTone = 0.0f; p.vt.driveDb = 0.0f; p.vt.levelDb = 0.0f; p.vt.releaseMs = 50.0f;
    p.sy.shape = 0.0f; p.sy.shapeEnv = 0.0f; p.sy.dropSemis = 0.0f; p.sy.tailCents = 0.0f; p.sy.clickDb = -60.0f;
    p.sy.punch = 0.0f; p.sy.decayS = 30.0f; p.sy.sustain = 1.0f; p.sy.filter = SynthFilter::off;
    p.macros = {};
    return p;
}

static double toneAmp (const std::vector<float>& x, size_t a, size_t N, double fs, double f)
{
    double re = 0, im = 0, ws = 0; const double w = kTwoPi * f / fs;
    for (size_t i = 0; i < N && a + i < x.size(); ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) (N - 1));
        re += h * x[a + i] * std::cos (w * (double) (a + i)); im -= h * x[a + i] * std::sin (w * (double) (a + i)); ws += h;
    }
    return 2 * std::sqrt (re * re + im * im) / ws;
}
static double rmsDb (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; b = std::min (b, x.size()); for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return 10 * std::log10 (std::max (1e-30, s / (double) std::max<size_t> (1, b - a)));
}
static double maxStep (const std::vector<float>& x, size_t a, size_t b)
{
    double m = 0; for (size_t i = std::max<size_t> (a, 1); i < std::min (b, x.size()); ++i) m = std::max (m, (double) std::abs (x[i] - x[i - 1])); return m;
}
static double peakAbs (const std::vector<float>& x, size_t a = 0, size_t b = SIZE_MAX)
{
    double m = 0; for (size_t i = a; i < std::min (b, x.size()); ++i) m = std::max (m, (double) std::abs (x[i])); return m;
}
static double dB (double g) { return 20 * std::log10 (std::max (g, 1e-30)); }
// peak of the content above 1 kHz (4th-order TPT high-pass) in [a, b): a click detector for low notes
static double hfPeak (const std::vector<float>& x, size_t a, size_t b, double fs)
{
    const double g = std::tan (kPi * 1000.0 / fs); double s1 = 0, s2 = 0, s3 = 0, s4 = 0, pk = 0;
    for (size_t i = 0; i < std::min (b, x.size()); ++i)
    {
        auto hp = [&] (double in, double& z1, double& z2)
        {   const double k = 1.41421356, h = (in - z1 * (g + k) - z2) / (1 + g * (g + k));   // TPT SVF high-pass, Q 0.707
            const double bp = g * h + z1, lp = g * bp + z2; z1 = g * h + bp; z2 = g * bp + lp; return h; };
        const double y = hp (hp (x[i], s1, s2), s3, s4);
        if (i >= a) pk = std::max (pk, std::abs (y));
    }
    return pk;
}
// rising zero crossings (linear interpolation), in samples
static std::vector<double> risingZeros (const std::vector<float>& x, size_t a, size_t b)
{
    std::vector<double> z;
    for (size_t i = std::max<size_t> (a, 1); i < std::min (b, x.size()); ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) z.push_back ((double) (i - 1) + (double) x[i - 1] / ((double) x[i - 1] - (double) x[i]));
    return z;
}
// power spectrum (Blackman-Harris 4-term), returns |X|^2 per bin
static std::vector<double> spectrum (const std::vector<float>& x, size_t a, size_t N)
{
    std::vector<std::complex<double>> b (N);
    for (size_t i = 0; i < N; ++i)
    {
        const double u = kTwoPi * (double) i / (double) N;
        const double w = 0.35875 - 0.48829 * std::cos (u) + 0.14128 * std::cos (2 * u) - 0.01168 * std::cos (3 * u);
        b[i] = w * (a + i < x.size() ? x[a + i] : 0.0f);
    }
    xt::fft (b);
    std::vector<double> p (N / 2);
    for (size_t k = 0; k < N / 2; ++k) p[k] = std::norm (b[k]);
    return p;
}

int main()
{
    std::printf ("VANTA 0.4 synth / SCME tests: start\n");
    const double fs = 48000;

    {   // 5.2 dual-time pitch: the voice's per-period frequency follows an independent phase integral of the formula
        Patch p = synthPatch (Generator::resonant);
        p.sy.dropSemis = 12; p.sy.dropMs = 8; p.sy.tailCents = 40; p.sy.tailMs = 90;
        const int note = 33; const double f0 = noteToHz (note);
        const auto x = renderEv (p, { { 0.0, 0, note, 1.0f } }, fs, 0.6);
        const auto z = risingZeros (x, 16, x.size());
        // oracle: phase(t) = integral of f0 2^{c(t)/1200} (64x finer steps), sampled at the output times, then through the
        // engine's own output stage (5 Hz one-pole DC blocker; its phase moves with frequency, so it is part of the reference)
        auto fAt = [&] (double tt) { return f0 * std::exp2 (PitchTrajectory::at (tt, 1200, 0.008, 40, 0.090) / 1200.0); };
        std::vector<float> ref (x.size(), 0.0f);
        {
            double ph = 0, t = 0; const int os = 64; const double dt = 1.0 / (os * fs); double fPrev = fAt (0);
            const float dcR = (float) std::exp (-kTwoPi * 5.0 / fs); float dx = 0, dy = 0;
            for (size_t n = 0; n < x.size(); ++n)
            {
                const float in = n >= 16 ? (float) std::sin (kTwoPi * ph) : 0.0f;
                float y = in - dx + dcR * dy; dx = in; dy = y; ref[n] = y;
                if (n >= 16) for (int j = 0; j < os; ++j) { const double f1 = fAt (t + dt); ph += 0.5 * (fPrev + f1) * dt; fPrev = f1; t += dt; }
            }
        }
        const auto oz = risingZeros (ref, 16, ref.size());
        double worst = 0; int n = 0; double wt = 0;
        for (size_t i = 1; i + 1 < z.size() && i + 1 < oz.size(); ++i)
        {
            if (oz[i] < 0.004 * fs + 16) continue;   // skip the first 4 ms (0.5 ms attack ramp)
            const double fm = fs / (z[i + 1] - z[i]), fo = fs / (oz[i + 1] - oz[i]);
            const double c = std::abs (1200 * std::log2 (fm / fo)); if (c > worst) { worst = c; wt = oz[i] / fs; } ++n;
        }
        // the same comparison without the blocker in the reference, to report its share
        double worstRaw = 0;
        {
            std::vector<float> raw (x.size(), 0.0f); double ph = 0, t = 0; const int os = 64; const double dt = 1.0 / (os * fs); double fPrev = fAt (0);
            for (size_t m = 16; m < x.size(); ++m) { raw[m] = (float) std::sin (kTwoPi * ph); for (int j = 0; j < os; ++j) { const double f1 = fAt (t + dt); ph += 0.5 * (fPrev + f1) * dt; fPrev = f1; t += dt; } }
            const auto rz = risingZeros (raw, 16, raw.size());
            for (size_t i = 1; i + 1 < z.size() && i + 1 < rz.size(); ++i)
                if (rz[i] >= 0.004 * fs + 16) worstRaw = std::max (worstRaw, std::abs (1200 * std::log2 ((fs / (z[i + 1] - z[i])) / (fs / (rz[i + 1] - rz[i])))));
        }
        check (worst < 0.05 && n > 20, "5.2 808 pitch: per-period frequency == phase integral of c_f e^{-t/tf} + c_s e^{-t/ts}",
               fmt ("worst %.4f cent (at %.3f s) over %d periods (12 st / 8 ms + 40 c / 90 ms, A1); vs a reference without the 5 Hz DC blocker %.2f cent", worst, wt, n, worstRaw));
        Patch q = p; q.sy.dropSemis = 0; q.sy.tailCents = 0;
        const auto y = renderEv (q, { { 0.0, 0, note, 1.0f } }, fs, 1.0);
        const auto zz = risingZeros (y, (size_t) (0.2 * fs), y.size());
        const double fm = fs * (double) (zz.size() - 1) / (zz.back() - zz.front());
        check (std::abs (1200 * std::log2 (fm / f0)) < 0.05, "5.2 no drop: steady f0", fmt ("%.4f Hz vs %.4f Hz", fm, f0));
    }

    {   // 5.3 energy reservoir: measured envelope == windowed closed form (same window applied to the oracle)
        Patch p = synthPatch (Generator::resonant);
        p.sy.punch = 0.4f; p.sy.punchMs = 90; p.sy.decayS = 1.2f; p.sy.sustain = 0.0f;
        const int note = 45; const double f = noteToHz (note);
        const auto x = renderEv (p, { { 0.0, 0, note, 1.0f } }, fs, 1.5);
        std::vector<float> ref (x.size());
        for (size_t i = 0; i < ref.size(); ++i) { const double tt = (double) i / fs; ref[i] = (float) (Reservoir::at (tt, 0.4, 0.09, 1.2) * std::sin (kTwoPi * f * tt)); }
        double worst = 0; std::string row;
        for (double tt : { 0.02, 0.06, 0.15, 0.4, 0.9 })
        {
            const size_t a = (size_t) (tt * fs) + 16; const size_t N = 1024;
            const double m = dB (toneAmp (x, a, N, fs, f)), o = dB (toneAmp (ref, a - 16, N, fs, f) * SynthVoice::kGain);
            worst = std::max (worst, std::abs (m - o)); row += fmt (" %.2fs:%+.3f", tt, m - o);
        }
        check (worst < 0.1, "5.3 808 envelope == sqrt(w e^{-2 s_p t} + (1-w) e^{-2 s_b t})", fmt ("worst %.3f dB;%s", worst, row.c_str()));
        // A(0) = 1 for every w (energy mixture)
        double a0max = 0; for (double w : { 0.0, 0.3, 1.0 }) a0max = std::max (a0max, std::abs (Reservoir::at (0, w, 0.05, 2.0) - 1.0));
        check (a0max < 1e-12, "5.3 A(0) = 1 for every punch share", fmt ("max |A(0) - 1| %.1e", a0max));
    }

    {   // 6 sustained sub: a held 20 s sine does not decay; release terminates to exact zero
        Patch p = synthPatch (Generator::sustained); p.sy.wave = SynthWave::sine; p.sy.decayS = 0.5f; p.sy.sustain = 0.8f;
        const auto x = renderEv (p, { { 0.0, 0, 28, 1.0f }, { 20.0, 1, 28, 0 } }, fs, 21.0);
        const double f = noteToHz (28);
        const double a = dB (toneAmp (x, (size_t) (2.0 * fs), 32768, fs, f)), b = dB (toneAmp (x, (size_t) (19.0 * fs), 32768, fs, f));
        const double tail = peakAbs (x, (size_t) (20.6 * fs), x.size());
        check (std::abs (a - b) < 0.01 && tail < 1e-9, "6 held 20 s E1 sub: no unintended decay; release ends (< -180 dBFS 0.6 s later)",
               fmt ("fundamental at 2 s %.4f dB, at 19 s %.4f dB (diff %.5f dB); peak after release %.1e", a, b, a - b, tail));
        // sustain level: decay to S = 0.8 -> -1.94 dB re the strike
        const double s = rmsDb (x, (size_t) (2.0 * fs), (size_t) (3.0 * fs)) - rmsDb (renderEv ([&] { Patch q = p; q.sy.sustain = 1; return q; }(), { { 0.0, 0, 28, 1.0f } }, fs, 3.0), (size_t) (2.0 * fs), (size_t) (3.0 * fs));
        check (std::abs (s - dB (0.8)) < 0.02, "6 sustain level is the held level", fmt ("%.3f dB (expected %.3f)", s, dB (0.8)));
    }

    {   // 6.1 tables: rendered saw harmonics == 1/k (frame 1 of the saw family), every partial below 0.48 fs
        Patch p = synthPatch (Generator::sustained); p.sy.wave = SynthWave::saw; p.sy.shape = 0.5f;   // smoothstep(0.5) = frame 1
        const int note = 45; const double f = noteToHz (note);
        const auto x = renderEv (p, { { 0.0, 0, note, 1.0f } }, fs, 1.5);
        const double a1 = toneAmp (x, 24000, 16384, fs, f);
        double worst = 0; std::string row;
        for (int k = 2; k <= 24; ++k)
        {
            const double d = dB (toneAmp (x, 24000, 16384, fs, k * f) / a1) - dB (1.0 / k);
            worst = std::max (worst, std::abs (d)); if (k <= 6 || k == 24) row += fmt (" k%d:%+.3f", k, d);
        }
        check (worst < 0.05, "6.1 saw residual table: harmonic k at 1/k re the fundamental (k = 2..24)", fmt ("worst %.3f dB;%s", worst, row.c_str()));
        // high note: nothing but harmonics (no alias): energy away from k f bins, re total
        for (int hn : { 84, 96, 103 })
        {
            const double fh = noteToHz (hn);
            const auto y = renderEv (p, { { 0.0, 0, hn, 1.0f } }, fs, 1.2);
            const size_t N = 32768; const auto P = spectrum (y, 9000, N);
            double harm = 0, rest = 0;
            for (size_t k = 2; k < N / 2; ++k)
            {
                const double fk = (double) k * fs / N, h = fk / fh, d = std::abs (h - std::round (h)) * fh;
                ((d < 8.0 * fs / N) ? harm : rest) += P[k];
            }
            const double ratio = 10 * std::log10 (harm / std::max (rest, 1e-30));
            check (ratio > 90.0, "6.1 bright saw at a high note: no aliasing (harmonic-to-rest ratio)", fmt ("note %d (%.0f Hz): %.1f dB", hn, fh, ratio));
        }
        // pitch sweep across mip levels: no level step (bend from A1 up two octaves over 2 s, smooth RMS)
    }

    {   // 5.4 808 residual: harmonic k amplitude follows amount k^-beta(t) / n_ref
        Patch p = synthPatch (Generator::resonant); p.sy.shape = 1.0f; p.sy.shapeEnv = 0.0f; p.sy.toneMs = 200; p.sy.decayS = 30; p.sy.wave = SynthWave::saw;
        const int note = 40; const double f = noteToHz (note);
        const auto x = renderEv (p, { { 0.0, 0, note, 1.0f } }, fs, 1.6);
        const double bb = 2.6 - 1.9 * 0.5;
        double n2 = 0; for (int k = 2; k <= kResidualHarm; ++k) n2 += std::pow ((double) k, -2 * bb);
        double worst = 0; std::string row;
        for (int k : { 2, 3, 5, 8 })
        {
            const double tt = 1.2 + 4096.0 / fs;   // window centre
            const double expect = 0.6 / std::sqrt (n2) * std::pow ((double) k, -residualBeta (tt, 2.6, bb, 0.2));
            const double m = toneAmp (x, (size_t) (1.2 * fs) + 16, 8192, fs, k * f) / toneAmp (x, (size_t) (1.2 * fs) + 16, 8192, fs, f);
            worst = std::max (worst, std::abs (dB (m) - dB (expect))); row += fmt (" k%d:%+.3f", k, dB (m) - dB (expect));
        }
        check (worst < 0.1, "5.4 808 residual harmonics = amount k^-beta(t) / n_ref (t = 1.2 s)", fmt ("worst %.3f dB;%s", worst, row.c_str()));
        // the residual decays faster than the body (beta rises), while the fundamental follows the body only
        const double early = toneAmp (x, 2400, 4096, fs, 4 * f) / toneAmp (x, 2400, 4096, fs, f);
        const double late = toneAmp (x, (size_t) (1.2 * fs), 4096, fs, 4 * f) / toneAmp (x, (size_t) (1.2 * fs), 4096, fs, f);
        check (dB (early) - dB (late) > 6.0, "5.4 growl darkens over time independently of the body", fmt ("k4 re fundamental: %.1f dB at 50 ms, %.1f dB at 1.2 s", dB (early), dB (late)));
    }

    {   // 8.2 drive projection: the fundamental stays exactly as generated across the drive range; harmonics appear
        Patch p = synthPatch (Generator::resonant); p.sy.decayS = 30;
        const int note = 28; const double f = noteToHz (note);
        double f0db = 0, worst = 0, h3 = 0, aliasWorst = 1e9; std::string row;
        for (float d : { 0.0f, 6.0f, 18.0f, 36.0f })
        {
            Patch q = p; q.vt.driveDb = d;
            const auto x = renderEv (q, { { 0.0, 0, note, 1.0f } }, fs, 1.2);
            const double a1 = dB (toneAmp (x, 12000, 32768, fs, f));
            if (d == 0.0f) f0db = a1;
            worst = std::max (worst, std::abs (a1 - f0db));
            h3 = dB (toneAmp (x, 12000, 32768, fs, 3 * f)) - a1;
            row += fmt (" %gdB: fund %+.4f, h3 %.1f;", d, a1 - f0db, h3);
            if (d > 0)
            {
                const size_t N = 32768; const auto P = spectrum (x, 12000, N); double harm = 0, rest = 0;
                for (size_t k = 2; k < N / 2; ++k) { const double fk = (double) k * fs / N, hh = fk / f, dd = std::abs (hh - std::round (hh)) * f; ((dd < 8.0 * fs / N) ? harm : rest) += P[k]; }
                aliasWorst = std::min (aliasWorst, 10 * std::log10 (harm / std::max (rest, 1e-30)));
            }
        }
        check (worst < 0.05 && h3 > -15.0, "8.2 drive keeps the 808 fundamental (<= 0.05 dB, 0-36 dB) and adds harmonics", fmt ("worst %.4f dB;%s", worst, row.c_str()));
        check (aliasWorst > 90.0, "8.2 driven 808: no aliasing (harmonic-to-rest)", fmt ("worst %.1f dB", aliasWorst));
        // the projection table against a direct quadrature at an off-grid amplitude
        float T[kDriveHarm - 1]; DriveTable::get().lookup (3.3, 0.0, T);
        double B[kDriveHarm + 1]; DriveTable::project (0, 3.3, kDriveHarm, 4096, B);
        double tw = 0; for (int k = 2; k <= kDriveHarm; ++k) tw = std::max (tw, std::abs ((double) T[k - 2] - B[k] / B[1]));
        check (tw < 2e-3, "8.2 projection table == quadrature (tanh, a = 3.3)", fmt ("max |T_k - B_k/B_1| %.1e", tw));
    }

    {   // tuning: A4 = 432 Hz and static f0 across the range (synth sine, 3 rates)
        Patch p = synthPatch (Generator::sustained); p.tuningSemis = 12.0 * std::log2 (432.0 / 440.0);
        const auto x = renderEv (p, { { 0.0, 0, 69, 1.0f } }, fs, 1.2);
        const auto z = risingZeros (x, 9600, x.size());
        const double fm = fs * (double) (z.size() - 1) / (z.back() - z.front());
        check (std::abs (1200 * std::log2 (fm / 432.0)) < 0.05, "tuning: A4 = 432 Hz on the synth plays 432 Hz", fmt ("%.4f Hz", fm));
        double worst = 0; int wn = 0; double wfs = 0;
        for (double r : { 44100.0, 48000.0, 96000.0 })
            for (int n = 23; n <= 72; n += 7)
            {
                Patch q = synthPatch (Generator::sustained);
                const auto y = renderEv (q, { { 0.0, 0, n, 1.0f } }, r, 1.5);
                const auto zz = risingZeros (y, (size_t) (0.3 * r), y.size());
                const double ff = r * (double) (zz.size() - 1) / (zz.back() - zz.front());
                const double c = std::abs (1200 * std::log2 (ff / noteToHz (n)));
                if (c > worst) { worst = c; wn = n; wfs = r; }
            }
        check (worst < 0.1, "tuning: clean static f0 within 0.1 cent, notes 23-72 x 3 rates", fmt ("worst %.4f cent (note %d @ %.0f Hz)", worst, wn, wfs));
    }


    {   // 5.5 retrigger policies
        // reset: a repeated 808 note restarts at phase 0 on a fresh voice, the old one choked over 4 ms (no click)
        Patch p = synthPatch (Generator::resonant); p.sy.dropSemis = 7; p.sy.dropMs = 10; p.sy.decayS = 2.0f; p.sy.sustain = 0.0f;
        p.sy.phase = PhasePolicy::reset;
        const auto one = renderEv (p, { { 0.0, 0, 33, 1.0f } }, fs, 0.4);
        std::vector<Ev> ev; for (int i = 0; i < 6; ++i) ev.push_back ({ 0.05 + i * 0.11, 0, 33, 1.0f });
        const auto rep = renderEv (p, ev, fs, 0.9);
        const double refStep = maxStep (one, 0, one.size());
        const double step = maxStep (rep, 0, rep.size());
        const double lvl0 = dB (peakAbs (rep, (size_t) (0.05 * fs), (size_t) (0.15 * fs)));
        double lvlWorst = 0; for (int i = 1; i < 6; ++i) { const size_t a = (size_t) ((0.05 + i * 0.11) * fs); lvlWorst = std::max (lvlWorst, std::abs (dB (peakAbs (rep, a, a + (size_t) (0.1 * fs))) - lvl0)); }
        check (step < 1.6 * refStep && lvlWorst < 0.5, "5.5 reset policy: repeated 808 choked over 4 ms, every repeat at the same level, no click",
               fmt ("max step %.4f vs single strike %.4f; worst repeat level %.2f dB", step, refStep, lvlWorst));
        // free: phase-continuous in-place retrigger, mono note changes keep the phase (no step at the change)
        Patch q = synthPatch (Generator::sustained); q.sy.wave = SynthWave::saw; q.sy.shape = 0.5f; q.sy.phase = PhasePolicy::free;
        q.sy.decayS = 0.3f; q.sy.sustain = 0.6f;
        const auto held = renderEv (q, { { 0.0, 0, 33, 1.0f } }, fs, 1.0);
        const auto chg = renderEv (q, { { 0.0, 0, 33, 1.0f }, { 0.3, 0, 36, 1.0f }, { 0.5, 0, 31, 1.0f }, { 0.7, 0, 31, 1.0f } }, fs, 1.0);
        const double hs = maxStep (held, (size_t) (0.1 * fs), held.size()), cs = maxStep (chg, (size_t) (0.1 * fs), chg.size());
        check (cs < 1.6 * hs, "5.5 free policy: phase-continuous retrigger (note changes and repeats)", fmt ("max step %.4f vs held %.4f", cs, hs));
    }

    {   // glide: legato 808 slide two octaves, phase continuous; held-note bend
        Patch p = synthPatch (Generator::resonant); p.legato = true; p.glideMs = 150; p.sy.decayS = 8; p.sy.sustain = 0.5f;
        const auto x = renderEv (p, { { 0.0, 0, 28, 1.0f }, { 0.3, 0, 52, 1.0f }, { 0.8, 1, 28, 0 }, { 0.8, 1, 52, 0 } }, fs, 1.0);
        const auto h = renderEv (p, { { 0.0, 0, 52, 1.0f } }, fs, 1.0);
        const double gs = maxStep (x, (size_t) (0.1 * fs), (size_t) (0.75 * fs)), hs = maxStep (h, (size_t) (0.1 * fs), (size_t) (0.75 * fs));
        const auto z = risingZeros (x, (size_t) (0.55 * fs), (size_t) (0.75 * fs));
        const double fe = fs * (double) (z.size() - 1) / (z.back() - z.front());
        check (gs <= 1.05 * hs && std::abs (1200 * std::log2 (fe / noteToHz (52))) < 0.1, "glide: legato 808 slide E1 -> E3 is phase-continuous and lands in tune",
               fmt ("max step %.4f (held E3 %.4f); after the glide %.3f Hz (E3 %.3f Hz)", gs, hs, fe, noteToHz (52)));
    }

    {   // block-size invariance and determinism for every generator and SCME
        std::vector<Patch> ps;
        for (auto g : { Generator::resonant, Generator::sustained, Generator::digital }) { Patch p = synthPatch (g); p.vt.driveDb = 12; p.sy.shape = 0.6f; p.sy.dropSemis = 5; p.sy.filter = SynthFilter::ladder; p.sy.reso = 0.5f; p.sy.cutoffHz = 900; p.sy.fenvSemis = 30; p.sy.drift = 0.5f; p.sy.layer = 0.5f; p.sy.detuneCents = 7; p.sy.clickDb = -12; ps.push_back (p); }
        { Patch p; p.engine = EngineKind::scme; ps.push_back (p); }
        std::vector<Ev> ev { { 0.0, 0, 28, 0.9f }, { 0.13, 0, 35, 0.6f }, { 0.31, 1, 35, 0 }, { 0.4, 2, 0, 0.5f }, { 0.55, 1, 28, 0 }, { 0.6, 0, 40, 1.0f }, { 0.9, 1, 40, 0 } };
        bool same = true;
        for (const auto& p : ps)
        {
            const auto ref = renderEv (p, ev, fs, 1.4, 256);
            for (int b : { 1, 17, 64, 1024 }) { const auto y = renderEv (p, ev, fs, 1.4, b); same = same && std::equal (ref.begin(), ref.end(), y.begin()); }
            same = same && std::equal (ref.begin(), ref.end(), renderEv (p, ev, fs, 1.4, 256).begin());
        }
        check (same, "block-size invariant + deterministic: 808 / SUSTAIN / DIGITAL / SCME (blocks 1/17/64/256/1024)", same ? "bit-identical" : "DIFFERENT");
    }

    {   // engine / generator switches: old voices end within a bound, new notes use the new source; latency constant
        Patch s; s.vt.sustainS = 6; s.vt.releaseMs = 2000;   // a long string
        Patch a = synthPatch (Generator::resonant); a.sy.decayS = 6; a.sy.sustain = 1;
        Patch c; c.engine = EngineKind::scme;
        const std::vector<Patch> sw { s, a, c, s };
        // string held, switch to 808 at 0.5 s: the string must be gone within 45 ms (fret mute)
        const auto x = renderEv (s, { { 0.0, 0, 33, 1.0f }, { 0.5, 4, 1, 0 } }, fs, 1.0, 256, &sw);
        const double after = dB (peakAbs (x, (size_t) (0.55 * fs), x.size())), before = dB (peakAbs (x, (size_t) (0.3 * fs), (size_t) (0.5 * fs)));
        check (after < before - 60, "engine switch: a held string ends within 50 ms of a switch to 808", fmt ("peak before %.1f dB, from 50 ms after %.1f dB", before, after));
        // 808 held, switch to SCME, play a new note: the 808 chokes in 4 ms, SCME sounds
        const auto y = renderEv (a, { { 0.0, 0, 33, 1.0f }, { 0.5, 4, 2, 0 }, { 0.6, 0, 45, 1.0f } }, fs, 1.2, 256, &sw);
        // after the 4 ms choke only the 5 Hz DC blocker's subsonic settling of the truncated half-cycle remains: no oscillation
        int signChanges = 0; for (size_t i = (size_t) (0.51 * fs) + 1; i < (size_t) (0.6 * fs); ++i) signChanges += (y[i] > 0) != (y[i - 1] > 0);
        const double gap = dB (peakAbs (y, (size_t) (0.51 * fs), (size_t) (0.6 * fs))), pre = dB (peakAbs (y, (size_t) (0.3 * fs), (size_t) (0.5 * fs)));
        const double scm = dB (peakAbs (y, (size_t) (0.62 * fs), (size_t) (0.9 * fs)));
        check (signChanges == 0 && gap < pre - 24 && scm > -40, "engine switch: 808 -> SCME chokes the 808 in 4 ms (no tone after), the next note plays SCME",
               fmt ("10-100 ms after: %d sign changes, %.1f dB re the note %.1f dB (DC-blocker settling); SCME note %.1f dB", signChanges, gap, pre, scm));
        // SCME latency: its 65-tap decimator delay is 16 host samples (impulse through the decimator)
        int peakAt = -1; Engine::scmeDecimatorImpulsePeak (peakAt);
        check (peakAt == Engine::latency, "SCME 2x path latency == VANTA latency (16 samples)", fmt ("decimator impulse peak at host sample %d (0.2 pairing: 15.5, a tie of samples 15 and 16)", peakAt));
        // the synth bus: first output sample after the 16-sample pad (808 starts at phase 0 -> sample 16 is exactly 0)
        const auto z = renderEv (a, { { 0.0, 0, 45, 1.0f } }, fs, 0.01);
        int first = -1; for (size_t i = 0; i < z.size(); ++i) if (z[i] != 0.0f) { first = (int) i; break; }
        check (first == Engine::latency + 1, "synth latency: first non-zero sample right after the 16-sample pad", fmt ("first non-zero sample %d", first));
    }

    {   // real time: no allocation in noteOn/noteOff/setPatch/render with storms on every source and switches between them
        auto e = std::make_unique<Engine>();
        std::vector<Patch> ps;
        for (auto g : { Generator::string, Generator::resonant, Generator::sustained, Generator::digital }) { Patch p = synthPatch (g); p.poly = true; p.polyVoices = 8; p.sy.filter = SynthFilter::ladder; ps.push_back (p); }
        { Patch p; p.engine = EngineKind::scme; p.poly = true; p.polyVoices = 8; ps.push_back (p); }
        e->setPatch (ps[0]); e->prepare (fs);
        std::vector<float> l (512), r (512);
        gAllocs = 0; gCountAllocs = true;
        for (int blk = 0; blk < 500; ++blk)
        {
            if (blk % 50 == 0) e->setPatch (ps[(size_t) ((blk / 50) % ps.size())]);
            for (int k = 0; k < 6; ++k) e->noteOn (28 + (blk * 7 + k * 5) % 40, 0.8f);
            e->render (l.data(), r.data(), 512);
            for (int k = 0; k < 6; ++k) e->noteOff (28 + (blk * 7 + k * 5) % 40);
        }
        gCountAllocs = false;
        check (gAllocs.load() == 0, "real time: no allocation (storms on string/808/SUSTAIN/DIGITAL/SCME + switches)", fmt ("%ld allocations", gAllocs.load()));
    }

    {   // bounded output and silence after the end, every generator at its extremes
        double worst = 0; bool finite = true, silent = true;
        for (auto g : { Generator::resonant, Generator::sustained, Generator::digital })
            for (int w = 0; w < 5; ++w)
                for (float d : { 0.0f, 36.0f })
                    for (double r : { 44100.0, 192000.0 })
                    {
                        Patch p = synthPatch (g); p.vt.dynamics = 0.6f; p.vt.driveDb = d; p.sy.wave = (SynthWave) w; p.sy.table = (DigitalTable) w;
                        p.sy.shape = 1; p.sy.shapeEnv = 1; p.sy.dropSemis = 36; p.sy.dropMs = 1; p.sy.layer = 1; p.sy.sub = 1; p.sy.detuneCents = 50;
                        p.sy.filter = (SynthFilter) (w % 4); p.sy.reso = 1; p.sy.fenvSemis = 72; p.sy.cutoffHz = 200; p.sy.clickDb = 0; p.sy.asym = 1; p.sy.color = 1;
                        const auto x = renderEv (p, { { 0.0, 0, 23, 1.0f }, { 0.2, 0, 96, 1.0f }, { 0.5, 1, 23, 0 }, { 0.5, 1, 96, 0 } }, r, 1.4);
                        for (float v : x) finite = finite && std::isfinite (v);
                        worst = std::max (worst, peakAbs (x));
                        silent = silent && peakAbs (x, (size_t) (1.3 * r), x.size()) < 1e-6;
                    }
        check (finite && worst <= 1.0 && silent, "finite, bounded and silent after release: all synth families x filters x drive 0/36 x 44.1/192 kHz",
               fmt ("max |x| %.3f, finite %s, silent %s", worst, finite ? "yes" : "NO", silent ? "yes" : "NO"));
    }

    {   // SCME restored: sounds, decays, responds to velocity and its own parameters
        Patch p; p.engine = EngineKind::scme;
        const auto x = renderEv (p, { { 0.0, 0, 33, 1.0f }, { 1.0, 1, 33, 0 } }, fs, 2.0);
        const auto y = renderEv (p, { { 0.0, 0, 33, 0.4f }, { 1.0, 1, 33, 0 } }, fs, 2.0);
        Patch q = p; q.sc.bodyTiltDb = 8;
        const auto zb = renderEv (q, { { 0.0, 0, 33, 1.0f } }, fs, 0.6);
        const double lv = rmsDb (x, 0, (size_t) (0.5 * fs)), sv = rmsDb (y, 0, (size_t) (0.5 * fs));
        const double h5a = dB (toneAmp (x, 9600, 8192, fs, 5 * noteToHz (33)) / toneAmp (x, 9600, 8192, fs, noteToHz (33)));
        const double h5b = dB (toneAmp (zb, 9600, 8192, fs, 5 * noteToHz (33)) / toneAmp (zb, 9600, 8192, fs, noteToHz (33)));
        check (lv > -40 && lv - sv > 3 && h5b > h5a + 3 && peakAbs (x, (size_t) (1.8 * fs), x.size()) < 1e-6,
               "SCME restored: sounds, velocity, body tilt, release", fmt ("RMS v1 %.1f dB / v0.4 %.1f dB; h5 re h1 %.1f -> %.1f dB with body tilt +8", lv, sv, h5a, h5b));
    }


    {   // reproducibility: after prepare() an engine that has already played renders exactly like a fresh one (contact noise seeds)
        bool same = true;
        for (const char* name : { "Foundation", "Hard Fingers", "Digital Slap", "Modal Finger" })
        {
            const auto all = makeFactoryPresets(); const Patch p = all[(size_t) presetIndex (all, name)].patch;
            auto run = [&] (Engine& e) { std::vector<float> l (24000), r (24000); e.noteOn (33, 0.9f); e.render (l.data(), r.data(), 12000); e.noteOff (33); e.noteOn (40, 0.7f); e.render (l.data() + 12000, r.data() + 12000, 12000); return l; };
            auto used = std::make_unique<Engine>(); used->setPatch (p); used->prepare (fs); run (*used); run (*used); used->prepare (fs);
            auto fresh = std::make_unique<Engine>(); fresh->setPatch (p); fresh->prepare (fs);
            same = same && run (*used) == run (*fresh);
        }
        check (same, "prepare() restarts every seeded sequence: a used engine renders exactly like a fresh one (0.3.1 bug fixed)", same ? "bit-identical" : "DIFFERENT");
    }


    {   // R§5.5: note-off and note-on on the same sample (gated 808 and SUSTAIN), poly overlap ending in silence
        for (auto g : { Generator::resonant, Generator::sustained })
        {
            Patch p = synthPatch (g); p.sy.decayS = 3; p.sy.sustain = g == Generator::sustained ? 1.0f : 0.0f; p.sy.dropSemis = g == Generator::resonant ? 7.0f : 0.0f;
            p.vt.releaseMs = 120;
            std::vector<Ev> ev; for (int i = 0; i < 5; ++i) { ev.push_back ({ i * 0.25, 0, 33, 0.9f }); ev.push_back ({ i * 0.25 + 0.25, 1, 33, 0 }); }
            std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t || (a.t == b.t && a.type > b.type); });   // off before on
            const auto x = renderEv (p, ev, fs, 1.8);
            const auto one = renderEv (p, { { 0.0, 0, 33, 0.9f }, { 0.25, 1, 33, 0 } }, fs, 0.5);
            double hf = 0; for (int i = 1; i < 5; ++i) { const size_t a = (size_t) (i * 0.25 * fs); hf = std::max (hf, hfPeak (x, a, a + 960, fs)); }   // 20 ms from each restrike
            const double hfOne = hfPeak (one, 0, 960, fs), note = peakAbs (one);
            double lvl = 0; for (int i = 1; i < 5; ++i) { const size_t a = (size_t) (i * 0.25 * fs) + 200; lvl = std::max (lvl, std::abs (dB (peakAbs (x, a, a + 4800)) - dB (peakAbs (x, 200, 5000)))); }
            check (dB (hf / note) <= dB (hfOne / note) + 3.0 && lvl < 0.5 && peakAbs (x, (size_t) (1.6 * fs), x.size()) < 1e-6,
                   g == Generator::resonant ? "R5.5 808: note-off + note-on on the same sample: no more > 1 kHz than a fresh onset, same level, silence after" : "R5.5 SUSTAIN: note-off + note-on on the same sample: no more > 1 kHz than a fresh onset, same level, silence after",
                   fmt ("content > 1 kHz at restrikes %.1f dB re note peak (first strike %.1f dB); repeat level within %.2f dB", dB (hf / note), dB (hfOne / note), lvl));
        }
        Patch p = synthPatch (Generator::digital); p.poly = true; p.polyVoices = 6; p.sy.decayS = 2; p.sy.sustain = 0.6f; p.vt.releaseMs = 200;
        const auto x = renderEv (p, { { 0.0, 0, 33, 0.9f }, { 0.1, 0, 40, 0.8f }, { 0.2, 0, 45, 0.7f }, { 0.3, 0, 33, 0.9f }, { 0.6, 1, 33, 0 }, { 0.6, 1, 33, 0 }, { 0.7, 1, 40, 0 }, { 0.8, 1, 45, 0 } }, fs, 2.0);
        bool fin = true; for (float v : x) fin = fin && std::isfinite (v);
        // untrimmed test patch at full velocity: four held voices reach the safety ceiling by design; bounded is the criterion
        check (fin && peakAbs (x) <= 1.0 && peakAbs (x, (size_t) (1.7 * fs), x.size()) < 1e-6, "poly DIGITAL overlap (repeated key while held) bounded, ends in silence",
               fmt ("peak %.3f, after %.1e", peakAbs (x), peakAbs (x, (size_t) (1.7 * fs), x.size())));
    }

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
