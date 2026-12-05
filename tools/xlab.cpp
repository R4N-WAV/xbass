// xlab - X 0.5.0 experiment harness (VANTA_DSP_Research_and_Architecture_0.5.0.md). Offline only; it never changes
// shipping defaults. Candidates are recalled through Patch::syInternal (internal switches, defaults = 0.4.0).
//
//   xlab --identity          machine, compiler and flags of this build (freeze with every CSV)
//   xlab --e1bands           companion section 1 table: sub [20,120) / phone [150,1000) power shares, E1, 3 windows
//   xlab --history           handoff section 4 E1 150-1000 Hz shares (historical fixture reconstruction)
//   xlab --ladder-fixture    handoff section 7.1: saw E1, cutoff 400 Hz, key track 0, Lock off, Resonance 0/30/60/90 %
//   xlab --ladder-scalar     companion section 2 scalar experiment (old sqrt makeup, A, B, C)
//   xlab --ladder-sweep      section 2 G: r in 0.05 steps x input levels x candidates (CSV)
//   xlab --ladder-linear     small-signal response: DC gain, resonance peak frequency / height, ring-down, boundedness
//   xlab --ladder-alias      A4 ladder alias (Blackman-Harris, xrender --alias fixture) per candidate at 44.1/48/384 kHz
//   xlab --ladder-engine     stock voice E1 fixture per candidate x resonance (fundamental, sub/phone shares)
#include "RenderUtil.h"
#include <chrono>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <filesystem>
#include <functional>
#include <iomanip>

using namespace xe;
using namespace xe::synth;

namespace
{
// ------------------------------------------------------------------------------------------------ analysis
// periodic 4-term Blackman-Harris (0.35875, -0.48829, +0.14128, -0.01168)
inline double bhPeriodic (size_t n, size_t N)
{
    const double u = kTwoPi * (double) n / (double) N;
    return 0.35875 - 0.48829 * std::cos (u) + 0.14128 * std::cos (2 * u) - 0.01168 * std::cos (3 * u);
}
struct Shares { double sub, phone, total; };
// power shares in [20,120) and [150,1000) re [20,20000), bins by centre frequency, periodic BH, no padding
Shares bandShares (const std::vector<float>& x, size_t a, size_t N, double fs)
{
    std::vector<std::complex<double>> b (N);
    for (size_t i = 0; i < N; ++i) b[i] = bhPeriodic (i, N) * (a + i < x.size() ? (double) x[a + i] : 0.0);
    xt::fft (b);
    double sub = 0, ph = 0, tot = 0;
    for (size_t k = 1; k < N / 2; ++k)
    {
        const double f = (double) k * fs / (double) N, p = std::norm (b[k]);
        if (f >= 20 && f < 20000) tot += p;
        if (f >= 20 && f < 120) sub += p;
        if (f >= 150 && f < 1000) ph += p;
    }
    auto db = [&] (double v) { return 10 * std::log10 (std::max (v, 1e-300) / std::max (tot, 1e-300)); };
    return { db (sub), db (ph), tot };
}
// periodic-Hann complex demodulator at f: 2 |sum w y e^{-i theta}| / sum w  (amplitude, dBFS)
double demodDb (const std::vector<double>& x, size_t a, size_t b, double fs, double f)
{
    double re = 0, im = 0, ws = 0; const size_t N = b - a;
    for (size_t i = 0; i < N; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) N);
        const double th = kTwoPi * f * (double) (a + i) / fs;
        re += w * x[a + i] * std::cos (th); im -= w * x[a + i] * std::sin (th); ws += w;
    }
    return 20 * std::log10 (std::max (1e-300, 2 * std::sqrt (re * re + im * im) / ws));
}
double demodDbF (const std::vector<float>& x, size_t a, size_t b, double fs, double f)
{
    std::vector<double> d (x.begin(), x.end()); return demodDb (d, a, std::min (b, d.size()), fs, f);
}
double peakAbs (const std::vector<float>& x) { double p = 0; for (float v : x) p = std::max (p, (double) std::abs (v)); return p; }
double h2aBH (const std::vector<float>& x, size_t start, double fs, double f0)   // xrender --alias metric, unchanged
{
    const size_t N = 1 << 16; std::vector<std::complex<double>> a (N);
    for (size_t i = 0; i < N; ++i) a[i] = bhPeriodic (i, N) * (start + i < x.size() ? x[start + i] : 0.0f);
    xt::fft (a); double harm = 0, rest = 0;
    for (size_t k = 1; k < N / 2; ++k)
    {
        const double f = (double) k * fs / (double) N; if (f < 20 || f > 20000) continue;
        const double h = f / f0, d = std::abs (h - std::round (h)) * f0;
        ((d < 8.0 * fs / (double) N) ? harm : rest) += std::norm (a[k]);
    }
    return 10 * std::log10 (harm / std::max (1e-30, rest));
}
const std::vector<FactoryPreset>& presets() { static const auto all = makeFactoryPresets(); return all; }
Patch preset (const char* name)
{
    const int i = presetIndex (presets(), name);
    if (i < 0) { std::fprintf (stderr, "no preset %s\n", name); std::exit (2); }
    return presets()[(size_t) i].patch;
}
Patch synBase (Generator g)
{
    Patch p; p.generator = g; p.macros = {}; p.vt.dynamics = 0; p.vt.velTone = 0; p.vt.driveDb = 0; p.vt.levelDb = 0;
    p.sy.decayS = 30; p.sy.sustain = 1; p.sy.punch = 0; p.sy.clickDb = -60; return p;
}
const char* compName (int c) { static const char* n[] = { "legacy-sqrt", "A-input", "B-hpfb", "C-parallel" }; return n[c & 3]; }

// ------------------------------------------------------------------------------------------------ --identity
int identity()
{
    std::printf ("compiler: %s\n", __VERSION__);
#if defined(__OPTIMIZE__)
    std::printf ("optimized: yes\n");
#endif
#if defined(NDEBUG)
    std::printf ("NDEBUG: yes\n");
#endif
    std::printf ("flags (CMake Release, engine): -O3 -DNDEBUG -ffp-contract=off -Wall -Wextra -Wpedantic -Wshadow -Wconversion\n");
    std::ifstream ci ("/proc/cpuinfo"); std::string line; int cores = 0; std::string model;
    while (std::getline (ci, line)) { if (line.rfind ("model name", 0) == 0) { ++cores; if (model.empty()) model = line.substr (line.find (':') + 2); } }
    std::printf ("cpu: %s (%d logical)\n", model.c_str(), cores);
    std::ifstream os ("/proc/sys/kernel/osrelease"); std::getline (os, line); std::printf ("kernel: %s\n", line.c_str());
    std::printf ("note: this is a cloud Linux container, NOT the reference machine; timings here are not release evidence\n");
    return 0;
}

// ------------------------------------------------------------------------------------------------ --e1bands
int e1bands()
{
    std::printf ("preset,base_drive,window_s,sub_db,phone_db\n");
    for (const char* name : { "Crunch 808", "Phone Growl 808" })
        for (int dr = 0; dr < 2; ++dr)
        {
            Patch p = preset (name);
            if (dr) p.vt.driveDb = 36;
            const auto s = xt::renderPhrase (p, { { 0, 2, 28, 1.0f } }, 48000, 2);
            for (double t : { 0.0, 0.10, 0.35 })
            {
                const auto sh = bandShares (s.l, (size_t) std::lround (t * 48000), 8192, 48000);
                std::printf ("%s,%s,%.2f,%.3f,%.3f\n", name, dr ? "36" : "factory", t, sh.sub, sh.phone);
            }
        }
    return 0;
}

