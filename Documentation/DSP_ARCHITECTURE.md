# DSP Architecture — as implemented

This file describes **what exists in code**, not the proposal. The proposal is `spec/X_DSP_Engine_Research_Paper_and_Architecture.md` (R§). Deviations and interpretations are numbered P1–P11 in `IMPLEMENTATION_PLAN.md`.

| SCME subsystem | Status |
|---|---|
| Modal bank | **Implemented (Stage 1), unit-tested** — `Source/Engine/ModalBank.{h,cpp}` |
| Excitation (pluck, pickup, velocity) | not started (Stage 2) |
| Harmonic-state controller | not started (Stage 3) |
| Shared nonlinearity + ADAA on the modal sum | not started (Stage 4); `Adaa1` exists from the VA engine |
| TPT filter, envelope, output (SCME voice) | not started (Stage 5); `Svf`, `Adsr`, output chain exist from the VA engine |
| Plugin integration | not started; awaiting the integration decision (plan §1) |

The plugin currently ships the earlier VA engine (`docs/ARCHITECTURE.md`), unchanged.

## ModalBank

**Role:** one note's set of independently damped complex oscillators and their weighted sum.

**Inputs:** sample rate (`prepare`), `ModalConfig` (`setConfig`), fundamental in Hz (`setFundamental`), excitation amplitudes and phases (`excite`), per-mode weights (`setWeights`).
**Output:** `render(out, n)` adds `n` samples of `Σ_k g_k · Re z_k` into `out`.
**State:** per mode `z_k = re_k + j·im_k` (float32), current gain `g_k` and its per-sample increment; the active mode count.

**Equations**

| Quantity | Formula | Precision |
|---|---|---|
| Mode frequency | `f_k = k f0 √((1 + B k²)/(1 + B))` (R§3.2) | double |
| Mode decay time | `T60_k = max(T60_min, T60_base / (1 + d (k−1)^p))` (R§3.3, P4) | double |
| Decay per sample | `δ_k = 1 − r_k = −expm1(−3 ln10 / (fs · T60_k))`, floored at 1e-9 so `r_k < 1` (R§3.3, R§3.5) | double |
| Rotation | `ω_k = 2π f_k / fs`, `γ_k = 1 − cos ω_k = 2 sin²(ω_k/2)` | double |
| Stored coefficients | `a_k = r_k e^{jω_k} − 1`: `ar = −(δ+γ) + δγ`, `ai = (1−δ) sin ω` | float |
| Recurrence | `z_k ← z_k + a_k z_k` ≡ `z_k ← r_k e^{jω_k} z_k` (R§6.4; P11 form) | float |
| Output | `y[n] = Σ_k g_k[n] · Re z_k[n+1]` — the spec's `real_next` | float |
| Nyquist gain | 1 for `f_k ≤ 0.40 fs`; `½(1 + cos(π (f_k/fs − 0.40)/0.05))` up to 0.45 fs; 0 above (R§6.3, P9) | double → float |
| Gain target | `nyquistGain_k × weight_k`, reached by a linear ramp over each `render` call | float |

**Parameter ranges (sanitised on input):** modes 1–32; B 0–0.01; T60 base and min 0.001–60 s; d 0–100; p 0.1–4. NaN/inf fall back to defaults. Research ranges (R§7) sit inside these.

**Behavioural rules**
- `setFundamental` and `setConfig` rewrite coefficients only; the complex state is never reset, so phase and amplitude stay continuous through pitch bends and parameter changes.
- `excite` **adds** `A_k(cos φ_k, sin φ_k)` to the state (P7). Modes at or above 0.45 fs and beyond `numModes` are not excited, and are never computed: cost per sample is bounded by `activeModes() ≤ 32`. Newly started modes jump straight to their target gain, so the attack is not reshaped by a gain ramp.
- Silence: after each `render`, if every `|z_k|²` < 1e-15 (≈ −150 dBFS, below the 24-bit floor) the state is zeroed and the bank reports silent (P8). This removes denormal recursion independently of the host's FTZ setting.
- Real-time: fixed-size `std::array` storage, no allocation, no locks, no I/O.

**Memory layout:** structure of arrays (`re`, `im`, `ar`, `ai`, `g`, `gInc`, …, 32 floats each, 32-byte aligned). AoS has not been benchmarked yet (Stage 7).

**Loop order:** samples outer, modes inner, with a scalar accumulator — the scalar reference. SIMD is Stage 7.
