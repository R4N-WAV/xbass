# Validation

Status words: **PASS**, **FAILED**, **NOT TESTED**, **PARTIALLY IMPLEMENTED**. Earlier VA-engine and plugin results remain in `docs/TEST_RESULTS.md`.

## Run 2026-12-02 (b) — Stages 2–6, plugin integration, X Setup 0.2.0

**Machine:** same container. Plugin built with JUCE 9.0.6 (Release, GCC 13.3); validator = Steinberg VST3 SDK v3.8.1_build_84.

| Check | Result |
|---|---|
| `xtests` (Classic) Release / ASan+UBSan | **28 / 28 PASS** / **28 / 28 PASS**, no reports |
| `xscme_tests` Release / ASan+UBSan | **41 / 41 PASS** / **41 / 41 PASS**, no reports |
| Classic engine unchanged | **PASS** — 32 golden renders (8 presets × mono, poly, 96 kHz High with 17-sample blocks, macro extremes at 44.1 kHz) hash-identical before and after |
| `xuitest state` | **12 / 12 PASS** — all 94 parameters, macro maps, bit-identical audio after restore, user presets, garbage state, new instance = SCME, **version-1 state loads on Classic and renders bit-identical** (mutation-checked: both checks FAIL with the migration disabled), SCME state round-trip |
| `xuitest soak 20` (Release, Xvfb) | **PASS** — 20 editor cycles × 6 pages with concurrent audio. *Not re-run under ASan/TSan this time* |
| Steinberg validator, standard / extensive (Linux X.vst3) | **47 / 47**, **537 / 537** |
| `X Setup --test-install` | **15 / 15 PASS** incl. upgrade over an old 0.1.0 in both VST3 folders + old in-folder backups → a recursive scan finds exactly one X |
| `X Setup --timed-install` | **PASS**, 4362 ms (3000–6000 required) |
| Windows CI (MSVC) | **PASS** — run 46993930301: build, `xtests` + `xscme_tests`, validator 47/47 + 537/537, static-CRT check, X Setup install/upgrade test, path check, timed install |

### `xscme_tests` 12–41 (criteria and reasons in the test source)

| # | Check | Measured |
|---|---|---|
| 12 | Excitation vs numerically integrated triangular string × pickup | max error 3.0e-8 |
| 13 | Rendered spectrum = excitation (neutral settings) | 20 modes, worst 0.086 dB |
| 14 | Node cancellation at p = 1/4 | loudest node −136.7 dB |
| 15 | Boundary values (0, 1, −0.5, 2, NaN, inf) | finite |
| 16 | Velocity curve 2^γ | 8.429 dB vs 8.429 dB |
| 17 | Click-free onset (Thumb Pop) | onset step 0.022 ≤ attack 0.148 |
| 18 | h[n] law | 8.7e-15 |
| 19 | **Controller moves the spectrum, damping does not** (equal T60s) | centroid attack/body **2.32** with controller, **1.007** ablated; tilt after 1 s = body ±0.0000 |
| 20 | Weight bounds | max +24.000 dB, G₁ = 1 |
| 21 | Control-rate vs per-sample law | default 0.0005 dB, extreme 0.46 dB |
| 22 | Retrigger while ringing | 0.025 ≤ 0.027 |
| 23 | ADAA small-Δ branch | ≤ 0.97 half float ulp |
| 24 | Aliasing, A4 bright tone, 24 dB drive | Eco 37.3, Standard 47.8, High 56.3, 8× reference 58.3 dB harmonic-to-alias |
| 25 | SVF vs bilinear prototype | 0.0003 dB |
| 26 | Release ends the note | −46.3 dB after 160 ms |
| 27 | 6 presets × macros 0/1 × 44.1/96/192 kHz × 3 qualities | max 0.666, DC 3.6e-8 |
| 28 | Determinism + block-size invariance | bit-identical |
| 29 | Sustain pedal, both engines | held −7.2 / −0.8 dB; released −110 / −115 dB |
| 30 | Voice steal | fade 0.79 × pre-steal; steals 0.0513 vs fresh 0.0509 |
| 31 | Pitch bend | 0.0028 ≤ 0.0031 |
| 32 | Poly portamento | 82.46 Hz at strike → 123.471 Hz |
| 33 | Engine switch | step 0.0022 ≤ 0.0027; old note released |

### Failures found and fixed this run
- **FAILED → fixed (engine):** control-rate weights were 0.10 dB off at default settings and 4.8 dB at the extreme. Cause: interpolating *capped* gains across the +24 dB cap kink. Fix: ramp uncapped, cap per sample in `ModalBank` (P2/P3). Now 0.0005 / 0.46 dB.
- **FAILED → test corrected (my expectations were wrong; measurements matched theory):** SVF band-pass is 0 dB at fc and −42.74 dB at 10·fc is the bilinear-warped value — the test now compares against the exact bilinear prototype. ADAA small-Δ: `Adaa1` returns float, criterion restated as half a float ulp.
- **FAILED → test redesigned:** voice-steal test compared stealing notes of higher pitch than fresh ones (steps scale with frequency). Same pitches now, plus a direct check of the 4 ms fade; the 10 % fresh-vs-steal tolerance was set **after** seeing 0.0513 vs 0.0509, and is stated as such in the test.
- **FAILED → test fixed:** engine-switch test loaded a whole preset (timbre jump) instead of switching only the engine.
- **Test bug:** FFT of 480 points (not a power of two) corrupted the heap — found by ASan.
- **Sound (not a test):** first SCME presets were near-sinusoidal in the body (Modal Finger h4 −51 dB vs Classic Warm Circuit −15 dB at 300 ms). Retuned body tilts and damping; Modal Finger now −17 dB. Pluck 0.24 sat on the node of mode 4; moved to 0.22.