// ------------------------------------------------------------------------------------------------ --history
// The handoff's historical 150-1000 Hz E1 shares were produced by an ad-hoc run that is not in the repository. Report the
// same six presets under a few explicit fixtures; the matching fixture (if any) is named in the CSV, never assumed.
int history()
{
    struct Fx { const char* id; double t0; size_t N; bool hann; };
    const Fx fx[] = { { "bh8192@0.00", 0.0, 8192, false }, { "bh8192@0.10", 0.10, 8192, false }, { "bh8192@0.35", 0.35, 8192, false },
                      { "bh32768@0.10", 0.10, 32768, false }, { "bh65536@0.00", 0.0, 65536, false } };
    std::printf ("preset,fixture,phone_db,sub_db,handoff_phone_db\n");
    const std::pair<const char*, double> ref[] = { { "Clean 808", -44.2 }, { "Phone Growl 808", -23.1 }, { "Crunch 808", -17.4 },
                                                   { "Clipped 808", -11.3 }, { "Fat Sub", -21.4 }, { "Sine Sub", -110.7 } };
    for (const auto& r : ref)
    {
        const auto s = xt::renderPhrase (preset (r.first), { { 0, 2, 28, 1.0f } }, 48000, 2);
        for (const auto& f : fx)
        {
            const auto sh = bandShares (s.l, (size_t) std::lround (f.t0 * 48000), f.N, 48000);
            std::printf ("%s,%s,%.2f,%.2f,%.1f\n", r.first, f.id, sh.phone, sh.sub, r.second);
        }
    }
    return 0;
}

// ------------------------------------------------------------------------------------------------ ladder fixtures
Patch ladderFixture (double reso, int comp, double aux = 0)
{
    Patch p = synBase (Generator::sustained); p.sy.wave = SynthWave::saw; p.sy.shape = 0.5f;
    p.sy.filter = SynthFilter::ladder; p.sy.cutoffHz = 400; p.sy.keyTrack = 0; p.sy.reso = (float) reso; p.sy.subLock = false;
    p.syInternal.ladderComp = comp; p.syInternal.ladderAuxRatio = aux;
    return p;
}
int ladderFixtureReport()
{
    // the handoff number was measured with Hann 32768 at 0.1 s on an E1 saw (shape 0.5, the classic 1/k frame)
    std::printf ("shape,reso,fund_dbfs_hann32768@0.1s,fund_dbfs_demod_1-2s\n");
    for (float shape : { 0.0f, 0.5f, 1.0f })
        for (double r : { 0.0, 0.3, 0.6, 0.9 })
        {
            Patch p = ladderFixture (r, 0); p.sy.shape = shape;
            const auto s = xt::renderPhrase (p, { { 0, 2.5, 28, 1.0f } }, 48000, 2.2);
            const double f0 = noteToHz (28);
            double re = 0, im = 0, ws = 0;
            for (size_t i = 0; i < 32768; ++i)
            { const double h = 0.5 - 0.5 * std::cos (kTwoPi * (double) i / 32767.0); re += h * s.l[4800 + i] * std::cos (kTwoPi * f0 * (double) i / 48000); im -= h * s.l[4800 + i] * std::sin (kTwoPi * f0 * (double) i / 48000); ws += h; }
            std::printf ("%.1f,%.2f,%.2f,%.2f\n", shape, r, 20 * std::log10 (2 * std::sqrt (re * re + im * im) / ws), demodDbF (s.l, 48000, 96000, 48000, f0));
        }
    return 0;
}

// scalar experiment input: x = 0.2 sum_{k=1}^{24} sin(k theta) / k, theta = 2 pi 41.2034446141 n / 48000
std::vector<double> scalarSaw (double amp, double fs, double seconds, double f0 = 41.2034446141)
{
    std::vector<double> x ((size_t) (fs * seconds));
    for (size_t n = 0; n < x.size(); ++n)
    {
        const double th = kTwoPi * f0 * (double) n / fs; double v = 0;
        for (int k = 1; k <= 24; ++k) v += std::sin (k * th) / k;
        x[n] = amp * v;
    }
    return x;
}
std::vector<double> runCand (const std::vector<double>& x, int comp, double fc, double K, double fAux, double fs)
{
    LadderCandidate L; Ladder Lg; std::vector<double> y (x.size());
    const double g = std::tan (kPi * fc / fs), ga = std::tan (kPi * std::min (fAux, 0.45 * fs) / fs);
    for (size_t n = 0; n < x.size(); ++n)
        y[n] = comp == 0 ? Lg.tick (x[n], g, K) * std::sqrt (1.0 + K) : L.tick ((LadderComp) comp, x[n], g, K, ga);
    return y;
}
int ladderScalar()
{
    const double fs = 48000, f0 = 41.2034446141;
    const auto x = scalarSaw (0.2, fs, 2.0);
    std::printf ("r,stock_sqrt,A_input,B_hpfb_0.75f0,C_parallel_2f0   (dB change re each path at r = 0)\n");
    double base[4] {};
    for (double r : { 0.0, 0.3, 0.6, 0.9, 1.0 })
    {
        double v[4];
        for (int c = 0; c < 4; ++c)
        {
            const auto y = runCand (x, c, 400, 3.9 * r, c == 2 ? 0.75 * f0 : 2 * f0, fs);
            v[c] = demodDb (y, 48000, 96000, fs, f0);
            if (r == 0.0) base[c] = v[c];
        }
        if (r == 0.0) std::printf ("0.00 (abs dBFS),%.3f,%.3f,%.3f,%.3f\n", v[0], v[1], v[2], v[3]);
        else std::printf ("%.2f,%+.3f,%+.3f,%+.3f,%+.3f\n", r, v[0] - base[0], v[1] - base[1], v[2] - base[2], v[3] - base[3]);
    }
    return 0;
}

// candidate list for sweeps: (comp, aux ratio)
struct Cand { int comp; double aux; std::string id; };
std::vector<Cand> candidates()
{
    return { { 0, 0, "legacy-sqrt" }, { 1, 0, "A-input" },
             { 2, 0.5, "B-hpfb-0.5f0" }, { 2, 0.75, "B-hpfb-0.75f0" }, { 2, 1.0, "B-hpfb-1.0f0" },
             { 3, 2, "C-par-2f0" }, { 3, 4, "C-par-4f0" }, { 3, 8, "C-par-8f0" } };
}

