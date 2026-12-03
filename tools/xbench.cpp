// xbench - VANTA CPU benchmarks (spec 13, master prompt phase 7). Single thread, wall clock, best of 3 runs.
//
// 1. engine: 1/2/4/8 sounding voices x Eco/Normal/High x 48/96 kHz (presets' own settings, poly)
// 2. worst case: 8 voices x 3 layers struck in the same block; worst 64-sample block vs its real-time budget
// 3. kernel layouts for the modal recursion: scalar (vectorisation disabled), SIMD across modes (production,
//    lanes = modes of one voice/layer), SIMD across voices (lanes = the same mode of 8 voices: no reduction)
#include "Engine.h"
#include "FactoryPresets.h"
#include <algorithm>
#include <chrono>
#include <memory>
#include <cstdio>
#include <vector>

using namespace xe;
using namespace xe::vanta;
using Clock = std::chrono::steady_clock;

static double seconds (Clock::time_point a, Clock::time_point b) { return std::chrono::duration<double> (b - a).count(); }

template <class F> static double best3 (F&& f) { double b = 1e9; for (int i = 0; i < 3; ++i) b = std::min (b, f()); return b; }

#if defined(__GNUC__) && ! defined(__clang__)
__attribute__ ((optimize ("no-tree-vectorize")))
#endif
static void scalarKernel (ModeArrays& L, const float* cr, const float* ci, int m, float* out, int n)
{
    for (int s = 0; s < n; ++s)
    {
        float acc = 0.0f;
        for (int k = 0; k < m; ++k)
        {
            const float r0 = L.re[k], i0 = L.im[k];
            const float r1 = r0 + (L.ar[k] * r0 - L.ai[k] * i0), i1 = i0 + (L.ai[k] * r0 + L.ar[k] * i0);
            L.re[k] = r1; L.im[k] = i1; acc += cr[k] * r1 - ci[k] * i1;
        }
        out[s] = acc;
    }
}

// SIMD across voices: state[mode][voice], 8 voices per lane group; each lane accumulates its own voice's output.
struct alignas (32) VoiceLanes { float re[kMaxModes][8], im[kMaxModes][8], ar[kMaxModes][8], ai[kMaxModes][8], cr[kMaxModes][8], ci[kMaxModes][8]; };
static void acrossVoicesKernel (VoiceLanes& V, int m, float (*out)[8], int n)
{
    for (int s = 0; s < n; ++s) for (int l = 0; l < 8; ++l) out[s][l] = 0.0f;
    for (int k = 0; k < m; ++k)
    {
        float r[8], i[8];
        for (int l = 0; l < 8; ++l) { r[l] = V.re[k][l]; i[l] = V.im[k][l]; }
        for (int s = 0; s < n; ++s)
            for (int l = 0; l < 8; ++l)
            {
                const float r1 = r[l] + (V.ar[k][l] * r[l] - V.ai[k][l] * i[l]), i1 = i[l] + (V.ai[k][l] * r[l] + V.ar[k][l] * i[l]);
                r[l] = r1; i[l] = i1; out[s][l] += V.cr[k][l] * r1 - V.ci[k][l] * i1;
            }
        for (int l = 0; l < 8; ++l) { V.re[k][l] = r[l]; V.im[k][l] = i[l]; }
    }
}

