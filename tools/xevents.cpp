// xevents: event-continuity (E1) and repeated-hit level (E7) reproducers for the factory bank.
//
//   xevents --clicks [preset|all] [--fs 48000] [--block 64]   event matrix, event-locked click score per event
//   xevents --repeat [preset|all] [--fs 48000]                64 identical hits per IOI/gate/velocity, per-hit level drift
//   xevents --wav preset scenario out.wav                     write one scenario's audio (for listening)
//
// Only events that land on a sounding signal (> -60 dBFS RMS in the preceding 20 ms) are scored.
// Click score: |second difference| peak inside the event window (event .. event + latency + 3 ms) relative to the
// maximum |second difference| in steady windows of the same render (20..60 ms after the event and the
// 40 ms before it). A step or slope break at an event shows as a large positive score; band-limited steady content
// does not. Reported in dB. Scores are relative to the patch's own steady roughness, so a bright saw and a sine can
// be compared. An authored transient (808 click / transient burst) is a deliberate onset: the "muted" column renders
// the same timeline with clickDb and transDb at -60 to separate it.
//
// Repeat: hit i level g_i = 20 log10(rms_i / rms_1) in note-relative windows 5..25 ms and 30..55 ms (after the
// 16-sample latency). Reports median(last 8) - median(first 8), fitted dB/hit on hits 5..64 and max deficit.
#include "EventUtil.h"
#include <algorithm>
#include <cstring>
#include <map>

using namespace xt;
using namespace xev;

namespace
{
int runClicks (const std::vector<xe::FactoryPreset>& all, const std::string& which, double fs, int block, double gate)
{
    int flagged = 0;
    std::printf ("preset,scenario,score_dB,score_muted_dB,event_s\n");
    for (const auto& pr : all)
    {
        if (which.rfind ("cat:", 0) == 0 ? pr.category != which.substr (4) : (which != "all" && pr.name != which)) continue;
        for (auto& s : eventMatrix (fs, block))
        {
            xe::Patch p = pr.patch;
            if (s.forcePoly) { p.poly = true; p.polyVoices = 8; }
            const xe::Patch alt = all[0].patch;   // "Init" for the preset-change case
            const auto y = renderEvents (p, &alt, s.ev, fs, s.seconds, block);
            const auto ym = renderEvents (muted (p), &alt, s.ev, fs, s.seconds, block);
            const auto a = clickScore (y, s.ev, fs), b = clickScore (ym, s.ev, fs);
            const bool bad = b.first > gate;
            flagged += bad ? 1 : 0;
            std::printf ("%s,%s,%.1f,%.1f,%.4f%s\n", pr.name.c_str(), s.name.c_str(), a.first, b.first, (double) b.second / fs, bad ? ",FLAG" : "");
        }
    }
    std::fprintf (stderr, "flagged %d (gate %.1f dB on the muted-transient render)\n", flagged, gate);
    return flagged;
}

int runRepeat (const std::vector<xe::FactoryPreset>& all, const std::string& which, double fs, bool verbose)
{
    int failed = 0;
    std::printf ("preset,vel,ioi_ms,gate,win,group_dB,slope_dB_per_hit,max_deficit_dB,hit2_dB,hit3_dB,hit4_dB\n");
    for (const auto& pr : all)
    {
        if (which == "all" ? pr.category != "808" : (which.rfind ("cat:", 0) == 0 ? pr.category != which.substr (4) : pr.name != which)) continue;
        for (float vel : { 64.0f / 127, 100.0f / 127, 1.0f })
            for (double ioi : { 0.080, 0.125, 0.250, 0.500 })
                for (double gate : { 0.4, 1.1 })
                {
                    std::vector<Ev> ev; std::vector<long> ons;
                    for (int i = 0; i < 64; ++i)
                    {
                        const long on = (long) std::lround ((0.1 + ioi * i) * fs);
                        ons.push_back (on); ev.push_back ({ on, 1, 33, vel }); ev.push_back ({ on + (long) (gate * ioi * fs), 0, 33, 0 });
                    }
                    const auto y = renderEvents (pr.patch, nullptr, ev, fs, 0.3 + ioi * 64, 256);
                    for (int w = 0; w < 2; ++w)
                    {
                        if (w == 1 && ioi < 0.07) continue;
                        const auto h = hitStats (y, ons, fs, w == 0 ? 0.005 : 0.030, w == 0 ? 0.025 : std::min (0.055, ioi - 0.005));
                        const bool bad = (gate < 1.0 || w == 0) && (std::abs (h.groupDiff) > 0.25 || std::abs (h.slope) > 0.005 || h.maxDeficit > 0.5);
                        failed += bad ? 1 : 0;
                        std::printf ("%s,%d,%.0f,%.1f,%s,%.3f,%.4f,%.3f,%.3f,%.3f,%.3f%s\n", pr.name.c_str(), (int) std::lround (vel * 127), ioi * 1000, gate,
                                     w == 0 ? "5-25" : "30-55", h.groupDiff, h.slope, h.maxDeficit, h.g[1], h.g[2], h.g[3], bad ? ",FAIL" : "");
                        if (verbose) { for (double v : h.g) std::printf ("%.2f ", v); std::printf ("\n"); }
                    }
                }
    }
    std::fprintf (stderr, "repeat: %d non-overlap cases outside the gates (|group| <= 0.25 dB, |slope| <= 0.005 dB/hit, deficit <= 0.5 dB)\n", failed);
    return failed;
}
} // namespace