// --ladder-sweep: scalar saw (companion input shape) at peak levels -36/-18/-6 dBFS and 0 dBFS (stock voice input level is
// ~0 dBFS peak before the voice gain: the ladder input is A (sin + residual), A <= 1), fc 400 Hz, r 0..1 step 0.05.
int ladderSweep()
{
    const double fs = 48000, f0 = 41.2034446141;
    const auto unit = scalarSaw (1.0, fs, 2.0);
    double pk = 0; for (double v : unit) pk = std::max (pk, std::abs (v));
    std::printf ("cand,in_peak_dbfs,r,fund_change_db,out_peak_dbfs,max_newton_iters\n");
    for (const auto& c : candidates())
        for (double lev : { -36.0, -18.0, -6.0, 0.0 })
        {
            std::vector<double> x (unit); for (auto& v : x) v *= std::pow (10.0, lev / 20.0) / pk;
            double base = 0;
            for (int i = 0; i <= 20; ++i)
            {
                const double r = 0.05 * i, K = 3.9 * r;
                LadderCandidate L; Ladder Lg; std::vector<double> y (x.size()); int maxIt = 0;
                const double g = std::tan (kPi * 400 / fs), ga = std::tan (kPi * std::min (c.aux * f0, 0.45 * fs) / fs);
                double opk = 0;
                for (size_t n = 0; n < x.size(); ++n)
                {
                    y[n] = c.comp == 0 ? Lg.tick (x[n], g, K) * std::sqrt (1.0 + K) : L.tick ((LadderComp) c.comp, x[n], g, K, ga);
                    maxIt = std::max (maxIt, L.lastIters); opk = std::max (opk, std::abs (y[n]));
                }
                const double v = demodDb (y, 48000, 96000, fs, f0);
                if (i == 0) base = v;
                std::printf ("%s,%.0f,%.2f,%+.3f,%.2f,%d\n", c.id.c_str(), lev, r, v - base, 20 * std::log10 (std::max (opk, 1e-30)), c.comp == 0 ? -1 : maxIt);
            }
        }
    return 0;
}

// --ladder-linear: small-signal behaviour at fc 400 Hz, f0 = E1 (aux corners relative to it).
//   DC gain and |H| peak from a -80 dBFS impulse response (FFT 65536); ring-down: excite with a 1-sample impulse scaled so
//   the initial ring amplitude is equal across candidates, report time to -60 dB re that ring; boundedness: random initial
//   states, zero input, 10 s, peak of the last second (limit cycle check).
int ladderLinear()
{
    const double fs = 48000, f0 = noteToHz (28);
    std::printf ("cand,r,dc_gain_db,peak_hz,peak_db_re_dc,peak_db_abs,ring_t60_ms,zero_input_last_s_peak\n");
    for (const auto& c : candidates())
        for (double r : { 0.0, 0.3, 0.6, 0.9, 1.0 })
        {
            const double K = 3.9 * r, g = std::tan (kPi * 400 / fs), ga = std::tan (kPi * std::min (c.aux * f0, 0.45 * fs) / fs);
            const size_t N = 1 << 16; std::vector<std::complex<double>> h (N);
            const double amp = 1e-4;
            { LadderCandidate L; Ladder Lg;
              for (size_t n = 0; n < N; ++n) { const double x = n == 0 ? amp : 0.0; h[n] = (c.comp == 0 ? Lg.tick (x, g, K) * std::sqrt (1.0 + K) : L.tick ((LadderComp) c.comp, x, g, K, ga)) / amp; } }
            xt::fft (h);
            double pkDb = -999, pkHz = 0;
            for (size_t k = 1; k < N / 2; ++k) { const double d = 20 * std::log10 (std::abs (h[k])); const double f = (double) k * fs / (double) N; if (f > 20 && f < 5000 && d > pkDb) { pkDb = d; pkHz = f; } }
            const double dc = 20 * std::log10 (std::abs (h[0]));
            // ring-down: impulse, envelope via |y| running max over 5 ms blocks
            double t60 = 0;
            { LadderCandidate L; Ladder Lg; std::vector<double> y (fs * 2);
              for (size_t n = 0; n < y.size(); ++n) { const double x = n == 0 ? 0.05 : 0.0; y[n] = c.comp == 0 ? Lg.tick (x, g, K) * std::sqrt (1.0 + K) : L.tick ((LadderComp) c.comp, x, g, K, ga); }
              const size_t B = 240; double e0 = 0; for (size_t n = 480; n < 480 + B; ++n) e0 = std::max (e0, std::abs (y[n]));   // 10-15 ms: ring amplitude
              for (size_t a = 480; a + B < y.size(); a += B) { double e = 0; for (size_t n = a; n < a + B; ++n) e = std::max (e, std::abs (y[n])); if (e < e0 * 1e-3) { t60 = (double) (a - 480) / fs * 1000; break; } }
              if (t60 == 0) t60 = 9999; }
            double tail = 0;
            { LadderCandidate L; Ladder Lg; Rng rng; rng.s = 0xC0FFEEu;
              for (int i = 0; i < 4; ++i) { L.s[i] = 2.0 * rng.next(); Lg.s[i] = L.s[i]; } L.q = rng.next();
              for (size_t n = 0; n < (size_t) (10 * fs); ++n) { const double y = c.comp == 0 ? Lg.tick (0.0, g, K) * std::sqrt (1.0 + K) : L.tick ((LadderComp) c.comp, 0.0, g, K, ga); if (n > 9 * fs) tail = std::max (tail, std::abs (y)); } }
            std::printf ("%s,%.1f,%.3f,%.1f,%.2f,%.2f,%.0f,%.3g\n", c.id.c_str(), r, dc, pkHz, pkDb - dc, pkDb, t60, tail);
        }
    return 0;
}

int ladderAlias()
{
    std::printf ("cand,fs,bh_h2a_db,peak_dbfs\n");
    for (const auto& c : candidates())
        for (double fs : { 44100.0, 48000.0, 384000.0 })
        {
            Patch p = synBase (Generator::sustained); p.sy.wave = SynthWave::saw; p.sy.shape = 1; p.vt.driveDb = 24;
            p.sy.filter = SynthFilter::ladder; p.sy.cutoffHz = 3000; p.sy.reso = 0.7f; p.sy.keyTrack = 0;
            p.syInternal.ladderComp = c.comp; p.syInternal.ladderAuxRatio = c.aux;
            const auto s = xt::renderPhrase (p, { { 0.0, 2.0, 69, 1.0f } }, fs, 2.0);
            std::printf ("%s,%.0f,%.1f,%.2f\n", c.id.c_str(), fs, h2aBH (s.l, (size_t) (0.5 * fs), fs, noteToHz (69)), 20 * std::log10 (peakAbs (s.l)));
        }
    return 0;
}

// stock-voice E1 fixture through the engine: fundamental (demod 1-2 s), shares at 0.10 / 0.35 s, delivered peak, ceiling duty
int ladderEngine()
{
    std::printf ("cand,reso,fund_dbfs,fund_change_db,sub_db@0.10,phone_db@0.10,sub_db@0.35,phone_db@0.35,peak_dbfs,ceiling_duty\n");
    for (const auto& c : candidates())
    {
        double base = 0;
        for (int i = 0; i <= 20; ++i)
        {
            const double r = 0.05 * i;
            const auto s = xt::renderPhrase (ladderFixture (r, c.comp, c.aux), { { 0, 2.5, 28, 1.0f } }, 48000, 2.2);
            const double f = demodDbF (s.l, 48000, 96000, 48000, noteToHz (28));
            if (i == 0) base = f;
            const auto a = bandShares (s.l, 4800, 8192, 48000), b = bandShares (s.l, 16800, 8192, 48000);
            size_t duty = 0; for (float v : s.l) duty += std::abs (v) > 0.95f ? 1 : 0;
            std::printf ("%s,%.2f,%.3f,%+.3f,%.2f,%.2f,%.2f,%.2f,%.2f,%.5f\n", c.id.c_str(), r, f, f - base, a.sub, a.phone, b.sub, b.phone,
                         20 * std::log10 (peakAbs (s.l)), (double) duty / (double) s.l.size());
        }
    }
    return 0;
}

