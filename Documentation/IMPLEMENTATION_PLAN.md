# Implementation Plan — SCME engine for X

**Date:** 2026-12-02 · **Inputs:** `REPOSITORY_AUDIT.md`, `GAP_ANALYSIS.md`, the two documents in `Documentation/spec/`.

## 1. Integration strategy — **needs user approval (major decision)**

The existing engine is a working, tested VA/subtractive instrument with 8 presets and saved-project state that depends on its 70 parameter IDs. SCME is a different sound generator. Three ways to bring SCME in:

| Option | What it means | Pros | Cons |
|---|---|---|---|
| **A. SCME as a second engine, selectable (recommended)** | New `ScmeVoice` beside the existing `Voice`. A new parameter `g_engine` (Classic / SCME) picks which voice type renders. Voice management, output stage, latency scheme, parameters, state and editor are shared | Non-destructive: old projects and presets keep sounding identical; ablation and A/B against the old engine come for free; incremental | Two engines to maintain; parameter count grows (~20 new IDs) |
| B. Replace the VA engine with SCME | Delete oscillators/texture/sub, repurpose the voice | One engine, smaller code | **Destructive**: breaks all 8 presets and every saved project; loses a working, tested engine before SCME has proven itself in listening tests (R§16.5 warns SCME may sound generic) |
| C. Hybrid: SCME modal bank as a new *source* inside the existing voice | Modal bank replaces/joins Osc A, then the existing filter→drive chain | Smallest change | Contradicts the spec's signal order (modes → **shared nonlinearity** → filter, R§6.2) and the master prompt's "do not reduce to oscillator + filter + distortion" |

**Decision (user, 2026-12-02): Option A — implemented.** (Recommendation was A.) State compatibility rule: `stateVersion` goes 1 → 2. A state with `stateVersion < 2` (all existing projects) loads with `g_engine = Classic`; new instances default to SCME. Nothing existing changes sound.

**Until approved, only non-destructive work proceeds:** Stages 1–5 build and test the SCME DSP as standalone engine classes in `xengine`, not wired into the plugin. Wiring (Stage 8) waits for the decision.

## 2. Spec interpretations and proposed deviations

None of these change SCME's mathematics silently. Items marked **approval** affect the central architecture (M§14); the others are implementation details, documented here per the deviation policy.

