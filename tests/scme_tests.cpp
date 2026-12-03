// xscme_tests - SCME engine tests (Stage 1: modal bank). Plain checks, exit code = number of failures.
// Every check states its acceptance criterion and the reason for the threshold.
// Spec: Documentation/spec/X_DSP_Engine_Research_Paper_and_Architecture.md (R) and the implementation plan (P).
#include "ModalBank.h"
#include "RenderUtil.h"
#include <cstdio>
#include <vector>

static int failures = 0, passes = 0;
static void check (bool ok, const char* name, const char* detail)
{
    std::printf ("[%s] %s  (%s)\n", ok ? "PASS" : "FAIL", name, detail);
    (ok ? passes : failures)++;
}

using xe::ModalBank;
using xe::ModalConfig;
static constexpr int kBlock = 16;   // the control-block size the SCME voice will use (plan P3)

// Renders `seconds` of a bank in fixed 16-sample blocks. Optional per-block callback (e.g. a pitch sweep).
template <typename F>
static std::vector<float> render (ModalBank& b, double fs, double seconds, F&& perBlock)
{
    std::vector<float> out ((size_t) (seconds * fs), 0.0f);
    for (size_t pos = 0; pos < out.size(); pos += kBlock)
    {
        perBlock (pos);
        b.render (out.data() + pos, (int) std::min<size_t> (kBlock, out.size() - pos));
    }
    return out;
}
static std::vector<float> render (ModalBank& b, double fs, double seconds) { return render (b, fs, seconds, [] (size_t) {}); }

static void exciteSingle (ModalBank& b, int k0, float amp, float phase)
{
    float a[ModalBank::kMaxModes] {}, ph[ModalBank::kMaxModes] {};
    a[k0] = amp; ph[k0] = phase;
    b.excite (a, ph, k0 + 1);
}

static void exciteAll (ModalBank& b, float phase)
{
    float a[ModalBank::kMaxModes], ph[ModalBank::kMaxModes];
    for (int k = 0; k < ModalBank::kMaxModes; ++k) { a[k] = 1.0f / (float) (k + 1); ph[k] = phase; }
    b.excite (a, ph, ModalBank::kMaxModes);
}

static double zeroCrossHz (const std::vector<float>& x, size_t a, size_t b, double fs)
{
    double first = -1, last = -1; int count = 0;
    for (size_t i = a + 1; i < b; ++i)
        if (x[i - 1] < 0 && x[i] >= 0)
        {
            const double t = (double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]);
            if (first < 0) first = t; else ++count;
            last = t;
        }
    return count > 0 ? count * fs / (last - first) : 0;
}

static double rms (const std::vector<float>& x, size_t a, size_t b)
{
    double e = 0; for (size_t i = a; i < b; ++i) e += (double) x[i] * x[i];
    return std::sqrt (e / (double) (b - a));
}

// ---------------------------------------------------------------- engine-level helpers (Stages 2-6)
struct Ev { double t; enum Kind { on, off, pedal, bend, patch } kind; int note; float value; xe::Patch newPatch {}; };

static xt::Stereo renderEvents (const xe::Patch& p0, std::vector<Ev> ev, double fs, double seconds, int block = 256)
{
    xe::Engine e; e.setPatch (p0); e.prepare (fs);
    std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    xt::Stereo s; s.fs = fs;
    const long total = (long) (seconds * fs);
    s.l.assign ((size_t) total, 0.0f); s.r.assign ((size_t) total, 0.0f);
    size_t k = 0; long pos = 0;
    while (pos < total)
    {
        long end = std::min (total, pos + block);
        while (k < ev.size() && (long) (ev[k].t * fs) <= pos)
        {
            const auto& x = ev[k++];
            switch (x.kind)
            {
                case Ev::on:    e.noteOn (x.note, x.value); break;
                case Ev::off:   e.noteOff (x.note); break;
                case Ev::pedal: e.setSustainPedal (x.value > 0.5f); break;
                case Ev::bend:  e.setPitchBend (x.value); break;
                case Ev::patch: e.setPatch (x.newPatch); break;
            }
        }
        if (k < ev.size() && (long) (ev[k].t * fs) < end) end = (long) (ev[k].t * fs);
        e.render (s.l.data() + pos, s.r.data() + pos, (int) (end - pos));
        pos = end;
    }
    return s;
}

// a clean, stationary SCME patch for spectral measurements: no saturation, open filter, no tilt, no damping spread
static xe::Patch measurementPatch()
{
    xe::Patch p; p.engine = xe::EngineType::scme;
    auto& c = p.sc;
    c.modes = 24; c.t60Base = 8; c.t60Min = 8; c.damping = 0; c.attackTiltDb = 0; c.bodyTiltDb = 0; c.oddEvenDb = 0;
    c.saturation = false; c.cutoffHz = 20000; c.velBright = 0; c.releaseMs = 50;
    p.weight = 0.5f; p.bite = 0.3f; p.motion = 0;
    return p;
}

// amplitude of a sinusoid at exactly f in x[a, a+N) (Hann-windowed single-bin DFT; window gain removed)
static double toneAmp (const std::vector<float>& x, size_t a, size_t N, double fs, double f)
{
    double re = 0, im = 0, wsum = 0;
    for (size_t i = 0; i < N; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (xe::kTwoPi * (double) i / (double) (N - 1));
        const double ph = xe::kTwoPi * f * (double) i / fs;
        re += w * x[a + i] * std::cos (ph); im -= w * x[a + i] * std::sin (ph); wsum += w;
    }
    return 2.0 * std::hypot (re, im) / wsum;
}

static double centroidHz (const std::vector<float>& x, size_t a, size_t N, double fs)
{
    std::vector<std::complex<double>> b (N);
    for (size_t i = 0; i < N; ++i) b[i] = (a + i < x.size() ? x[a + i] : 0.0f) * (0.5 - 0.5 * std::cos (xe::kTwoPi * (double) i / (double) (N - 1)));
    xt::fft (b);
    double num = 0, den = 0;
    for (size_t k = 1; k < N / 2; ++k) { const double pw = std::norm (b[k]); num += pw * (double) k * fs / (double) N; den += pw; }
    return num / den;
}

static double maxStep (const std::vector<float>& x, double fs, double a, double b)
{
    double m = 0;
    for (size_t i = std::max<size_t> (1, (size_t) (a * fs)); i < std::min (x.size(), (size_t) (b * fs)); ++i) m = std::max (m, (double) std::abs (x[i] - x[i - 1]));
    return m;
}

static xe::FactoryPreset scmePreset (const char* name)
{
    for (auto& pr : xe::makeFactoryPresets()) if (pr.name == name) return pr;
    return {};
}