// ------------------------------------------------------------------------------------------------ --drive (section 3)
// Signed fundamental change re the undriven render, sub / phone shares at 0.10 and 0.35 s, delivered peak, H2/H1.
struct DriveRow { double fund, sub10, ph10, sub35, ph35, peak, h2h1; };
DriveRow measureDrive (const std::vector<float>& x, double f0, double fund0)
{
    DriveRow r {};
    std::vector<double> d (x.begin(), x.end());
    r.fund = demodDb (d, 24000, 48000, 48000, f0) - fund0;
    const auto a = bandShares (x, 4800, 8192, 48000), b = bandShares (x, 16800, 8192, 48000);
    r.sub10 = a.sub; r.ph10 = a.phone; r.sub35 = b.sub; r.ph35 = b.phone;
    r.peak = 20 * std::log10 (peakAbs (x));
    r.h2h1 = demodDb (d, 24000, 48000, 48000, 2 * f0) - demodDb (d, 24000, 48000, 48000, f0);
    return r;
}
int drive()
{
    const double fs = 48000;
    std::printf ("section,source,note,drive_db,variant,fund_change_db,sub@0.10,phone@0.10,sub@0.35,phone@0.35,peak_dbfs,h2_re_h1_db,lambda_note\n");
    // ---- A. filter off: 808 growl 0.3 and SUSTAIN saw, E1 and E2 (octave twin)
    for (int src = 0; src < 2; ++src)
        for (int note : { 28, 40 })
        {
            Patch base = synBase (src == 0 ? Generator::resonant : Generator::sustained);
            base.sy.wave = SynthWave::saw; base.sy.shape = src == 0 ? 0.3f : 0.5f;
            const double f0 = noteToHz (note);
            const auto clean = xt::renderPhrase (base, { { 0, 2.5, note, 1.0f } }, fs, 1.2);
            std::vector<double> cd (clean.l.begin(), clean.l.end());
            const double fund0 = demodDb (cd, 24000, 48000, fs, f0);
            for (double db : { 6.0, 18.0, 36.0 })
            {
                struct V { const char* id; int harm; double cap; double asymLaw; };
                for (const V v : { V { "proj16", 16, 99, -1 }, V { "proj48", 48, 99, -1 }, V { "proj48+cap-6", 48, -6, -1 }, V { "proj48+cap-3", 48, -3, -1 }, V { "proj16+envasym1", 16, 99, 1.0 } })
                {
                    Patch p = base; p.vt.driveDb = (float) db; p.syInternal.driveHarm = v.harm; p.syInternal.shareCapDb = v.cap; p.syInternal.asymEnvMax = v.asymLaw;
                    const auto s = xt::renderPhrase (p, { { 0, 2.5, note, 1.0f } }, fs, 1.2);
                    const auto r = measureDrive (s.l, f0, fund0);
                    std::printf ("A-filter-off,%s,%d,%.0f,%s,%+.4f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,%s\n", src == 0 ? "808" : "saw", note, db, v.id, r.fund, r.sub10, r.ph10, r.sub35, r.ph35, r.peak, r.h2h1,
                                 v.cap < 0 && src == 1 ? "cap applies to 808 only" : "");
                }
                // split drive (0.3.1 string path: LR4 130 Hz, 2x ADAA) on the clean render, same g and make-up law
                vanta::SplitBandDrive sd; sd.prepare (fs, 130.0);
                const float g = (float) std::pow (10.0, db / 20.0), mk = (float) vanta::driveMakeup (g);
                std::vector<float> y (clean.l.size());
                for (size_t i = 0; i < y.size(); ++i) y[i] = sd.process (clean.l[i] / 0.95f * 4.0f, g, mk, 2) * 0.95f / 4.0f;
                std::vector<float> ya (y.begin() + 16, y.end());   // align the 16-sample stage latency
                const auto r = measureDrive (ya, f0, fund0);
                std::printf ("A-filter-off,%s,%d,%.0f,split130,%+.4f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,\n", src == 0 ? "808" : "saw", note, db, r.fund, r.sub10, r.ph10, r.sub35, r.ph35, r.peak, r.h2h1);
            }
        }
    // ---- B. factory 808 gates (companion section 1 windows): Phone Growl (factory drive) and Crunch (36 dB), E1
    for (const char* name : { "Phone Growl 808", "Crunch 808", "Clipped 808" })
        for (int dr = 0; dr < 2; ++dr)
        {
            Patch p0 = preset (name); if (dr) p0.vt.driveDb = 36;
            Patch c = p0; c.vt.driveDb = 0;
            const auto clean = xt::renderPhrase (c, { { 0, 2, 28, 1.0f } }, fs, 2);
            std::vector<double> cd (clean.l.begin(), clean.l.end());
            const double fund0 = demodDb (cd, 24000, 48000, fs, noteToHz (28));
            struct V { const char* id; int harm; double cap; };
            for (const V v : { V { "stock-proj16", 16, 99 }, V { "proj48", 48, 99 }, V { "proj48+cap-6", 48, -6 } })
            {
                Patch p = p0; p.syInternal.driveHarm = v.harm; p.syInternal.shareCapDb = v.cap;
                const auto s = xt::renderPhrase (p, { { 0, 2, 28, 1.0f } }, fs, 2);
                const auto r = measureDrive (s.l, noteToHz (28), fund0);
                std::printf ("B-preset,%s,28,%s,%s,%+.4f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,fund re same preset at 0 dB drive\n", name, dr ? "36" : "factory", v.id, r.fund, r.sub10, r.ph10, r.sub35, r.ph35, r.peak, r.h2h1);
            }
        }
    // ---- C. pre vs post with each preset's own resonant filter (Lock as stored, then Lock on), factory drive and 30 dB
    for (const char* name : { "Warm Saw", "Ladder Growl", "Acid Line" })
        for (double db : { -1.0, 30.0 })
            for (int lock = 0; lock < 2; ++lock)
                for (int place = 0; place < 2; ++place)
                {
                    Patch p = preset (name); if (db >= 0) p.vt.driveDb = (float) db; if (lock) p.sy.subLock = true;
                    p.syInternal.drivePlace = place;
                    Patch c = p; c.vt.driveDb = 0;
                    for (int note : { 28, 40 })
                    {
                        const auto clean = xt::renderPhrase (c, { { 0, 2, note, 1.0f } }, fs, 1.2);
                        std::vector<double> cd (clean.l.begin(), clean.l.end());
                        const double fund0 = demodDb (cd, 24000, 48000, fs, noteToHz (note));
                        const auto s = xt::renderPhrase (p, { { 0, 2, note, 1.0f } }, fs, 1.2);
                        const auto r = measureDrive (s.l, noteToHz (note), fund0);
                        std::printf ("C-placement,%s%s,%d,%s,%s,%+.4f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,fund re same patch undriven\n", name, lock ? " +Lock" : "", note,
                                     db < 0 ? "factory" : "30", place ? "post" : "pre", r.fund, r.sub10, r.ph10, r.sub35, r.ph35, r.peak, r.h2h1);
                    }
                }
    return 0;
}

