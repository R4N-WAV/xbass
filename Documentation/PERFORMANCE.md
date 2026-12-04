# VANTA — performance

## X 0.4.0: whole-engine callback timings (`tools/xcallback.cpp`)

Xeon @ 2.10 GHz shared VM (4 vCPU), GCC 13.3 `-O3`, x86-64 baseline ISA, one thread, 6 s per case, 0.5 s warm-up
excluded; every `Engine::render()` call timed. Pattern: every 250 ms a chord of N voices (held 200 ms). Full table
(1/4/8 voices x 48/96 kHz x 64/512 blocks): `audio_tests/v0.4.0/callback.csv`; 0.3.1 baseline:
`audio_tests/baseline_0.3.1/callback.csv`. Max values include VM scheduling noise.

| preset (8 voices, 48 kHz, 64-sample blocks) | p50 us | p99 us | p99 % of 1333 us |
|---|---|---|---|
| Clean 808 | 55.6 | 74.7 | 5.6 |
| Sine Sub | 41.4 | 64.4 | 4.8 |
| Warm Saw (ladder) | 83.5 | 112.1 | 8.4 |
| Ladder Growl | 106.0 | 177.4 | 13.3 |
| Hollow Digital | 52.6 | 122.6 | 9.2 |
| Modal Finger (SCME, 2x) | 96.3 | 165.9 | 12.4 |
| Foundation (STRING) | ~250 | ~420 | ~32-47 (VM noise) |

STRING regression check, interleaved runs of a 0.3.1 build (worktree at fc0b8ac) and the 0.4.0 build, identical
flags: p50 medians 248 vs 253 us (ranges 203-252 vs 249-343): no measurable change. At 96 kHz / 64 samples the
string's 8-voice p99 approaches the deadline on this VM (as in 0.3.1); synth sources stay <= 27 %.

---

## X 0.3.0 measurements

Machine: Linux container, Intel Xeon @ 2.30 GHz (4 vCPU, shared VM), GCC 13.3, `-O3`, one thread. Tool: `xbench`
(`tools/xbench.cpp`), best of 3 runs. VM timing noise is visible in single-block maxima; medians and percentiles are
reported where it matters. Reproduce: `./build/tools/xbench` (baseline) and a build with `-DX_AVX2=ON`.

## 1. Engine, sustained notes (x86-64 baseline / SSE2 — the release configuration)

"Six Strings" preset, poly 8, notes from E1 up in fourths, 5 s after the strikes. % = share of one core.

| fs | quality (modes) | 1 voice | 2 voices | 4 voices | 8 voices |
|---|---|---|---|---|---|
| 48 kHz | Eco (48) | 0.44 % | 0.86 % | 1.65 % | 3.07 % |
| 48 kHz | Normal (96) | 0.69 % | 1.36 % | 2.71 % | 4.58 % |
| 48 kHz | High (128, 2× drive) | 0.93 % | 1.83 % | 3.53 % | 5.79 % |
| 96 kHz | Eco | 0.77 % | 1.48 % | 2.85 % | 5.80 % |
| 96 kHz | Normal | 1.17 % | 2.29 % | 4.47 % | 8.30 % |
| 96 kHz | High | 1.67 % | 3.09 % | 6.02 % | 10.69 % |

Mode counts are ceilings: a layer only runs its live modes and modes at or above 0.45 fs are never created, so higher
notes and decayed tails cost less. Before the table-reuse change (mode tables rebuilt every 16 samples) Normal at
48 kHz cost 1.49 % for one voice and 10.85 % for eight; reuse halved it with identical test results.

## 2. Worst case: 8 voices × 3 strikes in the same 64-sample block (High, 48 kHz)

| block type | median | 95th / 99th pct | budget |
|---|---|---|---|
| attack block (24 strikes + render) | 305 µs | 431 µs (95th) = 32 % | 1333 µs |
| sustain block (8 voices, ≤ 3 layers each) | 121 µs | 233 µs (99th) | 1333 µs |

The single largest sustain block in 15 000 was 1.5 ms (> budget): an OS/VM pre-emption, not engine work (the
99th percentile is 233 µs). A real host's audio thread runs at higher priority; this still needs checking in a DAW.

## 3. Modal kernel layouts (spec 13.1–13.3), ns per mode-sample

8 voice-layers × m modes, 16-sample control blocks.

| modes | scalar (vectorisation off) | SIMD across modes (production) | SIMD across voices (`state[mode][voice]`) |
|---|---|---|---|
| SSE2 build, 32 | 1.736 | 0.554 | 0.604 |
| SSE2 build, 64 | 1.190 | 0.450 | 0.555 |
| SSE2 build, 128 | 1.148 | 0.431 | 0.459 |
| AVX2/FMA build, 32 | 1.318 | 0.343 | 0.304 |
| AVX2/FMA build, 64 | 1.320 | 0.290 | 0.304 |
| AVX2/FMA build, 128 | 1.259 | 0.320 | 0.310 |

**Decision:** SIMD across modes. It is 2.7× faster than scalar, equal to or faster than across-voices in the
baseline build, works for one voice (the common mono bass case, where across-voices would leave 7 of 8 lanes empty),
and keeps each voice's layers independent (different live-mode counts, per-layer coefficients). Hybrid dispatch by
voice count was not implemented: the measured gap does not justify a second kernel.

**AVX2:** the kernel alone is ~30 % faster, but the whole engine measured **~15 % slower** in the AVX2 build
(Normal, 1 voice: 0.83 % vs 0.70 %; 8 voices 5.27 % vs 4.59 %, repeated twice). Release builds therefore stay at the
x86-64 baseline (no runtime dispatch). SSE2 and AVX2 builds render **bit-identical** output (32/32 render-pack files),
because contraction is disabled (`-ffp-contract=off`, MSVC `/fp:precise`) and the kernel's summation order is fixed.

## 4. Not measured

- Windows/MSVC timings beyond one informational CI run (shared runner: Normal 0.86 % for 1 voice, 5.52 % for 8 voices at 48 kHz).
- CPU inside a DAW (FL Studio, Reaper, Cubase), including at small host buffers.
- ARM/Apple Silicon.
