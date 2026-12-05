// 0.5.2 feature regressions: Release law and tails (E6 / E4), stereo width with a protected mono sum (E11).
// Independent references: closed-form release law, least-squares partial fits at known frequency, sample-exact fold.
#include "RenderUtil.h"
#include "ReleaseLaw.h"
#include <cstdio>
#include <string>
#include "FactoryPresets.h"

using namespace xe;
using namespace xt;

static int failures = 0, passes = 0;
static void check (bool ok, const std::string& name, const std::string& detail)
{
    std::printf ("[%s] %s  (%s)\n", ok ? "PASS" : "FAIL", name.c_str(), detail.c_str());
    std::fflush (stdout);
    (ok ? passes : failures)++;
}
template <class... A> static std::string fmt (const char* f, A... a) { char b[512]; std::snprintf (b, sizeof b, f, a...); return b; }

static double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-30)); }
static double rms (const std::vector<float>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) std::max<size_t> (1, b - a)); }
static double rmsD (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return std::sqrt (s / (double) std::max<size_t> (1, b - a)); }
// amplitude of the partial at f (least squares on sin/cos over [a, b))
static double partial (const std::vector<double>& x, size_t a, size_t b, double f, double fs)
{
    double ss = 0, cc = 0, sc = 0, xs = 0, xc = 0;
    for (size_t i = a; i < b; ++i) { const double w = 2 * kPi * f * (double) i / fs, s = std::sin (w), c = std::cos (w); ss += s * s; cc += c * c; sc += s * c; xs += x[i] * s; xc += x[i] * c; }
    const double det = ss * cc - sc * sc; const double A = (xs * cc - xc * sc) / det, B = (xc * ss - xs * sc) / det;
    return std::hypot (A, B);
}
static std::vector<double> lowpass70 (const std::vector<double>& x, double fs)
{
    std::vector<double> y (x.size()); double z[4] {}; const double a = std::exp (-2 * kPi * 70.0 / fs);
    for (size_t i = 0; i < x.size(); ++i) { double v = x[i]; for (auto& s : z) { s = v + a * (s - v); v = s; } y[i] = v; }
    return y;
}