int main (int argc, char** argv)
{
    std::string mode = argc > 1 ? argv[1] : "--clicks", which = argc > 2 ? argv[2] : "all";
    double fs = 48000; int block = 64; double gate = 12.0; bool verbose = false;
    for (int i = 3; i < argc; ++i)
    {
        if (! std::strcmp (argv[i], "--fs") && i + 1 < argc) fs = std::atof (argv[++i]);
        else if (! std::strcmp (argv[i], "--block") && i + 1 < argc) block = std::atoi (argv[++i]);
        else if (! std::strcmp (argv[i], "--gate") && i + 1 < argc) gate = std::atof (argv[++i]);
        else if (! std::strcmp (argv[i], "-v")) verbose = true;
    }
    const auto all = xe::makeFactoryPresets();
    if (mode == "--clicks") return runClicks (all, which, fs, block, gate) > 0 ? 1 : 0;
    if (mode == "--repeat") return runRepeat (all, which, fs, verbose) > 0 ? 1 : 0;
    if (mode == "--release")
    {
        // E4 audit: tail measured from audio after an early (100 ms) and a late (1.5 s) note-off, MIDI 33, velocity 100.
        // Reference = RMS of the 20 ms before the note-off; T20 / T40 = first 10 ms window 20 / 40 dB below it;
        // end = last sample above -90 dBFS. Knob = the preset's Release (ms).
        std::printf ("preset,category,knob_ms,oneshot,early_T20_ms,early_T40_ms,early_end_ms,late_T20_ms,late_T40_ms,late_end_ms\n");
        for (const auto& pr : all)
        {
            if (which.rfind ("cat:", 0) == 0 ? pr.category != which.substr (4) : (which != "all" && pr.name != which)) continue;
            const double knob = pr.patch.engine == xe::EngineKind::scme ? pr.patch.sc.releaseMs : pr.patch.vt.releaseMs;
            std::printf ("%s,%s,%.0f,%d", pr.name.c_str(), pr.category.c_str(), knob, pr.patch.oneShot ? 1 : 0);
            for (double gate : { 0.10, 1.5 })
            {
                const long on = (long) (0.1 * fs), off = on + (long) (gate * fs), lat = xe::Engine::latency;
                const std::vector<Ev> ev { { on, 1, 33, 100.0f / 127 }, { off, 0, 33, 0 } };
                const double secs = 0.1 + gate + 14.0;
                const auto y = renderEvents (pr.patch, nullptr, ev, fs, secs, 256);
                auto rmsAt = [&] (long a, long n) { double q = 0; for (long i = a; i < a + n && i < (long) y.size(); ++i) q += (double) y[(size_t) i] * y[(size_t) i]; return std::sqrt (q / (double) n); };
                const long w = (long) (0.010 * fs);
                const double ref = rmsAt (off + lat - 2 * w, 2 * w);
                double t20 = -1, t40 = -1;
                for (long a = off + lat; a + w < (long) y.size(); a += w / 2)
                {
                    const double r = rmsAt (a, w);
                    if (t20 < 0 && r < ref * 0.1) t20 = (double) (a - off - lat) / fs * 1000;
                    if (t40 < 0 && r < ref * 0.01) { t40 = (double) (a - off - lat) / fs * 1000; break; }
                }
                long last = off; for (long i = (long) y.size() - 1; i > off; --i) if (std::abs (y[(size_t) i]) > 3.16e-5f) { last = i; break; }
                std::printf (",%.0f,%.0f,%.0f", t20, t40, (double) (last - off - lat) / fs * 1000);
            }
            std::printf ("\n");
        }
        return 0;
    }
    if (mode == "--onset")
    {
        // control: the same strike from silence in a fresh instance (no outgoing voice). An event score close to this
        // value is explained by the authored onset, not by the handover.
        std::printf ("preset,onset_from_silence_dB\n");
        for (const auto& pr : all)
        {
            if (which.rfind ("cat:", 0) == 0 ? pr.category != which.substr (4) : (which != "all" && pr.name != which)) continue;
            const long on = (long) (0.2 * fs), lat = xe::Engine::latency;
            const std::vector<Ev> ev { { on, 1, 33, 0.8f }, { on + (long) (0.12 * fs), 0, 33, 0 } };
            const auto y = renderEvents (muted (pr.patch), nullptr, ev, fs, 0.6, block);
            auto d2 = [&] (long n) { return std::abs ((double) y[(size_t) n] - 2.0 * y[(size_t) n - 1] + y[(size_t) n - 2]); };
            double pk = 0, ref = 0;
            for (long n = on + lat - 2; n <= on + lat + (long) (0.003 * fs); ++n) pk = std::max (pk, d2 (n));
            for (long n = on + lat + (long) (0.02 * fs); n < on + lat + (long) (0.06 * fs); ++n) ref = std::max (ref, d2 (n));
            std::printf ("%s,%.1f\n", pr.name.c_str(), 20.0 * std::log10 (std::max (pk, 1e-9) / std::max (ref, 3.0e-4)));
        }
        return 0;
    }
    if (mode == "--bisect" && argc > 3)
    {
        // stage ablation of one scenario: which stage makes the event discontinuous (first failing tap)
        const int i = xe::presetIndex (all, which); if (i < 0) return 2;
        struct Ab { const char* name; void (*f) (xe::Patch&); };
        const Ab abl[] = {
            { "as-is", [] (xe::Patch&) {} },
            { "filter off", [] (xe::Patch& p) { p.sy.filter = xe::SynthFilter::off; } },
            { "sublock off", [] (xe::Patch& p) { p.sy.subLock = false; } },
            { "layer 0", [] (xe::Patch& p) { p.sy.layer = 0; } },
            { "drift 0", [] (xe::Patch& p) { p.sy.drift = 0; } },
            { "drive 0", [] (xe::Patch& p) { p.vt.driveDb = 0; } },
            { "shape 0", [] (xe::Patch& p) { p.sy.shape = 0; } },
            { "phase reset", [] (xe::Patch& p) { p.sy.phase = xe::PhasePolicy::reset; } },
            { "ladderHold off", [] (xe::Patch& p) { p.sy.ladderHold = false; } },
            { "keytrack 0", [] (xe::Patch& p) { p.sy.keyTrack = 0; } },
            { "lockMode 0", [] (xe::Patch& p) { p.sy.lockMode = 0; } },
            { "lp12", [] (xe::Patch& p) { p.sy.filter = xe::SynthFilter::lp12; } },
            { "attack 0", [] (xe::Patch& p) { p.sy.attackMs = 0; } },
            { "all off", [] (xe::Patch& p) { p.sy.filter = xe::SynthFilter::off; p.sy.subLock = false; p.sy.layer = 0; p.sy.drift = 0; p.vt.driveDb = 0; p.sy.shape = 0; } },
        };
        for (auto& s : eventMatrix (fs, block))
            if (s.name == argv[3])
                for (const auto& a : abl)
                {
                    auto p = all[(size_t) i].patch; a.f (p); if (s.forcePoly) { p.poly = true; p.polyVoices = 8; }
                    const auto y = renderEvents (p, &all[0].patch, s.ev, fs, s.seconds, block);
                    const auto sc = clickScore (y, s.ev, fs);
                    std::printf ("%-12s %6.1f dB at %.4f s\n", a.name, sc.first, (double) sc.second / fs);
                    if (verbose && sc.second >= 0)
                        for (long n = sc.second + 8; n < sc.second + 40; ++n) std::printf ("  %ld %+.6f\n", n - sc.second, y[(size_t) n]);
                }
        return 0;
    }
    if (mode == "--wav" && argc > 4)
    {
        const int i = xe::presetIndex (all, which); if (i < 0) return 2;
        for (auto& s : eventMatrix (fs, block))
            if (s.name == argv[3])
            {
                auto p = all[(size_t) i].patch; if (s.forcePoly) { p.poly = true; p.polyVoices = 8; }
                Stereo st; st.fs = fs; st.l = renderEvents (p, &all[0].patch, s.ev, fs, s.seconds, block); st.r = st.l;
                return writeWav24 (argv[4], st) ? 0 : 3;
            }
        return 4;
    }
    std::fprintf (stderr, "usage: xevents --clicks|--repeat [preset|all] [--fs N] [--block N] [--gate dB] [-v]\n");
    return 2;
}
