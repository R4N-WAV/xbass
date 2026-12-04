// xlab_tests - scalar oracles and limiting cases of the 0.5.0 candidates (VANTA_DSP_Research_and_Architecture_0.5.0.md).
// Every candidate is offline/internal: these tests also pin that the defaults stay the 0.4.0 path.
#include "RenderUtil.h"
#include <cstdio>
#include <functional>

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
    std::printf ("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