// ------------------------------------------------------------------------------------------------ --round2 (section 5)
// Phone-ready blind round 2. Page material (neutral ids, no labels) -> <pageDir>; key, raw factory-gain copies and the
// matched-gain log -> <keyDir> (kept apart from the page). Sides are assigned from a recorded private seed.
std::vector<xt::Note> riffNotes (int transpose)
{
    std::vector<xt::Note> r = { { 0.00, 0.25, 28, 1.00f }, { 0.30, 0.55, 28, 0.55f }, { 0.60, 0.80, 40, 0.80f }, { 0.90, 1.15, 28, 0.60f },
                                { 1.20, 1.70, 31, 0.90f }, { 1.80, 2.05, 33, 0.85f }, { 2.10, 2.35, 33, 0.50f }, { 2.40, 2.75, 35, 0.90f },
                                { 2.65, 3.00, 38, 0.80f }, { 3.00, 4.00, 28, 1.00f } };
    for (auto& n : r) n.note += transpose;
    return r;
}
constexpr double kRiffS = 4.8;
double stMaxDb (const std::vector<float>& x)
{
    double best = 0; const size_t w = 4800;
    for (size_t a = 0; a + w < x.size(); a += 480) { double e = 0; for (size_t i = a; i < a + w; ++i) e += (double) x[i] * x[i]; best = std::max (best, e / (double) w); }
    return 10 * std::log10 (std::max (best, 1e-20));
}
void wav16 (const std::string& path, const std::vector<float>& x, uint32_t seed)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) { std::fprintf (stderr, "cannot write %s\n", path.c_str()); std::exit (3); }
    const uint32_t n = (uint32_t) x.size(), bytes = n * 2;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (1); u32 (48000); u32 (96000); u16 (2); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    uint32_t r = seed; auto rnd = [&] { r = r * 1664525u + 1013904223u; return (double) (r >> 8) / 16777216.0; };
    for (float v : x) { const int16_t q = (int16_t) std::clamp (std::lround (std::clamp ((double) v, -1.0, 1.0) * 32767.0 + (rnd() - rnd())), -32768L, 32767L); std::fwrite (&q, 2, 1, f); }
    std::fclose (f);
}
uint64_t fnv (const std::vector<float>& x) { uint64_t h = 1469598103934665603ull; for (float v : x) { uint32_t b; std::memcpy (&b, &v, 4); for (int i = 0; i < 4; ++i) { h ^= (b >> (8 * i)) & 0xff; h *= 1099511628211ull; } } return h; }
std::string jsEsc (const std::string& t) { std::string o; for (char c : t) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o; }

// render with a resonance ramp (setPatch every 64 samples; the engine's documented control path)
std::vector<float> renderResoSweep (Patch p, const std::vector<xt::Note>& notes, double r0, double r1)
{
    auto e = std::make_unique<Engine>(); p.sy.reso = (float) r0; e->setPatch (p); e->prepare (48000);
    struct Ev { long pos; bool on; int note; float vel; }; std::vector<Ev> ev;
    for (auto& n : notes) { ev.push_back ({ (long) (n.on * 48000), true, n.note, n.vel }); ev.push_back ({ (long) (n.off * 48000), false, n.note, 0 }); }
    std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.pos < b.pos; });
    const long total = (long) (kRiffS * 48000); std::vector<float> l ((size_t) total), r ((size_t) total);
    size_t k = 0; long pos = 0;
    while (pos < total)
    {
        long end = std::min (total, pos + 64);
        while (k < ev.size() && ev[k].pos <= pos) { if (ev[k].on) e->noteOn (ev[k].note, ev[k].vel); else e->noteOff (ev[k].note); ++k; }
        if (k < ev.size() && ev[k].pos < end) end = ev[k].pos;
        p.sy.reso = (float) (r0 + (r1 - r0) * (double) pos / (double) total); e->setPatch (p);
        e->render (l.data() + pos, r.data() + pos, (int) (end - pos));
        pos = end;
    }
    return l;
}
std::vector<float> splitDriveRiff (Patch p, float driveDb, int tr)
{
    p.vt.driveDb = 0; const auto x = xt::renderPhrase (p, riffNotes (tr), 48000, kRiffS).l;
    vanta::SplitBandDrive sd; sd.prepare (48000, 130.0);
    const float g = (float) std::pow (10.0, driveDb / 20.0), mk = (float) vanta::driveMakeup (g);
    std::vector<float> y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = sd.process (x[i] / 0.95f * 4.0f, g, mk, 2) * 0.95f / 4.0f;
    // the projection side carries the engine's 16-sample latency; the split stage adds its own 16: align to the engine
    std::vector<float> a (y.size(), 0.0f); for (size_t i = 16; i < y.size(); ++i) a[i - 16] = y[i];
    return a;
}

