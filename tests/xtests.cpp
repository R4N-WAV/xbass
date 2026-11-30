// xtests - engine unit/DSP tests. Plain asserts, no framework; exit code = number of failures.
// Each check states its acceptance criterion and why (master prompt 8.4: explain thresholds).
#include "RenderUtil.h"
#include <cstdio>
#include <functional>

static int failures = 0, passes = 0;
static void check (bool ok, const char* name, const char* detail)
{
    std::printf ("[%s] %s  (%s)\n", ok ? "PASS" : "FAIL", name, detail);
    (ok ? passes : failures)++;
}

static xe::Patch sinePatch()
{
    xe::Patch p;
    p.a.levelDb = -96; p.b.levelDb = -96; p.subLevelDb = -6; p.subOctave = 0; p.subWave = xe::SubWave::sine;
    p.cutoffHz = 20000; p.keyTrack = 0; p.amp = { 2, 100, 1.0f, 50 };
    return p;
}

// estimate frequency from positive-going zero crossings with linear interpolation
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

int main()
{
    char buf[256];

    // 1. Pitch accuracy of the sub across the bass range and sample rates.
    //    Criterion: |error| < 0.1 cent. Why: beating against other instruments becomes audible near ~1 cent.
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int note : { 16, 24, 33, 45, 57 })
        {
            const auto s = xt::renderPhrase (sinePatch(), { { 0.0, 3.0, note, 1.0f } }, fs, 3.0);
            const double hz = zeroCrossHz (s.l, (size_t) (0.5 * fs), (size_t) (2.9 * fs), fs);
            const double cents = 1200.0 * std::log2 (hz / xe::noteToHz (note));
            std::snprintf (buf, sizeof buf, "fs %.0f note %d: %.4f Hz, %.4f cents", fs, note, hz, cents);
            check (std::abs (cents) < 0.1, "sub pitch accuracy", buf);
        }

    // 2. Sub starts at zero phase on a fresh note. Criterion: first non-latency sample |x| < 0.01 (no onset click).
    {
        const auto s = xt::renderPhrase (sinePatch(), { { 0.0, 0.5, 33, 1.0f } }, 48000, 0.5);
        const float first = std::abs (s.l[(size_t) xe::Engine::latency + 1]);
        std::snprintf (buf, sizeof buf, "first sample %.5f", first);
        check (first < 0.01f, "sub zero-phase onset", buf);
    }

    // 3. Determinism: identical renders. Why: presets/tests must be reproducible.
    {
        const auto presets = xe::makeFactoryPresets();
        const auto a = xt::renderPhrase (presets[4].patch, xt::demoPhrase(), 48000, 5.5);
        const auto b = xt::renderPhrase (presets[4].patch, xt::demoPhrase(), 48000, 5.5);
        check (a.l == b.l && a.r == b.r, "deterministic render", "Dark Rotor rendered twice");
    }

    // 4. Block-size invariance: block sizes 1, 17, 64, 256, 1024 give bit-identical output.
    //    Why: hosts (FL Studio included) vary block size; output must not depend on it.
    {
        const auto presets = xe::makeFactoryPresets();
        for (size_t pi : { (size_t) 2, (size_t) 6 })
        {
            const auto ref = xt::renderPhrase (presets[pi].patch, xt::demoPhrase(), 48000, 5.5, 256);
            bool same = true;
            for (int bs : { 1, 17, 64, 1024 })
            {
                const auto t = xt::renderPhrase (presets[pi].patch, xt::demoPhrase(), 48000, 5.5, bs);
                same = same && t.l == ref.l && t.r == ref.r;
            }
            std::snprintf (buf, sizeof buf, "%s: blocks 1/17/64/256/1024", presets[pi].name.c_str());
            check (same, "block-size invariance", buf);
        }
    }

    // 5. Finite, bounded output for every preset with macros at both extremes, at 44.1-192 kHz.
    //    Criterion: all samples finite and |x| <= 1.0 (safety stage). Why: a NaN can crash or deafen a host session.
    {
        bool ok = true; double worst = 0;
        for (auto pr : xe::makeFactoryPresets())
            for (float m : { 0.0f, 1.0f })
                for (double fs : { 44100.0, 96000.0, 192000.0 })
                {
                    pr.patch.weight = pr.patch.bite = pr.patch.motion = m;
                    const auto s = xt::renderPhrase (pr.patch, xt::demoPhrase(), fs, 5.5);
                    for (size_t i = 0; i < s.l.size(); ++i)
                    {
                        ok = ok && xe::isFiniteSample (s.l[i]) && xe::isFiniteSample (s.r[i]);
                        worst = std::max ({ worst, (double) std::abs (s.l[i]), (double) std::abs (s.r[i]) });
                    }
                }
        std::snprintf (buf, sizeof buf, "max |x| = %.4f", worst);
        check (ok && worst <= 1.0, "finite & bounded, all presets x macro extremes x fs", buf);
    }

    // 6. Filter stability sweep: random fast cutoff/resonance modulation incl. self-oscillation edge.
    {
        xe::Svf s; float lp, bp, hp; bool ok = true; xe::Rng rng;
        for (double fs : { 44100.0, 192000.0 })
            for (int i = 0; i < 400000; ++i)
            {
                const double fc = 20.0 * std::pow (1000.0, 0.5 + 0.5 * rng.next());
                const float g = (float) std::tan (xe::kPi * std::min (fc, 0.45 * fs) / fs);
                const float k = 2.0f - 1.96f * (0.5f + 0.5f * rng.next());
                s.tick (rng.next(), g, k, lp, bp, hp);
                ok = ok && xe::isFiniteSample (lp) && std::abs (lp) < 200.0f;
            }
        check (ok, "SVF stability under random modulation", "400k samples x 2 rates, |lp| < 200");
    }

    // 7. ADAA ill-conditioned branch: constant and near-constant input stays finite and matches f(x).
    {
        xe::Adaa1 a; bool ok = true;
        a.process (xe::Shape::tanh, 0.7f, true);   // prime: the first sample legitimately averages from state 0
        for (int i = 0; i < 1000; ++i) { const float y = a.process (xe::Shape::tanh, 0.7f + 1e-7f * (i % 3), true); ok = ok && std::abs (y - std::tanh (0.7f)) < 1e-3f; }
        check (ok, "ADAA small-delta branch", "primed, near-constant input -> tanh(0.7) within 1e-3");
    }

    // 8. Glide is monotonic and lands on the target. Criterion: pitch (zero-crossing rate) never reverses
    //    by more than 1 cent between 20 ms windows during an upward 200 ms glide.
    {
        auto p = sinePatch(); p.glideMs = 200; p.legato = true;
        const double fs = 48000;
        const auto s = xt::renderPhrase (p, { { 0.0, 1.0, 33, 1.0f }, { 0.5, 1.4, 45, 1.0f } }, fs, 1.4);
        bool mono = true; double prev = 0;
        for (double t = 0.52; t < 0.72; t += 0.02)
        {
            const double hz = zeroCrossHz (s.l, (size_t) (t * fs), (size_t) ((t + 0.04) * fs), fs);
            if (prev > 0 && 1200 * std::log2 (hz / prev) < -1.0) mono = false;
            prev = hz;
        }
        const double endHz = zeroCrossHz (s.l, (size_t) (0.9 * fs), (size_t) (1.3 * fs), fs);
        std::snprintf (buf, sizeof buf, "end %.3f Hz vs %.3f", endHz, xe::noteToHz (45));
        check (mono && std::abs (1200 * std::log2 (endHz / xe::noteToHz (45))) < 0.5, "glide monotonic + lands", buf);
    }

    // 9. Legato retrigger has no click. Criterion: max sample step in the 5 ms around the legato note change
    //    is no larger than 1.5x the steady-state max step (a click would be a spike well above the waveform's own slope).
    {
        auto p = sinePatch(); p.legato = true; p.glideMs = 0;
        const double fs = 48000;
        const auto s = xt::renderPhrase (p, { { 0.0, 1.0, 33, 1.0f }, { 0.5, 1.0, 36, 1.0f } }, fs, 1.0);
        auto maxStep = [&] (double a, double b) { double m = 0; for (size_t i = (size_t) (a * fs); i < (size_t) (b * fs); ++i) m = std::max (m, (double) std::abs (s.l[i] - s.l[i - 1])); return m; };
        const double steady = maxStep (0.6, 0.9), around = maxStep (0.495, 0.505);
        std::snprintf (buf, sizeof buf, "steady %.5f, at change %.5f", steady, around);
        check (around <= 1.5 * steady, "legato note change click-free", buf);
    }

    // 10. Silence: no notes -> exactly zero output (denormal/idle CPU guard).
    {
        const auto s = xt::renderPhrase (xe::makeFactoryPresets()[6].patch, {}, 48000, 1.0);
        bool zero = true; for (float x : s.l) zero = zero && x == 0.0f;
        check (zero, "silence when idle", "1 s, no notes, aggressive patch");
    }

    // 11. Reported latency is honest and constant: standard output starts exactly `latency` samples late, and the
    //     high-quality (2x + FIR) path is time-aligned with it. Criterion: standard first |x|>1e-6 at latency..latency+2;
    //     cross-correlation peak between the two modes at lag 0. Why: the host compensates by the reported value.
    {
        auto p = sinePatch(); p.a = { xe::Wave::sine, 0, 0, 0, -6 }; p.subLevelDb = -96; p.amp = { 0.5f, 100, 1.0f, 50 };
        p.quality = xe::Quality::standard;
        const auto st = xt::renderPhrase (p, { { 0.0, 0.3, 45, 1.0f } }, 48000, 0.3);
        p.quality = xe::Quality::high;
        const auto hi = xt::renderPhrase (p, { { 0.0, 0.3, 45, 1.0f } }, 48000, 0.3);
        size_t first = 0; while (first < st.l.size() && std::abs (st.l[first]) < 1e-6f) ++first;
        int bestLag = 0; double best = -1e9;
        for (int lag = -40; lag <= 40; ++lag)
        {
            double c = 0;
            for (size_t i = 100; i < 6000; ++i) c += (double) st.l[i] * hi.l[(size_t) ((long) i + lag)];
            if (c > best) { best = c; bestLag = lag; }
        }
        std::snprintf (buf, sizeof buf, "standard first output %zu, reported %d, high-vs-standard lag %d", first, xe::Engine::latency, bestLag);
        check (first >= (size_t) xe::Engine::latency && first <= (size_t) xe::Engine::latency + 2 && bestLag == 0, "latency report", buf);
    }

    // 12. Sub stays mono. Criterion: Split Matter-style wide Reese has low-band side/mid < -30 dB.
    {
        const auto s = xt::renderPhrase (xe::makeFactoryPresets()[4].patch, xt::demoPhrase(), 48000, 5.5);
        const auto m = xt::measure (s);
        std::snprintf (buf, sizeof buf, "low side/mid %.1f dB, mono loss %.2f dB", m.lowSideRatioDb, m.monoLowLossDb);
        check (m.lowSideRatioDb < -30.0, "low band mono-safe (Reese)", buf);
    }

    // 13. One-shot (808) repeated notes retrigger. Regression for a bug found in the Phase 3 spectrograms:
    //     one-shot note-off left the voice "held", so the next note glided instead of striking.
    //     Criterion: short-term level just after the repeat is > 2x the level just before it.
    {
        const auto pr = xe::makeFactoryPresets()[2];   // Drop Point
        const double fs = 48000;
        const auto s = xt::renderPhrase (pr.patch, { { 0.0, 0.85, 33, 0.9f }, { 1.0, 1.25, 33, 0.9f } }, fs, 1.4);
        auto rms = [&] (double a, double b) { double e = 0; for (size_t i = (size_t) (a * fs); i < (size_t) (b * fs); ++i) e += (double) s.l[i] * s.l[i]; return std::sqrt (e / ((b - a) * fs)); };
        const double before = rms (0.95, 0.999), after = rms (1.005, 1.055);
        std::snprintf (buf, sizeof buf, "rms before %.4f, after %.4f", before, after);
        check (after > 2.0 * before, "one-shot 808 retriggers on repeated note", buf);
    }

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures;
}
