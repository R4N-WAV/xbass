# Gap Analysis — existing X vs. the SCME specification

**Date:** 2026-12-02. Spec references: **R§** = research paper section, **M§** = master prompt section.
Classifications: **VERIFIED** (implemented and verified by a test run this session) · **PARTIAL** · **MISSING** · **INADEQUATE** (implemented but technically inadequate) · **INVESTIGATE**.

A class or function with a similar name was not counted as an implementation. Each row cites the evidence.

## A. Core SCME sound generation

| Requirement | Status | Evidence |
|---|---|---|
| Modal representation `x = Σ A_k(t) cos φ_k(t)` (R§3.1) | **MISSING** | No modal code exists. Sound comes from polyBLEP oscillators (`Engine.cpp` `oscSample`) |
| Modal frequencies `f_k = k f0 √((1+Bk²)/(1+B))` (R§3.2, M§4.1) | **MISSING** | — |
| Complex modal recurrence with damping radius (R§3.4, R§6.4, M§4.2) | **MISSING** | — |
| Frequency-dependent T60 → `r_k = 10^(−3/(fs·T60_k))` (R§3.3, M§4.3) | **MISSING** | — |
| Stability guard `0 ≤ r_k < 1` for any input (R§3.5) | **MISSING** | — |
| Nyquist-aware mode limit (`f_k < 0.45 fs`, smooth attenuation) (R§6.3) | **MISSING** | Existing oscillators clamp the *phase increment* at 0.45 (`std::min(0.45, …)`); that is a different mechanism |
| Phase continuity on pitch change, no state reset (R§3.4) | **PARTIAL** (concept) | Existing oscillators keep phase across glide/bend (xtests 8, 9 pass). Not applicable to modes yet |
| Pluck excitation `E_k = sin(πkp)/(k²p(1−p))` (R§4.3, M§4.4) | **MISSING** | — |
| Pickup weighting `P_k = sin(πkq)` (R§4.4, M§4.4) | **MISSING** | — |
| Velocity mapping `velocity^γ` (R§6.7) | **INADEQUATE** | Fixed linear `0.65 + 0.35·vel` in `Voice::tick`; no curve parameter |
| Harmonic-state controller `h[n]`, `β[n]`, `G_k[n]` (R§6.6, M§4.5) — *the defining subsystem* | **MISSING** | Closest existing feature, texture-amount-by-mod-envelope, is a different mechanism |
| Shared nonlinearity after **modal** summation (R§6.9, M§4.6) | **MISSING** as specified | A shared ADAA drive exists, but after the filter on an oscillator mix (`Voice::tick` drive section). Spec order is modes → nonlinearity → filter |
| First-order ADAA, tanh, stable log-cosh (R§4.6, M§4.7) | **VERIFIED** (building block) | `Adaa1` in `Modules.h`; xtests 7 passes; formula matches R§4.6 exactly |
| ADAA small-Δ second-order expansion `f(m) + f''(m)d²/24` (R§4.6) | **PARTIAL** | Only first-order `f(m)` at `|d|<1e-5` |
| ADAA tested against an oversampled reference (M§4.7) | **MISSING** | Alias measured only as harmonic-to-alias ratio in `xrender` (Eco 32.3 / Std 46.7 / High 54.1 dB *(per docs/)*); no oversampled reference comparison |
| Oversampling 1×/2×/4×, selective (R§4.10) | **PARTIAL** | 1×/2× exist but oversample the *whole voice*, not only the nonlinearity; no 4× |
| TPT SVF LP/BP/HP (R§4.9, M§4.8) | **VERIFIED** (building block) | `Svf`; xtests 6 (stability under random modulation) passes |
| Cutoff smoothing, resonance limits, fs recalculation (M§4.8) | **PARTIAL** | Cutoff smoothed 4 ms; `k ≥ 0.04` bounds resonance; `g` recomputed from fs per sample. No frequency-response unit test |
| Chebyshev waveshaping (R§4.8) | **MISSING** | Experimental in spec; not required |
| Inharmonicity / dispersion | **MISSING** | — |

## B. Output management (M§4.9)

| Requirement | Status | Evidence |
|---|---|---|
| DC management | **VERIFIED** (existing chain) | 8 Hz one-pole high-pass; DC measured 0 on all presets *(per docs/ RENDER_REPORT)* |
| Smooth output level | **VERIFIED** | `outSm` 20 ms |
| Peak protection | **VERIFIED** | soft ceiling; xtests 5: all presets ≤ 1.0 at 44.1/96/192 kHz |
| Mono/stereo | **PARTIAL** | Stereo + mono-fold supported in `processBlock`; no automated mono-bus test |
| No NaN/Inf | **VERIFIED** for existing engine | xtests 5 |
| Silence handling | **VERIFIED** | xtests 10: exact zero when idle |