int round2 (const char* pageDir, const char* keyDir, uint32_t privateSeed)
{
    namespace fsys = std::filesystem;
    fsys::create_directories (pageDir); fsys::create_directories (std::string (keyDir) + "/raw");
    struct Side { std::string label; std::function<std::vector<float> (int)> make; };
    struct Dec { std::string question, decision, hold; Side x, y; };
    auto pr = [] (const char* n) { return preset (n); };
    auto riffOf = [] (Patch p, int tr) { return xt::renderPhrase (p, riffNotes (tr), 48000, kRiffS).l; };
    auto c8 = [] (Patch p) { p.syInternal.ladderComp = 3; p.syInternal.ladderAuxRatio = 8; return p; };
    std::vector<Dec> d;
    // 1. ladder core, Lock off, resonance sweep 0 -> 0.9 across the riff
    { Patch a = pr ("Ladder Growl"); a.sy.subLock = false; Patch b = c8 (a);
      d.push_back ({ "The filter resonance rises during the clip. Which keeps the bottom through the sweep?", "ladder core (Lock off)", "Ladder Growl, Lock off, same cutoff, resonance 0 -> 90 %",
                     { "0.4.0 ladder (sqrt makeup)", [a] (int t) { return renderResoSweep (a, riffNotes (t), 0.0, 0.9); } },
                     { "candidate C: parallel low restore at 8 f0", [b] (int t) { return renderResoSweep (b, riffNotes (t), 0.0, 0.9); } } }); }
    // 2. candidate core (Lock off) vs the owner's round-1 preference (old ladder + Sub Lock on)
    { Patch a = pr ("Ladder Growl"); a.sy.subLock = true; Patch b = c8 (pr ("Ladder Growl")); b.sy.subLock = false;
      d.push_back ({ "Resonant filter bass: which sounds heavier while the filter still speaks?", "candidate core vs Sub Lock", "Ladder Growl, factory resonance",
                     { "0.4.0 ladder + Sub Lock on", [=] (int t) { return riffOf (a, t); } }, { "candidate C 8 f0, Lock off", [=] (int t) { return riffOf (b, t); } } }); }
    // 3. lock policy on the fixed candidate core
    { Patch a = c8 (pr ("Ladder Growl")); a.sy.subLock = true; Patch b = a; b.syInternal.lockPolicy = 1;
      d.push_back ({ "Which holds weight while the filter still speaks?", "lock policy (fixed core C 8 f0)", "Ladder Growl, candidate core, Lock on",
                     { "Lock: fundamental + sub", [=] (int t) { return riffOf (a, t); } }, { "Lock: + low harmonics up to 150 Hz", [=] (int t) { return riffOf (b, t); } } }); }
    // 4. pre vs post drive placement, same projection, same resonant filter
    { Patch a = pr ("Ladder Growl"); a.vt.driveDb = 30; Patch b = a; b.syInternal.drivePlace = 1;
      d.push_back ({ "Driven resonant bass: which gets gritty without thinning?", "drive placement", "Ladder Growl, drive 30 dB, same projection and filter",
                     { "drive before the filter (0.4.0)", [=] (int t) { return riffOf (a, t); } }, { "drive after the filter", [=] (int t) { return riffOf (b, t); } } }); }
    // 5. projection 16 vs 48 harmonics, filter off
    { Patch a = pr ("Phone Growl 808"); a.vt.driveDb = 30; Patch b = a; b.syInternal.driveHarm = 48;
      d.push_back ({ "Driven 808: which reads as heavier and grittier?", "projection harmonic count", "Phone Growl 808, drive 30 dB, filter off",
                     { "projection H2-16 (0.4.0)", [=] (int t) { return riffOf (a, t); } }, { "projection H2-48", [=] (int t) { return riffOf (b, t); } } }); }
    // 6. round 1 leftover: 808 drive method with the preset trim kept
    { Patch a = pr ("Clean 808"); a.vt.driveDb = 18;
      d.push_back ({ "Driven 808: which sounds better: weight, grit, clarity on the low notes?", "round 1: 808 drive method (trims kept)", "Clean 808, drive 18 dB, preset trim",
                     { "projection drive (synth method)", [=] (int t) { return riffOf (a, t); } }, { "split drive above 130 Hz (string method)", [=] (int t) { return splitDriveRiff (a, 18, t); } } }); }
    // 7. round 1 leftover: fingerstyle VANTA vs SCME
    d.push_back ({ "Fingerstyle: which sounds more like a real, playable bass?", "round 1: fingerstyle engine", "riff, factory trims",
                   { "VANTA STRING Foundation", [=] (int t) { return riffOf (pr ("Foundation"), t); } }, { "SCME Modal Finger", [=] (int t) { return riffOf (pr ("Modal Finger"), t); } } });
    // 8. round 1 leftover: punch model
    { Patch a = pr ("Clean 808"), b = a; b.sy.punch = 0.0f;
      d.push_back ({ "808 body: which has the better attack-to-tail shape?", "round 1: punch", "Clean 808, one option changes",
                     { "punch + body (two-stage decay)", [=] (int t) { return riffOf (a, t); } }, { "single exponential decay", [=] (int t) { return riffOf (b, t); } } }); }
    // 9. round 1 leftover: tail bend
    { Patch a = pr ("Long 808"), b = a; b.sy.tailCents = 0.0f;
      d.push_back ({ "808 pitch: which sounds more natural after the initial drop?", "round 1: tail bend", "Long 808, one option changes",
                     { "fast drop + slow settle", [=] (int t) { return riffOf (a, t); } }, { "fast drop only", [=] (int t) { return riffOf (b, t); } } }); }
    // 10. hidden identical control
    d.push_back ({ "Which do you prefer?", "control (identical bytes and gain)", "Warm Saw both sides",
                   { "Warm Saw", [=] (int t) { return riffOf (pr ("Warm Saw"), t); } }, { "Warm Saw (identical)", [=] (int t) { return riffOf (pr ("Warm Saw"), t); } } });

    // private shuffle of decision order and sides
    std::vector<int> order (d.size()); for (size_t i = 0; i < d.size(); ++i) order[i] = (int) i;
    uint32_t r = privateSeed; auto rnd = [&] { r = r * 1664525u + 1013904223u; return r >> 8; };
    for (size_t i = order.size() - 1; i > 0; --i) std::swap (order[i], order[rnd() % (i + 1)]);
    std::ostringstream man, key; man << std::fixed << std::setprecision (2); key << std::fixed << std::setprecision (3);
    man << "{\n\"round\": \"X 0.5.0 candidate, listening round 2\",\n\"decisions\": [\n";
    key << "{\n\"private_seed\": " << privateSeed << ",\n\"note\": \"KEY - keep away from the listener until the results are exported. Gains are the presentation gains applied to the 16-bit page files; raw/ holds factory-gain copies.\",\n\"decisions\": [\n";
    for (size_t n = 0; n < order.size(); ++n)
    {
        const Dec& q = d[(size_t) order[n]];
        const bool swap = (rnd() & 1) != 0;
        const std::string id = "d" + std::to_string (n + 1);
        man << " {\"id\":\"" << id << "\",\"question\":\"" << jsEsc (q.question) << "\",\"files\":{";
        key << " {\"id\":\"" << id << "\",\"decision\":\"" << jsEsc (q.decision) << "\",\"held_constant\":\"" << jsEsc (q.hold) << "\",\"A\":\"" << jsEsc (swap ? q.y.label : q.x.label)
            << "\",\"B\":\"" << jsEsc (swap ? q.x.label : q.y.label) << "\",\"versions\":{";
        for (int v = 0; v < 2; ++v)
        {
            const int tr = v ? 12 : 0; const char* vn = v ? "octave" : "original";
            std::vector<float> A = (swap ? q.y : q.x).make (tr), B = (swap ? q.x : q.y).make (tr);
            const bool control = q.decision.rfind ("control", 0) == 0;
            if (control) B = A;
            const std::string ra = std::string (keyDir) + "/raw/" + id + "_" + vn + "_A.wav", rb = std::string (keyDir) + "/raw/" + id + "_" + vn + "_B.wav";
            wav16 (ra, A, 7u); wav16 (rb, B, 7u);
            const double sa = stMaxDb (A), sb = stMaxDb (B), target = std::min (sa, sb);
            double ga = target - sa, gb = target - sb;
            double pk = std::max (20 * std::log10 (peakAbs (A)) + ga, 20 * std::log10 (peakAbs (B)) + gb);
            const double safety = pk > -1.0 ? -1.0 - pk : 0.0;   // both reduced equally
            ga += safety; gb += safety;
            for (auto& x : A) x = (float) (x * std::pow (10.0, ga / 20)); for (auto& x : B) x = (float) (x * std::pow (10.0, gb / 20));
            const double f0 = noteToHz (28 + tr);
            const double fa = demodDbF (A, 150000, 190000, 48000, f0), fb = demodDbF (B, 150000, 190000, 48000, f0);
            const std::string fa1 = id + (v ? "_oct" : "") + "_A.wav", fb1 = id + (v ? "_oct" : "") + "_B.wav";
            wav16 (std::string (pageDir) + "/" + fa1, A, control ? 99u : 11u + (uint32_t) n); wav16 (std::string (pageDir) + "/" + fb1, B, control ? 99u : 101u + (uint32_t) n);
            man << (v ? "," : "") << "\"" << vn << "\":[\"" << fa1 << "\",\"" << fb1 << "\"]";
            key << (v ? "," : "") << "\"" << vn << "\":{\"gain_db_A\":" << ga << ",\"gain_db_B\":" << gb << ",\"st_max_matched_A\":" << stMaxDb (A) << ",\"st_max_matched_B\":" << stMaxDb (B)
                << ",\"peak_matched_A\":" << 20 * std::log10 (peakAbs (A)) << ",\"peak_matched_B\":" << 20 * std::log10 (peakAbs (B))
                << ",\"long_low_note_fund_matched_A_dbfs\":" << fa << ",\"long_low_note_fund_matched_B_dbfs\":" << fb
                << ",\"raw_float_fnv_A\":\"" << std::hex << fnv (A) << "\",\"raw_float_fnv_B\":\"" << fnv (B) << std::dec << "\"}";
        }
        man << "}}" << (n + 1 < order.size() ? ",\n" : "\n");
        key << "}}" << (n + 1 < order.size() ? ",\n" : "\n");
    }
    man << "]\n}\n"; key << "]\n}\n";
    wav16 (std::string (pageDir) + "/soundcheck.wav", xt::renderPhrase (preset ("Foundation"), riffNotes (12), 48000, kRiffS).l, 3u);   // not part of any pair
    std::ofstream (std::string (pageDir) + "/manifest.json") << man.str();
    std::ofstream (std::string (keyDir) + "/round2_KEY.json") << key.str();
    std::printf ("round 2: %zu decisions -> %s (key in %s)\n", d.size(), pageDir, keyDir);
    return 0;
}

