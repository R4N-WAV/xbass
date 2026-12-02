# DSP Architecture — as implemented

This file describes **what exists in code**, not the proposal. The proposal is `spec/X_DSP_Engine_Research_Paper_and_Architecture.md` (R§). Deviations and interpretations are numbered P1–P16 in `IMPLEMENTATION_PLAN.md`.

| SCME subsystem | Status |
|---|---|
| Modal bank | **Implemented, tested** — `Source/Engine/ModalBank.{h,cpp}` |
| Excitation (pluck, pickup, velocity) | **Implemented, tested** — `ModalExcitation.h` |
| Harmonic-state controller | **Implemented, tested** — `HarmonicState.h` |
| Shared nonlinearity + ADAA on the modal sum | **Implemented, tested** — `ScmeVoice.cpp` (reuses `Adaa1`) |
| TPT filter, envelope, output (SCME voice) | **Implemented, tested** — `ScmeVoice.{h,cpp}` (reuses `Svf`, `Adsr`) |
| Voice management (both engines) | **Implemented, tested** — `Engine.{h,cpp}` |
| Plugin integration | **Implemented (Option A), validated** — `g_engine` + `sc_*` parameters |
| SIMD backends | **NOT STARTED** (Stage 7) |

X 0.2.0 has two engines. **Classic** is the earlier VA engine (`docs/ARCHITECTURE.md`), unchanged and bit-identical. **SCME** is described below. New instances start on SCME; projects saved before 0.2.0 load on Classic.

## Signal flow (SCME, per voice)

```
note-on ─► ModalExcitation: A_k = unit-energy(E_k(p) · P_k(q)) · velocity^γ, phase −π/2, ADDED to the state
             │
             ▼
        ModalBank: z_k ← z_k + a_k z_k   (f_k stiff-string law, T60_k damping law, Nyquist fade)
             ▲                                  │  Σ_k min(g_k, cap_k) · Re z_k
HarmonicState: h ← h·e^{−N/(fs τ)} each control block (N = 16)
  tilt = body + h · (attack_eff − body)  [dB/oct];  attack_eff = body + (attack − body)(1 − vb(1 − vel))
  G_k = 10^((tilt · log2 k + parity_k)/20)  ─► bank, geometric ramp over the block, +24 dB cap per sample
                                                │
                                                ▼
             × 0.35 × level ─► tanh(drive · x) with 1st-order ADAA (Quality ≥ Standard) × 1/√drive
                                                ▼
             TPT SVF (LP / BP / HP; cutoff + key track, smoothed; g interpolated per sample)
                                                ▼
             × amp envelope (attack, sustain = 1, release) × steal fade ─► voice sum (mono to L and R)
                                                ▼
     shared with Classic: 2× halfband (High) or 16-sample delay ─► 8 Hz DC blocker ─► output gain ─► soft ceiling
```

**Control rate.** Every 16 samples *counted from note-on* (so independent of host block size — tested bit-identical for blocks 1…1024) the voice updates glide/bend pitch, the modal configuration (only if changed), 20 ms one-pole smoothing of tilts, odd/even, drive, cutoff and level, and the harmonic-state weights. Drive, make-up gain, level and filter `g` are linearly interpolated per sample.

**Decay vs release.** Modal damping alone shapes a held note (sustain is 1). Note-off starts the release envelope (−40 dB at the release time). One-shot mode ignores note-off and lets the modes ring out. When the release ends or the bank falls below −150 dBFS, the voice is free.

**Voice management (shared code, templated over the voice type).** Mono last-note priority with a 16-note stack, legato glide (no re-excitation: the modes slide), poly 1–8 with oldest-voice steal and a 4 ms fade, CC64 sustain pedal. SCME only: poly portamento (glide mode Always) and the held note's own velocity when mono returns to it. Switching engine releases the old engine's notes; new notes go to the selected engine.

## SCME host parameters (state version 2; IDs permanent)

| ID | Name | Range | Default | Maps to |
|---|---|---|---|---|
| `g_engine` | Engine | Classic / SCME | SCME | engine selection |
| `sc_modes` | Modal Modes | 8–32 | 24 | `numModes` |
| `sc_inharm` | Inharmonicity | 0–5 ×10⁻⁴ | 0 | B |
| `sc_t60`, `sc_t60min` | Ring Time, Min Ring Time | 0.08–8 s, 0.04–4 s | 2.5, 0.15 | T60 base, floor |
| `sc_damp`, `sc_dcurve` | Damping Spread, Curve | 0–4, 0.5–3 | 0.6, 1.2 | d, p |
| `sc_pluck`, `sc_pickup` | Pluck, Pickup Position | 5–50 %, 2–35 % | 20, 12 | p, q |
| `sc_vcurve`, `sc_vbright` | Velocity Curve, Brightness | 0.5–3, 0–100 % | 1.4, 50 | γ, vb |
| `sc_atilt`, `sc_btilt` | Attack Tilt, Body Tilt | −12…+18, −18…+12 dB/oct | +6, −6 | harmonic state |
| `sc_oddeven` | Odd/Even Balance | ±12 dB | 0 | parity (P13) |
| `sc_trans` | Transient Time | 2–250 ms | 40 | τ_h |
| `sc_sat`, `sc_drive` | Saturation, Modal Drive | on/off, 0–24 dB | on, 6 | nonlinearity |
| `sc_ftype`, `sc_cutoff`, `sc_res`, `sc_key` | Modal Filter | LP/BP/HP, 20 Hz–20 kHz, 0–100 %, 0–100 % | LP, 12 kHz, 0, 0 | SVF |
| `sc_attack`, `sc_release`, `sc_level` | Modal Attack, Release, Level | 0.5–100 ms, 5–5000 ms, −24…+12 dB | 1, 250, 0 | envelope, level |

Shared with Classic: voice mode/poly/legato/glide/bend/one-shot, output, quality, macros. SCME macro targets: attack tilt, body tilt, ring-time scale, drive, pluck, cutoff.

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
