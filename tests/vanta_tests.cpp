// VANTA engine tests. Each check states its acceptance criterion and the spec section it validates
// (Documentation/spec/VANTA_DSP_Specification.md). Plain asserts + exit code; registered with CTest.
#include "RenderUtil.h"
#include <atomic>
#include <cinttypes>
#include <cstdlib>
#include <functional>
#include <new>
#include <random>

// ---------------------------------------------------------------- allocation counter (real-time safety, spec 13.5)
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
using namespace xe::vanta;

static int failures = 0, passes = 0;
static void check (bool ok, const char* name, const std::string& detail)
{
    std::printf ("[%s] %s  (%s)\n", ok ? "PASS" : "FAIL", name, detail.c_str());
    (ok ? passes : failures)++;
}
template <class... A> static std::string fmt (const char* f, A... a) { char b[512]; std::snprintf (b, sizeof b, f, a...); return b; }

// ---------------------------------------------------------------- helpers
struct Ev { double t; int type; int note; float v; };   // type 0 on, 1 off, 2 bend (v = -1..1), 3 pedal (v > 0.5 = down)

static std::vector<float> renderEv (const Patch& p, std::vector<Ev> ev, double fs, double seconds, int block = 256,
                                    std::function<void (Engine&, long)> perBlock = {})
{
    // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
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
            else if (x.type == 2) e.setPitchBend (x.v); else e.setSustainPedal (x.v > 0.5f);
        }
        long end = std::min (total, pos + block);
        if (k < ev.size() && (long) (ev[k].t * fs) < end) end = std::max (pos + 1, (long) (ev[k].t * fs));
        if (perBlock) perBlock (e, pos);
        e.render (l.data() + pos, r.data() + pos, (int) (end - pos));
        pos = end;
    }
    return l;
}

static Patch presetPatch (const char* name) { const auto all = makeFactoryPresets(); return all[(size_t) presetIndex (all, name)].patch; }
static Patch defaultPatch() { return presetPatch ("Foundation"); }
static Patch linearPatch()   // tension, drive, noise off: the voice is a linear system
{
    Patch p = defaultPatch();
    p.internal.tension = false; p.internal.drive = false; p.internal.noise = false;
    p.vt.finger = 0.0f;   // 0.5.1: alternating fingers deliberately differ per strike; the linear layer tests isolate layers
    return p;
}

// windowed DTFT amplitude at f (Hann), amplitude of a steady sinusoid
static double toneAmp (const std::vector<float>& x, size_t a, size_t N, double fs, double f)
{
    double re = 0, im = 0, wsum = 0;
    const double w = kTwoPi * f / fs;
    for (size_t i = 0; i < N && a + i < x.size(); ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) (N - 1));
        re += h * x[a + i] * std::cos (w * (double) i); im -= h * x[a + i] * std::sin (w * (double) i); wsum += h;
    }
    return 2.0 * std::sqrt (re * re + im * im) / wsum;
}

static double peakFreq (const std::vector<float>& x, size_t a, size_t N, double fs, double guess)
{
    double lo = guess * 0.97, hi = guess * 1.03;
    for (int it = 0; it < 60; ++it)
    {
        const double m1 = lo + (hi - lo) * 0.382, m2 = lo + (hi - lo) * 0.618;
        if (toneAmp (x, a, N, fs, m1) > toneAmp (x, a, N, fs, m2)) hi = m2; else lo = m1;
    }
    return 0.5 * (lo + hi);
}

static double rmsDb (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; b = std::min (b, x.size());
    for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return 10 * std::log10 (std::max (1e-30, s / (double) std::max<size_t> (1, b - a)));
}

static double centroidHz (const std::vector<float>& x, size_t a, size_t N, double fs)
{
    std::vector<std::complex<double>> b (N);
    for (size_t i = 0; i < N; ++i) b[i] = (a + i < x.size() ? x[a + i] : 0.0f) * (0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) (N - 1)));
    xt::fft (b);
    double num = 0, den = 0;
    for (size_t k = 1; k < N / 2; ++k) { const double p = std::norm (b[k]); num += p * (double) k * fs / (double) N; den += p; }
    return num / std::max (den, 1e-30);
}

static double maxStep (const std::vector<float>& x, size_t a, size_t b)
{
    double m = 0; b = std::min (b, x.size());
    for (size_t i = std::max<size_t> (a, 1); i < b; ++i) m = std::max (m, (double) std::abs (x[i] - x[i - 1]));
    return m;
}

static double peakAbs (const std::vector<float>& x) { double m = 0; for (float v : x) m = std::max (m, (double) std::abs (v)); return m; }
static double dB (double g) { return 20 * std::log10 (std::max (g, 1e-30)); }

// scalar reference of the modal kernel: no vectorisation, double accumulation (spec 13.4)
#if defined(__GNUC__) && ! defined(__clang__)
__attribute__ ((optimize ("no-tree-vectorize")))
#endif
static void referenceKernel (ModeArrays& L, const float* cr, const float* ci, int m, float* out, int n)
{
    for (int s = 0; s < n; ++s)
    {
        double acc = 0.0;
        for (int k = 0; k < m; ++k)
        {
            const float r0 = L.re[k], i0 = L.im[k];
            const float r1 = r0 + (L.ar[k] * r0 - L.ai[k] * i0);
            const float i1 = i0 + (L.ai[k] * r0 + L.ar[k] * i0);
            L.re[k] = r1; L.im[k] = i1;
            acc += (double) cr[k] * r1 - (double) ci[k] * i1;
        }
        out[s] = (float) acc;
    }
}