## C. Voice management and musical behaviour (R§10.3, M§7.4)

| Requirement | Status | Evidence |
|---|---|---|
| Mono / last-note priority / legato / glide | **VERIFIED** | xtests 8, 9 |
| Poly allocation + stealing with fade | **PARTIAL** | Implemented (`findVoiceFor`, `beginStealFade`); no test |
| Retrigger without discontinuity | **VERIFIED** (mono VA) | xtests 9, 13 |
| Sustain pedal | **MISSING** | No CC64 handling (grep) |
| Pitch bend | **PARTIAL** | Implemented; untested |
| Portamento in poly | **MISSING** | Poly note-on passes `glideMs = 0` |
| Bounded execution | **VERIFIED** (by inspection) | Fixed-size arrays; loops bounded by `maxVoices` (8) and stack (16) |

## D. Real-time safety (R§10, M§7)

| Requirement | Status | Evidence |
|---|---|---|
| No allocation in callback | **VERIFIED by inspection** | Engine state is `std::array`; `processBlock` uses a stack scratch. No allocation-tracking test exists → automated proof **MISSING** |
| No blocking locks | **VERIFIED by inspection** | Audio thread uses `SpinLock` try-lock only |
| No I/O / logging in callback | **VERIFIED by inspection** | — |
| Parameter atomics, smoothing in audio thread | **PARTIAL** | Atomics yes; several parameters unsmoothed (audit W9) |
| Preset load off the audio thread | **VERIFIED** | Message-thread load; deferred if called elsewhere (D-017) |
| Denormal strategy | **PARTIAL** | `ScopedNoDenormals` in `processBlock`; engine itself has no flush; never tested under long near-silent recursion |
| Sample-rate change recalculation | **VERIFIED** (existing) | `prepare(fs)`; xtests 1, 5 run at 44.1–192 kHz |
| Variable / zero block sizes | **VERIFIED** | xtests 4; `numSamples == 0` early return |

## E. CPU / SIMD (R§9, M§6)

| Requirement | Status | Evidence |
|---|---|---|
| Scalar reference for SCME | **MISSING** | — |
| float32 audio / double coefficients | **PARTIAL** | Existing engine follows this (double phases/coefficients, float audio) |
| SSE2 / AVX2 backends, CPU detection | **MISSING** | No intrinsics, no flags, no dispatch |
| SoA vs AoS comparison | **MISSING** | — |
| Scalar/SIMD tolerance tests | **MISSING** | — |
| FMA vs non-FMA tests | **MISSING** | — |
| Benchmark matrix (fs × block × voices × modes × NL × backend) | **MISSING** | `docs/TEST_RESULTS.md` lists polyphony CPU as not measured |

## F. Plugin / host (R§14, M§8)

| Requirement | Status | Evidence |
|---|---|---|
| VST3 build | **PARTIAL** (not re-verified this session) | *per docs/*: builds on Linux and Windows CI, validator 47/47 + 537/537. JUCE submodule not initialised in this container |
| State restoration, automation | **PARTIAL** | *per docs/*: `xuitest state` 7/7 |
| FL Studio / Cubase / Reaper | **MISSING (NOT TESTED)** | No host available in container |

## G. Validation (R§13, M§9)

| Requirement | Status | Evidence |
|---|---|---|
| Modal / excitation / harmonic-state / ADAA / filter unit tests | **MISSING** for SCME; filter stability + ADAA small-Δ exist | `tests/xtests.cpp` |
| Spectral tests with documented FFT/window | **PARTIAL** | `RenderUtil.h` has FFT + Hann + harmonic-to-alias |
| Ablation configurations A–G (R§13.7) | **MISSING** | — |
| Level-matched listening procedure | **PARTIAL** | Phase 3 render pack + listening notes exist for the VA engine; user review pending |

## H. Documentation (M§13)

| Document | Status |
|---|---|
| `Documentation/REPOSITORY_AUDIT.md` | done (this stage) |
| `Documentation/GAP_ANALYSIS.md` | done (this file) |
| `Documentation/IMPLEMENTATION_PLAN.md` | done (this stage) |
| `Documentation/DSP_ARCHITECTURE.md`, `VALIDATION.md`, `PERFORMANCE.md`, `CHANGELOG.md` | **MISSING** — started as stages land |

## Summary

The infrastructure around the sound engine (build, CI, plugin lifecycle, state, presets, editor, installer, output stage, filter, ADAA) is real and largely verified. **The SCME sound engine itself — modal bank, excitation, damping, harmonic-state controller and the modes→nonlinearity→filter order — is entirely missing.** That is the central gap, and filling it is new code rather than a modification of the existing oscillators.