int main()
{
    const auto all = makeFactoryPresets();
    auto preset = [&] (const char* n) { const int i = presetIndex (all, n); return i >= 0 ? all[(size_t) i].patch : Patch {}; };
    const double fs = 48000;

    // ---------------------------------------------------------------- E6: control law
    {
        const double u[7] = { 0, .10, .25, .50, .75, .90, 1 }, ms[7] = { 0, 5.89, 30.0, 240.0, 1710.0, 5507.0, 12000 };
        double worst = 0, inv = 0;
        for (int i = 0; i < 7; ++i)
        {
            worst = std::max (worst, std::abs (releaselaw::toMs (u[i]) - ms[i]) / std::max (1.0, ms[i]));
            inv = std::max (inv, std::abs (releaselaw::toNorm (releaselaw::toMs (u[i])) - u[i]));
        }
        check (worst < 0.002 && releaselaw::toMs (1.0) == 12000.0 && releaselaw::toMs (0.0) == 0.0 && inv < 1e-12,
               "E6 Release law anchors 0/5.89/30/240/1710/5507/12000 ms, exact endpoints, inverse", fmt ("worst rel. error %.4f, inverse %.1e", worst, inv));
        // drag sensitivity: ms per 10 px on a 450 px travel at 20 / 100 / 1000 / 8000 ms (0.5.1: linear-skewed 10..3000)
        std::string d; for (double t : { 20.0, 100.0, 1000.0, 8000.0 }) { const double un = releaselaw::toNorm (t); d += fmt ("%.0f ms: %.1f ms/10px; ", t, releaselaw::toMs (un + 10.0 / 450.0) - t); }
        check (true, "E6 drag sensitivity (report)", d);
    }
    // ---------------------------------------------------------------- E6/E4: tails measured from audio, synth source
    for (double T : { 0.0, 1.0, 10.0, 100.0, 1000.0, 6000.0, 12000.0 })
    {
        Patch p = preset ("Warm Sub"); p.vt.releaseMs = (float) T;
        const double offAt = 0.5;
        const auto s = renderPhrase (p, { { 0.1, offAt, 33, 0.8f } }, fs, offAt + T * 0.001 + 0.6);
        const size_t off = (size_t) (offAt * fs) + Engine::latency;
        const double ref = rms (s.l, off - 960, off);
        // -60 dB relative to the level at note-off is reached by T (before the terminal fade), and nothing remains after T + 1 ms
        // end of the tail as the voices produce it: the output's 5 Hz DC blocker (y = x - x1 + R y1, unchanged since 0.5.1) is
        // inverted exactly, since after a fast stop it settles infrasonically for ~0.15 s; that settle is not the release
        std::vector<double> h (s.l.size()); { double y1 = 0, x1 = 0; const double r = (double) (float) std::exp (-2 * kPi * 5.0 / fs);
            for (size_t i = 0; i < h.size(); ++i) { const double y = s.l[i]; const double x = y + x1 - r * y1; y1 = y; x1 = x; h[i] = x; } }
        size_t last = off; for (size_t i = h.size(); i-- > off;) if (std::abs (h[i]) > 1e-4) { last = i; break; }
        const double endMs = (double) (last - off) / fs * 1000.0;
        double at60 = 0; if (T >= 100) { const size_t a = off + (size_t) (0.9 * T * 0.001 * fs); at60 = db (rms (s.l, a, a + 240) / ref); }   // expected -54 dB
        const bool ok = endMs <= std::max (60.0, T + 6.0) && endMs >= 0.9 * T - 1.0 && (T < 100 || (at60 < -50 && at60 > -58));
        check (ok, fmt ("E6 Release %.0f ms: tail ends at T (synth)", T), fmt ("end %.1f ms after note-off; level at 0.9 T %.1f dB", endMs, at60));
    }
    // early note-off: an 808 with a long release keeps ringing (0.5.1: the body decay multiplied the release)
    {
        Patch p = preset ("Clean 808"); p.vt.releaseMs = 3000.0f;
        const auto a = renderPhrase (p, { { 0.1, 0.2, 33, 0.8f } }, fs, 3.5);
        const size_t off = (size_t) (0.2 * fs) + Engine::latency;
        const double r0 = rms (a.l, off - 480, off), r1 = rms (a.l, off + (size_t) (0.95 * fs), off + (size_t) (1.05 * fs));
        check (db (r1 / r0) > -24.0 && db (r1 / r0) < -16.0, "E4 Clean 808 at 3000 ms: early note-off tail is -20 dB at 1 s (release slope only)", fmt ("%.1f dB at 1 s", db (r1 / r0)));
    }
    // 12 s bounce: Long 808, release 12000 ms, one 100 ms note: audible for > 6 s, silent after 12.05 s, host tail covers it
    {
        Patch p = preset ("Long 808"); p.vt.releaseMs = 12000.0f;
        const auto a = renderPhrase (p, { { 0.1, 0.2, 33, 0.8f } }, fs, 13.0);
        const size_t off = (size_t) (0.2 * fs) + Engine::latency;
        const double r0 = rms (a.l, off - 480, off), r6 = rms (a.l, off + 6 * (size_t) fs, off + 6 * (size_t) fs + 4800);
        double after = 0; for (size_t i = off + (size_t) (12.002 * fs); i < a.l.size(); ++i) after = std::max (after, (double) std::abs (a.l[i]));
        check (std::abs (db (r6 / r0) + 30.0) < 3.0 && after < 1e-5 && Engine::tailSeconds (p, fs) >= 12.0,
               "E6 12 s release bounce: -30 dB at 6 s, below -100 dBFS after 12 s, host tail >= 12 s",
               fmt ("%.1f dB at 6 s; peak after 12 s %.1e; tail %.2f s", db (r6 / r0), after, Engine::tailSeconds (p, fs)));
    }

    // ---------------------------------------------------------------- E11: width
    struct WCase { const char* name; int note; bool chord; };
    for (const WCase c : { WCase { "Reese Sub", 28, false }, WCase { "Long 808", 33, false }, WCase { "Warm Saw", 33, false },
                            WCase { "Ladder Growl", 40, false }, WCase { "Six Strings", 40, true }, WCase { "Sine Sub", 33, false } })
        for (double fc : { 80.0, 160.0, 320.0 })
        {
            Patch m0 = preset (c.name), w1 = m0; m0.width = 0.0f; w1.width = 1.0f; m0.widthCutHz = w1.widthCutHz = (float) fc;
            std::vector<Note> notes { { 0.05, 1.6, c.note, 0.85f } };
            if (c.chord) { notes.push_back ({ 0.05, 1.6, c.note + 7, 0.8f }); notes.push_back ({ 0.05, 1.6, c.note + 12, 0.8f }); }
            const auto a = renderPhrase (m0, notes, fs, 2.0), b = renderPhrase (w1, notes, fs, 2.0);
            std::vector<double> mid (b.l.size()), side (b.l.size()), ref (a.l.size()), L (b.l.size());
            double fold = 0;
            for (size_t i = 0; i < b.l.size(); ++i)
            {
                mid[i] = 0.5 * ((double) b.l[i] + b.r[i]); side[i] = 0.5 * ((double) b.l[i] - b.r[i]); ref[i] = a.l[i]; L[i] = b.l[i];
                fold = std::max (fold, std::abs (mid[i] - ref[i]));
            }
            const size_t w0 = (size_t) (0.4 * fs), w1e = (size_t) (1.5 * fs);
            const double foldDb = db (fold / std::max (1e-12, rmsD (ref, w0, w1e)));
            const double f0lo = 440.0 * std::exp2 ((c.note - 69) / 12.0);   // lowest note's H1, least squares (>= 6 cycles)
            const double lowSide = db (partial (side, w0, w1e, f0lo, fs) / std::max (1e-12, partial (mid, w0, w1e, f0lo, fs)));
            const auto ls = lowpass70 (side, fs);
            const double sm = db (rmsD (side, w0, w1e) / rmsD (mid, w0, w1e));
            const double f0 = 440.0 * std::exp2 ((c.note - 69) / 12.0);
            const double h1L = db (partial (L, w0, w1e, f0, fs) / partial (mid, w0, w1e, f0, fs));
            double pk = 0; for (size_t i = 0; i < b.l.size(); ++i) pk = std::max ({ pk, (double) std::abs (b.l[i]), (double) std::abs (b.r[i]) });
            const bool voiced = std::string (c.name) != "Sine Sub" && std::string (c.name) != "Long 808";   // near-sine sources: little upper band to spread
            const bool ok = foldDb <= -110.0 && (lowSide <= -30.0 || rmsD (ls, w0, w1e) < 1e-6) && std::abs (h1L) <= 0.5 && pk <= 0.9951 && (! voiced || sm > -30.0);
            check (ok, fmt ("E11 width 100 %% %s, cutoff %.0f Hz: exact fold, H1 side <= -30 dB, L-only H1 within 0.5 dB", c.name, fc),
                   fmt ("fold %.1f dB, H1 side/mid %.1f dB, side/mid %.1f dB, L-only H1 %+.2f dB, peak %.3f", foldDb, lowSide, sm, h1L, pk));
        }
    // moving cutoff: 80 -> 1200 -> 80 Hz sweep while a saw holds, no zipper: fold stays exact, side second difference bounded
    {
        Patch p = preset ("Warm Saw"); p.width = 1.0f;
        auto e = std::make_unique<Engine>(); e->setPatch (p); e->prepare (fs); e->noteOn (33, 0.85f);
        std::vector<float> l ((size_t) (3 * fs)), r (l.size());
        Patch ref = p; ref.width = 0.0f; auto e0 = std::make_unique<Engine>(); e0->setPatch (ref); e0->prepare (fs); e0->noteOn (33, 0.85f);
        std::vector<float> l0 (l.size()), r0 (l.size());
        double fold = 0, d2 = 0;
        for (size_t pos = 0; pos < l.size(); pos += 64)
        {
            const double u = (double) pos / (double) l.size(), tri = u < 0.5 ? 2 * u : 2 - 2 * u;
            p.widthCutHz = (float) (80.0 * std::pow (15.0, tri)); e->setPatch (p);
            e->render (l.data() + pos, r.data() + pos, 64); e0->render (l0.data() + pos, r0.data() + pos, 64);
        }
        for (size_t i = 2; i < l.size(); ++i)
        {
            fold = std::max (fold, std::abs (0.5 * ((double) l[i] + r[i]) - l0[i]));
            if (i > (size_t) (0.3 * fs)) d2 = std::max (d2, std::abs (0.5 * (((double) l[i] - r[i]) - 2 * ((double) l[i - 1] - r[i - 1]) + ((double) l[i - 2] - r[i - 2]))));
        }
        check (fold < 1e-6 && d2 < 0.02, "E11 cutoff sweep 80 -> 1200 -> 80 Hz: exact fold, no side discontinuity", fmt ("fold %.1e, side max 2nd diff %.4f", fold, d2));
    }
    // width 0 is the 0.5.1 output: L == R exactly
    {
        Patch p = preset ("Reese Sub"); p.width = 0.0f;
        const auto a = renderPhrase (p, demoPhrase(), fs, 5.0);
        bool same = true; for (size_t i = 0; i < a.l.size(); ++i) same = same && a.l[i] == a.r[i];
        check (same, "E11 width 0: both channels identical (0.5.1 mono output)", "L == R for every sample");
    }

    // ---------------------------------------------------------------- E10: performance macros (synth families)
    {
        struct Case { const char* name; bool voiced; bool motionH3; };
        const Case cases[] = { { "Clean 808", true, true }, { "Sine Sub", false, true }, { "Warm Sub", true, true }, { "Reese Sub", true, false },
                               { "Warm Saw", true, true }, { "Ladder Growl", true, true }, { "Hollow Digital", true, true } };
        const int note = 33; const double f0 = 55.0;
        auto held = [&] (Patch p, float w, float b, float m, double secs)
        {
            p.weight = w; p.bite = b; p.motion = m; p.oneShot = false;
            const auto s = renderPhrase (p, { { 0.1, secs - 0.2, note, 0.8f } }, fs, secs);
            return std::vector<double> (s.l.begin(), s.l.end());
        };
        for (const auto& c : cases)
        {
            const Patch base = preset (c.name);
            const size_t a = (size_t) (0.30 * fs), b = (size_t) (0.70 * fs);
            auto harm = [&] (const std::vector<double>& x, int k) { return partial (x, a, b, k * f0, fs); };
            auto h1Early = [&] (const std::vector<double>& x) { return partial (x, (size_t) (0.12 * fs), (size_t) (0.22 * fs), f0, fs); };   // before WEIGHT's decay change acts
            // WEIGHT 0 -> 1 at BITE / MOTION as voiced
            const auto w0 = held (base, 0.0f, base.bite, 0.0f, 1.0), w5 = held (base, 0.5f, base.bite, 0.0f, 1.0), w1 = held (base, 1.0f, base.bite, 0.0f, 1.0);
            auto dens = [&] (const std::vector<double>& x) { const double h1 = harm (x, 1), h2 = harm (x, 2), h3 = harm (x, 3); return 10 * std::log10 ((h2 * h2 + h3 * h3) / (h1 * h1)); };
            const double dW = dens (w1) - dens (w0), h1W = db (h1Early (w1) / h1Early (w5));
            // a detuned layer (Reese) spreads H2/H3 into beating pairs the fixed-frequency fit reads only in part: 2 dB there
            const double needW = c.motionH3 ? 3.0 : 2.0;
            check (dW >= needW && h1W <= 2.5 && h1W >= -1.0, fmt ("E10 %s WEIGHT 0 -> 1: (H2+H3)/H1 travel >= %.0f dB, H1 within -1..+2.5 dB", c.name, needW),
                   fmt ("density %.1f -> %.1f dB (%+.1f), H1 %+.2f dB vs 50 %%", dens (w0), dens (w1), dW, h1W));
            // BITE 0.3 -> 1: upper band (300..1800 Hz partials) vs H1
            const auto b3 = held (base, 0.5f, 0.3f, 0.0f, 1.0), b1 = held (base, 0.5f, 1.0f, 0.0f, 1.0), b0 = held (base, 0.5f, 0.0f, 0.0f, 1.0);
            auto upper = [&] (const std::vector<double>& x) { double e = 0; for (int k = 6; k * f0 <= 1800; ++k) { const double h = harm (x, k); e += h * h; } const double h1 = harm (x, 1); return 10 * std::log10 (e / (h1 * h1) + 1e-30); };
            const double dB = upper (b1) - upper (b0), h1B = db (harm (b1, 1) / harm (b3, 1));
            check (dB >= 4.0 && h1B >= -3.0, fmt ("E10 %s BITE 0 -> 1: 300-1800 Hz / H1 travel >= 4 dB, H1 loss <= 3 dB (headroom makeup)", c.name),
                   fmt ("upper/H1 %.1f -> %.1f dB (%+.1f), H1 %+.2f dB vs 30 %%", upper (b0), upper (b1), dB, h1B));
            // MOTION 1: H3 moves (tape), H1 steady. Phase of each partial over 40 ms windows, 20 ms hop, 2.5 s held
            const auto mo = held (base, 0.5f, base.bite, 1.0f, 3.0);
            auto centsRange = [&] (int k)
            {
                // Hann window of 110 ms (6 cycles of H1: neighbouring partials rejected), 20 ms hop
                std::vector<double> ph; const size_t W = (size_t) (0.11 * fs), H = (size_t) (0.02 * fs);
                for (size_t s0 = (size_t) (0.4 * fs); s0 + W < (size_t) (2.7 * fs); s0 += H)
                {
                    double xs = 0, xc = 0;
                    for (size_t n = s0; n < s0 + W; ++n)
                    { const double w = 2 * kPi * k * f0 * (double) n / fs, hw = 0.5 - 0.5 * std::cos (2 * kPi * (double) (n - s0) / (double) W); xs += hw * mo[n] * std::sin (w); xc += hw * mo[n] * std::cos (w); }
                    ph.push_back (std::atan2 (xc, xs));
                }
                for (size_t q = 1; q < ph.size(); ++q) { while (ph[q] - ph[q - 1] > kPi) ph[q] -= 2 * kPi; while (ph[q] - ph[q - 1] < -kPi) ph[q] += 2 * kPi; }
                double lo = 1e9, hi = -1e9;
                for (size_t q = 5; q < ph.size(); ++q)
                {   // frequency from the phase slope over 100 ms (five hops)
                    const double df = (ph[q] - ph[q - 5]) / (2 * kPi * 0.10);
                    const double c = 1200 * std::log2 ((k * f0 + df) / (k * f0));
                    lo = std::min (lo, c); hi = std::max (hi, c);
                }
                return hi - lo;
            };
            const double r1 = centsRange (1), r3 = centsRange (3);
            const auto st = held (base, 0.5f, base.bite, 0.0f, 3.0);
            double dRms = 0; { double e0 = 0, e1 = 0; for (size_t n = (size_t) (0.4 * fs); n < (size_t) (2.7 * fs); ++n) { e0 += st[n] * st[n]; e1 += mo[n] * mo[n]; } dRms = 10 * std::log10 (e1 / e0); }
            if (c.motionH3)
                check (r3 >= 8.0 && r1 <= std::max (1.0, 0.15 * r3), fmt ("E10 %s MOTION 1: H3 moves >= 8 cents p-p, H1 steady", c.name),
                       fmt ("H3 %.1f cents p-p, H1 %.2f cents p-p, level %+.2f dB vs MOTION 0", r3, r1, dRms));
            else
                check (r1 <= 1.0, fmt ("E10 %s MOTION 1: H1 steady (detuned layer: H3 reading not meaningful)", c.name),
                       fmt ("H3 %.1f cents p-p, H1 %.2f cents p-p, level %+.2f dB", r3, r1, dRms));
            // eight extreme combinations: finite, peak below 0 dBFS (after the preset trim)
            double pk = 0; bool finite = true;
            for (int m = 0; m < 8; ++m)
            {
                Patch p = base; p.weight = (m & 1) ? 1.0f : 0.0f; p.bite = (m & 2) ? 1.0f : 0.0f; p.motion = (m & 4) ? 1.0f : 0.0f;
                const auto s = renderPhrase (p, { { 0.05, 0.40, 28, 1.0f }, { 0.45, 0.80, 40, 1.0f }, { 0.85, 1.4, 33, 1.0f } }, fs, 1.8);
                for (float v : s.l) { finite = finite && std::isfinite (v); pk = std::max (pk, (double) std::abs (v)); }
            }
            check (finite && pk < 0.95, fmt ("E10 %s: 8 extreme macro combinations finite, below the output safety knee (-0.45 dBFS)", c.name), fmt ("max peak %.1f dBFS", db (pk)));
        }
    }

    // ---------------------------------------------------------------- E5: 32 net-new 808s (appended, playable, in tune, bounded)
    {
        const auto all = makeFactoryPresets();
        const size_t n052 = sizeof (presetdata::kSynthSpecs052) / sizeof (presetdata::kSynthSpecs052[0]);
        bool appended = all.size() == 100 + n052 && n052 == 32;
        for (size_t i = 0; i < n052 && appended; ++i) appended = all[100 + i].name == presetdata::kSynthSpecs052[i].name && all[100 + i].category == "808";
        bool unique = true; for (size_t i = 0; i < all.size(); ++i) for (size_t j = i + 1; j < all.size(); ++j) unique = unique && all[i].name != all[j].name;
        check (appended && unique && presetIndex (all, "Clean 808") == 49 && presetIndex (all, "Iron Strings") == 99,
               "E5 32 new 808s appended after the 100 legacy presets (legacy indices unchanged), names unique",
               fmt ("%zu presets, Clean 808 at %d, Iron Strings at %d", all.size(), presetIndex (all, "Clean 808"), presetIndex (all, "Iron Strings")));
        const double fs = 48000;
        double worstPk = 0, worstExt = 0, worstCents = 0; std::string wPk, wExt, wC, kneeList; bool finite = true;
        for (size_t i = 100; i < all.size(); ++i)
        {
            const auto& pr = all[i];
            for (int key : { 24, 36, 48, 60, 72 })
            {
                const auto s = renderPhrase (pr.patch, { { 0.0, 0.8, key, 1.0f } }, fs, 1.2);
                double pk = 0; for (size_t q = 0; q < s.l.size(); ++q) { finite = finite && std::isfinite (s.l[q]) && std::isfinite (s.r[q]); pk = std::max ({ pk, (double) std::abs (s.l[q]), (double) std::abs (s.r[q]) }); }
                if (pk > worstPk) { worstPk = pk; wPk = pr.name + " key " + std::to_string (key); }
            }
            for (int m = 0; m < 8; ++m)
            {
                Patch p = pr.patch; p.weight = (m & 1) ? 1.0f : 0.0f; p.bite = (m & 2) ? 1.0f : 0.0f; p.motion = (m & 4) ? 1.0f : 0.0f;
                const auto s = renderPhrase (p, { { 0.0, 0.35, 28, 1.0f }, { 0.4, 0.75, 40, 1.0f }, { 0.8, 1.3, 52, 1.0f } }, fs, 1.6);
                double pkm = 0;
                for (size_t q = 0; q < s.l.size(); ++q) { finite = finite && std::isfinite (s.l[q]); const double a = std::max (std::abs (s.l[q]), std::abs (s.r[q])); pkm = std::max (pkm, a); if (a > worstExt) { worstExt = a; wExt = pr.name + " macros " + std::to_string (m); } }
                if (pkm >= 0.95) kneeList += pr.name + " (W" + std::to_string (m & 1) + " B" + std::to_string ((m >> 1) & 1) + " M" + std::to_string ((m >> 2) & 1) + fmt (" %.1f dBFS) ", db (pkm));
            }
            // H1 in tune after the designed pitch settling: held E1, fundamental from the phase slope over 0.9..1.3 s
            const auto s = renderPhrase (pr.patch, { { 0.0, 1.6, 28, 0.8f } }, fs, 1.6);
            std::vector<double> mo (s.l.size()); for (size_t q = 0; q < mo.size(); ++q) mo[q] = 0.5 * ((double) s.l[q] + s.r[q]);
            const double f0 = 440.0 * std::exp2 ((28 - 69) / 12.0);
            std::vector<double> ph;
            // window: the latest of 0.9 / 0.35 / 0.12 s (0.4 s long) still within 30 dB of the patch's peak (short patches read early)
            double pkAll = 0; for (double v : mo) pkAll = std::max (pkAll, std::abs (v));
            double tw = 0.12;
            for (double c : { 0.9, 0.35 }) if (rmsD (mo, (size_t) (c * fs), (size_t) ((c + 0.4) * fs)) >= 0.0316 * pkAll) { tw = c; break; }
            for (double t0 = tw; t0 <= tw + 0.4001; t0 += 0.05)
            {
                const size_t a = (size_t) (t0 * fs), W = (size_t) (0.2 * fs); double xs = 0, xc = 0;
                for (size_t q = a - W / 2; q < a + W / 2; ++q) { const double w = 2 * kPi * f0 * (double) q / fs, hw = 0.5 - 0.5 * std::cos (2 * kPi * (double) (q - (a - W / 2)) / (double) W); xs += hw * mo[q] * std::sin (w); xc += hw * mo[q] * std::cos (w); }
                ph.push_back (std::atan2 (xc, xs));
            }
            for (size_t q = 1; q < ph.size(); ++q) { while (ph[q] - ph[q - 1] > kPi) ph[q] -= 2 * kPi; while (ph[q] - ph[q - 1] < -kPi) ph[q] += 2 * kPi; }
            const double df = (ph.back() - ph.front()) / (2 * kPi * 0.4), cents = 1200 * std::log2 ((f0 + df) / f0);
            if (std::abs (cents) > std::abs (worstCents)) { worstCents = cents; wC = pr.name + fmt (" (window from %.2f s)", tw); }
        }
        check (finite && worstPk < 0.95, "E5 new 808s at default macros, keys C1..C5, velocity 127: finite, below the output safety knee",
               fmt ("worst %.1f dBFS (%s)", db (worstPk), wPk.c_str()));
        check (finite && worstExt < 1.0, "E5 new 808s: 8 extreme macro combinations at velocity 127 finite and within full scale",
               fmt ("worst %.2f dBFS (%s); at the knee: %s", db (worstExt), wExt.c_str(), kneeList.empty() ? "none" : kneeList.c_str()));
        check (std::abs (worstCents) <= 12.0, "E5 new 808s: H1 within 12 cents of the key after the designed settle (held E1, latest window within 30 dB of peak)",
               fmt ("worst %+.1f cents (%s)", worstCents, wC.c_str()));
    }

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