| # | Spec text | Problem / gap | Proposal | Status |
|---|---|---|---|---|
| P1 | `G_k[n] = exp(β[n]·log k)` and the dB form `tilt_db_per_octave·log2 k` (R§6.6) | Two forms given | They are the same law: `G_k = k^β` with `β = tilt_dB/oct ÷ 20·log10(2) = tilt/6.0206`. Use the dB parameter (meaningful units, R§6.6 "IMPORTANT"), evaluate as `k^β`. `G_1 = 1`, so **the fundamental's level is invariant under tilt** — this is the normalisation reference | implementation detail |
| P2 | "properly normalised and bounded gain model" (R§6.6) | Attack tilt +18 dB/oct on mode 32 = +90 dB before excitation; even with the 1/k² pluck (−12 dB/oct) that is +30 dB on mode 32 | Two candidate bounds, to be **measured** in Stage 3: (a) per-mode cap `G_k ≤ +24 dB`; (b) energy normalisation so `Σ(A_k G_k)²` equals its value at tilt 0. (b) changes the fundamental level during the attack, (a) doesn't. Default (a); (b) tested as an alternative | **approval** after Stage 3 measurements |
| P3 | `G_k[n]` must not cost log/exp per mode per sample (R§8.2) | `h[n]` is exponential, so `k^{β[n]}` is not a cheap recurrence | Evaluate `G_k` at a fixed internal **control rate of 16 samples** (0.33 ms at 48 kHz), linearly interpolated per sample. Error bound documented and tested against per-sample evaluation. Fixed internal block keeps the existing block-size-invariance guarantee | implementation detail |
| P4 | `tau_k = tau_0/(1+d(k−1)^p)` plus parameters "BASE T60" and "MINIMUM T60" (R§3.3, R§7) | Formula and parameter list don't name the same quantities | `T60_k = max(T60_min, T60_base / (1 + d·(k−1)^p))`. Parameters: base T60, min T60, damping differentiation `d` (0–4), curve `p` (0.5–3) | implementation detail |
| P5 | "frequency-dependent decay" (R§3.3) | The formula is in mode **index**, so mode 4 decays the same on E1 and on G3 | Implement as specified (index). Flag as an experimental hypothesis: a frequency-based variant `(f_k/f_ref)` may track a real string better. Tested only if listening says it matters | flagged, not changed |
| P6 | `A_k = E_k·P_k·velocity_gain`, initial phase "consistent", "not random" (R§6.5) | Cosine phase (`real = A_k`) starts every mode at its peak → a step at note-on (click). A magnetic pickup senses string **velocity**, which for a displacement pluck starts at zero and scales with `ω_k` | Default phase `φ = −π/2` (every mode starts at zero → click-free onset). Keep `E_k·P_k` exactly as specified. A "velocity pickup" factor `×k` is offered as a Stage 2 experiment only, not a default | **approval** for the extra `×k` option; phase choice is an implementation detail tested in Stage 2 |
| P7 | Retrigger "no discontinuities" (M§4.5) | Overwriting the state of a ringing mode is a discontinuity | On retrigger, **add** the new excitation to the existing complex state (the string is struck again while ringing). With the `−π/2` phase the added component starts at zero, so output stays continuous | implementation detail |
| P8 | Denormals: "do not use arbitrary thresholds" (R§9.9) | Decaying recurrences reach denormals (T60 = 40 ms hits float's normal minimum in ≈ 0.5 s) | Per control block, if every mode's `|z|²` < 1e-15 (≈ −150 dBFS, below the 24-bit noise floor of −144 dB) zero the state and mark the bank silent. Justified by the 24-bit floor; tested | implementation detail |
| P9 | Mode count "should be frequency dependent" (R§16.3) | — | At excitation, modes with `f_k ≥ 0.45 fs` are not excited and not computed; the active count is fixed for the note so cost stays bounded. Modes between 0.40 fs and 0.45 fs get a raised-cosine fade, re-evaluated when pitch moves (bend) | implementation detail |
| P11 | Recurrence `z' = r e^{jω} z` with float coefficients `r cos ω`, `r sin ω` (R§6.4) | Measured in Stage 1: rounding `r cos ω` and `r sin ω` separately perturbs the realised radius by ~6e-8 per sample. At T60 = 8 s (1 − r = 1.8e-5) that is up to 0.15 % T60 error **that changes with frequency**, so a pitch sweep changed the modal energy by 9.5e-4 and a 10 s render drifted to −73 dB vs a long-double reference (both failed their tests) | Evaluate the same product as `z' = z + a·z`, `a = r e^{jω} − 1` (computed in double without cancellation, stored in float). Algebraically identical; +2 adds per mode-sample. Result: sweep energy error 1.6e-5, drift −95 dB, T60 error ≤ 0.05 %. Above ~8 kHz both forms are similar (≤ 0.2 %) | implemented, measured (VALIDATION.md) |
| P12 | `A_k = E_k P_k velocity_gain` (R§6.5) — absolute level unspecified | The raw product's energy swings by >20 dB with p and q | Scale `E_k P_k` to unit energy, so pluck/pickup change timbre, not loudness; signs kept | implemented, tested (xscme 12–13) |
| P13 | `parity_db·parity(k)` with parity ±1 (R§6.6) | Applied literally it moves the fundamental | b > 0 lowers even modes by b dB; b < 0 lowers odd modes above k = 1; the fundamental never moves | implemented, tested (xscme 20) |
| P14 | Selective oversampling around the nonlinearity only (R§4.10, §9.10) | Would add a second halfband pair per voice and change the reported 16-sample latency | Kept the existing quality modes: Eco = plain tanh, Standard = ADAA, High = whole SCME voice at 2× (same constant latency). Selective per-voice oversampling deferred to Stage 7 with benchmarks | deviation, measured (xscme 24) |
| P15 | Second-order ADAA small-Δ term `f''(m)d²/24` (R§4.6) | Its size (≤ 3e-12) is below the float output's resolution | Kept the first-order midpoint; shown equal to the exact mean within half a float ulp | measured (xscme 23) |
| P16 | Classic engine behaviour on upgrade | Option A promise: old projects sound identical | Poly portamento and held-note velocity on mono note return apply to SCME only; Classic proven bit-identical on 32 golden renders. Exception: the sustain pedal (CC64) now works on both engines — it was simply ignored before | implemented |
| P10 | Doc paths `Documentation/…` (M§2) | Repo already uses `docs/` | Follow the master prompt: new docs in `Documentation/`; `docs/` keeps the earlier history; README points to both | implementation detail |

## 3. What is retained, modified, added

**Retained unchanged:** build system, CI, installer, editor, AnalysisTap, existing VA voice and its 8 presets, all 70 parameter IDs, latency scheme (16 samples), DC blocker, safety ceiling.
**Modified (non-destructively):** `Adaa1` (add second-order small-Δ branch, Stage 4), `HalfbandDecimator` (remove per-tap modulo, Stage 7, must stay bit-compatible within tolerance), `Engine` voice dispatch (Stage 8, after approval), parameter table (new IDs only), `stateVersion` 2 migration.
**Added:** `ModalBank`, `ModalExcitation`, `HarmonicState`, `ScmeVoice`, sustain pedal, poly portamento, SIMD backends + dispatch, benchmark harness, SCME tests, ablation renders, the four remaining docs.
**Potentially destructive:** only option B above (not proposed) and the `stateVersion` migration (tested by round-tripping a v1 state).

## 4. Stages

Each stage: compile, run all tests (old 28 + new), document, commit. No stage starts while a previous stage's test fails.

| Stage | Content | Depends on | Correctness tests | Exit |
|---|---|---|---|---|
| **0** Audit | three docs | — | — | **done** |
| **1** Modal foundation | `ModalBank`: frequency law, T60→radius, complex recurrence (SoA, float32 state, double coefficients), frequency update without state reset, Nyquist fade, silence flush | 0 | frequency vs independent calc; measured pitch; measured T60 vs target; radius < 1 under garbage input; phase continuity under sweeps; no energy above 0.45 fs; float vs double long-run drift; flush | **done** — 19/19 (`xscme_tests`) |
| **2** Excitation | `ModalExcitation`: pluck `E_k`, pickup `P_k`, safe limits, `velocity^γ`, phase convention, additive retrigger | 1 | spectrum vs analytic `E_k P_k`; node cancellation; boundary limits; onset click; retrigger continuity | **done** (xscme 12–17) |
| **3** Harmonic state | `HarmonicState`: `h[n]`, `β[n]`, `G_k`, bounds (P2), control-rate interpolation (P3), smoothing | 2 | `h` decay vs analytic; attack vs body spectra; centroid trajectory monotonic; gain bounds; control-rate error; retrigger | **done** (xscme 18–22; centroid ratio 2.3 vs 1.0 ablated) |
| **4** Nonlinearity | modes → `tanh(drive·x)` ADAA (reuse `Adaa1`) → optional 2× path; second-order small-Δ | 3 | curve, small/large inputs, antiderivative check, alias vs 8× oversampled reference | **done** (xscme 23–24) |
| **5** Output | `ScmeVoice` complete: TPT filter, amp/release envelope, DC, gain | 4 | filter frequency response; release behaviour; full-chain finite/bounded; DC | **done** (xscme 25–28) |
| **6** Voices | poly/mono/legato for SCME voice, sustain pedal, poly portamento, pitch bend | 5 | steal fade, pedal hold/release, bend continuity, repeated notes | **done** (xscme 29–33) |
| **7** SIMD | SSE2 + AVX2 modal kernels, runtime dispatch, SoA vs AoS, benchmark harness | 6 | scalar/SIMD max-abs + RMS + drift tolerances; FMA vs non-FMA | measured speedups, else not kept |
| **8** Plugin | `g_engine`, SCME parameters (new IDs), state v2 migration, detail page group | 6 + **approval of §1** | validator, state round-trip incl. v1 → v2, automation | **done** — validator 47/47 + 537/537, state 12/12 incl. v1→v2 |
| **9** Hosts | FL Studio, Cubase, Reaper checklists | 8 + user's machine | user-run | all available hosts pass |
| **10** UI + presets | mockups ≥ 2, user selects, implement; SCME presets | 9 | — | approved UI |
| **11** Final | full suite, benchmarks, listening/ablation A–G | all | — | acceptance criteria met or listed as incomplete |

## 5. Benchmarks (Stage 7, `xbench`)

Matrix from R§12.2 / M§10: fs {44.1, 48, 88.2, 96, 192} kHz × block {16…512} × voices {1…64} × modes {8, 16, 24, 32} × NL {off, ADAA, 2×, 4×} × backend {scalar, SSE2, AVX2}. Report mean, max, p95, p99 per block, % of block deadline, deadline misses. Release builds; CPU, OS, compiler and flags recorded. Anything not run is written **NOT TESTED**. Measurements from this cloud container are labelled as such; they do not represent the user's i5-11600K.

## 6. What can only be done with the user

- Approve §1 (integration) and P2/P6 (after Stage 3/2 measurements).
- Listening tests and ablation judgements (I cannot hear audio here).
- FL Studio / Cubase / Reaper host tests.
- UI mockup selection; JUCE licence choice (D-001).