// ------------------------------------------------------------------------------------------------ --macro-audit (stage 6)
// Every factory preset, E1 held 1.2 s at velocity 1, at its stored macro positions (nominal) and at each macro axis
// 0/.25/.5/.75/1 plus the 8 corners. Fundamental (periodic-Hann demodulator at the note frequency) in two identical
// windows: early 0.10-0.30 s (attack/body, before deliberate decay differences grow) and late 0.50-1.00 s. Worst change
// vs nominal is flagged at 1 dB (early window). Delivered output (trim, DC blocker, ceiling included).
int macroAudit()
{
    std::printf ("preset,category,nominal_fund_early_dbfs,worst_early_change_db,worst_setting,worst_late_change_db,max_peak_dbfs,ceiling_engaged,flag\n");
    for (const auto& pr : presets())
    {
        const double f0 = noteToHz (28);
        auto meas = [&] (const Patch& p, double& early, double& late, double& pk)
        {
            const auto s = xt::renderPhrase (p, { { 0, 1.2, 28, 1.0f } }, 48000, 1.2);
            early = demodDbF (s.l, 4800, 14400, 48000, f0); late = demodDbF (s.l, 24000, 48000, 48000, f0); pk = 20 * std::log10 (peakAbs (s.l));
        };
        double e0, l0, p0; meas (pr.patch, e0, l0, p0);
        double worstE = 0, worstL = 0, maxPk = p0; std::string worstAt = "-";
        std::vector<std::array<float, 3>> settings;
        for (int ax = 0; ax < 3; ++ax)
            for (float v : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
            { std::array<float, 3> m { pr.patch.weight, pr.patch.bite, pr.patch.motion }; m[(size_t) ax] = v; settings.push_back (m); }
        for (int c = 0; c < 8; ++c) settings.push_back ({ (float) (c & 1), (float) ((c >> 1) & 1), (float) ((c >> 2) & 1) });
        for (const auto& m : settings)
        {
            Patch p = pr.patch; p.weight = m[0]; p.bite = m[1]; p.motion = m[2];
            double e, l, pk; meas (p, e, l, pk);
            maxPk = std::max (maxPk, pk);
            if (e - e0 < worstE) { worstE = e - e0; char b[64]; std::snprintf (b, sizeof b, "W%.2f B%.2f M%.2f", m[0], m[1], m[2]); worstAt = b; }
            worstL = std::min (worstL, l - l0);
        }
        std::printf ("%s,%s,%.2f,%+.2f,%s,%+.2f,%.2f,%s,%s\n", pr.name.c_str(), pr.category.c_str(), e0, worstE, worstAt.c_str(), worstL, maxPk,
                     maxPk > 20 * std::log10 (0.95) ? "yes" : "no", worstE < -1.0 ? "LOSS>1dB" : "");
    }
    return 0;
}

// ------------------------------------------------------------------------------------------------ --cost
// Callback cost of each candidate vs its 0.4.0 path: 8-voice poly chord re-struck every 250 ms, 48 kHz, 64-sample blocks,
// 0.5 s warm-up excluded, 20 s measured, single thread. Informational: this is not the reference machine.
int cost()
{
    std::printf ("case,p50_us,p99_us,max_us,deadline_us\n");
    struct C { const char* id; const char* preset; int comp; double aux; int harm; int place; int sat = 0; };
    for (const C c : { C { "Ladder Growl 0.4.0", "Ladder Growl", 0, 0, 16, 0 }, C { "Ladder Growl C8", "Ladder Growl", 3, 8, 16, 0 },
                       C { "Ladder Growl A", "Ladder Growl", 1, 0, 16, 0 }, C { "Ladder Growl B0.75", "Ladder Growl", 2, 0.75, 16, 0 },
                       C { "Ladder Growl H48 post", "Ladder Growl", 0, 0, 48, 1 },
                       C { "Phone Growl 808 0.4.0", "Phone Growl 808", 0, 0, 16, 0 }, C { "Phone Growl 808 H48", "Phone Growl 808", 0, 0, 48, 0 },
                       C { "Phone Growl 808 Saturate", "Phone Growl 808", 0, 0, 48, 0, 1 }, C { "Ladder Growl Saturate", "Ladder Growl", 3, 8, 48, 1, 1 } })
    {
        Patch p = preset (c.preset); p.poly = true; p.polyVoices = 8;
        p.syInternal.ladderComp = c.comp; p.syInternal.ladderAuxRatio = c.aux; p.syInternal.driveHarm = c.harm; p.syInternal.drivePlace = c.place;
        p.sy.ladderHold = false; p.sy.lockMode = 0; p.sy.drivePos = 0; p.sy.driveType = c.sat;   // the switches above decide
        p.vt.driveDb = std::max (p.vt.driveDb, 24.0f);
        auto e = std::make_unique<Engine>(); e->setPatch (p); e->prepare (48000);
        std::vector<float> l (64), r (64); std::vector<double> t;
        const int blocks = (int) (20.5 * 48000 / 64);
        for (int b = 0; b < blocks; ++b)
        {
            if (b % 188 == 0) for (int v = 0; v < 8; ++v) { e->noteOff (28 + 3 * v); e->noteOn (28 + 3 * v, 0.9f); }
            const auto t0 = std::chrono::steady_clock::now();
            e->render (l.data(), r.data(), 64);
            const double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count();
            if (b > 375) t.push_back (us);
        }
        std::sort (t.begin(), t.end());
        std::printf ("%s,%.1f,%.1f,%.1f,%.1f\n", c.id, t[t.size() / 2], t[(size_t) (0.99 * (double) t.size())], t.back(), 64e6 / 48000);
    }
    return 0;
}

// ------------------------------------------------------------------------------------------------ --string-alias
// STRING drive alias (xrender --alias fixture: bright A4, +24 dB), column `model`: 0 = 2x FIR + ADAA1 (stringAA 1), 1 = shipping 4x IIR (stringAA 5);
// plus drive 0/12/24/36 at 44.1 kHz and the fundamental / pickup-tone check (E1 fundamental and 1-4 kHz band) per model.
int stringAlias()
{
    Patch base = preset ("Foundation"); base.internal.tension = false; base.internal.noise = false; base.vt.stiffness = 0; base.vt.driveDb = 24;
    base.vt.contact = 1; base.vt.pluck = 0.06f; base.vt.pickup = 0.06f; base.vt.strike = 0.6f; base.vt.sustainS = 8; base.vt.damping = 0; base.vt.settle = 0;
    std::printf ("section,model,fs,drive_db,bh_h2a_db\n");
    for (int aa : { 1, 3, 5 })
        for (double fs : { 44100.0, 48000.0, 96000.0, 384000.0 })
        {
            Patch p = base; p.internal.stringAA = aa;
            const auto s = xt::renderPhrase (p, { { 0.0, 2.0, 69, 1.0f } }, fs, 2.0);
            std::printf ("alias_aa%d,%d,%.0f,24,%.1f\n", aa, aa >= 3 ? 1 : 0, fs, h2aBH (s.l, (size_t) (0.5 * fs), fs, noteToHz (69)));
        }
    for (int model : { 0, 1 })
        for (float d : { 0.0f, 12.0f, 24.0f, 36.0f })
        {
            Patch p = base; p.internal.stringAA = model ? 5 : 1; p.vt.driveDb = d;
            const auto s = xt::renderPhrase (p, { { 0.0, 2.0, 69, 1.0f } }, 44100, 2.0);
            std::printf ("drive_sweep,%d,44100,%.0f,%.1f\n", model, d, h2aBH (s.l, (size_t) (0.5 * 44100), 44100, noteToHz (69)));
        }
    std::printf ("section,model,preset,e1_fund_dbfs,riff_peak_dbfs,band_1k_4k_db\n");
    for (const char* name : { "Foundation", "Grind", "Punk Pick", "Fuzz Rail" })
        for (int model : { 0, 1 })
        {
            Patch p = preset (name); p.internal.stringAA = model ? 5 : 1;
            const auto s = xt::renderPhrase (p, { { 0, 1.2, 28, 1.0f } }, 48000, 1.2);
            std::vector<std::complex<double>> b (16384);
            for (size_t i = 0; i < b.size(); ++i) b[i] = bhPeriodic (i, b.size()) * (double) s.l[4800 + i];
            xt::fft (b); double band = 0, tot = 0;
            for (size_t k = 1; k < b.size() / 2; ++k) { const double f = (double) k * 48000 / (double) b.size(), pw = std::norm (b[k]); tot += pw; if (f >= 1000 && f < 4000) band += pw; }
            std::printf ("tone,%d,%s,%.3f,%.2f,%.2f\n", model, name, demodDbF (s.l, 4800, 28800, 48000, noteToHz (28)), 20 * std::log10 (peakAbs (s.l)), 10 * std::log10 (band / tot));
        }
    return 0;
}

// ------------------------------------------------------------------------------------------------ --string-aa-check
// Model 0 vs 1 STRING drive stage: impulse alignment of low/high bands, magnitude through the crossover with drive near
// identity, CPU of whole 8-voice string callbacks.
int stringAaCheck()
{
    const double fs = 48000;
    for (int aa : { 1, 5 })
    {
        vanta::SplitBandDrive d; d.prepare (fs, 130.0); d.aa = aa;
        std::vector<double> y (4096);
        for (size_t n = 0; n < y.size(); ++n) y[n] = d.process (n == 0 ? 1.0f : 0.0f, 1.0e-3f, 1.0f, 2);
        // magnitude / group delay of the whole (linearised) stage at 60, 130, 300, 1k, 5k, 10k, 18k Hz
        std::printf ("aa %d:", aa);
        size_t pk = 0; for (size_t n = 0; n < y.size(); ++n) if (std::abs (y[n]) > std::abs (y[pk])) pk = n;
        std::printf (" impulse peak at %zu;", pk);
        for (double f : { 60.0, 130.0, 300.0, 1000.0, 5000.0, 10000.0, 18000.0 })
        {
            std::complex<double> H (0), Hd (0); const double w = kTwoPi * f / fs, dw = kTwoPi * 1.0 / fs;
            for (size_t n = 0; n < y.size(); ++n) { H += y[n] * std::polar (1.0, -w * (double) n); Hd += y[n] * std::polar (1.0, -(w + dw) * (double) n); }
            const double gd = -(std::arg (Hd / H)) / dw;
            std::printf (" %.0f Hz %+.3f dB gd %.2f;", f, 20 * std::log10 (std::abs (H)), gd);
        }
        std::printf ("\n");
    }
    for (int model : { 0, 1 })
    {
        Patch p = preset ("Grind"); p.internal.stringAA = model ? 5 : 1; p.poly = true; p.polyVoices = 8;
        auto e = std::make_unique<Engine>(); e->setPatch (p); e->prepare (fs);
        std::vector<float> l (64), r (64); std::vector<double> t;
        for (int b = 0; b < (int) (10.5 * fs / 64); ++b)
        {
            if (b % 188 == 0) for (int v = 0; v < 8; ++v) { e->noteOff (28 + 5 * v); e->noteOn (28 + 5 * v, 0.9f); }
            const auto t0 = std::chrono::steady_clock::now(); e->render (l.data(), r.data(), 64);
            if (b > 375) t.push_back (std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count());
        }
        std::sort (t.begin(), t.end());
        double mean = 0; for (double v : t) mean += v / (double) t.size();
        std::printf ("cpu model %d (Grind, 8 voices, 48k/64): mean %.1f us, p50 %.1f, p99 %.1f\n", model, mean, t[t.size() / 2], t[(size_t) (0.99 * (double) t.size())]);
    }
    return 0;
}
} // namespace

int main (int argc, char** argv)
{
    const std::string m = argc > 1 ? argv[1] : "";
    if (m == "--identity") return identity();
    if (m == "--e1bands") return e1bands();
    if (m == "--history") return history();
    if (m == "--ladder-fixture") return ladderFixtureReport();
    if (m == "--ladder-scalar") return ladderScalar();
    if (m == "--ladder-sweep") return ladderSweep();
    if (m == "--ladder-linear") return ladderLinear();
    if (m == "--ladder-alias") return ladderAlias();
    if (m == "--ladder-engine") return ladderEngine();
    if (m == "--drive") return drive();
    if (m == "--string-aa-check") return stringAaCheck();
    if (m == "--string-alias") return stringAlias();
    if (m == "--cost") return cost();
    if (m == "--macro-audit") return macroAudit();
    if (m == "--round2" && argc > 4) return round2 (argv[2], argv[3], (uint32_t) std::strtoul (argv[4], nullptr, 10));
    std::fprintf (stderr, "usage: xlab --identity|--e1bands|--history|--ladder-fixture|--ladder-scalar|--ladder-sweep|--ladder-linear|--ladder-alias|--ladder-engine\n");
    return 1;
}
