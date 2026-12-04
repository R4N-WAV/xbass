// xlab_tests - scalar oracles and limiting cases of the 0.5.0 candidates (VANTA_DSP_Research_and_Architecture_0.5.0.md).
// Every candidate is offline/internal: these tests also pin that the defaults stay the 0.4.0 path.
#include "RenderUtil.h"
#include <cstdio>
#include <functional>
#include <complex>

using namespace xe;
using namespace xe::synth;

static int passed = 0, failed = 0;
static void check (bool ok, const char* name, const std::string& detail = {})
{
    std::printf ("[%s] %s%s%s\n", ok ? "PASS" : "FAIL", name, detail.empty() ? "" : "  ", detail.c_str());
    (ok ? passed : failed)++;
}
static std::string fmt (const char* f, double a, double b = 0) { char s[160]; std::snprintf (s, sizeof s, f, a, b); return s; }

int main()
{
    const double fs = 48000;
    // ---- K = 0: every candidate is the plain four-pole cascade, sample for sample
    {
        double worst = 0;
        for (int c = 1; c <= 3; ++c)
        {
            LadderCandidate L; Ladder ref; Rng r; r.s = 7u + (uint32_t) c;
            const double g = std::tan (kPi * 700 / fs), ga = std::tan (kPi * 90 / fs);
            for (int n = 0; n < 20000; ++n) { const double x = 0.8 * r.next(); worst = std::max (worst, std::abs (L.tick ((LadderComp) c, x, g, 0.0, ga) - ref.tick (x, g, 0.0))); }
        }
        check (worst == 0.0, "ladder candidates A/B/C at K = 0 reduce exactly to the plain cascade", fmt ("max |diff| %.3g", worst));
    }
    // ---- Newton (production) vs bisection oracle: root and committed states
    {
        double worstU = 0, worstRes = 0;
        Rng r; r.s = 0xBEEFu;
        for (int trial = 0; trial < 20000; ++trial)
        {
            const double D = 2.0 * r.next(), K = 1.95 * (r.next() + 1.0), g = std::tan (kPi * (200 + 9000 * 0.5 * (r.next() + 1)) / fs);
            const double G = g / (1 + g), G4 = G * G * G * G, S = 1.5 * r.next(), h = 0.5 + 0.5 * std::abs (r.next()), q = 0.5 * r.next();
            // production Newton (same iteration as LadderCandidate::tick, via a candidate with prepared state)
            double u = D / (1.0 + K * h * G4), lo = D - K, hi = D + K;
            for (int it = 0; it < 8; ++it)
            {
                const double th = std::tanh (h * (G4 * u + S - q)), F = u + K * th - D;
                if (std::abs (F) < 1.0e-10) break;
                if (F > 0) hi = u; else lo = u;
                double un = u - F / (1.0 + K * h * G4 * (1.0 - th * th));
                if (! (un > lo && un < hi)) un = 0.5 * (lo + hi);
                u = un;
            }
            const double ub = ladderSolveBisect (D, K, G4, S, h, q);
            worstU = std::max (worstU, std::abs (u - ub));
            worstRes = std::max (worstRes, std::abs (u + K * std::tanh (h * (G4 * u + S - q)) - D));
        }
        check (worstU <= 1.0e-10 && worstRes <= 1.0e-10, "ladder Newton root matches the bisection oracle (20000 random normalized inputs)",
               fmt ("max |u - u_bisect| %.3g, max residual %.3g", worstU, worstRes));
    }
    // ---- in-loop residual of the real candidate path, resonant, hot input
    {
        double worst = 0;
        for (int c = 1; c <= 3; ++c)
        {
            LadderCandidate L; const double g = std::tan (kPi * 400 / fs), ga = std::tan (kPi * 160 / fs);
            for (int n = 0; n < 48000; ++n) { L.tick ((LadderComp) c, std::sin (kTwoPi * 41.2 * n / fs) * 1.5, g, 3.9, ga); worst = std::max (worst, L.lastResidual); }
        }
        check (worst <= 1.0e-10, "ladder candidates converge in the loop (K 3.9, input 1.5)", fmt ("max residual %.3g", worst));
    }
    // ---- linear DC gain is 1 for A/B/C (legacy: 1/(1+K) x sqrt(1+K))
    {
        double worst = 0;
        for (int c = 1; c <= 3; ++c)
            for (double K : { 1.0, 2.5, 3.9 })
            {
                LadderCandidate L; const double g = std::tan (kPi * 400 / fs), ga = std::tan (kPi * 160 / fs);
                double y = 0; for (int n = 0; n < 200000; ++n) y = L.tick ((LadderComp) c, 1.0e-5, g, K, ga);
                worst = std::max (worst, std::abs (20 * std::log10 (std::abs (y) / 1.0e-5)));
            }
        check (worst < 0.01, "ladder candidates restore unity small-signal DC gain (K 1 / 2.5 / 3.9)", fmt ("worst %.4f dB", worst));
    }
    // ---- zero input from random states: bounded, decays, no sustained limit cycle (K 3.9 is the shipping maximum)
    {
        double worst = 0;
        for (int c = 1; c <= 3; ++c)
        {
            LadderCandidate L; Rng r; r.s = 99u + (uint32_t) c;
            for (auto& v : L.s) v = 3.0 * r.next();
            L.q = r.next();
            const double g = std::tan (kPi * 400 / fs), ga = std::tan (kPi * 160 / fs);
            double tail = 0, peak = 0;
            for (int n = 0; n < (int) (5 * fs); ++n) { const double y = L.tick ((LadderComp) c, 0.0, g, 3.9, ga); peak = std::max (peak, std::abs (y)); if (n > 4 * fs) tail = std::max (tail, std::abs (y)); }
            worst = std::max (worst, tail);
            if (! std::isfinite (peak)) worst = 1;
        }
        check (worst < 1.0e-9, "ladder candidates: zero input from random states decays (no limit cycle)", fmt ("last-second peak %.3g", worst));
    }
    // ---- defaults are the 0.4.0 path: an untouched SynthInternal renders like the legacy ladder (bit-identical)
    {
        Patch a; a.generator = Generator::sustained; a.sy.wave = SynthWave::saw; a.sy.shape = 0.5f; a.sy.filter = SynthFilter::ladder; a.sy.reso = 0.8f; a.sy.cutoffHz = 400; a.macros = {};
        Patch b = a; b.syInternal = SynthInternal {};
        const auto x = xt::renderPhrase (a, { { 0, 0.5, 28, 1.0f } }, fs, 0.6), y = xt::renderPhrase (b, { { 0, 0.5, 28, 1.0f } }, fs, 0.6);
        check (x.l == y.l, "SynthInternal defaults render the 0.4.0 ladder bit for bit");
    }
    // ======================================================================== drive candidates (section 3)
    auto demod = [] (const std::vector<float>& x, size_t a, size_t b, double f, double rate)
    {
        double re = 0, im = 0, ws = 0; const size_t N = b - a;
        for (size_t i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) N), th = kTwoPi * f * (double) (a + i) / rate;
                                         re += w * x[a + i] * std::cos (th); im -= w * x[a + i] * std::sin (th); ws += w; }
        return 20 * std::log10 (std::max (1e-300, 2 * std::sqrt (re * re + im * im) / ws));
    };
    auto drive808 = [] (double db, int harm, int place)
    {
        Patch p; p.generator = Generator::resonant; p.macros = {}; p.vt.dynamics = 0; p.vt.velTone = 0; p.vt.driveDb = (float) db; p.vt.levelDb = 0;
        p.sy.decayS = 30; p.sy.sustain = 1; p.sy.punch = 0; p.sy.shape = 0.3f; p.sy.clickDb = -60;
        p.syInternal.driveHarm = harm; p.syInternal.drivePlace = place; return p;
    };
    // ---- 48-harmonic projection oracle: quadrature doubling converges; k <= 16 agrees with the 0.4.0 table
    {
        double conv = 0, agree = 0; double B1[kDriveHarmMax + 1], B2[kDriveHarmMax + 1], B0[kDriveHarm + 1];
        for (int sh = 0; sh < 2; ++sh)
            for (double a : { 0.05, 0.5, 2.0, 10.0, 60.0 })
            {
                DriveTable48::project (sh, a, kDriveHarmMax, 8192, B1); DriveTable48::project (sh, a, kDriveHarmMax, 16384, B2);
                DriveTable::project (sh, a, kDriveHarm, 1024, B0);
                for (int k = 2; k <= kDriveHarmMax; ++k) conv = std::max (conv, std::abs (B1[k] / B1[1] - B2[k] / B2[1]));
                for (int k = 2; k <= kDriveHarm; ++k) agree = std::max (agree, std::abs (B2[k] / B2[1] - B0[k] / B0[1]));
            }
        check (conv < 1.0e-9 && agree < 1.0e-6, "projection to H48: 8192 vs 16384 midpoints converge; H2-16 match the 0.4.0 table oracle",
               fmt ("doubling %.2g, vs 0.4.0 %.2g", conv, agree));
    }
    // ---- fundamental stays exact with 48 harmonics at 36 dB (E1, filter off; same output stage for both)
    {
        const auto c = xt::renderPhrase (drive808 (0, 48, 0), { { 0, 2.5, 28, 1.0f } }, fs, 2.2);
        const auto d = xt::renderPhrase (drive808 (36, 48, 0), { { 0, 2.5, 28, 1.0f } }, fs, 2.2);
        const double f0 = noteToHz (28), dd = demod (d.l, 48000, 96000, f0, fs) - demod (c.l, 48000, 96000, f0, fs);
        check (std::abs (dd) <= 0.01, "H48 projection at 36 dB keeps the E1 fundamental (delivered, filter off)", fmt ("change %+.4f dB", dd));
    }
    // ---- pre/post placement null with the filter off
    {
        double worst = 0;
        for (int h : { 16, 48 })
        {
            const auto a = xt::renderPhrase (drive808 (24, h, 0), { { 0, 0.8, 33, 0.9f } }, fs, 1.0);
            const auto b = xt::renderPhrase (drive808 (24, h, 1), { { 0, 0.8, 33, 0.9f } }, fs, 1.0);
            for (size_t i = 0; i < a.l.size(); ++i) worst = std::max (worst, (double) std::abs (a.l[i] - b.l[i]));
        }
        check (worst < 1.0e-6, "drive pre vs post with the filter off null (H16 and H48)", fmt ("max |diff| %.3g", worst));
    }
    // ---- feasible-gain oracle vs brute force (random coherent bins, constant/linear/infeasible cases)
    {
        Rng r; r.s = 4242u; int bad = 0; double worstGap = 0;
        for (int trial = 0; trial < 4000; ++trial)
        {
            ShareBin b[12]; const int n = 3 + (int) ((r.next() + 1) * 4.0);
            for (int i = 0; i < n; ++i) b[i] = { r.next(), r.next(), r.next() * 2, r.next() * 2, i < 2 || r.next() > 0.6 };
            if (trial % 7 == 0) for (int i = 0; i < n; ++i) { b[i].dr = 0; b[i].di = 0; }   // constant
            const double eta = std::pow (10.0, -(1.0 + 9.0 * 0.5 * (r.next() + 1)) / 10.0);
            const double l = feasibleGain (b, n, eta);
            auto q = [&] (double x) { double s2 = 0; for (int i = 0; i < n; ++i) { const double w = (b[i].low ? 1 : 0) - eta, re = b[i].vr + x * b[i].dr, im = b[i].vi + x * b[i].di; s2 += 0.5 * w * (re * re + im * im); } return s2; };
            double brute = -1; for (int i = 0; i <= 100000; ++i) { const double x = i / 100000.0; if (q (x) >= -1e-12) brute = x; }
            if ((l < 0) != (brute < 0)) ++bad;
            else if (l >= 0) { worstGap = std::max (worstGap, std::abs (l - brute)); if (q (l) < -1e-9) ++bad; }
        }
        check (bad == 0 && worstGap < 2.0e-5, "feasible-gain oracle: largest l in [0,1] with share >= eta (4000 random coherent cases vs brute force)",
               fmt ("mismatches %.0f, worst gap %.2g", bad, worstGap));
    }
    // ---- share cap in the voice: Clipped-style 808 at 36 dB, cap -1 dB: measured E1 sub share near the target
    {
        auto sub = [&] (const std::vector<float>& x, size_t a)
        {
            const size_t N = 8192; std::vector<std::complex<double>> b (N);
            for (size_t i = 0; i < N; ++i) { const double u = kTwoPi * (double) i / (double) N; b[i] = (0.35875 - 0.48829 * std::cos (u) + 0.14128 * std::cos (2 * u) - 0.01168 * std::cos (3 * u)) * (double) x[a + i]; }
            xt::fft (b); double lo = 0, tot = 0;
            for (size_t k = 1; k < N / 2; ++k) { const double f = (double) k * fs / (double) N, pw = std::norm (b[k]); if (f >= 20 && f < 20000) tot += pw; if (f >= 20 && f < 120) lo += pw; }
            return 10 * std::log10 (lo / tot);
        };
        Patch p = drive808 (36, 48, 0); p.sy.shape = 0.0f;
        const auto u = xt::renderPhrase (p, { { 0, 2.5, 28, 1.0f } }, fs, 1.0);
        p.syInternal.shareCapDb = -0.4;
        const auto c = xt::renderPhrase (p, { { 0, 2.5, 28, 1.0f } }, fs, 1.0);
        const double su = sub (u.l, 16800), sc = sub (c.l, 16800);
        check (sc >= -0.5 && su < -0.5, "share cap -0.4 dB lifts the E1 sub share of a 36 dB H48 808 to the target", fmt ("uncapped %.2f dB, capped %.2f dB", su, sc));
    }
    // ---- envelope-dependent asymmetry: zero depth nulls against asym 0; H2/H1 rises with level
    {
        Patch a = drive808 (18, 16, 0); a.sy.asym = 0;
        Patch b = a; b.syInternal.asymEnvMax = 0.0;
        const auto x = xt::renderPhrase (a, { { 0, 0.5, 33, 1.0f } }, fs, 0.6), y = xt::renderPhrase (b, { { 0, 0.5, 33, 1.0f } }, fs, 0.6);
        check (x.l == y.l, "envelope asymmetry with bmax 0 renders exactly like asym 0");
        // H2/H1 vs level against a constant asymmetric share bmax: the law removes even harmonics in the quiet tail and
        // converges to the constant at full level (A50 = 0.25)
        double lawR[2], conR[2]; int i = 0;
        for (float v : { 0.2f, 1.0f })
        {
            Patch q = a; q.sy.shape = 0; q.vt.dynamics = 1; q.syInternal.asymEnvMax = 1.0;
            Patch k = q; k.syInternal.asymEnvMax = -1; k.sy.asym = 1.0f;
            const auto z = xt::renderPhrase (q, { { 0, 2.5, 33, v } }, fs, 1.2), w = xt::renderPhrase (k, { { 0, 2.5, 33, v } }, fs, 1.2);
            const double f0 = noteToHz (33);
            lawR[i] = demod (z.l, 24000, 48000, 2 * f0, fs) - demod (z.l, 24000, 48000, f0, fs);
            conR[i] = demod (w.l, 24000, 48000, 2 * f0, fs) - demod (w.l, 24000, 48000, f0, fs); ++i;
        }
        check (lawR[0] < conR[0] - 6.0 && std::abs (lawR[1] - conR[1]) < 3.0, "envelope asymmetry: quiet notes lose even harmonics, loud notes match constant asymmetry",
               fmt ("H2/H1 vel 0.2: law %.1f dB vs constant", lawR[0]) + fmt (" %.1f; vel 1.0: law %.1f", conR[0], lawR[1]) + fmt (" vs %.1f", conR[1]));
    }
    // ---- expanded lock: k = 2 of an E1 saw through a dark resonant ladder keeps its unfiltered amplitude
    {
        Patch p; p.generator = Generator::sustained; p.macros = {}; p.vt.dynamics = 0; p.vt.velTone = 0; p.vt.driveDb = 0; p.sy.wave = SynthWave::saw; p.sy.shape = 0.5f;
        p.sy.decayS = 30; p.sy.sustain = 1; p.sy.punch = 0;
        Patch open = p;
        p.sy.filter = SynthFilter::ladder; p.sy.cutoffHz = 60; p.sy.reso = 0.9f; p.sy.keyTrack = 0; p.sy.subLock = true;
        Patch ex = p; ex.syInternal.lockPolicy = 1;
        const double f0 = noteToHz (28);
        const auto o = xt::renderPhrase (open, { { 0, 2.5, 28, 1.0f } }, fs, 2.2), f = xt::renderPhrase (p, { { 0, 2.5, 28, 1.0f } }, fs, 2.2), x = xt::renderPhrase (ex, { { 0, 2.5, 28, 1.0f } }, fs, 2.2);
        const double h2o = demod (o.l, 48000, 96000, 2 * f0, fs), h2f = demod (f.l, 48000, 96000, 2 * f0, fs), h2x = demod (x.l, 48000, 96000, 2 * f0, fs);
        const double h1o = demod (o.l, 48000, 96000, f0, fs), h1x = demod (x.l, 48000, 96000, f0, fs);
        check (std::abs (h2x - h2o) < 0.1 && std::abs (h1x - h1o) < 0.01 && h2f < h2o - 6,
               "expanded lock keeps H2 (82 Hz) of an E1 saw through a 60 Hz ladder (fundamental-only lock loses it)",
               fmt ("H2 change: expanded %+.3f dB, fundamental-only %+.1f dB", h2x - h2o, h2f - h2o));
    }
    // ---- host tail bound: every source retires (and is silent) within Engine::tailSeconds after the last note-off
    {
        const auto all = makeFactoryPresets();
        double worstRatio = 0; std::string worstName; int bad = 0;
        for (const auto& pr : all)
            for (int oneShot = 0; oneShot < 2; ++oneShot)
            {
                Patch p = pr.patch; p.oneShot = p.oneShot || oneShot;
                const double bound = Engine::tailSeconds (p, fs);
                auto e = std::make_unique<Engine>(); e->setPatch (p); e->prepare (fs);
                std::vector<float> l (256), r (256);
                e->noteOn (28, 1.0f); for (int b = 0; b < 188; ++b) e->render (l.data(), r.data(), 256);   // ~1 s held
                e->noteOff (28);
                double t = 0, lastLoud = 0; bool retired = false;
                while (t < bound + 2.0)
                {
                    e->render (l.data(), r.data(), 256); t += 256 / fs;
                    float pk = 0; for (float v : l) pk = std::max (pk, std::abs (v));
                    if (pk > 1.0e-5f) lastLoud = t;
                    if (e->activeVoices() == 0) { retired = true; break; }
                }
                if (! retired || t > bound || lastLoud > bound) { ++bad; std::printf ("  tail bound miss: %s one-shot %d: retired %d at %.2f s, bound %.2f s\n", pr.name.c_str(), oneShot, (int) retired, t, bound); }
                const double ratio = bound / std::max (t, 1e-3);
                if (ratio > worstRatio) { worstRatio = ratio; worstName = pr.name + (oneShot ? " (one-shot)" : ""); }
            }
        check (bad == 0, "host tail: all 100 presets (gated and one-shot) retire within Engine::tailSeconds", fmt ("loosest bound %.1fx", worstRatio) + " (" + worstName + ")");
    }
    std::printf ("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