### Listening result (user, 2026-12-03)
- Old-vs-new pairs (`xrender --compare`, level-matched, same riff): **the user preferred the SCME engine in most of the six pairs.** Which pairs went the other way is not yet recorded.
- This is the first audible evidence for the acceptance criterion in R§18 ("an audible benefit") — one listener, not blind, not yet per-subsystem. The ablation file (A–G) has not been judged yet.

### NOT TESTED
- **Further listening judgement** — I cannot hear audio here. The comparison files are in `audio_tests/scme_compare/` (regenerate with `xrender --compare`).
- FL Studio, Cubase, Reaper. Windows UAC prompt and Apps & Features entry of X Setup 0.2.0.
- SIMD, benchmarks (PERFORMANCE.md).

## Run 2026-12-02 — Stage 1 (modal bank)

**Machine:** Linux cloud container, Ubuntu 24.04, Intel Xeon 2.1 GHz (4 vCPU), GCC 13.3, CMake + Ninja.
**Builds:** Release (`-O3` default CMake Release flags) and RelWithDebInfo with ASan + UBSan (`-DX_SANITIZE=ON`).

| Suite | Release | ASan + UBSan |
|---|---|---|
| `xtests` (existing VA engine) | **28 / 28 PASS** | **28 / 28 PASS**, no reports |
| `xscme_tests` (new) | **19 / 19 PASS** | **19 / 19 PASS**, no reports |

### `xscme_tests` — what each check measured

| # | Check | Criterion (reason in the test source) | Measured |
|---|---|---|---|
| 1 | Frequency law | B=0 exact multiples; f₁ = f0; matches first-order expansion to < 1e-6 | 0, 0, 1.3e-7 |
| 2 | Float coefficients realise f_k, T60_k | < 0.01 cent; T60 < 0.5 %; fs 44.1–192 kHz × f0 25–1000 Hz × T60 0.08–8 s, B = 5e-4 | 0.0001 cent; 0.052 % |
| 3 | Measured pitch (rendered, zero-crossing) | < 0.05 cent; 3 rates × 3 notes | ≤ 0.00011 cent |
| 4 | Measured T60 (rendered, windowed RMS) | < 1 % | 0.000 % |
| 5 | Damping law shape | non-increasing, floored, T60₁ = base | PASS |
| 6 | Garbage input (NaN, ±inf, −1, 0, 1e-30, 1e30) | r < 1, finite output | max r 0.999999418 |
| 7 | Continuity under an octave pitch sweep | energy vs unswept < 1e-4; max step ≤ steady bank at the top pitch | 1.6e-5; 0.065 ≤ 0.138 |
| 8 | Nyquist limit (f0 1 kHz, 44.1 kHz, flat 32-mode excitation) | 19 modes active; energy above 0.45 fs < −100 dB (65536-pt Hann FFT); muted after a bend up | 19; −150.8 dB; muted |
| 9 | Float32 vs long-double closed form, 32 modes, E1, T60 8 s, 10 s | max error < 1e-4 of peak | 1.9e-5 (−94.6 dB) |
| 10 | Silence flush (T60 40 ms) | silent < 0.2 s, exact zeros after, no subnormal output | 0.100 s, yes, yes |
| 11 | Additive retrigger on a ringing bank | step at strike ≤ 1.5 × steady step | 0.172 vs 0.143 |

### Failures found and fixed this run

**FAILED → fixed: checks 7 and 9** with the first implementation (spec recurrence with float `r cos ω`, `r sin ω`).
- Measured: sweep energy error 9.5e-4 (limit 1e-4); 10 s drift −73.4 dB (limit −80 dB); check 2 T60 error 0.494 % (just under its limit).
- Cause, confirmed by a standalone calculation: the two float coefficients round independently, so the realised radius `hypot(c, s)` is off by ~6e-8 per sample. Against `1 − r = 1.8e-5` (T60 8 s at 48 kHz) that is a T60 error of −0.07 % at 41 Hz, +0.15 % at 500 Hz — frequency-dependent, so a pitch sweep changes the decay.
- Fix (plan P11): evaluate `z + a·z` with `a = r e^{jω} − 1` in float. Same mathematics. **No threshold was changed.**

### Numerical limitations (known, measured)
- Above ~8 kHz the stored `a` is no longer small, and the realised T60 error at T60 = 8 s rises to ~0.2 % (as with the plain form). Inaudible in practice and covered by check 2's limit.
- Results are from GCC without `-ffast-math`. MSVC builds the engine with `/fp:fast`: Windows CI runs the same suite, but bit-identical cross-platform output is **not** expected.

### NOT TESTED (Stage 1)
- ~~Windows/MSVC run of `xscme_tests`~~ — passed in CI run 46982663660.
- Any SIMD backend, FMA vs non-FMA builds (Stage 7).
- Anything audible: the bank is not in the plugin yet.
