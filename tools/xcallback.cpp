// xcallback - whole-engine callback timing (spec 0.4.0 section 11). Measures the wall-clock time of every
// Engine::render() call ("callback") for realistic workloads and reports p50 / p95 / p99 / max against the real-time
// deadline N / fs. Single thread; 0.5 s warm-up excluded; note events are split sample-accurately as in the plugin.
//
// usage: xcallback [csv]      scenarios: preset x voices x sample rate x buffer size. Presets missing from this build
//                             (e.g. 0.4.0 generators on the 0.3.1 baseline) are skipped, so the same tool runs on both.
#include "Engine.h"
#include "FactoryPresets.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace xe;
using Clock = std::chrono::steady_clock;

struct Result { double p50, p95, p99, mx, deadlineUs; };

static Result run (const Patch& patch, int voices, double fs, int block, double seconds)
{
    auto eng = std::make_unique<Engine>();
    Patch p = patch;
    if (voices > 1) { p.poly = true; p.polyVoices = std::max (voices, 1); }
    eng->setPatch (p); eng->prepare (fs);
    const long total = (long) (seconds * fs), warm = (long) (0.5 * fs);
    // note pattern: every 250 ms a chord of `voices` notes (re-struck), held 200 ms; mono = a bass line
    const int base[8] = { 28, 35, 40, 43, 47, 52, 55, 59 };
    struct Ev { long pos; bool on; int note; };
    std::vector<Ev> ev;
    for (long t = 0, i = 0; t < total; t += (long) (0.25 * fs), ++i)
        for (int v = 0; v < voices; ++v)
        {
            const int n = base[v] + (int) (i % 3) * 2;
            ev.push_back ({ t + v, true, n }); ev.push_back ({ t + (long) (0.2 * fs) + v, false, n });
        }
    std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.pos < b.pos; });
    std::vector<float> l ((size_t) block), r ((size_t) block);
    std::vector<double> us;
    size_t k = 0;
    for (long pos = 0; pos < total; pos += block)
    {
        const int n = (int) std::min<long> (block, total - pos);
        const auto t0 = Clock::now();
        int done = 0;
        while (done < n)
        {
            while (k < ev.size() && ev[k].pos <= pos + done) { if (ev[k].on) eng->noteOn (ev[k].note, 0.9f); else eng->noteOff (ev[k].note); ++k; }
            int end = n;
            if (k < ev.size() && ev[k].pos < pos + n) end = (int) (ev[k].pos - pos);
            eng->render (l.data() + done, r.data() + done, end - done);
            done = end;
        }
        const auto t1 = Clock::now();
        if (pos >= warm) us.push_back (std::chrono::duration<double, std::micro> (t1 - t0).count());
    }
    std::sort (us.begin(), us.end());
    auto q = [&] (double f) { return us[(size_t) std::min ((double) us.size() - 1, f * (double) us.size())]; };
    return { q (0.50), q (0.95), q (0.99), us.back(), 1.0e6 * block / fs };
}

int main (int argc, char** argv)
{
    const bool csv = argc > 1 && std::string (argv[1]) == "csv";
    const auto all = makeFactoryPresets();
    const char* names[] = { "Foundation", "Six Strings", "Grind", "Clean 808", "Long 808", "Sine Sub", "Warm Saw", "Ladder Growl", "Hollow Digital", "Modal Finger" };
    if (csv) std::printf ("preset,voices,fs,block,p50_us,p95_us,p99_us,max_us,deadline_us,p99_pct,max_pct\n");
    else std::printf ("%-16s %2s %6s %5s | %8s %8s %8s %8s | deadline %%: p99   max\n", "preset", "v", "fs", "block", "p50 us", "p95 us", "p99 us", "max us");
    const std::string only = argc > 2 ? argv[2] : "";   // optional: one preset only
    for (const char* name : names)
    {
        if (! only.empty() && only != name) continue;
        const int idx = presetIndex (all, name);
        if (idx < 0) continue;
        for (int voices : { 1, 4, 8 })
            for (double fs : { 48000.0, 96000.0 })
                for (int block : { 64, 512 })
                {
                    if (voices == 8 && block == 64 && fs == 96000.0) {}   // keep: worst realistic case
                    const auto r = run (all[(size_t) idx].patch, voices, fs, block, 6.0);
                    if (csv)
                        std::printf ("%s,%d,%.0f,%d,%.2f,%.2f,%.2f,%.2f,%.1f,%.2f,%.2f\n", name, voices, fs, block, r.p50, r.p95, r.p99, r.mx, r.deadlineUs,
                                     100 * r.p99 / r.deadlineUs, 100 * r.mx / r.deadlineUs);
                    else
                        std::printf ("%-16s %2d %6.0f %5d | %8.1f %8.1f %8.1f %8.1f | %14.1f %5.1f\n", name, voices, fs, block, r.p50, r.p95, r.p99, r.mx,
                                     100 * r.p99 / r.deadlineUs, 100 * r.mx / r.deadlineUs);
                }
    }
    return 0;
}
