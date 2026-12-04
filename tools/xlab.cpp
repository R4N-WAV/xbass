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
    std::fprintf (stderr, "usage: xlab --identity|--e1bands|--history|--ladder-fixture|--ladder-scalar|--ladder-sweep|--ladder-linear|--ladder-alias|--ladder-engine\n");
    return 1;
}