int main()
{
    char buf[320];

    // 1. Frequency law (R 3.2). (a) B = 0 gives exact integer multiples; (b) f_1 = f0 for any B;
    //    (c) for small B the law must agree with its independent first-order expansion
    //    f_k / (k f0) = 1 + B (k^2 - 1) / 2 + O(B^2 k^4). With B = 1e-6, k <= 32 the O() term is < 1e-6 relative.
    {
        double worstA = 0, worstB = 0, worstC = 0;
        for (int k = 1; k <= 32; ++k)
        {
            worstA = std::max (worstA, std::abs (ModalBank::modeFrequency (41.2034, k, 0.0) - k * 41.2034));
            const double expansion = 1.0 + 1.0e-6 * (k * k - 1) / 2.0;
            worstC = std::max (worstC, std::abs (ModalBank::modeFrequency (41.2034, k, 1.0e-6) / (k * 41.2034) - expansion));
        }
        for (double B : { 0.0, 1e-5, 5e-4, 1e-2 })
            worstB = std::max (worstB, std::abs (ModalBank::modeFrequency (55.0, 1, B) - 55.0));
        std::snprintf (buf, sizeof buf, "B=0 max err %.2e Hz, f1 err %.2e Hz, expansion err %.2e", worstA, worstB, worstC);
        check (worstA < 1e-9 && worstB < 1e-9 && worstC < 1e-6, "modal frequency law", buf);
    }

    // 2. Realised frequency and decay of the float coefficients actually used. The stored (c, s) define the
    //    rotation exactly: w = atan2(s, c), r = hypot(c, s). Criteria: frequency error < 0.01 cent on every mode
    //    (well under the ~1 cent where beating becomes audible); T60 error < 0.5 % (below a just-noticeable
    //    difference in decay time, which is several percent). Tested at the extremes of the research ranges.
    {
        double worstCents = 0, worstT60 = 0;
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (double f0 : { 25.0, 41.2034, 110.0, 440.0, 1000.0 })
                for (double t60 : { 0.08, 2.0, 8.0 })
                {
                    ModalBank b; b.prepare (fs);
                    ModalConfig c; c.numModes = 32; c.inharmonicity = 5e-4; c.t60Base = t60; c.t60Min = 0.04; c.dampingDiff = 0.5;
                    b.setConfig (c); b.setFundamental (f0);
                    for (int k = 0; k < 32; ++k)
                    {
                        if (b.frequency (k) >= ModalBank::kLimit * fs) break;
                        const double w = b.realisedOmega (k);
                        const double r = b.realisedRadius (k);
                        const double fReal = w * fs / xe::kTwoPi;
                        const double t60Real = -3.0 / (fs * std::log10 (r));
                        worstCents = std::max (worstCents, std::abs (1200.0 * std::log2 (fReal / b.frequency (k))));
                        worstT60 = std::max (worstT60, std::abs (t60Real / b.t60 (k) - 1.0));
                    }
                }
        std::snprintf (buf, sizeof buf, "worst %.5f cent, worst T60 %.4f %%", worstCents, 100.0 * worstT60);
        check (worstCents < 0.01 && worstT60 < 0.005, "float coefficients realise f_k and T60_k", buf);
    }

    // 3. Measured pitch from rendered audio (mode 1 only, zero-crossing estimate over 1.5 s).
    //    Criterion: < 0.05 cent, same order as the existing sub test (< 0.1 cent) with margin.
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (double f0 : { 30.8677, 55.0, 220.0 })
        {
            ModalBank b; b.prepare (fs);
            ModalConfig c; c.t60Base = 60.0; b.setConfig (c); b.setFundamental (f0);
            exciteSingle (b, 0, 0.5f, (float) (-xe::kPi / 2));
            const auto x = render (b, fs, 2.0);
            const double hz = zeroCrossHz (x, (size_t) (0.2 * fs), (size_t) (1.7 * fs), fs);
            const double cents = 1200.0 * std::log2 (hz / f0);
            std::snprintf (buf, sizeof buf, "fs %.0f f0 %.4f: measured %.5f Hz, %.5f cent", fs, f0, hz, cents);
            check (std::abs (cents) < 0.05, "measured modal pitch", buf);
        }

    // 4. Measured T60 from rendered audio: RMS over whole-period-ish windows 1 s apart gives the decay rate.
    //    Criterion: within 1 % of T60_k (windowed-RMS estimate; the coefficient-level check above is tighter).
    {
        double worst = 0;
        for (double fs : { 44100.0, 96000.0 })
            for (int k0 : { 0, 4, 15 })
            {
                ModalBank b; b.prepare (fs);
                ModalConfig c; c.numModes = 32; c.t60Base = 4.0; c.t60Min = 0.3; c.dampingDiff = 0.2; c.dampingCurve = 1.5;
                b.setConfig (c); b.setFundamental (55.0);
                exciteSingle (b, k0, 0.5f, 0.0f);
                const auto x = render (b, fs, 1.4);
                const double win = 0.1;   // 0.1 s = 5.5+ cycles of 55 Hz; Hann-free RMS bias cancels in the ratio
                const double r1 = rms (x, (size_t) (0.1 * fs), (size_t) ((0.1 + win) * fs));
                const double r2 = rms (x, (size_t) (0.3 * fs), (size_t) ((0.3 + win) * fs));
                const double dbPerS = 20.0 * std::log10 (r1 / r2) / 0.2;
                const double t60 = 60.0 / dbPerS;
                worst = std::max (worst, std::abs (t60 / b.t60 (k0) - 1.0));
            }
        std::snprintf (buf, sizeof buf, "worst measured T60 error %.3f %%", 100.0 * worst);
        check (worst < 0.01, "measured modal T60", buf);
    }

    // 5. Damping law shape (R 3.3, plan P4): T60_k non-increasing in k for d >= 0, floored at T60_min,
    //    T60_1 = T60_base. Why: upper modes must never outlive lower ones in this model.
    {
        bool ok = true;
        for (double d : { 0.0, 0.1, 1.0, 10.0 })
            for (double p : { 0.5, 1.0, 2.0, 3.0 })
            {
                ModalConfig c; c.t60Base = 3.0; c.t60Min = 0.05; c.dampingDiff = d; c.dampingCurve = p;
                c = ModalBank::sanitize (c);
                ok = ok && std::abs (ModalBank::modeT60 (c, 1) - 3.0) < 1e-12;
                for (int k = 2; k <= 32; ++k)
                    ok = ok && ModalBank::modeT60 (c, k) <= ModalBank::modeT60 (c, k - 1) + 1e-12 && ModalBank::modeT60 (c, k) >= 0.05;
            }
        check (ok, "damping law: monotonic, floored, T60_1 = base", "d in {0,0.1,1,10} x p in {0.5,1,2,3}");
    }

    // 6. Stability under invalid input (R 3.5): NaN/inf/negative/zero/huge configuration and fundamentals must
    //    still give 0 <= r_k < 1 and finite output. Why: a host can send any value; a radius >= 1 grows forever.
    {
        bool ok = true; double worstR = 0;
        const double nan = std::nan (""), inf = INFINITY;
        const double bad[] = { nan, inf, -inf, -1.0, 0.0, 1e-30, 1e30 };
        for (double v : bad)
            for (double fs : { 44100.0, 192000.0 })
            {
                ModalBank b; b.prepare (fs);
                ModalConfig c; c.numModes = (int) (v > 0 && v < 1e9 ? v : -5); c.inharmonicity = v; c.t60Base = v; c.t60Min = v;
                c.dampingDiff = v; c.dampingCurve = v;
                b.setConfig (c); b.setFundamental (v);
                for (int k = 0; k < ModalBank::kMaxModes; ++k)
                {
                    const double r = b.realisedRadius (k);
                    worstR = std::max (worstR, r);
                    ok = ok && r < 1.0 && std::isfinite (r);
                }
                exciteAll (b, 0.3f);
                for (float y : render (b, fs, 0.25)) ok = ok && xe::isFiniteSample (y);
            }
        ok = ok && ModalBank::radiusForT60 (nan, 48000) == 0.0 && ModalBank::radiusForT60 (-1, 48000) == 0.0
                && ModalBank::radiusForT60 (1e30, 48000) < 1.0;
        std::snprintf (buf, sizeof buf, "max radius %.9f over NaN/inf/neg/0/tiny/huge inputs", worstR);
        check (ok, "radius < 1 and finite output for garbage input", buf);
    }

    // 7. Phase continuity (R 3.4): a pitch sweep must not reset or rescale the modal state.
    //    (a) The state energy sum |z_k|^2 of a swept bank equals that of an unswept bank (radius does not depend
    //        on frequency), relative difference < 1e-4 (float rounding only).
    //    (b) No click: the largest sample step during an octave sweep 55 -> 110 Hz is no larger than the largest
    //        step of a bank sitting at 110 Hz the whole time (the sweep only ever runs at or below 110 Hz).
    {
        const double fs = 48000;
        ModalConfig c; c.numModes = 24; c.t60Base = 3.0; c.dampingDiff = 0.3;
        ModalBank swept, still, top;
        for (auto* b : { &swept, &still, &top }) { b->prepare (fs); b->setConfig (c); }
        swept.setFundamental (55.0); still.setFundamental (55.0); top.setFundamental (110.0);
        exciteAll (swept, (float) (-xe::kPi / 2)); exciteAll (still, (float) (-xe::kPi / 2)); exciteAll (top, (float) (-xe::kPi / 2));
        const auto xs = render (swept, fs, 0.6, [&] (size_t pos)
        {
            const double t = (double) pos / fs;
            if (t >= 0.1 && t < 0.5) swept.setFundamental (55.0 * std::pow (2.0, (t - 0.1) / 0.4));
            else if (t >= 0.5) swept.setFundamental (110.0);
        });
        render (still, fs, 0.6);
        const auto xt = render (top, fs, 0.6);
        const double eRel = std::abs (swept.energy() / still.energy() - 1.0);
        double stepSweep = 0, stepTop = 0;
        for (size_t i = (size_t) (0.1 * fs); i < (size_t) (0.5 * fs); ++i)
        {
            stepSweep = std::max (stepSweep, (double) std::abs (xs[i] - xs[i - 1]));
            stepTop = std::max (stepTop, (double) std::abs (xt[i] - xt[i - 1]));
        }
        std::snprintf (buf, sizeof buf, "energy ratio err %.2e; max step sweep %.5f vs steady-110Hz %.5f", eRel, stepSweep, stepTop);
        check (eRel < 1e-4 && stepSweep <= stepTop, "phase/amplitude continuity under pitch sweep", buf);
    }

    // 8. Nyquist handling (R 6.3, plan P9). f0 = 1 kHz at 44.1 kHz: modes 1..19 lie below 0.45 fs = 19845 Hz.
    //    Criteria: exactly 19 modes active; FFT energy above 0.45 fs is < -100 dB relative to the total
    //    (Hann window, 65536 points); after bending up a fifth, every mode now at or above 0.45 fs has gain 0.
    {
        const double fs = 44100;
        ModalBank b; b.prepare (fs);
        ModalConfig c; c.numModes = 32; c.t60Base = 8.0; b.setConfig (c); b.setFundamental (1000.0);
        float a[32], ph[32]; for (int k = 0; k < 32; ++k) { a[k] = 0.05f; ph[k] = 0.0f; }   // flat spectrum: worst case
        b.excite (a, ph, 32);
        const int nActive = b.activeModes();
        const auto x = render (b, fs, 1.6);
        const size_t N = 65536;
        std::vector<double> re (N), im (N, 0.0);
        for (size_t i = 0; i < N; ++i) re[i] = x[i + 4096] * (0.5 - 0.5 * std::cos (xe::kTwoPi * (double) i / (double) (N - 1)));
        // direct DFT is too slow at this size; use a radix-2 FFT
        for (size_t i = 1, j = 0; i < N; ++i) { size_t bit = N >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { std::swap (re[i], re[j]); } }
        for (size_t len = 2; len <= N; len <<= 1)
        {
            const double ang = -xe::kTwoPi / (double) len;
            for (size_t i = 0; i < N; i += len)
                for (size_t j = 0; j < len / 2; ++j)
                {
                    const double wr = std::cos (ang * (double) j), wi = std::sin (ang * (double) j);
                    const size_t u = i + j, v = i + j + len / 2;
                    const double vr = re[v] * wr - im[v] * wi, vi = re[v] * wi + im[v] * wr;
                    re[v] = re[u] - vr; im[v] = im[u] - vi; re[u] += vr; im[u] += vi;
                }
        }
        double total = 0, above = 0;
        for (size_t k = 1; k < N / 2; ++k)
        {
            const double p = re[k] * re[k] + im[k] * im[k];
            total += p;
            if ((double) k * fs / (double) N > ModalBank::kLimit * fs) above += p;
        }
        const double aboveDb = 10.0 * std::log10 (std::max (1e-300, above) / total);
        b.setFundamental (1000.0 * 1.5);
        bool gated = true;
        std::vector<float> scratch (kBlock, 0.0f);
        b.render (scratch.data(), kBlock);   // gains land on their new targets after one control block
        for (int k = 0; k < nActive; ++k)
            if (b.frequency (k) >= ModalBank::kLimit * fs) gated = gated && b.gain (k) == 0.0f;
        std::snprintf (buf, sizeof buf, "active %d (expect 19), energy above 0.45 fs %.1f dB, out-of-band modes muted after bend: %s",
                       nActive, aboveDb, gated ? "yes" : "no");
        check (nActive == 19 && aboveDb < -100.0 && gated, "Nyquist-aware mode limit", buf);
    }

    // 9. Long-run numerical drift (R 3.5, 9.1): float32 recurrence vs a double closed-form reference
    //    x[n] = sum_k a_k r_k^(n+1) cos(w_k (n+1) + phi_k), 32 modes, f0 = 41.2 Hz (E1), T60 8 s, 10 s.
    //    Criterion: max |error| < 1e-4 x the initial peak (-80 dB: far below the audibility of a
    //    waveform difference against the signal itself). Reported over the whole 10 s.
    {
        const double fs = 48000, f0 = 41.2034;
        ModalBank b; b.prepare (fs);
        ModalConfig c; c.numModes = 32; c.t60Base = 8.0; c.t60Min = 8.0; b.setConfig (c); b.setFundamental (f0);
        float a[32], ph[32];
        for (int k = 0; k < 32; ++k) { a[k] = 0.5f / (float) (k + 1); ph[k] = (float) (-xe::kPi / 2); }
        b.excite (a, ph, 32);
        const auto x = render (b, fs, 10.0);
        double maxErr = 0, peak = 0;
        const double r = std::pow (10.0, -3.0 / (fs * 8.0));
        for (size_t n = 0; n < x.size(); ++n)
        {
            long double ref = 0;
            for (int k = 0; k < 32; ++k)
            {
                const long double w = 2.0L * 3.141592653589793238462643383279L * (long double) (f0 * (k + 1)) / (long double) fs;
                ref += (long double) a[k] * std::pow ((long double) r, (long double) (n + 1)) * std::cos (w * (long double) (n + 1) + (long double) ph[k]);
            }
            peak = std::max (peak, (double) std::abs (ref));
            maxErr = std::max (maxErr, (double) std::abs ((long double) x[n] - ref));
        }
        std::snprintf (buf, sizeof buf, "max |float - double ref| = %.3e, peak %.3f, relative %.2e (%.1f dB)",
                       maxErr, peak, maxErr / peak, 20.0 * std::log10 (maxErr / peak));
        check (maxErr / peak < 1e-4, "float32 vs long-double reference over 10 s", buf);
    }

    // 10. Silence flush (R 9.9, plan P8). T60 = 40 ms: the bank must zero itself once below -150 dB.
    //     Criteria: silent within 0.2 s (150 dB at 60 dB per 40 ms takes 0.1 s, plus one block), output exactly 0
    //     afterwards, and nothing below float's normal range ever reaches the output.
    {
        const double fs = 48000;
        ModalBank b; b.prepare (fs);
        ModalConfig c; c.numModes = 32; c.t60Base = 0.04; c.t60Min = 0.04; b.setConfig (c); b.setFundamental (55.0);
        exciteAll (b, (float) (-xe::kPi / 2));
        double silentAt = -1;
        const auto x = render (b, fs, 1.0, [&] (size_t pos) { if (silentAt < 0 && b.isSilent()) silentAt = (double) pos / fs; });
        bool zeroAfter = silentAt > 0, noDenormal = true;
        for (size_t i = 0; i < x.size(); ++i)
        {
            if (silentAt > 0 && (double) i / fs >= silentAt) zeroAfter = zeroAfter && x[i] == 0.0f;
            noDenormal = noDenormal && (x[i] == 0.0f || std::fpclassify (x[i]) == FP_NORMAL);
        }
        std::snprintf (buf, sizeof buf, "silent at %.4f s, zero after: %s, no subnormal output: %s", silentAt, zeroAfter ? "yes" : "no", noDenormal ? "yes" : "no");
        check (silentAt > 0 && silentAt < 0.2 && zeroAfter && noDenormal, "silence flush", buf);
    }

    // 11. Additive retrigger (plan P7): striking a ringing bank with sine-phase excitation leaves the output
    //     continuous. Criterion: the largest step in the 1 ms around the strike is <= 1.5x the largest step of
    //     the same bank in steady ringing after it (the new modes start at zero, so no jump is added).
    {
        const double fs = 48000;
        ModalBank b; b.prepare (fs);
        ModalConfig c; c.numModes = 24; c.t60Base = 2.0; b.setConfig (c); b.setFundamental (55.0);
        exciteAll (b, (float) (-xe::kPi / 2));
        const size_t strike = (size_t) (0.3 * fs) / kBlock * kBlock;
        const auto x = render (b, fs, 0.6, [&] (size_t pos) { if (pos == strike) exciteAll (b, (float) (-xe::kPi / 2)); });
        double around = 0, steady = 0;
        for (size_t i = strike - 24; i < strike + 24; ++i) around = std::max (around, (double) std::abs (x[i] - x[i - 1]));
        for (size_t i = strike + 2400; i < strike + 9600; ++i) steady = std::max (steady, (double) std::abs (x[i] - x[i - 1]));
        std::snprintf (buf, sizeof buf, "max step at strike %.5f, steady after %.5f", around, steady);
        check (around <= 1.5 * steady, "retrigger on a ringing bank is click-free", buf);
    }

    //==========================================================================================================
    // STAGE 2 - EXCITATION
    //==========================================================================================================

    // 12. Pluck x pickup amplitudes vs an independent reference: the Fourier sine series of the triangular
    //     string shape y(x) = x/p (x < p), (1-x)/(1-p) (x >= p), integrated numerically (Simpson, 200k intervals),
    //     times sin(pi k q). Criterion: the unit-energy vectors agree to 1e-6 for several (p, q).
    {
        double worst = 0;
        const double cases[][2] = { { 0.2, 0.12 }, { 0.08, 0.08 }, { 0.33, 0.2 }, { 0.5, 0.35 }, { 0.05, 0.02 } };
        for (const auto& c : cases)
        {
            const double pp = c[0], q = c[1];
            const int n = 32, M = 200000;
            std::vector<double> ref (n);
            double e = 0;
            for (int k = 1; k <= n; ++k)
            {
                double sum = 0;
                for (int i = 0; i <= M; ++i)
                {
                    const double x = (double) i / M;
                    const double y = x < pp ? x / pp : (1.0 - x) / (1.0 - pp);
                    const double w = (i == 0 || i == M) ? 1 : (i % 2 ? 4 : 2);
                    sum += w * y * std::sin (xe::kPi * k * x);
                }
                ref[(size_t) k - 1] = 2.0 * sum / (3.0 * M) * std::sin (xe::kPi * k * q);
                e += ref[(size_t) k - 1] * ref[(size_t) k - 1];
            }
            float a[32];
            xe::ModalExcitation::pluckPickup (pp, q, n, a);
            for (int k = 0; k < n; ++k) worst = std::max (worst, std::abs ((double) a[k] - ref[(size_t) k] / std::sqrt (e)));
        }
        std::snprintf (buf, sizeof buf, "max |A_k - reference| = %.2e over 5 (p, q) pairs x 32 modes", worst);
        check (worst < 1e-6, "pluck x pickup excitation vs integrated string shape", buf);
    }

    // 13. Rendered spectrum carries the excitation: A1, measurement patch (no tilt, no saturation, equal T60 for all
    //     modes so ratios are time-invariant). Criterion: |measured A_k/A_1 - analytic| < 0.2 dB for every mode
    //     above -60 dB. Why: the voice must deliver the excitation unchanged when every other stage is neutral.
    {
        const double fs = 48000, f0 = xe::noteToHz (33);
        auto p = measurementPatch();
        const auto s = xt::renderPhrase (p, { { 0.0, 2.0, 33, 1.0f } }, fs, 1.6);
        float a[24]; xe::ModalExcitation::pluckPickup (p.sc.pluck, p.sc.pickup, 24, a);
        const size_t start = (size_t) (0.1 * fs), N = 65536;
        const double m1 = toneAmp (s.l, start, N, fs, f0);
        double worst = 0; int counted = 0;
        for (int k = 1; k <= 24; ++k)
        {
            const double want = std::abs (a[k - 1] / a[0]);
            if (20 * std::log10 (want) < -60) continue;
            const double got = toneAmp (s.l, start, N, fs, k * f0) / m1;
            worst = std::max (worst, std::abs (20 * std::log10 (got / want)));
            ++counted;
        }
        std::snprintf (buf, sizeof buf, "%d modes compared, worst %.4f dB", counted, worst);
        check (worst < 0.2 && counted >= 10, "rendered spectrum matches excitation", buf);
    }

    // 14. Node cancellation: pluck at p = 1/4 removes modes 4, 8, 12, ... (sin(pi k / 4) = 0).
    //     Criterion: those modes measure < -80 dB relative to the fundamental in the render.
    {
        const double fs = 48000, f0 = xe::noteToHz (33);
        auto p = measurementPatch(); p.sc.pluck = 0.25f; p.weight = 0.5f;
        p.macros = {};
        const auto s = xt::renderPhrase (p, { { 0.0, 2.0, 33, 1.0f } }, fs, 1.6);
        const double m1 = toneAmp (s.l, 4800, 65536, fs, f0);
        double worst = -999;
        for (int k : { 4, 8, 12, 16, 20 }) worst = std::max (worst, 20 * std::log10 (toneAmp (s.l, 4800, 65536, fs, k * f0) / m1));
        std::snprintf (buf, sizeof buf, "loudest node mode %.1f dB re fundamental", worst);
        check (worst < -80.0, "pluck-position node cancellation", buf);
    }

    // 15. Boundary safety: pluck/pickup at 0, 1, negative, NaN, inf -> finite amplitudes and finite audio.
    {
        bool ok = true;
        const float bad[] = { 0.0f, 1.0f, -0.5f, 2.0f, NAN, INFINITY };
        for (float v : bad)
        {
            float a[32]; xe::ModalExcitation::pluckPickup (v, v, 32, a);
            for (float x : a) ok = ok && std::isfinite (x);
            auto p = measurementPatch(); p.sc.pluck = v; p.sc.pickup = v; p.macros = {};
            const auto s = xt::renderPhrase (p, { { 0.0, 0.3, 33, 1.0f } }, 48000, 0.4);
            for (float x : s.l) ok = ok && xe::isFiniteSample (x);
        }
        check (ok, "excitation boundary values", "p, q in {0, 1, -0.5, 2, NaN, inf}");
    }

    // 16. Velocity response: velocity_gain = velocity^gamma (R 6.7). Criterion: level(vel 1) / level(vel 0.5)
    //     = 2^gamma within 0.05 dB (no saturation, no velocity brightness, so the path is linear).
    {
        auto p = measurementPatch(); p.sc.velCurve = 1.4f;
        const auto a = xt::renderPhrase (p, { { 0.0, 1.0, 33, 1.0f } }, 48000, 0.5);
        const auto b = xt::renderPhrase (p, { { 0.0, 1.0, 33, 0.5f } }, 48000, 0.5);
        const double ratioDb = 20 * std::log10 (rms (a.l, 2400, 24000) / rms (b.l, 2400, 24000));
        const double want = 20 * std::log10 (std::pow (2.0, 1.4));
        std::snprintf (buf, sizeof buf, "measured %.3f dB, expected %.3f dB", ratioDb, want);
        check (std::abs (ratioDb - want) < 0.05, "velocity curve", buf);
    }

    // 17. Onset without a click (plan P6: all modes start at phase -pi/2, Re z = 0). Brightest preset (Thumb Pop,
    //     saturation on). Criterion: the largest step in the first 0.5 ms is <= the largest step in the following
    //     20 ms (the attack itself) - i.e. the onset adds no step of its own. Latency (16 samples) is skipped.
    {
        const auto pr = scmePreset ("Thumb Pop");
        const double fs = 48000, t0 = 16.0 / fs;
        const auto s = xt::renderPhrase (pr.patch, { { 0.0, 1.0, 28, 1.0f } }, fs, 0.2);
        const double onset = maxStep (s.l, fs, t0, t0 + 0.0005), attack = maxStep (s.l, fs, t0 + 0.0005, t0 + 0.0205);
        std::snprintf (buf, sizeof buf, "onset %.5f vs attack %.5f", onset, attack);
        check (onset <= attack, "click-free onset", buf);
    }

    //==========================================================================================================
    // STAGE 3 - HARMONIC STATE
    //==========================================================================================================

    // 18. Transient state h[n] = a_h^n (R 6.6). Criterion: advancing in 16-sample blocks matches
    //     exp(-n / (fs tau)) to 1e-9 relative, for tau 2 ms .. 250 ms.
    {
        double worst = 0;
        for (double tau : { 0.002, 0.04, 0.25 })
        {
            xe::HarmonicState h; h.trigger();
            for (int b = 1; b <= 200; ++b)
            {
                h.advance (16, 48000, tau);
                const double want = std::exp (-16.0 * b / (48000 * tau));
                if (want > 1e-8) worst = std::max (worst, std::abs (h.h / want - 1));
            }
        }
        std::snprintf (buf, sizeof buf, "max relative error %.2e", worst);
        check (worst < 1e-9, "transient state decay law", buf);
    }

    // 19. THE SCME CLAIM: the spectrum changes during the note because of the harmonic state, not because of
    //     damping. Equal T60 for every mode (no damping spread), attack tilt +12, body tilt -6 dB/oct.
    //     Criteria: (a) with the controller, centroid(first 10.7 ms) / centroid(at 400 ms) >= 1.3;
    //     (b) ablated (controller off) the same ratio is within 3 % of 1 - so the movement is the controller's;
    //     (c) after 1 s the voice's tilt equals the body tilt within 0.01 dB/oct.
    {
        const double fs = 48000;
        auto p = measurementPatch(); p.sc.attackTiltDb = 12; p.sc.bodyTiltDb = -6; p.sc.transientMs = 60; p.macros = {};
        double ratio[2] {}; float tiltEnd = 0;
        for (int on = 1; on >= 0; --on)
        {
            p.ablate.harmonicState = on == 1;
            const auto s = xt::renderPhrase (p, { { 0.0, 2.0, 33, 1.0f } }, fs, 0.5);
            ratio[on] = centroidHz (s.l, 16, 512, fs) / centroidHz (s.l, (size_t) (0.4 * fs), 512, fs);
            if (on)
            {
                xe::Engine e; e.setPatch (p); e.prepare (fs); e.noteOn (33, 1.0f);
                std::vector<float> l (48000), r (48000); e.render (l.data(), r.data(), 48000);
                tiltEnd = e.scmeVoice (0).currentTiltDb();
            }
        }
        std::snprintf (buf, sizeof buf, "centroid ratio attack/body: controller %.3f, ablated %.3f; tilt after 1 s %.4f dB/oct", ratio[1], ratio[0], tiltEnd);
        check (ratio[1] >= 1.3 && std::abs (ratio[0] - 1.0) < 0.03 && std::abs (tiltEnd - -6.0f) < 0.01f, "harmonic state drives the attack-to-body spectrum", buf);
    }

    // 20. Gain bounds (plan P2/P13): for tilt -24..+24 dB/oct and balance -12..+12 dB every G_k is finite,
    //     <= +24 dB, >= 0, and G_1 = 1 exactly (fundamental never moves).
    {
        bool ok = true; float maxDb = -999;
        for (float tilt = -24; tilt <= 24; tilt += 0.5f)
            for (float bal = -12; bal <= 12; bal += 1.5f)
            {
                float w[32]; xe::HarmonicState::weights (tilt, bal, 32, w);
                ok = ok && w[0] == 1.0f;
                for (float g : w) { ok = ok && std::isfinite (g) && g >= 0; maxDb = std::max (maxDb, 20 * std::log10 (std::max (g, 1e-30f))); }
            }
        std::snprintf (buf, sizeof buf, "max gain %.3f dB", maxDb);
        check (ok && maxDb <= 24.0001f, "harmonic weights bounded, fundamental fixed", buf);
    }

    // 21. Control-rate accuracy (plan P3): the bank moves each UNCAPPED gain geometrically between 16-sample
    //     control points and applies the +24 dB cap per sample. Reference: the exact per-sample law min(24, G_k(h[n])).
    //     Criteria: default settings (tau 40 ms, +6 / -6 dB/oct) error < 0.01 dB; worst case of the research
    //     ranges (tau 2 ms, +18 / -18, 44.1 kHz) < 1 dB.
    {
        auto worstDb = [] (double tau, float att, float body, double fs)
        {
            double worst = 0, h0 = 1.0;
            for (int b = 0; b < 400; ++b)
            {
                const double h1 = h0 * std::exp (-16.0 / (fs * tau));
                for (int k = 1; k <= 32; ++k)
                {
                    const double l2 = std::log2 ((double) k);
                    auto gdb = [&] (double h) { return (body + h * (att - body)) * l2; };
                    const double a = gdb (h0), c = gdb (h1);
                    for (int i = 1; i <= 16; ++i)
                    {
                        const double hExact = h0 * std::exp (-(double) i / (fs * tau));
                        const double interp = std::min (24.0, a + (c - a) * i / 16.0);   // geometric in gain = linear in dB, then cap
                        worst = std::max (worst, std::abs (interp - std::min (24.0, gdb (hExact))));
                    }
                }
                h0 = h1;
            }
            return worst;
        };
        const double def = worstDb (0.04, 6, -6, 48000), ext = worstDb (0.002, 18, -18, 44100);
        std::snprintf (buf, sizeof buf, "default %.4f dB, extreme %.3f dB", def, ext);
        check (def < 0.01 && ext < 1.0, "control-rate harmonic weights vs per-sample law", buf);
    }

    // 22. Retrigger while ringing (plan P7): striking the same note again adds energy without a step.
    //     Criterion: largest step in +-1 ms around the strike <= the largest step of the new attack 1..20 ms after.
    {
        const auto pr = scmePreset ("Modal Finger");
        const double fs = 48000, t = 0.5 + 16.0 / fs;
        const auto s = xt::renderPhrase (pr.patch, { { 0.0, 0.5, 28, 0.9f }, { 0.5, 1.0, 28, 0.9f } }, fs, 0.8);
        const double around = maxStep (s.l, fs, t - 0.001, t + 0.001), after = maxStep (s.l, fs, t + 0.001, t + 0.02);
        std::snprintf (buf, sizeof buf, "around strike %.5f vs new attack %.5f", around, after);
        check (around <= after, "retrigger click-free", buf);
    }

    //==========================================================================================================
    // STAGE 4 - NONLINEARITY + ADAA
    //==========================================================================================================

    // 23. ADAA ill-conditioned branch accuracy (R 4.6). Below |dx| = 1e-5 Adaa1 returns f(midpoint). The exact
    //     value is the mean of tanh over [x0, x1] (computed by long-double Simpson). Adaa1 returns float, so the
    //     best possible answer is the exact value rounded to float. Criterion: error <= half a float ulp of the
    //     exact value (+1e-12). This shows the midpoint error f''(m) dx^2 / 24 (<= 3.2e-12 here) is invisible
    //     at float output precision, so the second-order term is not needed (plan P15).
    {
        double worst = 0;
        for (double x0 : { -3.0, -0.7, 0.0, 0.31, 1.2, 4.0 })
            for (double d : { 9.9e-6, 5e-6, 1e-7 })
            {
                xe::Adaa1 a; a.x1 = (float) x0;
                const double x0f = (double) (float) x0, x1f = (double) (float) (x0 + d);
                const double y = a.process (xe::Shape::tanh, (float) (x0 + d), true);
                long double sum = 0; const int M = 1000;
                for (int i = 0; i <= M; ++i) { const long double x = x0f + (x1f - x0f) * i / M; sum += (i == 0 || i == M ? 1 : (i % 2 ? 4 : 2)) * std::tanh (x); }
                const double exact = (double) (sum / (3.0L * M));
                const float ef = (float) exact;
                const double halfUlp = 0.5 * ((double) std::nextafter (std::abs (ef), INFINITY) - std::abs (ef));
                worst = std::max (worst, std::abs (y - exact) / (halfUlp + 1e-12));
            }
        std::snprintf (buf, sizeof buf, "max error %.3f x (half float ulp)", worst);
        check (worst <= 1.0, "ADAA small-delta branch vs exact mean", buf);
    }

    // 24. Aliasing of the shared nonlinearity, measured (R 4.6, 4.10). Bright stationary tone (A4, 24 modes up to
    //     10.6 kHz, body tilt +6 dB/oct, 24 dB drive, controller off). Harmonic-to-alias ratio in 20 Hz..20 kHz for
    //     Eco (plain tanh), Standard (ADAA), High (ADAA + 2x) at 48 kHz, and a reference rendered at 384 kHz (8x).
    //     Criteria: Standard >= Eco + 3 dB; High >= Standard; reference >= High. Values are recorded in VALIDATION.md.
    {
        auto p = measurementPatch(); p.macros = {};
        p.sc.bodyTiltDb = 6; p.sc.attackTiltDb = 6; p.sc.saturation = true; p.sc.driveDb = 24; p.sc.cutoffHz = 20000;
        p.ablate.harmonicState = false;
        double r[4] {};
        const xe::Quality q[3] = { xe::Quality::eco, xe::Quality::standard, xe::Quality::high };
        for (int i = 0; i < 4; ++i)
        {
            const double fs = i < 3 ? 48000.0 : 384000.0;
            p.quality = i < 3 ? q[i] : xe::Quality::eco;
            const auto s = xt::renderPhrase (p, { { 0.0, 2.0, 69, 1.0f } }, fs, i < 3 ? 1.6 : 0.6);
            r[i] = xt::harmonicToAliasDb (s.l, (size_t) (0.25 * fs), fs, xe::noteToHz (69));
        }
        std::snprintf (buf, sizeof buf, "harmonic-to-alias: Eco %.1f dB, Standard %.1f dB, High %.1f dB, 8x reference %.1f dB", r[0], r[1], r[2], r[3]);
        check (r[1] >= r[0] + 3 && r[2] >= r[1] && r[3] >= r[2], "nonlinearity aliasing ranks Eco < ADAA < 2x < 8x", buf);
    }

    //==========================================================================================================
    // STAGE 5 - FILTER, ENVELOPE, FULL CHAIN
    //==========================================================================================================

    // 25. TPT SVF frequency response (R 4.9) at fc = 1 kHz, k = sqrt 2, 48 kHz, from a 16384-point impulse
    //     response, against the exact bilinear transform of the analog prototype (frequency warped by
    //     W = tan(pi f / fs) / tan(pi fc / fs)): LP = 1/D, HP = W^2/D, normalised BP = kW/D, D = |1 - W^2 + jkW|.
    //     Criterion: within 0.05 dB at fc/4, fc, 4 fc and 10 fc for all three outputs.
    {
        const double fs = 48000, fc = 1000; const size_t N = 16384;
        const float g = (float) std::tan (xe::kPi * fc / fs), k = 1.41421356f;
        std::vector<std::complex<double>> L (N), B (N), H (N);
        xe::Svf f; float lp, bp, hp;
        for (size_t i = 0; i < N; ++i) { f.tick (i == 0 ? 1.0f : 0.0f, g, k, lp, bp, hp); L[i] = lp; B[i] = bp * k; H[i] = hp; }
        xt::fft (L); xt::fft (B); xt::fft (H);
        auto at = [&] (std::vector<std::complex<double>>& X, double f) { const double bin = f * N / fs; const size_t b0 = (size_t) bin; const double t = bin - b0;
                                                                          return 20 * std::log10 ((1 - t) * std::abs (X[b0]) + t * std::abs (X[b0 + 1])); };
        double worst = 0;
        for (double f : { fc / 4, fc, 4 * fc, 10 * fc })
        {
            const double W = std::tan (xe::kPi * f / fs) / std::tan (xe::kPi * fc / fs);
            const double D = std::hypot (1 - W * W, (double) k * W);
            worst = std::max ({ worst, std::abs (at (L, f) - 20 * std::log10 (1 / D)), std::abs (at (H, f) - 20 * std::log10 (W * W / D)),
                                std::abs (at (B, f) - 20 * std::log10 (k * W / D)) });
        }
        std::snprintf (buf, sizeof buf, "worst deviation from bilinear prototype %.4f dB (LP at fc %.3f dB, at 10 fc %.2f dB)", worst, at (L, fc), at (L, 10 * fc));
        check (worst < 0.05, "TPT SVF frequency response", buf);
    }

    // 26. Release (R 6.8): after note-off the release envelope, not the modal damping, ends the note.
    //     Modal Finger (release 160 ms; T60 of mode 1 is 3 s). Criterion: 160 ms after note-off the level is
    //     >= 35 dB below the level just before note-off (the modes alone would fall only ~3 dB in that time).
    {
        const auto pr = scmePreset ("Modal Finger");
        const double fs = 48000;
        const auto s = xt::renderPhrase (pr.patch, { { 0.0, 0.6, 28, 0.9f } }, fs, 1.0);
        const double before = rms (s.l, (size_t) (0.58 * fs), (size_t) (0.6 * fs));
        const double after = rms (s.l, (size_t) (0.76 * fs), (size_t) (0.78 * fs));
        std::snprintf (buf, sizeof buf, "drop after 160 ms release: %.1f dB", 20 * std::log10 (before / after));
        check (20 * std::log10 (before / after) >= 35, "release envelope ends the note", buf);
    }

    // 27. Full chain: every SCME preset x macros at both extremes x 44.1/96/192 kHz x all quality modes:
    //     finite, |x| <= 1, |DC| < 1e-4. Why: a NaN or runaway in any corner reaches the host.
    {
        bool ok = true; double worstPeak = 0, worstDc = 0;
        for (auto pr : xe::makeFactoryPresets())
        {
            if (pr.patch.engine != xe::EngineType::scme) continue;
            for (float m : { 0.0f, 1.0f })
                for (double fs : { 44100.0, 96000.0, 192000.0 })
                    for (auto q : { xe::Quality::eco, xe::Quality::standard, xe::Quality::high })
                    {
                        pr.patch.weight = pr.patch.bite = pr.patch.motion = m; pr.patch.quality = q;
                        const auto s = xt::renderPhrase (pr.patch, xt::demoPhrase(), fs, 5.5);
                        for (size_t i = 0; i < s.l.size(); ++i)
                        {
                            ok = ok && xe::isFiniteSample (s.l[i]) && xe::isFiniteSample (s.r[i]);
                            worstPeak = std::max ({ worstPeak, (double) std::abs (s.l[i]), (double) std::abs (s.r[i]) });
                        }
                        worstDc = std::max (worstDc, std::abs (xt::measure (s).dc));
                    }
        }
        std::snprintf (buf, sizeof buf, "max |x| %.4f, max |DC| %.2e", worstPeak, worstDc);
        check (ok && worstPeak <= 1.0 && worstDc < 1e-4, "full chain finite, bounded, DC-free (6 presets x 2 x 3 fs x 3 q)", buf);
    }

    // 28. Determinism and block-size invariance for SCME (the control grid is relative to note-on, not to host
    //     blocks). Criterion: blocks of 1/17/64/1024 bit-identical to 256; two renders identical.
    {
        bool same = true;
        for (const char* name : { "Steel Pick", "Iron Strings", "Fretless Line" })
        {
            const auto pr = scmePreset (name);
            const auto ref = xt::renderPhrase (pr.patch, xt::demoPhrase(), 48000, 5.5, 256);
            const auto again = xt::renderPhrase (pr.patch, xt::demoPhrase(), 48000, 5.5, 256);
            same = same && again.l == ref.l;
            for (int bs : { 1, 17, 64, 1024 })
            {
                const auto t = xt::renderPhrase (pr.patch, xt::demoPhrase(), 48000, 5.5, bs);
                same = same && t.l == ref.l && t.r == ref.r;
            }
        }
        check (same, "SCME deterministic + block-size invariant", "3 presets, blocks 1/17/64/256/1024");
    }

    //==========================================================================================================
    // STAGE 6 - VOICE MANAGEMENT
    //==========================================================================================================

    // 29. Sustain pedal (CC64), both engines. Key released at 0.3 s while the pedal is down (0.1-0.9 s).
    //     Criteria: level at 0.6-0.62 s is within 12 dB of 0.28-0.3 s (still sounding; only modal decay);
    //     30-40 ms after pedal-up... release done: level at 1.25 s is >= 40 dB below 0.28 s.
    {
        const double fs = 48000;
        bool ok = true; char detail[2][96] {};
        int idx = 0;
        for (const char* name : { "Modal Finger", "Bedrock" })
        {
            const auto pr = scmePreset (name);
            const auto s = renderEvents (pr.patch, { { 0.0, Ev::on, 28, 0.9f }, { 0.1, Ev::pedal, 0, 1.0f }, { 0.3, Ev::off, 28, 0.0f },
                                                     { 0.9, Ev::pedal, 0, 0.0f } }, fs, 1.4);
            const double a = rms (s.l, (size_t) (0.28 * fs), (size_t) (0.3 * fs)), b = rms (s.l, (size_t) (0.6 * fs), (size_t) (0.62 * fs));
            const double c = rms (s.l, (size_t) (1.25 * fs), (size_t) (1.27 * fs));
            const double held = 20 * std::log10 (a / b), gone = 20 * std::log10 (a / std::max (c, 1e-12));
            ok = ok && held < 12 && gone >= 40;
            std::snprintf (detail[idx++], 96, "%s: -%.1f dB while held, -%.1f dB after pedal up", name, held, gone);
        }
        std::snprintf (buf, sizeof buf, "%s; %s", detail[0], detail[1]);
        check (ok, "sustain pedal holds and releases", buf);
    }

    // 30. Voice stealing (poly, Iron Strings, 6 voices): 9 overlapping notes alternating E1 / B1, so fresh and
    //     stealing note-ons have the same pitches (sample steps scale with frequency). A stolen voice fades over
    //     4 ms before the new note starts. Criteria: (a) during each 4 ms fade the largest step is no larger than
    //     in the 20 ms of mix before it (the fade itself adds no click); (b) the steal note-ons step no more than
    //     1.1x the fresh note-ons (10 %: the mix around a steal differs - six voices ringing - and a click would
    //     be a multiple, not a few percent; tolerance set after the test was redesigned, see VALIDATION.md).
    {
        const auto pr = scmePreset ("Iron Strings");
        const double fs = 48000;
        std::vector<xt::Note> notes;
        for (int i = 0; i < 9; ++i) notes.push_back ({ 0.1 * i, 2.0, i % 2 ? 35 : 28, 0.9f });
        const auto s = xt::renderPhrase (pr.patch, notes, fs, 1.2);
        double fresh = 0, steals = 0, fadeRatio = 0;
        for (int i = 6; i < 9; ++i)
        {
            const double t = 0.1 * i + 16.0 / fs;
            fadeRatio = std::max (fadeRatio, maxStep (s.l, fs, t, t + 0.004) / maxStep (s.l, fs, t - 0.02, t));
        }
        for (int i = 0; i < 9; ++i)
        {
            const double t = 0.1 * i + 16.0 / fs;
            const double m = maxStep (s.l, fs, t - 0.002, t + 0.012);
            if (i < 6) fresh = std::max (fresh, m); else steals = std::max (steals, m);
        }
        std::snprintf (buf, sizeof buf, "fade/pre-steal step ratio %.3f; max step fresh note-ons %.4f, steals %.4f", fadeRatio, fresh, steals);
        check (fadeRatio <= 1.0 && steals <= 1.1 * fresh, "poly voice steal click-free", buf);
    }

    // 31. Pitch bend continuity (engine level): +2 semitone bend over 0.3 s, updated every 2 ms.
    //     Criterion: max step during the bend <= max step of the same note held bent at +2 st the whole time.
    {
        auto pr = scmePreset ("Modal Finger");
        const double fs = 48000;
        std::vector<Ev> ev { { 0.0, Ev::on, 33, 0.9f } };
        for (double t = 0.2; t <= 0.5; t += 0.002) ev.push_back ({ t, Ev::bend, 0, (float) ((t - 0.2) / 0.3) });
        const auto bent = renderEvents (pr.patch, ev, fs, 0.6, 64);
        const auto top = renderEvents (pr.patch, { { 0.0, Ev::bend, 0, 1.0f }, { 0.0, Ev::on, 33, 0.9f } }, fs, 0.6, 64);
        const double during = maxStep (bent.l, fs, 0.2, 0.5), ref = maxStep (top.l, fs, 0.2, 0.5);
        std::snprintf (buf, sizeof buf, "max step bending %.5f vs held at +2 st %.5f", during, ref);
        check (during <= ref, "pitch bend continuity", buf);
    }

    // 32. Poly portamento (SCME): glide mode Always, 200 ms. The second voice starts at the previous note's pitch
    //     and arrives at its own. Criterion: mode-1 frequency at the strike within 0.5 % of note 40, and after
    //     300 ms within 0.01 % of note 47.
    {
        auto p = scmePreset ("Iron Strings").patch; p.glideAlways = true; p.glideMs = 200;
        xe::Engine e; e.setPatch (p); e.prepare (48000);
        std::vector<float> l (14400), r (14400);
        e.noteOn (40, 0.9f); e.render (l.data(), r.data(), 480);
        e.noteOn (47, 0.9f); e.render (l.data(), r.data(), 16);
        const double atStrike = e.scmeVoice (1).modes().frequency (0);
        e.render (l.data(), r.data(), 14400);
        const double later = e.scmeVoice (1).modes().frequency (0);
        std::snprintf (buf, sizeof buf, "voice 2 f1: %.3f Hz at strike (note 40 = %.3f), %.3f Hz after 300 ms (note 47 = %.3f)",
                       atStrike, xe::noteToHz (40), later, xe::noteToHz (47));
        check (std::abs (atStrike / xe::noteToHz (40) - 1) < 0.005 && std::abs (later / xe::noteToHz (47) - 1) < 1e-4, "poly portamento", buf);
    }

    // 33. Engine switch mid-note (only the engine parameter changes): a sounding classic note is released (not cut) and the next note plays on SCME.
    //     Criteria: no step at the switch larger than the steady classic waveform's; the classic note is gone
    //     after its release; the next note-on produces SCME voices.
    {
        const auto classic = scmePreset ("Bedrock").patch;
        auto sc = classic; sc.engine = xe::EngineType::scme;   // what the Engine switch does: only the engine changes
        const double fs = 48000;
        std::vector<Ev> ev { { 0.0, Ev::on, 33, 0.9f }, { 0.5, Ev::patch, 0, 0 }, { 0.9, Ev::on, 40, 0.9f } };
        ev[1].newPatch = sc;
        const auto s = renderEvents (classic, ev, fs, 1.2);
        const double steady = maxStep (s.l, fs, 0.3, 0.5), atSwitch = maxStep (s.l, fs, 0.5, 0.52);
        const double tail = rms (s.l, (size_t) (0.85 * fs), (size_t) (0.9 * fs));
        xe::Engine e; e.setPatch (classic); e.prepare (fs); e.noteOn (33, 0.9f); e.setPatch (sc); e.noteOn (40, 0.9f);
        std::vector<float> l (64), r (64); e.render (l.data(), r.data(), 64);
        const bool scmeSounding = e.scmeVoice (0).isActive();
        std::snprintf (buf, sizeof buf, "step at switch %.5f vs steady %.5f, classic tail rms %.2e, SCME voice active %s", atSwitch, steady, tail, scmeSounding ? "yes" : "no");
        check (atSwitch <= steady && tail < 1e-4 && scmeSounding, "engine switch releases old notes, routes new ones", buf);
    }

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures;
}