int main()
{
#if defined(__AVX2__)
    const char* isa = "AVX2/FMA build";
#else
    const char* isa = "x86-64 baseline (SSE2) build";
#endif
    std::printf ("# xbench (%s)\n\n", isa);
    const auto presets = makeFactoryPresets();

    // ---- 1. engine
    std::printf ("## Engine: render 5 s after striking N voices (Six Strings preset, poly 8, notes E1..)\n\n");
    std::printf ("| fs | quality | voices | x realtime | %% of one core | us per voice-second |\n|---|---|---|---|---|---|\n");
    for (double fs : { 48000.0, 96000.0 })
        for (auto q : { Quality::eco, Quality::normal, Quality::high })
            for (int nv : { 1, 2, 4, 8 })
            {
                Patch p = presets[7].patch; p.polyVoices = 8; p.quality = q; p.vt.sustainS = 8.0f;
                const double secs = 5.0;
                const double t = best3 ([&]
                {
                    // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
                    auto eHeap = std::make_unique<Engine>(); Engine& e = *eHeap; e.setPatch (p); e.prepare (fs);
                    for (int v = 0; v < nv; ++v) e.noteOn (28 + 5 * v, 0.9f);
                    std::vector<float> l (512), r (512);
                    const long total = (long) (secs * fs);
                    const auto a = Clock::now();
                    for (long i = 0; i < total; i += 512) e.render (l.data(), r.data(), 512);
                    return seconds (a, Clock::now());
                });
                std::printf ("| %.0f | %s | %d | %.1f | %.2f | %.1f |\n", fs, q == Quality::eco ? "Eco" : q == Quality::normal ? "Normal" : "High", nv,
                             secs / t, 100.0 * t / secs, 1e6 * t / secs / nv);
            }

    // ---- 2. worst case
    std::printf ("\n## Worst case: 8 voices x 3 strikes in one block (Six Strings, High, 48 kHz), 64-sample blocks\n\n");
    {
        Patch p = presets[7].patch; p.polyVoices = 8; p.quality = Quality::high;
        std::vector<double> attack, other;
        for (int rep = 0; rep < 20; ++rep)
        {
            // the engine is ~125 kB: heap, never the stack (MSVC does not overlap sibling scopes in main)
            auto eHeap = std::make_unique<Engine>(); Engine& e = *eHeap; e.setPatch (p); e.prepare (48000);
            float l[64], r[64];
            for (int b = 0; b < 750; ++b)
            {
                const bool hit = b % 250 == 0;
                const auto a = Clock::now();
                if (hit) for (int s = 0; s < 3; ++s) for (int v = 0; v < 8; ++v) e.noteOn (28 + 5 * v, 1.0f);
                e.render (l, r, 64);
                (hit ? attack : other).push_back (seconds (a, Clock::now()));
            }
        }
        auto pct = [] (std::vector<double> v, double q) { std::sort (v.begin(), v.end()); return v[(size_t) (q * (double) (v.size() - 1))]; };
        const double budget = 64.0 / 48000.0;
        std::printf ("attack blocks (24 strikes + 64 samples): median %.1f us, 95th pct %.1f us (%.1f %% of the %.0f us budget)\n",
                     1e6 * pct (attack, 0.5), 1e6 * pct (attack, 0.95), 100 * pct (attack, 0.95) / budget, 1e6 * budget);
        std::printf ("sustain blocks (8 voices, up to 3 layers each): median %.1f us, 99th pct %.1f us, max %.1f us (max includes OS scheduling noise)\n",
                     1e6 * pct (other, 0.5), 1e6 * pct (other, 0.99), 1e6 * pct (other, 1.0));
    }

    // ---- 3. kernels
    std::printf ("\n## Modal kernel layouts: ns per mode-sample (8 voice-layers x m modes, 16-sample control blocks)\n\n| modes | scalar | SIMD across modes (production) | SIMD across voices |\n|---|---|---|---|\n");
    for (int m : { 32, 64, 128 })
    {
        std::vector<ModeArrays> layers (8); VoiceLanes V {};
        alignas (32) float cr[kMaxModes], ci[kMaxModes];
        for (int k = 0; k < kMaxModes; ++k)
        {
            const Rotation rt = rotation (decayFromRate (2.0 / 48000.0), kTwoPi * 41.2 * (k + 1) / 48000.0);
            cr[k] = 0.01f; ci[k] = 0.002f;
            for (int v = 0; v < 8; ++v)
            {
                layers[(size_t) v].ar[k] = (float) rt.ar; layers[(size_t) v].ai[k] = (float) rt.ai; layers[(size_t) v].re[k] = 0.1f; layers[(size_t) v].im[k] = 0.0f;
                V.ar[k][v] = (float) rt.ar; V.ai[k][v] = (float) rt.ai; V.re[k][v] = 0.1f; V.im[k][v] = 0.0f; V.cr[k][v] = 0.01f; V.ci[k][v] = 0.002f;
            }
        }
        const long samples = 48000 * 2;
        float out[kControlBlock]; float outV[kControlBlock][8]; volatile float sink = 0;
        auto run = [&] (int which)
        {
            const auto a = Clock::now();
            for (long i = 0; i < samples; i += kControlBlock)
            {
                if (which == 2) { acrossVoicesKernel (V, m, outV, kControlBlock); sink = sink + outV[0][0]; continue; }
                for (auto& L : layers)
                {
                    if (which == 0) scalarKernel (L, cr, ci, m, out, kControlBlock);
                    else modalKernel (L, cr, ci, m, out, kControlBlock);
                    sink = sink + out[0];
                }
                // keep the states bounded: they decay slowly and are re-seeded once per second
                if (i % 48000 == 0) for (auto& L : layers) for (int k = 0; k < m; ++k) L.re[k] = 0.1f;
                if (i % 48000 == 0) for (int k = 0; k < m; ++k) for (int v = 0; v < 8; ++v) V.re[k][v] = 0.1f;
            }
            return seconds (a, Clock::now());
        };
        const double norm = 1e9 / ((double) samples * 8.0 * m);
        std::printf ("| %d | %.3f | %.3f | %.3f |\n", m, best3 ([&] { return run (0); }) * norm, best3 ([&] { return run (1); }) * norm, best3 ([&] { return run (2); }) * norm);
    }
    return 0;
}