int main()
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);   // unbuffered: a crash still shows how far the run got
    std::printf ("VANTA tests: start\n");
    const double rates[] = { 44100.0, 48000.0, 96000.0 };

    // =========================================================== 3. modal state and numerical implementation
    {   // 3.1 frequency law
        double worst = 0;
        for (double B : { 0.0, 1e-4, 4e-4 })
            for (int k = 1; k <= 64; ++k)
            {
                const double ref = k * 55.0 * std::sqrt ((1 + B * k * k) / (1 + B));
                worst = std::max (worst, std::abs (modeFrequency (55.0, k, B) - ref));
            }
        const bool pinned = modeFrequency (41.2034, 1, 4e-4) == 41.2034;
        check (worst < 1e-9 && pinned, "3.1 stiff-string law, fundamental pinned to f0", fmt ("max err %.2e Hz, f1 == f0: %s", worst, pinned ? "yes" : "no"));
    }
    {   // 3.2 stable coefficients: realised T60 and frequency from the float coefficients, vs naive r cos / r sin storage
        double worstT = 0, worstNaive = 0, worstCent = 0, lowT = 0, lowNaive = 0;
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (double f : { 27.5, 41.2, 110.0, 1000.0, 8000.0 })
                for (double t60 : { 0.02, 0.5, 4.0, 8.0 })
                {
                    const double sig = kLn1000 / t60, w = kTwoPi * f / fs;
                    const Rotation rt = rotation (decayFromRate (sig / fs), w);
                    const float ar = (float) rt.ar, ai = (float) rt.ai;
                    const double r = std::hypot (1.0 + (double) ar, (double) ai);
                    const double t = -3.0 / (fs * std::log10 (r));
                    worstT = std::max (worstT, std::abs (t / t60 - 1));
                    worstCent = std::max (worstCent, std::abs (1200 * std::log2 (std::atan2 ((double) ai, 1.0 + ar) / w)));
                    const double rr = std::exp (-sig / fs);
                    const float nc = (float) (rr * std::cos (w)), ns = (float) (rr * std::sin (w));
                    const double rn = std::hypot ((double) nc, (double) ns);
                    worstNaive = std::max (worstNaive, std::abs (-3.0 / (fs * std::log10 (rn)) / t60 - 1));
                    if (f <= 1000.0) { lowT = std::max (lowT, std::abs (t / t60 - 1)); lowNaive = std::max (lowNaive, std::abs (-3.0 / (fs * std::log10 (rn)) / t60 - 1)); }
                }
        // Below 1 kHz (where bass modes ring longest) the increment form is exact to float precision. Above, |a| is
        // dominated by sin w and float rounding of ai bounds the radius to ~1e-8: 0.1 % of an 8 s T60 at 8 kHz, a decay
        // that the loss model only produces with damping = 0. Both bounds and the naive comparison are recorded.
        check (lowT < 1e-4 && worstT < 5e-3 && worstCent < 0.01, "3.2 float coefficients realise T60 and frequency",
               fmt ("T60 err <= 1 kHz: %.6f %% (naive r cos/r sin: %.4f %%); all: %.4f %% (naive %.3f %%); freq err %.5f cent",
                    100 * lowT, 100 * lowNaive, 100 * worstT, 100 * worstNaive, worstCent));
        double worstD = 0;
        for (double x = 1e-9; x < 0.05; x *= 1.37) worstD = std::max (worstD, std::abs (decayFromRate (x) / -std::expm1 (-x) - 1));
        check (worstD < 1e-12, "3.2 decayFromRate series == -expm1", fmt ("max relative err %.2e for x in [1e-9, 0.05)", worstD));
    }
    {   // 3.3 measured decay of a single mode through the production kernel (float state), all rates
        double worst = 0;
        for (double fs : rates)
            for (double f : { 30.0, 220.0, 3000.0 })
                for (double t60 : { 0.1, 1.0, 8.0 })
                {
                    ModeArrays L {}; float cr[kMaxModes] {}, ci[kMaxModes] {};
                    const Rotation rt = rotation (decayFromRate (kLn1000 / t60 / fs), kTwoPi * f / fs);
                    L.ar[0] = (float) rt.ar; L.ai[0] = (float) rt.ai; L.re[0] = 1.0f;
                    const long n = (long) (std::min (t60, 2.0) * fs);
                    float tmp[kControlBlock];
                    for (long i = 0; i < n; i += kControlBlock) modalKernel (L, cr, ci, kLanes, tmp, (int) std::min<long> (kControlBlock, n - i));
                    const double mag = std::hypot ((double) L.re[0], (double) L.im[0]);
                    const double tMeas = -3.0 * ((double) n / fs) / std::log10 (mag);
                    worst = std::max (worst, std::abs (tMeas / t60 - 1));
                }
        check (worst < 2e-3, "3.3 measured T60 through the float kernel", fmt ("worst |T60 err| %.4f %% (27 cases x 3 rates)", 100 * worst));
    }
    {   // 3.2 long-term drift: float kernel vs long-double reference, 10 s, 64 modes
        const double fs = 48000; std::mt19937 rng (7);
        ModeArrays L {}; float cr[kMaxModes], ci[kMaxModes];
        long double zr[kMaxModes], zi[kMaxModes], ar[kMaxModes], ai[kMaxModes];
        for (int k = 0; k < kMaxModes; ++k)
        {
            const double f = modeFrequency (41.2034, k + 1, 1e-4);
            const Rotation rt = rotation (decayFromRate (lossRate (lossModel (8.0, 2.0), f) / fs), kTwoPi * f / fs);
            L.ar[k] = (float) rt.ar; L.ai[k] = (float) rt.ai; ar[k] = L.ar[k]; ai[k] = L.ai[k];
            L.re[k] = (float) (std::uniform_real_distribution<double> (-1, 1) (rng) / (k + 1)); L.im[k] = 0; zr[k] = L.re[k]; zi[k] = 0;
            cr[k] = 1.0f; ci[k] = 0.0f;
        }
        double worst = 0, peak = 0; float tmp[kControlBlock];
        for (long i = 0; i < (long) (10 * fs); i += kControlBlock)
        {
            modalKernel (L, cr, ci, kMaxModes, tmp, kControlBlock);
            for (int s = 0; s < kControlBlock; ++s)
            {
                long double acc = 0;
                for (int k = 0; k < kMaxModes; ++k)
                {
                    const long double r1 = zr[k] + (ar[k] * zr[k] - ai[k] * zi[k]), i1 = zi[k] + (ai[k] * zr[k] + ar[k] * zi[k]);
                    zr[k] = r1; zi[k] = i1; acc += r1;
                }
                worst = std::max (worst, (double) std::abs ((long double) tmp[s] - acc)); peak = std::max (peak, (double) std::abs (acc));
            }
        }
        check (worst / peak < 1e-4, "3.2 float32 state vs long-double reference over 10 s", fmt ("max |diff| %.2e, peak %.3f, relative %.1f dB", worst, peak, dB (worst / peak)));
    }
    {   // 13.4 SIMD kernel vs scalar reference
        std::mt19937 rng (3); ModeArrays A {}, B {}; float cr[kMaxModes], ci[kMaxModes];
        for (int k = 0; k < kMaxModes; ++k)
        {
            const Rotation rt = rotation (decayFromRate (3.0 / 48000.0 * (1 + k)), kTwoPi * 50.0 * (k + 1) / 48000.0);
            A.ar[k] = B.ar[k] = (float) rt.ar; A.ai[k] = B.ai[k] = (float) rt.ai;
            A.re[k] = B.re[k] = std::uniform_real_distribution<float> (-0.1f, 0.1f) (rng); A.im[k] = B.im[k] = 0.0f;
            cr[k] = std::uniform_real_distribution<float> (-1, 1) (rng); ci[k] = std::uniform_real_distribution<float> (-1, 1) (rng);
        }
        double worst = 0, peak = 0; float a[kControlBlock], b[kControlBlock];
        for (int i = 0; i < 3000; ++i)
        {
            modalKernel (A, cr, ci, kMaxModes, a, kControlBlock); referenceKernel (B, cr, ci, kMaxModes, b, kControlBlock);
            for (int s = 0; s < kControlBlock; ++s) { worst = std::max (worst, (double) std::abs (a[s] - b[s])); peak = std::max (peak, (double) std::abs (b[s])); }
        }
        bool sameState = true;
        for (int k = 0; k < kMaxModes; ++k) sameState = sameState && A.re[k] == B.re[k] && A.im[k] == B.im[k];
        check (worst / peak < 1e-5 && sameState, "13.4 vectorised kernel == scalar reference",
               fmt ("state bit-identical: %s; output max |diff| %.2e rel %.1f dB (summation order only)", sameState ? "yes" : "no", worst, dB (worst / peak)));
    }
    {   // garbage inputs: every law stays finite / stable
        bool ok = true;
        for (double v : { std::nan (""), (double) INFINITY, -(double) INFINITY, -1.0, 0.0, 1e-300, 1e300 })
        {
            const LossModel lm = lossModel (v, v);
            const double d = decayFromRate (v);
            ok = ok && std::isfinite (lm.sigma0) && std::isfinite (lm.sigma2) && d > 0 && d <= 1;
            cplx z[kMaxModes], c[kMaxModes]; double f[kMaxModes], s[kMaxModes];
            for (int k = 0; k < kMaxModes; ++k) { f[k] = 50.0 * (k + 1); s[k] = 1.0; }
            StrikeShape sh; sh.pluck = v; sh.strike = v; sh.contact = 0.01; sh.contactRef = 0.01;
            strikeStates (sh, kMaxModes, s, f, z);
            PickupShape pu; pu.position = v; pu.width = 0.04; pu.toneHz = 3000;
            sensingWeights (pu, kMaxModes, f, s, 50.0, 48000.0, c);
            for (int k = 0; k < kMaxModes; ++k) ok = ok && std::isfinite (z[k].real()) && std::isfinite (z[k].imag()) && std::isfinite (std::abs (c[k]));
        }
        check (ok, "garbage parameters stay finite", "NaN/inf/neg/0/tiny/huge into loss, decay, strike, pickup laws");
    }
    {   // 3.1 / 18 measured pitch over the range and rates (tension off: it raises pitch on purpose)
        Patch p = linearPatch(); p.internal.drive = true;
        double worst = 0; std::string where;
        for (double fs : rates)
            for (int note : { 23, 28, 40, 52, 64, 72 })
            {
                const auto x = renderEv (p, { { 0.0, 0, note, 0.8f } }, fs, 2.6);
                const double f = peakFreq (x, (size_t) (0.5 * fs), (size_t) (2.0 * fs), fs, noteToHz (note));
                const double c = 1200 * std::log2 (f / noteToHz (note));
                if (std::abs (c) > std::abs (worst)) { worst = c; where = fmt ("note %d @ %.0f Hz", note, fs); }
            }
        check (std::abs (worst) < 0.05, "3.1 measured fundamental, notes 23-72 x 3 rates", fmt ("worst %.4f cent (%s)", worst, where.c_str()));
    }
    {   // 7. decay of the fundamental and of an upper mode follows sigma(f) in the full voice
        Patch p = linearPatch(); p.vt.settle = 0.0f;
        const double fs = 48000; const int note = 28;
        const auto x = renderEv (p, { { 0.0, 0, note, 1.0f } }, fs, 3.2);
        // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
        auto eHeap = std::make_unique<Engine>(); Engine& e = *eHeap; e.setPatch (p); e.prepare (fs); e.noteOn (note, 1.0f); float l[64], r[64]; e.render (l, r, 64);
        const auto& v = e.voice (0);
        double worst = 0; std::string diag;
        for (int k : { 0, 5, 11 })
        {
            const double f = v.modeHz (k), sig = v.modeSigma (k);
            const size_t N = 16384;
            const double a1 = toneAmp (x, (size_t) (0.6 * fs), N, fs, f), a2 = toneAmp (x, (size_t) (1.6 * fs), N, fs, f);
            const double sigMeas = std::log (a1 / a2) / 1.0;
            worst = std::max (worst, std::abs (sigMeas / sig - 1));
            diag += fmt ("mode %d %.0f Hz: T60 %.3f s measured %.3f s; ", k + 1, f, kLn1000 / sig, kLn1000 / sigMeas);
        }
        check (worst < 0.03, "7.5 voice decay follows sigma(f) for modes 1, 6, 12", fmt ("worst decay-rate error %.2f %%; ", 100 * worst) + diag);
        const LossModel lm = lossModel (4.0, 0.3);
        check (t60For (lm, 0) > t60For (lm, 100) && t60For (lm, 100) > t60For (lm, 1000) && std::abs (t60For (lm, 1000) - 0.3) < 1e-9
                   && std::abs (t60For (lm, 0) - 4.0) < 1e-9 && t60For (lossModel (20, 20), 0) <= kT60Max,
               "7.2 loss model: T60(0) = sustain, T60(1 kHz) = target, monotonic, <= 8 s",
               fmt ("T60 0/100/1000/3000 Hz = %.3f / %.3f / %.3f / %.3f s", t60For (lm, 0), t60For (lm, 100), t60For (lm, 1000), t60For (lm, 3000)));
    }

    // =========================================================== 4./5. excitation and pickup
    {   // pluck nulls
        cplx z[kMaxModes];
        StrikeShape sh; sh.pluck = 0.2; sh.strike = 0.0; sh.contact = sh.contactRef = 0.0;
        strikeStates (sh, 32, nullptr, nullptr, z);
        const double n5 = std::abs (z[4]) / std::abs (z[0]), n10 = std::abs (z[9]) / std::abs (z[0]);
        sh.pluck = 0.25; strikeStates (sh, 32, nullptr, nullptr, z);
        const double n4 = std::abs (z[3]) / std::abs (z[0]);
        check (n5 < 1e-12 && n10 < 1e-12 && n4 < 1e-12, "4.2 pluck-position nulls are exact and predictable",
               fmt ("p=0.2: mode 5 %.0f dB, mode 10 %.0f dB; p=0.25: mode 4 %.0f dB re fundamental", dB (n5), dB (n10), dB (n4)));
        sh.pluck = Patch().vt.pluck; strikeStates (sh, 32, nullptr, nullptr, z);
        double minLow = 1e9; for (int k = 0; k < 12; ++k) minLow = std::min (minLow, std::abs (z[k]) * (k + 1) * (k + 1) / (std::abs (z[0]) / std::sin (kPi * sh.pluck)));
        check (minLow > 0.2, "4.2 default pluck position has no near-null in modes 1-12", fmt ("p = %.3f: weakest |sin(k pi p)| in modes 1-12 = %.3f (%.1f dB)", sh.pluck, minLow, dB (minLow)));
    }
    {   // pickup nulls + aperture
        double f[kMaxModes], s[kMaxModes]; cplx c[kMaxModes], c2[kMaxModes];
        for (int k = 0; k < kMaxModes; ++k) { f[k] = 41.2 * (k + 1); s[k] = 1.0; }
        PickupShape pu; pu.position = 0.25; pu.width = 0.0; pu.sensing = Sensing::displacement;
        sensingWeights (pu, kMaxModes, f, s, 41.2, 48000, c);
        const double n4 = std::abs (c[3]) / std::abs (c[0]), n8 = std::abs (c[7]) / std::abs (c[0]);
        check (n4 < 1e-12 && n8 < 1e-12, "5.2 pickup-position nulls", fmt ("q=0.25: mode 4 %.0f dB, mode 8 %.0f dB", dB (n4), dB (n8)));
        pu.position = 0.16; pu.width = 0.02; sensingWeights (pu, kMaxModes, f, s, 41.2, 48000, c);
        pu.width = 0.08; sensingWeights (pu, kMaxModes, f, s, 41.2, 48000, c2);
        double worst = 0;
        for (int k : { 10, 20, 40, 60 })
        {
            const double meas = (std::abs (c2[k - 1]) / std::abs (c2[0])) / (std::abs (c[k - 1]) / std::abs (c[0]));
            const double pred = (gaussianWindow (k, 0.08) / gaussianWindow (1, 0.08)) / (gaussianWindow (k, 0.02) / gaussianWindow (1, 0.02));
            worst = std::max (worst, std::abs (dB (meas) - dB (pred)));
        }
        const double att60 = dB (gaussianWindow (60, 0.08) / gaussianWindow (60, 0.02));
        check (worst < 1e-6 && att60 < -6, "5.3 finite aperture attenuates high spatial modes",
               fmt ("8 %% vs 2 %% aperture at mode 60: %.1f dB; matches Gaussian law within %.1e dB", att60, worst));
    }
    {   // rendered spectrum = excitation x sensing (independently testable factors, spec 2.1)
        Patch p = linearPatch(); p.vt.settle = 0.0f;
        const double fs = 48000; const int note = 33;
        const auto x = renderEv (p, { { 0.0, 0, note, 1.0f } }, fs, 0.6);
        // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
        auto eHeap = std::make_unique<Engine>(); Engine& e = *eHeap; e.setPatch (p); e.prepare (fs); e.noteOn (note, 1.0f); float l[16], r[16]; e.render (l, r, 1);
        const auto& v = e.voice (0);
        // after one sample the layer holds z(0) advanced by 1 step; reconstruct predicted amplitudes |C_k z_k| e^{-sigma t}
        double worst = 0;
        const auto& Z = v.layerModes (0);
        const size_t a = (size_t) (0.1 * fs), N = 8192; const double tc = (double) (a + N / 2) / fs;
        const double cal = std::pow (10.0, (p.outputDb + p.vt.levelDb) / 20.0);   // preset output trim and level
        for (int k = 0; k < 8; ++k)
        {
            const double pred = std::abs (cplx (v.sensingRe()[k], v.sensingIm()[k]) * cplx (Z.re[k], Z.im[k])) * std::exp (-v.modeSigma (k) * tc) * v.layerCal (0) * cal;
            const double meas = toneAmp (x, a, N, fs, v.modeHz (k));
            if (pred > 1e-4) worst = std::max (worst, std::abs (dB (meas / pred)));
        }
        check (worst < 0.5, "2.1 rendered partials = |C_k| x |z_k(0)| x decay (modes 1-8)", fmt ("worst deviation %.3f dB", worst));
    }
    {   // pluck / pickup position: timbre changes, level stays within a bounded window; no unusable pickup position
        const double fs = 48000; Patch p = linearPatch();
        double lo = 1e9, hi = -1e9, clo = 1e9, chi = 0, fundWorst = 1e9;
        std::string tab;
        for (float pl : { 0.05f, 0.12f, 0.17f, 0.3f, 0.5f })
            for (float q : { 0.03f, 0.08f, 0.16f, 0.25f, 0.35f })
            {
                p.vt.pluck = pl; p.vt.pickup = q;
                const auto x = renderEv (p, { { 0.0, 0, 33, 0.9f } }, fs, 0.6);
                const double r = rmsDb (x, 0, x.size());
                lo = std::min (lo, r); hi = std::max (hi, r);
                const double c = centroidHz (x, 0, 16384, fs); clo = std::min (clo, c); chi = std::max (chi, c);
                const double fund = dB (toneAmp (x, 2400, 16384, fs, noteToHz (33))) - (r + 3.01);
                fundWorst = std::min (fundWorst, fund);
            }
        check (hi - lo < 6.0 && chi / clo > 2.0, "4.2/5.4 position changes timbre, not level",
               fmt ("RMS spread %.2f dB over 25 pluck x pickup pairs; centroid %.0f..%.0f Hz", hi - lo, clo, chi));
        check (fundWorst > -24.0, "5.4 no pickup/pluck position loses the fundamental", fmt ("weakest fundamental %.1f dB re total RMS", fundWorst));
    }
    {   // sensing models: velocity brighter than displacement; magnetic tames the top; no level jump
        const double fs = 48000; Patch p = linearPatch();
        p.vt.contact = 1.0f; p.vt.damping = 0.0f; p.vt.settle = 0.0f;   // bright string: differences above the pickup resonance are measurable
        double r[3], c[3], hf[3];
        for (int s = 0; s < 3; ++s)
        {
            p.internal.sensing = (Sensing) s;
            const auto x = renderEv (p, { { 0.0, 0, 52, 0.9f } }, fs, 0.6);
            r[s] = rmsDb (x, 0, x.size()); c[s] = centroidHz (x, 0, 16384, fs);
            std::vector<std::complex<double>> b (8192);
            for (size_t i = 0; i < b.size(); ++i) b[i] = x[i] * (0.5 - 0.5 * std::cos (kTwoPi * (double) i / 8191.0));
            xt::fft (b); double hi = 0, tot = 0;
            for (size_t i = 1; i < b.size() / 2; ++i) { tot += std::norm (b[i]); if ((double) i * fs / 8192.0 > 7000.0) hi += std::norm (b[i]); }
            hf[s] = 10 * std::log10 (std::max (hi, 1e-30) / tot);
        }
        const double spread = std::max ({ r[0], r[1], r[2] }) - std::min ({ r[0], r[1], r[2] });
        check (c[1] > 1.3 * c[0] && hf[2] < hf[1] - 3.0 && spread < 3.0, "5.1/5.4 displacement vs velocity vs magnetic sensing",
               fmt ("centroid %.0f / %.0f / %.0f Hz, energy > 7 kHz %.1f / %.1f / %.1f dB, RMS %.2f / %.2f / %.2f dB (spread %.2f dB)",
                    c[0], c[1], c[2], hf[0], hf[1], hf[2], r[0], r[1], r[2], spread));
    }

    // =========================================================== 6. independent excitation layers
    {   // linearity: (A then B) - (B alone) == A alone  ->  the second strike does not touch the first strike's energy
        const double fs = 48000; Patch p = linearPatch();
        const auto ab = renderEv (p, { { 0.0, 0, 33, 1.0f }, { 0.4, 0, 33, 0.7f } }, fs, 2.0);
        const auto a  = renderEv (p, { { 0.0, 0, 33, 1.0f } }, fs, 2.0);
        const auto b  = renderEv (p, { { 0.4, 0, 33, 0.7f } }, fs, 2.0);
        double err = 0, ref = 0, hfErr = 0;
        for (size_t i = (size_t) (0.4 * fs); i < ab.size(); ++i) { const double d = ab[i] - b[i] - a[i]; err += d * d; ref += (double) a[i] * a[i]; }
        // brightness of A's tail inside the AB render vs alone
        std::vector<float> resid (ab.size()); for (size_t i = 0; i < ab.size(); ++i) resid[i] = ab[i] - b[i];
        hfErr = centroidHz (resid, (size_t) (0.5 * fs), 16384, fs) / centroidHz (a, (size_t) (0.5 * fs), 16384, fs);
        check (10 * std::log10 (err / ref) < -60 && std::abs (hfErr - 1) < 0.01, "6.4 repeated note: old tail continues unchanged (no re-brightening)",
               fmt ("residual of old tail after 2nd strike %.1f dB; centroid ratio %.4f", 10 * std::log10 (err / ref), hfErr));
    }
    {   // fresh strike state + retirement policy under rapid repeats
        const double fs = 48000; Patch p = defaultPatch();
        // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
        auto eHeap = std::make_unique<Engine>(); Engine& e = *eHeap; e.setPatch (p); e.prepare (fs);
        std::vector<float> l ((size_t) fs * 2), r ((size_t) fs * 2);
        int maxLayers = 0; bool settleOk = true; long pos = 0;
        for (int s = 0; s < 10; ++s)
        {
            e.noteOn (33, 0.6f + 0.04f * s);
            const auto& v = e.voice (0);
            if (s == 1) { int fresh = 0, old = 0; for (int j = 0; j < kLayers; ++j) if (v.layerActive (j)) (v.layerSettle (j) > 0.99 ? fresh : old)++; settleOk = fresh == 1 && old == 1; }
            maxLayers = std::max (maxLayers, v.activeLayerCount());
            e.render (l.data() + pos, r.data() + pos, (int) (0.09 * fs)); pos += (long) (0.09 * fs);
            e.noteOff (33);
        }
        e.render (l.data() + pos, r.data() + pos, (int) (l.size() - (size_t) pos));
        const auto single = renderEv (p, { { 0.0, 0, 33, 1.0f } }, fs, 0.3);
        const double st = maxStep (l, 0, l.size()), ss = maxStep (single, 0, single.size());
        bool finite = true; for (float x : l) finite = finite && std::isfinite (x);
        check (maxLayers <= kLayers && settleOk && finite && st < 1.6 * ss, "6.3 bounded layers, fresh strike has its own settle state, retirement click-free",
               fmt ("max layers %d (cap %d), new layer settle 1 / old layer settled: %s, max step %.4f vs single strike %.4f",
                    maxLayers, kLayers, settleOk ? "yes" : "no", st, ss));
    }

    // =========================================================== 7.4 / 3.4 pitch changes without phase reset
    {
        const double fs = 48000; Patch p = defaultPatch();
        std::vector<Ev> ev { { 0.0, 0, 33, 0.9f } };
        for (int i = 0; i <= 200; ++i) ev.push_back ({ 0.5 + i * 0.005, 2, 0, (float) std::sin (i * 0.05) });
        const auto x = renderEv (p, ev, fs, 2.0);
        const auto ref = renderEv (p, { { 0.0, 0, 33, 0.9f } }, fs, 2.0);
        const double sb = maxStep (x, (size_t) (0.5 * fs), (size_t) (1.6 * fs)), sr = maxStep (ref, (size_t) (0.5 * fs), (size_t) (1.6 * fs));
        // envelope continuity: 60 ms RMS windows every 10 ms, compared with the same metric on the held note
        auto envJump = [&] (const std::vector<float>& y, double a, double b)
        {
            double j = 0, pv = rmsDb (y, (size_t) (a * fs), (size_t) ((a + 0.06) * fs));
            for (double t = a + 0.01; t < b; t += 0.01) { const double c = rmsDb (y, (size_t) (t * fs), (size_t) ((t + 0.06) * fs)); j = std::max (j, std::abs (c - pv)); pv = c; }
            return j;
        };
        const double jb = envJump (x, 0.5, 1.6), jr = envJump (ref, 0.5, 1.6);
        check (sb < 1.3 * sr && jb < jr + 0.5, "3.4/7.4 pitch bend: no phase reset, no click, continuous decay",
               fmt ("max step bending %.4f vs held %.4f; max envelope step %.2f dB vs held %.2f dB", sb, sr, jb, jr));
    }
    {   // wide legato glide (spec 7.4): continuous decay, no new strike
        const double fs = 48000; Patch p = defaultPatch(); p.legato = true; p.glideMs = 300;
        // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
        auto eHeap = std::make_unique<Engine>(); Engine& e = *eHeap; e.setPatch (p); e.prepare (fs);
        std::vector<float> l ((size_t) (1.5 * fs)), r (l.size());
        e.noteOn (28, 0.9f); e.render (l.data(), r.data(), (int) (0.4 * fs));
        e.noteOn (52, 0.9f);
        const uint32_t strikes = e.voice (0).strikes();
        e.render (l.data() + (size_t) (0.4 * fs), r.data() + (size_t) (0.4 * fs), (int) (l.size() - (size_t) (0.4 * fs)));
        double jump = 0, prev = rmsDb (l, (size_t) (0.3 * fs), (size_t) (0.36 * fs));
        for (double t = 0.31; t < 1.2; t += 0.01) { const double cur = rmsDb (l, (size_t) (t * fs), (size_t) ((t + 0.06) * fs)); jump = std::max (jump, std::abs (cur - prev)); prev = cur; }
        const auto held = renderEv (p, { { 0.0, 0, 28, 0.9f } }, fs, 1.5);
        double hj = 0, hp = rmsDb (held, (size_t) (0.3 * fs), (size_t) (0.36 * fs));
        for (double t = 0.31; t < 1.2; t += 0.01) { const double cur = rmsDb (held, (size_t) (t * fs), (size_t) ((t + 0.06) * fs)); hj = std::max (hj, std::abs (cur - hp)); hp = cur; }
        check (jump < hj + 1.0 && strikes == 1 && maxStep (l, (size_t) (0.39 * fs), (size_t) (0.8 * fs)) < 1.2 * maxStep (l, (size_t) (0.1 * fs), (size_t) (0.39 * fs)),
               "7.4 two-octave legato glide: continuous decay, no re-strike", fmt ("max envelope step (60 ms RMS, 10 ms hop) %.2f dB vs %.2f dB held, strikes %u", jump, hj, strikes));
    }

    // =========================================================== 8. amplitude-dependent tension
    {
        // pitch measured against the same render with tension off (same window, same bias); model = mean of the
        // voice's own tension offset over the window
        const double fs = 48000; Patch p = linearPatch(); p.internal.tension = true; p.vt.tension = 1.0f;
        Patch q = p; q.vt.tension = 0.0f;
        const auto x = renderEv (p, { { 0.0, 0, 28, 1.0f } }, fs, 3.0), y = renderEv (q, { { 0.0, 0, 28, 1.0f } }, fs, 3.0);
        // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
        auto eHeap = std::make_unique<Engine>(); Engine& e = *eHeap; e.setPatch (p); e.prepare (fs); e.noteOn (28, 1.0f);
        float l[256], r[256]; double sum = 0; int cnt = 0;
        for (int i = 0; i < 240; ++i) { e.render (l, r, 64); const double t = (i + 1) * 64 / fs; if (t >= 0.05 && t <= 0.05 + 8192 / fs) { sum += e.voice (0).tensionOffset(); ++cnt; } }
        const double predCents = 1200 * std::log2 (1 + sum / std::max (1, cnt));
        auto cents = [&] (const std::vector<float>& s, double t0, size_t N) { return 1200 * std::log2 (peakFreq (s, (size_t) (t0 * fs), N, fs, noteToHz (28)) / noteToHz (28)); };
        const double early = cents (x, 0.05, 8192) - cents (y, 0.05, 8192);
        const double late = cents (x, 2.0, (size_t) (0.9 * fs)) - cents (y, 2.0, (size_t) (0.9 * fs));
        Patch z = q; z.internal.tension = false;
        const auto w = renderEv (z, { { 0.0, 0, 28, 1.0f } }, fs, 3.0);
        double same = 0; for (size_t i = 0; i < w.size(); ++i) same = std::max (same, (double) std::abs (w[i] - y[i]));
        check (early > 2.0 && std::abs (early - predCents) < 0.25 * predCents && late < 0.3 * early && same == 0.0,
               "8.4 tension: harder strike raises pitch, settles as energy decays, depth 0 == off",
               fmt ("onset +%.2f cent (model %.2f), after 2 s +%.2f cent; depth 0 bit-identical to disabled: %s", early, predCents, late, same == 0.0 ? "yes" : "no"));
        // bounded under repeated hard strikes
        Patch hq = defaultPatch(); hq.vt.tension = 1.0f;
        // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
        auto e2Heap = std::make_unique<Engine>(); Engine& e2 = *e2Heap; e2.setPatch (hq); e2.prepare (fs);
        double maxD = 0;
        for (int i = 0; i < 12; ++i) { e2.noteOn (28, 1.0f); for (int b = 0; b < 8; ++b) { e2.render (l, r, 256); maxD = std::max (maxD, e2.voice (0).tensionOffset()); } }
        check (maxD <= 2 * kTensionMax + 1e-12, "8.4 tension bounded under repeated hard strikes", fmt ("max offset %.2f cent (bound %.2f)", 1200 * std::log2 (1 + maxD), 1200 * std::log2 (1 + 2 * kTensionMax)));
    }

    // =========================================================== 9. velocity
    {
        const double fs = 48000; Patch p = defaultPatch();
        double prevR = -1e9, prevC = -1e9; bool monoR = true, monoC = true; std::string tab;
        double fundSoft = 0, fundHard = 0, cSoft = 0, cHard = 0;
        for (int vi = 1; vi <= 10; ++vi)
        {
            const float v = (float) vi / 10.0f;
            const auto x = renderEv (p, { { 0.0, 0, 33, v } }, fs, 0.5);
            const double r = rmsDb (x, 0, x.size());
            double c;   // brightness: energy above the 5th harmonic re total, first 85 ms (dB)
            {
                std::vector<std::complex<double>> b (4096);
                for (size_t i = 0; i < b.size(); ++i) b[i] = x[i] * (0.5 - 0.5 * std::cos (kTwoPi * (double) i / 4095.0));
                xt::fft (b); double hi = 0, tot = 0;
                for (size_t i = 1; i < b.size() / 2; ++i) { tot += std::norm (b[i]); if ((double) i * fs / 4096.0 > 5.5 * noteToHz (33)) hi += std::norm (b[i]); }
                c = 10 * std::log10 (hi / tot);
            }
            monoR = monoR && r > prevR; monoC = monoC && (vi == 1 || c >= prevC - 0.05);
            if (vi == 2) cSoft = c;
            if (vi == 10) cHard = c;
            prevR = r; prevC = c;
            if (vi == 2) fundSoft = toneAmp (x, 2400, 16384, fs, noteToHz (33));
            if (vi == 10) fundHard = toneAmp (x, 2400, 16384, fs, noteToHz (33));
            tab += fmt ("%.0f:%.1f/%.1f ", v * 100, r, c);
        }
        const double expect = dB (velocityAmplitude (0.2, p.vt.dynamics));
        check (monoR && monoC && cHard > cSoft + 3.0, "9 velocity: level and brightness rise monotonically",
               fmt ("upper-partial share v=1 vs v=0.2: %+.1f dB; velocity:RMS dB/upper share dB ", cHard - cSoft) + tab);
        check (std::abs (dB (fundSoft / fundHard) - expect) < 1.5, "9 soft notes keep a coherent fundamental",
               fmt ("fundamental at v=0.2 %.1f dB re v=1 (amplitude law %.1f dB)", dB (fundSoft / fundHard), expect));
        double worst = 0;
        for (int v = 60; v < 127; v += 11)
        {
            const auto a = renderEv (p, { { 0.0, 0, 33, (float) v / 127.0f } }, fs, 0.3), b = renderEv (p, { { 0.0, 0, 33, (float) (v + 1) / 127.0f } }, fs, 0.3);
            worst = std::max (worst, std::abs (rmsDb (b, 0, b.size()) - rmsDb (a, 0, a.size())));
        }
        check (worst < 0.4, "9 no timbral/level jump between adjacent velocities", fmt ("max level change per velocity step %.3f dB", worst));
    }

    // =========================================================== 10. nonlinear stage
    {   // ADAA closed form vs numerical mean
        double worst = 0;
        for (double g : { 0.5, 4.0, 60.0 })
            for (double a : { -1.3, -0.2, 0.0, 0.01, 0.7 })
                for (double b : { -0.9, 0.0, 0.01, 0.6 })
                {
                    if (a == b) continue;
                    double s = 0; const int n = 20000;
                    for (int i = 0; i <= n; ++i) { const double x = b + (a - b) * i / n; s += (i == 0 || i == n ? 0.5 : 1.0) * saturate (x, g); }
                    worst = std::max (worst, std::abs (s / n - saturateAdaa (a, b, g)));
                }
        const bool same = std::abs (saturateAdaa (0.3, 0.3, 7.0) - saturate (0.3, 7.0)) < 1e-15;
        check (worst < 1e-8 && same, "10.3 ADAA antiderivative exact, no ill-conditioned branch", fmt ("max |closed form - numeric mean| %.1e; a == b gives N(a): %s", worst, same ? "yes" : "no"));
    }
    {   // LR4 recombination: |LP4 + HP4| = 1 at every frequency (allpass)
        double worst = 0;
        for (double f : { 20.0, 50.0, 90.0, 110.0, 130.0, 300.0, 1000.0, 5000.0, 15000.0 })
        {
            Lr4Crossover x; x.setup (110.0, 48000.0);
            double e = 0; const int n = 96000;
            for (int i = 0; i < n; ++i)
            {
                float lo, hi; x.process ((float) std::sin (kTwoPi * f * i / 48000.0), lo, hi);
                if (i >= n / 2) e += (double) (lo + hi) * (lo + hi);
            }
            worst = std::max (worst, std::abs (10 * std::log10 (e / (n / 2) * 2)));
        }
        check (worst < 0.01, "10.2 LR4 crossover recombines flat (phase-coherent)", fmt ("max |sum| deviation %.4f dB, 20 Hz-15 kHz", worst));
    }
    {   // sub preservation + density, and level vs drive
        const double fs = 48000; Patch p = defaultPatch(); p.internal.tension = false; p.internal.noise = false;
        double f0d[2], hd[2], lvl[2];
        for (int i = 0; i < 2; ++i)
        {
            p.vt.driveDb = i == 0 ? 0.0f : 36.0f;
            const auto x = renderEv (p, { { 0.0, 0, 28, 1.0f } }, fs, 1.0);
            f0d[i] = toneAmp (x, 4800, 32768, fs, noteToHz (28));
            double e = 0; std::vector<std::complex<double>> b (32768);
            for (size_t k = 0; k < b.size(); ++k) b[k] = x[4800 + k] * (0.5 - 0.5 * std::cos (kTwoPi * k / 32767.0));
            xt::fft (b);
            double tot = 0; for (size_t k = 1; k < b.size() / 2; ++k) { tot += std::norm (b[k]); if (k * fs / b.size() > 1500) e += std::norm (b[k]); }
            hd[i] = 10 * std::log10 (e / tot); lvl[i] = rmsDb (x, 0, x.size());
        }
        check (std::abs (dB (f0d[1] / f0d[0])) < 1.0 && hd[1] - hd[0] > 3.0, "10.5 sub preserved while drive adds upper density",
               fmt ("E1 fundamental %+.2f dB at 36 dB drive; energy above 1.5 kHz %+.1f dB (%.1f -> %.1f dB re total)", dB (f0d[1] / f0d[0]), hd[1] - hd[0], hd[0], hd[1]));
        check (std::abs (lvl[1] - lvl[0]) < 3.0, "10.5 no large level jump from 0 to 36 dB drive", fmt ("RMS change %+.2f dB", lvl[1] - lvl[0]));
    }
    {   // aliasing: Eco < Normal < High <= high-rate reference (bright high note, 24 dB drive)
        Patch p = defaultPatch(); p.internal.tension = false; p.internal.noise = false; p.vt.stiffness = 0.0f;
        p.vt.driveDb = 24; p.vt.contact = 1.0f; p.vt.pluck = 0.06f; p.vt.pickup = 0.06f; p.vt.strike = 0.6f; p.vt.sustainS = 8; p.vt.damping = 0.0f; p.vt.settle = 0.0f;
        double h[4];
        for (int q = 0; q < 3; ++q)
        {
            p.quality = (Quality) q;
            const auto x = renderEv (p, { { 0.0, 0, 69, 1.0f } }, 48000, 2.0);
            h[q] = xt::harmonicToAliasDb (x, 24000, 48000, noteToHz (69));
        }
        p.quality = Quality::high;
        const auto ref = renderEv (p, { { 0.0, 0, 69, 1.0f } }, 384000, 2.0);
        h[3] = xt::harmonicToAliasDb (ref, 192000, 384000, noteToHz (69));
        check (h[0] < h[1] && h[1] < h[2], "10.4 aliasing ranks Eco < Normal < High",
               fmt ("harmonic-to-alias: Eco %.1f dB, Normal %.1f dB, High %.1f dB, 384 kHz reference %.1f dB", h[0], h[1], h[2], h[3]));
    }

    // =========================================================== engine behaviour, real-time, voices
    {   // determinism + block-size invariance
        bool same = true; std::string where;
        for (const char* pn : { "Foundation", "Thumb Strike", "Six Strings" })
            for (int q = 0; q < 3; ++q)
            {
                Patch p = presetPatch (pn); p.quality = (Quality) q;
                std::vector<Ev> ev { { 0.0, 0, 33, 0.9f }, { 0.2, 0, 40, 0.7f }, { 0.25, 2, 0, 0.5f }, { 0.31, 0, 33, 1.0f }, { 0.5, 1, 33, 0 },
                                     { 0.52, 3, 0, 1 }, { 0.6, 1, 40, 0 }, { 0.7, 3, 0, 0 }, { 0.75, 0, 45, 0.5f }, { 0.9, 1, 45, 0 } };
                const auto ref = renderEv (p, ev, 48000, 1.2, 1024);
                for (int b : { 1, 17, 64, 256 })
                    if (renderEv (p, ev, 48000, 1.2, b) != ref) { same = false; where = fmt ("preset %s q %d block %d", pn, q, b); }
            }
        check (same, "deterministic + block-size invariant (blocks 1/17/64/256/1024)", same ? "3 presets x 3 qualities, bit-identical" : where);
    }
    {   // latency: every quality mode delays by exactly Engine::latency
        size_t first[3]; std::vector<float> x[3];
        for (int q = 0; q < 3; ++q)
        {
            Patch p = defaultPatch(); p.quality = (Quality) q;
            p.vt.driveDb = 0.0f;   // same modes in every quality (note 72: 41 modes below 0.45 fs), near-linear stage
            x[q] = renderEv (p, { { 0.0, 0, 72, 1.0f } }, 48000, 0.2);
            first[q] = 0; while (first[q] < x[q].size() && std::abs (x[q][first[q]]) < 1e-7f) ++first[q];
        }
        // cross-correlation peak between Eco and High in the first 50 ms
        int best = 0; double bv = -1, cc[17];
        for (int lag = -8; lag <= 8; ++lag)
        {
            double s = 0; for (size_t i = 100; i < 4800; ++i) s += (double) x[0][i] * x[2][(size_t) ((long) i + lag)];
            cc[lag + 8] = s;
            if (s > bv) { bv = s; best = lag; }
        }
        const double y0 = cc[best + 7], y1 = cc[best + 8], y2 = cc[best + 9];
        const double frac = best + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2);   // parabolic peak
        // Eco/Normal start exactly at the reported latency; High's linear-phase halfbands pre-ring a few samples
        // ahead of their centre, so High is checked by alignment (cross-correlation lag 0) instead
        check (first[0] == (size_t) Engine::latency && first[1] == (size_t) Engine::latency && std::abs (frac) < 0.5,
               "14 latency identical in every quality (reported 16)", fmt ("first output sample Eco %zu / Normal %zu / High %zu (pre-ring); Eco-High lag %.2f samples", first[0], first[1], first[2], frac));
    }
    {   // idle silence and full stop after release
        Patch p = defaultPatch();
        const auto x = renderEv (p, {}, 48000, 0.5);
        const auto y = renderEv (p, { { 0.0, 0, 33, 1.0f }, { 0.3, 1, 33, 0 } }, 48000, 4.0);
        bool silent = true; for (float v : x) silent = silent && v == 0.0f;
        bool sub = false; for (float v : y) sub = sub || (v != 0.0f && std::abs (v) < 1.17549435e-38f);
        bool tailZero = true; for (size_t i = (size_t) (3.5 * 48000); i < y.size(); ++i) tailZero = tailZero && y[i] == 0.0f;
        check (silent && tailZero && ! sub, "silence when idle, exact zero after release, no subnormal output",
               fmt ("idle silent %s, zero 3.2 s after release %s, subnormal samples %s", silent ? "yes" : "no", tailZero ? "yes" : "no", sub ? "yes" : "none"));
    }
    {   // no allocation on the audio path (spec 13.5)
        Patch p = presetPatch ("Six Strings");
        // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
        auto eHeap = std::make_unique<Engine>(); Engine& e = *eHeap; e.setPatch (p); e.prepare (48000);
        std::vector<float> l (512), r (512);
        gAllocs = 0; gCountAllocs = true;
        for (int i = 0; i < 400; ++i)
        {
            e.noteOn (24 + (i * 7) % 40, 0.5f + 0.5f * (float) ((i * 13) % 10) / 10.0f);
            if (i % 3 == 0) e.noteOff (24 + (i * 5) % 40);
            e.setPitchBend ((float) std::sin (i * 0.3)); e.setSustainPedal (i % 50 < 10);
            e.setPatch (p);
            e.render (l.data(), r.data(), 1 + (i * 37) % 512);
        }
        gCountAllocs = false;
        check (gAllocs.load() == 0, "13.5 no allocation in noteOn/noteOff/setPatch/render", fmt ("%ld allocations during 400 blocks with note storms", gAllocs.load()));
    }
    {   // finite and bounded: every preset x macro extremes x rates x quality
        bool ok = true; double worst = 0;
        for (const auto& pr : makeFactoryPresets())
            for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
                for (int q = 0; q < 3; ++q)
                    for (int mc = 0; mc < 2; ++mc)
                    {
                        Patch p = pr.patch; p.quality = (Quality) q;
                        p.weight = p.bite = p.motion = (float) mc;
                        const auto x = renderEv (p, { { 0.0, 0, 23, 1.0f }, { 0.05, 0, 35, 1.0f }, { 0.1, 0, 72, 1.0f }, { 0.12, 0, 23, 1.0f }, { 0.3, 1, 23, 0 } }, fs, 0.5, 512);
                        for (float v : x) ok = ok && std::isfinite (v);
                        worst = std::max (worst, peakAbs (x));
                    }
        check (ok && worst <= 1.0, "finite & bounded: all presets x macros 0/1 x 4 rates x 3 qualities", fmt ("%zu presets, max |x| %.3f", makeFactoryPresets().size(), worst));
    }
    {   // presets at default macro positions never reach the safety ceiling (no hidden limiting)
        double worst = 0; std::string who;
        for (const auto& pr : makeFactoryPresets())
            for (int note : { 23, 33, 45, 57 })
            {
                const auto x = renderEv (pr.patch, { { 0.0, 0, note, 1.0f } }, 48000, 0.6);
                if (peakAbs (x) > worst) { worst = peakAbs (x); who = pr.name + fmt (" note %d", note); }
            }
        check (worst < 0.95, "12 presets peak below the safety ceiling at full velocity", fmt ("highest peak %.1f dBFS (%s)", dB (worst), who.c_str()));
    }
    {   // sustain pedal, steal, mono fret change, one-shot
        const double fs = 48000; Patch p = defaultPatch(); p.poly = true;
        const auto held = renderEv (p, { { 0.0, 3, 0, 1 }, { 0.01, 0, 33, 0.9f }, { 0.2, 1, 33, 0 }, { 0.8, 3, 0, 0 } }, fs, 1.6);
        const double during = rmsDb (held, (size_t) (0.6 * fs), (size_t) (0.7 * fs)), after = rmsDb (held, (size_t) (1.4 * fs), (size_t) (1.5 * fs));
        check (during > -50 && after < during - 40, "sustain pedal holds, pedal up mutes", fmt ("%.1f dB while held, %.1f dB 0.6 s after pedal up", during, after));
        p.polyVoices = 2;
        const auto st = renderEv (p, { { 0.0, 0, 33, 0.9f }, { 0.1, 0, 40, 0.9f }, { 0.2, 0, 45, 0.9f }, { 0.3, 0, 52, 0.9f } }, fs, 0.6);
        const auto fresh = renderEv (p, { { 0.0, 0, 52, 0.9f } }, fs, 0.6);
        check (maxStep (st, (size_t) (0.15 * fs), (size_t) (0.45 * fs)) < 1.5 * maxStep (fresh, 0, fresh.size()), "voice steal click-free",
               fmt ("max step around steals %.4f vs fresh note %.4f", maxStep (st, (size_t) (0.15 * fs), (size_t) (0.45 * fs)), maxStep (fresh, 0, fresh.size())));
        Patch m = defaultPatch();
        const auto fc = renderEv (m, { { 0.0, 0, 28, 1.0f }, { 0.5, 0, 40, 0.8f } }, fs, 1.0);
        const double oldAfter = toneAmp (fc, (size_t) (0.62 * fs), 8192, fs, noteToHz (28)), oldBefore = toneAmp (fc, (size_t) (0.3 * fs), 8192, fs, noteToHz (28));
        check (dB (oldAfter / oldBefore) < -30, "mono fret change mutes the previous note quickly", fmt ("old fundamental %.1f dB 120 ms after the new note", dB (oldAfter / oldBefore)));
        m.oneShot = true;
        const auto os = renderEv (m, { { 0.0, 0, 28, 1.0f }, { 0.1, 1, 28, 0 } }, fs, 1.2);
        check (rmsDb (os, (size_t) (1.0 * fs), (size_t) (1.1 * fs)) > rmsDb (os, (size_t) (0.2 * fs), (size_t) (0.3 * fs)) - 20, "one-shot: note-off does not mute",
               fmt ("%.1f dB at 1 s vs %.1f dB at 0.2 s", rmsDb (os, (size_t) (1.0 * fs), (size_t) (1.1 * fs)), rmsDb (os, (size_t) (0.2 * fs), (size_t) (0.3 * fs))));
    }
    {   // 11. contact noise: deterministic, bounded, off at -60 dB
        Patch p = defaultPatch(); p.vt.noiseDb = -12;
        const auto a = renderEv (p, { { 0.0, 0, 33, 1.0f } }, 48000, 0.2), b = renderEv (p, { { 0.0, 0, 33, 1.0f } }, 48000, 0.2);
        p.vt.noiseDb = -60; const auto c = renderEv (p, { { 0.0, 0, 33, 1.0f } }, 48000, 0.2);
        Patch q = p; q.internal.noise = false; const auto d = renderEv (q, { { 0.0, 0, 33, 1.0f } }, 48000, 0.2);
        double diff = 0; for (size_t i = 0; i < a.size(); ++i) diff = std::max (diff, (double) std::abs (a[i] - c[i]));
        check (a == b && c == d && diff > 0 && diff < 0.5 * peakAbs (c), "11 contact noise seeded, bounded, removable",
               fmt ("repeatable: %s; -60 dB == off: %s; max contribution at -12 dB %.1f dB re note peak", a == b ? "yes" : "no", c == d ? "yes" : "no", dB (diff / peakAbs (c))));
    }
    {   // 12. note-to-note consistency (smooth, bounded, not flattened)
        const double fs = 48000; Patch p = defaultPatch();
        double prev = 0, maxAdj = 0, lo = 1e9, hi = -1e9; std::string tab;
        for (int note = 23; note <= 64; ++note)
        {
            const auto x = renderEv (p, { { 0.0, 0, note, 0.8f } }, fs, 0.5);
            const double r = rmsDb (x, 0, x.size());
            if (note > 23) maxAdj = std::max (maxAdj, std::abs (r - prev));
            prev = r; lo = std::min (lo, r); hi = std::max (hi, r);
            if (note % 6 == 5) tab += fmt ("%d:%.1f ", note, r);
        }
        check (maxAdj < 1.0 && hi - lo < 10.0, "12 note-to-note level smooth over B0-E4", fmt ("max adjacent %.2f dB, range %.1f dB; %s", maxAdj, hi - lo, tab.c_str()));
    }

    {   // 0.3.0 bug: a re-strike after note-off was calibrated against the release mute and jumped up to +11 dB.
        // Typing-keyboard case (fixed velocity 100), same note every 150 ms: every strike within 2 dB of the first.
        const double fs = 48000; Patch p = defaultPatch(); const float v = 100.0f / 127.0f;
        std::vector<Ev> ev;
        for (int i = 0; i < 8; ++i) { ev.push_back ({ i * 0.15, 0, 36, v }); ev.push_back ({ i * 0.15 + 0.12, 1, 36, 0 }); }
        const auto x = renderEv (p, ev, fs, 1.4);
        const double first = rmsDb (x, 0, 5760);
        double worst = 0;
        for (int i = 1; i < 8; ++i) { const size_t a0 = (size_t) (i * 0.15 * fs); worst = std::max (worst, std::abs (rmsDb (x, a0, a0 + 5760) - first)); }
        check (worst < 2.0, "repeated notes keep their level (no re-strike boost)", fmt ("worst strike %.2f dB away from the first", worst));
        // play-aware dynamics: only for identical velocities; a varying source is passed through untouched
        const float fast = Engine::playAwareVelocity (v, 0.1, 0.6f), pause = Engine::playAwareVelocity (v, 2.0, 0.6f), mid = Engine::playAwareVelocity (v, 0.5, 0.6f);
        const double dFast = 20 * std::log10 (velocityAmplitude (fast, 0.6) / velocityAmplitude (v, 0.6));
        const double dPause = 20 * std::log10 (velocityAmplitude (pause, 0.6) / velocityAmplitude (v, 0.6));
        check (dFast < -1.0 && dFast >= -1.51 && dPause > 0.9 && dPause <= 1.01 && mid == v,
               "play-aware dynamics bounded (computer keyboard)", fmt ("fast repeat %+.2f dB, after a pause %+.2f dB, 0.5 s gap unchanged", dFast, dPause));
    }

    {   // 0.3.1 tuning: A4 = 432 Hz moves every note by 12 log2(432/440) semitones
        Patch p = linearPatch(); p.tuningSemis = 12.0 * std::log2 (432.0 / 440.0);
        const auto x = renderEv (p, { { 0.0, 0, 69, 0.8f } }, 48000, 1.2);
        const double f = peakFreq (x, 4800, 32768, 48000, 432.0);
        check (std::abs (1200 * std::log2 (f / 432.0)) < 0.05, "Tune: A4 = 432 Hz plays 432 Hz", fmt ("measured %.3f Hz", f));
    }

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
