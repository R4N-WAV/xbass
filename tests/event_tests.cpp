// 0.5.2 event-continuity (E1) and repeated-hit (E7) regressions, on the factory presets as the producer loads them
// (makeFactoryPresets -> Engine), through the engine's public MIDI entry points. Each failing input found by
// `xevents --clicks / --repeat / --bisect` on 0.5.1 is kept here.
#include "EventUtil.h"
#include <cstdio>
#include <string>

using namespace xe;
using namespace xev;

static int failures = 0, passes = 0;
static void check (bool ok, const char* name, const std::string& detail)
{
    std::printf ("[%s] %s  (%s)\n", ok ? "PASS" : "FAIL", name, detail.c_str());
    std::fflush (stdout);
    (ok ? passes : failures)++;
}
template <class... A> static std::string fmt (const char* f, A... a) { char b[512]; std::snprintf (b, sizeof b, f, a...); return b; }

int main()
{
    const auto all = makeFactoryPresets();
    auto preset = [&] (const char* n) { const int i = presetIndex (all, n); return i >= 0 ? all[(size_t) i].patch : Patch {}; };
    const double fs = 48000; const int block = 64;
    auto scenario = [&] (const char* name) { for (auto& s : eventMatrix (fs, block)) if (s.name == name) return s; return Scenario {}; };
    auto score = [&] (const Patch& p, const char* sc) { const auto s = scenario (sc); auto q = p; if (s.forcePoly) { q.poly = true; q.polyVoices = 8; }
                                                         return clickScore (renderEvents (q, &all[0].patch, s.ev, fs, s.seconds, block), s.ev, fs).first; };

    // ---- E1: Reese Sub (the factory Reese) - 0.5.1 scores in brackets (xevents --clicks "Reese Sub")
    {
        const Patch r = preset ("Reese Sub");
        const char* cases[] = { "legato-overlap", "octaves", "staccato+0", "staccato+63", "pedal", "preset-change", "release-tail-steal" };
        const double was[] = { 40.9, 39.8, 15.1, 15.1, 31.9, 50.6, -0.3 };
        for (int i = 0; i < 7; ++i)
        {
            const double s = score (r, cases[i]);
            const bool ok = s <= 12.0 && (was[i] < 12.0 || s <= was[i] - 15.0 || s <= 0.0);
            check (ok, fmt ("E1 Reese Sub %s: event score <= 12 dB and >= 15 dB below 0.5.1", cases[i]).c_str(), fmt ("%.1f dB (0.5.1: %.1f dB)", s, was[i]));
        }
    }
    // every SUB and ANALOG preset: no event into a sounding note above 12 dB (0.5.1: 15 SUB + 34 ANALOG events)
    {
        int bad = 0; std::string worst; double w = -200;
        for (const auto& pr : all)
        {
            if (pr.category != "SUB" && pr.category != "ANALOG") continue;
            for (auto& s : eventMatrix (fs, block))
            {
                if (s.name == "steal-9-poly") continue;   // authored 1 ms onset of a fresh voice over a choke (see VALIDATION)
                auto p = muted (pr.patch); if (s.forcePoly) { p.poly = true; p.polyVoices = 8; }
                const double v = clickScore (renderEvents (p, &all[0].patch, s.ev, fs, s.seconds, block), s.ev, fs).first;
                if (v > 12.0) ++bad;
                if (v > w) { w = v; worst = pr.name + " / " + s.name; }
            }
        }
        check (bad == 0, "E1 SUB + ANALOG: no event above 12 dB in the event matrix", fmt ("%d flagged; worst %.1f dB (%s)", bad, w, worst.c_str()));
    }
    // in-place re-strike at another velocity: output continuous (velocity gain folded into the attack ramp)
    {
        Patch p = preset ("Warm Sub"); p.sy.phase = PhasePolicy::free; p.poly = false;
        std::vector<Ev> ev { { 4800, 1, 33, 1.0f }, { 24000 + 13, 1, 33, 0.3f }, { 40000, 0, 33, 0 } };
        const double s = clickScore (renderEvents (p, nullptr, ev, fs, 1.2, block), ev, fs).first;
        check (s <= 6.0, "E1 in-place re-strike at velocity 127 -> 38: no step", fmt ("%.1f dB", s));
    }
    // block-size invariance of the fix (same timeline at 32 / 511 frames)
    {
        const auto s = scenario ("legato-overlap"); const Patch r = preset ("Reese Sub");
        const auto a = renderEvents (r, nullptr, s.ev, fs, s.seconds, 32), b = renderEvents (r, nullptr, s.ev, fs, s.seconds, 511);
        double d = 0; for (size_t i = 0; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i]));
        check (d < 1.0e-6, "E1 Reese Sub legato: identical at 32 and 511 frames", fmt ("max diff %.2e", d));
    }
    for (double rate : { 44100.0, 96000.0 })
    {
        const auto s = eventMatrix (rate, block)[5];   // legato-overlap
        const double v = clickScore (renderEvents (preset ("Reese Sub"), nullptr, s.ev, rate, s.seconds, block), s.ev, rate).first;
        check (v <= 12.0, fmt ("E1 Reese Sub legato at %.0f Hz", rate).c_str(), fmt ("%.1f dB", v));
    }

    // ---- E7: 64 identical hits stay level (0.5.1: -0.94 dB from hit 3 at 125 ms, -13 dB with overlapping same-pitch notes)
    for (const char* n : { "Clean 808", "Long 808", "Crunch 808", "Short Punch 808" })
        for (double ioi : { 0.080, 0.125, 0.250 })
            for (double gate : { 0.4, 1.1 })
            {
                std::vector<Ev> ev; std::vector<long> ons;
                for (int i = 0; i < 64; ++i)
                {
                    const long on = (long) std::lround ((0.1 + ioi * i) * fs);
                    ons.push_back (on); ev.push_back ({ on, 1, 33, 100.0f / 127 }); ev.push_back ({ on + (long) (gate * ioi * fs), 0, 33, 0 });
                }
                const auto y = renderEvents (preset (n), nullptr, ev, fs, 0.3 + ioi * 64, 256);
                const auto a = hitStats (y, ons, fs, 0.005, 0.025);
                const auto b = hitStats (y, ons, fs, 0.030, std::min (0.055, ioi - 0.005));
                const bool ok = std::abs (a.groupDiff) <= 0.25 && std::abs (a.slope) <= 0.005 && a.maxDeficit <= 0.5
                             && std::abs (b.groupDiff) <= 0.25 && std::abs (b.slope) <= 0.005 && b.maxDeficit <= 0.5;
                check (ok, fmt ("E7 %s: 64 hits at %.0f ms, gate %.0f %%", n, ioi * 1000, gate * 100).c_str(),
                       fmt ("5-25 ms: group %+.3f dB, slope %+.4f dB/hit, deficit %.3f dB; 30-55 ms: %+.3f / %+.4f / %.3f",
                            a.groupDiff, a.slope, a.maxDeficit, b.groupDiff, b.slope, b.maxDeficit));
            }
    // overlapping same-pitch notes: the older note-off does not release the newer note; balanced offs end in silence
    {
        const Patch p = preset ("Long 808");
        std::vector<Ev> ev { { 4800, 1, 33, 0.8f }, { 14400, 1, 33, 0.8f }, { 16800, 0, 33, 0 }, { 48000, 0, 33, 0 } };
        const auto y = renderEvents (p, nullptr, ev, fs, 4.0, 256);
        double sOver = 0, sRef = 0; for (long n = 24000; n < 26400; ++n) sOver += (double) y[(size_t) n] * y[(size_t) n];
        std::vector<Ev> e1 { { 14400, 1, 33, 0.8f }, { 48000, 0, 33, 0 } };
        const auto r = renderEvents (p, nullptr, e1, fs, 4.0, 256);
        for (long n = 24000; n < 26400; ++n) sRef += (double) r[(size_t) n] * r[(size_t) n];
        const double d = 10.0 * std::log10 (sOver / sRef);
        double tail = 0; for (size_t n = y.size() - 4800; n < y.size(); ++n) tail = std::max (tail, (double) std::abs (y[n]));
        check (std::abs (d) < 0.5 && tail < 1.0e-5, "E7 note-off ownership: off of the older same-pitch note keeps the newer note",
               fmt ("newer note %+.2f dB vs alone; end peak %.1e", d, tail));
    }
    // play-aware dynamics is opt-in: identical velocities pass through unchanged by default
    {
        auto e = std::make_unique<Engine>(); check (! e->playAware, "E7 play-aware dynamics off by default", "Engine::playAware == false");
    }

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
