# Validation

Status words: **PASS**, **FAILED**, **NOT TESTED**, **PARTIALLY IMPLEMENTED**. Earlier VA-engine and plugin results remain in `docs/TEST_RESULTS.md`.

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
- Windows/MSVC run of `xscme_tests` — wired into CI; result pending the next CI run.
- Any SIMD backend, FMA vs non-FMA builds (Stage 7).
- Anything audible: the bank is not in the plugin yet.
