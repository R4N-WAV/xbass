// xscme_tests - SCME engine tests (Stage 1: modal bank). Plain checks, exit code = number of failures.
// Every check states its acceptance criterion and the reason for the threshold.
// Spec: Documentation/spec/X_DSP_Engine_Research_Paper_and_Architecture.md (R) and the implementation plan (P).
#include "ModalBank.h"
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

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures;
}
