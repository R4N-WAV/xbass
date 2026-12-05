// 0.5.2 feature regressions: Release law and tails (E6 / E4), stereo width with a protected mono sum (E11).
// Independent references: closed-form release law, least-squares partial fits at known frequency, sample-exact fold.
#include "RenderUtil.h"
#include "ReleaseLaw.h"
#include <cstdio>
#include <string>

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

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
