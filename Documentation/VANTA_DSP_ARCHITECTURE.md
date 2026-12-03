# VANTA — DSP architecture (as implemented)

> VANTA is an original state-evolving modal synthesis engine for expressive, production-ready bass sound.

VANTA is the single synthesis engine of X. It is a *physically informed* model of a plucked electric-bass string, its
excitation and its magnetic pickup — not a complete physical simulation. Every law below is implemented in
`Source/Engine/VantaModel.h` as a pure function and checked by `tests/vanta_tests.cpp` (section numbers refer to
`Documentation/spec/VANTA_DSP_Specification.md`).

The previous engines (the VA/subtractive "Classic" voice and the SCME modal voice) are **removed** — no selector, no
parallel path, no compatibility mode. See "What was removed" at the end.

## 1. Signal flow (one voice = one string)

```
note-on ─► strike (new excitation layer j, max 3 per voice)
             z_jk(0) = A(v) · strikeStates(pluck p, strike β, contact width c(v), release time T(v))
             layer output gain  cal_j = loudness calibration (pickup-aware, reference velocity)
                    │
                    ▼
   modes k = 1..m (m ≤ 48 / 96 / 128 by quality, all < 0.45 fs)
     f_k  = k f0 √((1 + B k²)/(1 + B)) · (1 + δ_tension)            shared by all layers (one string)
     σ_jk = σ0 + σ2 f_k² + σ_mute + σ_settle,k · h_j(t)              per layer: settle is the layer's own
     z_jk[n+1] = z_jk[n] + a_jk z_jk[n],  a_jk = r_jk e^{jω_k} − 1   float state, double-built coefficients
                    │
                    ▼  pickup (sensing, separate from excitation)
   y = Σ_j cal_j · g_att,j(t) · Σ_k Re(C_k z_jk)  +  Σ_j contact-noise_j
     C_k = sin(kπq) · e^{−(kπσ_w)²/2} · (−σ_k + jω_k)/ω_1 · H_LC(jω_k) · Nyquist fade
                    │
                    ▼  source stage
   × level × note calibration ─► LR4 split @130 Hz ─ low ─────────────────────────────┐
                                                  └ high ─ [2×] N(gx) ADAA [2×] × make-up ┴─► voice out
engine: Σ voices ─► (16-sample pad for Eco/Normal) ─► 5 Hz DC blocker ─► output gain ─► safety ceiling ─► L = R
```

## 2. Modal state (spec 3, 7)

| Item | Implementation | Why |
|---|---|---|
| Frequencies | `f_k = k f0 √((1+Bk²)/(1+B))`, B = Stiffness × 10⁻⁴, 0 … 4×10⁻⁴ | Stiff-string law normalised so the **fundamental is exactly f0** (the spec's unnormalised form detunes the fundamental by √(1+B)). Pitch measured within 0.002 cent, notes 23–72, 44.1/48/96 kHz. |
| Loss | `σ(f) = σ0 + σ2 f²` (1/s); `T60 = ln1000/σ`; Sustain sets T60(f→0) (0.3–8 s, capped at 8 s); Damping log-interpolates T60(1 kHz) from Sustain down to 30 ms | The spec's recommended loss-rate form: physically interpretable, high modes decay faster, predictable. Default T60(1 kHz) ≈ 1.0 s. |
| Coefficients | `a = r e^{jω} − 1` with `1 − r` from a cancellation-free series (x < 10⁻³) or `expm1`, and `1 − cos ω = 2 sin²(ω/2)`; built in double, stored in float | Realised T60 error ≤ 0.0031 % below 1 kHz (naive `r cos ω`, `r sin ω` storage: 0.40 %, 128× worse). Above 1 kHz float rounding of `sin ω` bounds accuracy to 0.11 % for an 8 s T60 at 8 kHz — a decay the loss model only produces with Damping 0. |
| State | float complex per mode per layer; structure-of-arrays, padded to 8 | Float vs long-double reference over 10 s: −111 dB. |
| Kernel | `modalKernel` (`VantaModalBank.h`): 8 modes per lane group, fixed-length inner loop, per-lane partial sums reduced in fixed order | Vectorises (SSE2/AVX) **without fast-math**; deterministic; bit-identical state to a scalar reference; SSE2 and AVX2 builds render bit-identical WAVs. |
| Control rate | every 16 samples **counted from the last strike**; pitch, smoothing, settle, tension, tables | Output is bit-identical for host blocks 1/17/64/256/1024. |
| Pitch changes | coefficients rewritten, state never reset (glide, bend, tension) | No phase reset, no clicks (tests 3.4/7.4). |
| Denormals | modes with \|z\|² < 10⁻²⁴ are zeroed each control block; layers end below 10⁻¹⁴ energy; DC blocker flushed | No subnormal values even without FTZ (offline tools). |
| Work bound | each layer only runs its live modes (highest non-zero mode, padded) | Upper modes die quickly; cost follows the sound. |
| Table reuse | mode tables (trig, loss, LC response, pickup weights) recomputed only when pitch moves by > 10⁻⁷ relative or a smoothed parameter moves | Halved steady-state CPU; output unchanged (tests pass bit-for-bit criteria). |

## 3. Excitation (spec 4) — `strikeStates`

- **Pluck** (released displacement): `q_k(0) ∝ sin(kπp)/k²`, rest velocity enforced exactly per mode:
  `z = q (1 − jσ/ω)` so `Re(s z) = 0` at t = 0.
- **Strike** (initial velocity, slap/pop): `q̇_k(0) ∝ sin(kπp)` → `z = −j · sin(kπp)/k`.
- **Strike mix** β (control "Strike") blends the two with equal power; each component is normalised so
  `Σ (k|z_k|)² = 1` at the reference velocity.
- **Contact width** c (spatial): Gaussian window of RMS width c/√12 (soft finger 8 % → pick 0.3 % of the string;
  velocity narrows it ×3 at Vel Tone 100 %).
- **Contact release time** T (temporal): second-order low-pass on the modal amplitudes
  `W(x) = 1/(1 + (x/0.73)²)`, x = f_k T (finger 3 ms → pick 0.15 ms; harder playing releases faster). A smooth Hann
  pulse was evaluated first and rejected: its 1/x³ roll-off removed everything above ~3 kHz from finger strikes
  (−52 dB at 7 kHz). The same T drives the layer's onset ramp.
- **Default pluck 0.23** (≈3/13 of the string): weakest of modes 1–12 is −13 dB. The previous default region
  (~0.17) sits next to the node of mode 6 (−24 dB) — exactly the spec's "accidental permanent null".
- Positions are independent: pluck never enters the pickup weights, pickup never enters the excitation.

## 4. Pickup / sensing (spec 5) — `sensingWeights`

- **Magnetic = velocity sensing**, exactly: output of mode k is `Re(s_k z_k)` with `s_k = −σ_k + jω_k` (the derivative
  of the damped mode, not just ω-weighting), scaled by 1/ω₁ so it is relative to the note's own fundamental.
- **Position** `sin(kπq)`, **finite aperture** Gaussian with RMS width w/√12 (w = 1–8 % of the string). The Gaussian
  was chosen over the uniform `sinc` aperture: same second-order behaviour (matched RMS width), no sign flips/notches,
  monotonic and therefore controllable. Only one aperture model is exposed.
- **Pickup LC resonance** `H(s) = ωc²/(s² + sωc/Q + ωc²)`, Q = 1.5, fc = Pickup Tone (1.2–8 kHz): the coil/load
  resonance that makes a magnetic pickup a tamed velocity sensor rather than an unbounded HF boost.
- **Normalisation**: the weights are scaled so a reference 1/k² string spectrum has unit sensed energy; then each strike
  gets a **loudness calibration** (output gain of its layer): sensed power of the reference-velocity strike,
  each mode weighted by the fraction of a 0.5 s window it lasts. Result: pluck × pickup positions change RMS by ≤ 1 dB
  over 25 combinations while the centroid moves 69 → 401 Hz; displacement/velocity/magnetic sensing differ by 0.02 dB in
  level. The states themselves stay in physical displacement units (tension reads them).
- `Sensing` (displacement / velocity / magnetic) is an internal switch for tests and `xrender --sensing`; the plugin
  always uses magnetic.

## 5. Independent excitation layers (spec 6)

- Three preallocated layers per voice (`kLayers`, compile-time). A strike always fills a layer of its own: state,
  settle state `h_j`, onset ramp, contact noise, calibration gain. Older layers are never touched.
- **Settle** (per layer): extra early loss `σ_settle,k = Settle · 12/s · f_k/1 kHz` (≤ 400/s), weighted by
  `h_j(t) = e^{−t/τ}` (τ = Settle Time). Each strike is bright and then settles on its own clock; a new strike cannot
  re-brighten an old tail. Measured: (A then B) − (B alone) reproduces A alone to −113 dB.
- **Retirement policy** (all three busy): merge the two most-settled layers. Layers with h = 0 obey identical linear
  dynamics, so the merge is exact; otherwise the energy joins the layer with the larger remaining settle loss (it can
  only get slightly darker, never brighter). States add (no discontinuity) and the calibration ratio is applied so the
  output is unchanged at the merge sample.
- Repeated same note: mono and poly both strike a new layer on the string already sounding that note.

## 6. Amplitude-dependent tension (spec 8)

`δ = Tension · 0.0104 · min(Σ_k k² |Σ_j z_jk|², 2)`, smoothed (4 ms), applied as `f0(1 + δ)`. This is the
small-slope result ΔL ∝ Σ k² q_k² with ΔT ∝ ΔL and Δf/f ≈ ΔT/2T, with the constant calibrated so a reference
strike at Tension 100 % starts ≈ 18 cents sharp. The modal magnitude is used (no 2f ripple, no intermodulation terms:
a documented simplification). Measured: +10.9 cents at onset for a hard E1 at Tension 100 % (model 11.2), +0.01 cent
after 2 s; Tension 0 is bit-identical to the feature disabled; bounded under repeated hard strikes.

## 7. Velocity (spec 9)

| Mapping | Law | Bounded |
|---|---|---|
| Amplitude | `v^(2·Dynamics)` | 0…1 |
| Contact width | ×3^(−VelTone(2v−1)) | 0.1 % … 24 % of string |
| Release time | ×3^(VelTone(1−2v)) | 0.05 … 9 ms |
| Drive | ±4 dB · VelTone around v = 0.5 | yes |
| Contact noise | `NoiseGain · v^1.5` | yes |
| Tension | through amplitude² (physical) | δ ≤ 2 × 0.0104 |

Measured on Foundation (A1): level and brightness monotonic in 10 steps; upper-partial share +5.0 dB from v 0.2 to 1.0;
fundamental at v 0.2 follows the amplitude law within 0.1 dB; ≤ 0.18 dB per MIDI velocity step.

## 8. Source drive (spec 10) — `VantaNonlinear.h`

- **LR4 crossover at 130 Hz** (two cascaded Butterworth TPT sections per band): LP4 + HP4 is an allpass, measured flat
  to 0.0001 dB from 20 Hz to 15 kHz. 130 Hz was chosen with `xrender --crossover` over 70/90/110/130/160 Hz: worst
  fundamental change at 36 dB drive for E0–A2 is 1.13 dB (110 Hz: 2.38 dB; 70 Hz: 5.31 dB) at the same density gain.
- **Nonlinearity** `N(x) = x/√(1 + (gx)²)` (unity small-signal gain, bound 1/g). Chosen over tanh because its
  first-order ADAA has the exact closed form `(a + b)/(√(1+g²a²) + √(1+g²b²))`: no logarithms, no ill-conditioned
  small-Δ branch (verified against numerical integration to 3×10⁻¹⁰).
- **Make-up** `(1 + (0.12 g)²)^{1/4}`: half the RMS loss of a reference sine — RMS changes −0.5 dB from 0 to 36 dB drive
  while E1's fundamental moves −0.65 dB and energy above 1.5 kHz rises +37 dB.
- **Quality**: Eco = plain N at host rate (48 modes); Normal = exact ADAA (96 modes); High = ADAA at 2× around N only
  (33-tap Kaiser halfband pair, exactly 16 host samples) (128 modes). Harmonic-to-alias at 48 kHz, A4, 24 dB drive:
  Eco 37.1, Normal 45.1, High 57.7 dB; 384 kHz reference 56.2 dB.
- **Latency** is 16 samples in every mode (Eco/Normal voices are padded by the engine). Quality is latched per voice
  at a fresh strike, so changing it never interrupts a sounding note.

## 9. Transient / contact noise (spec 11)

Deterministic seeded noise (seed = voice ⊕ strike number), band-pass 1.5 → 6 kHz following Contact, envelope
1.5 ms + 2T, level Contact Noise (−60 dB = off) × v^1.5. Off/−60 dB is bit-identical to the feature disabled. It is a
small, bounded addition (−10 dB re note peak at −12 dB setting); whether it helps musically needs listening.

## 10. Source voicing (spec 12)

- Strike loudness calibration (§4) makes early loudness independent of pluck/pickup/sensing **and of the note**:
  B0–E4 RMS spans 1.7 dB, adjacent notes ≤ 0.07 dB. Natural differences remain where they are physical: higher notes
  decay faster (T60 4.5 s → 3.3 s for E1 → E4), brightness rises with pitch.
- `kCalibSlopeDb` (note-range calibration curve) exists and is **0 dB**: no listening data justified a perceptual
  tilt yet. It is a single constant once a decision is made.
- Presets are levelled by `xrender --level` to −16 dBFS short-term max on the reference riff; all riff peaks are
  ≤ −5.5 dBFS, so the engine's safety ceiling (soft knee above −0.45 dBFS, bounded at 0 dBFS) never engages in
  normal use. There is no limiter.

## 11. Voice management

Mono: repeated note = new layer on the sounding string; a different note = fret change (old voice muted within 40 ms
on its own voice, new note on another of 4 mono voices; Glide "Always" starts the new strike at the old pitch);
Legato = the string slides (no strike). Poly 1–8 with oldest-voice steal (4 ms fade). Sustain pedal (CC64), one-shot,
pitch bend (±24 st, smoothed), mod wheel → Motion macro. Release = finger mute: extra loss on every mode
(T60 = Release), never an amplitude envelope.

## 12. Host parameters (state version 3)

`m_weight m_bite m_motion out_gain v_mode v_poly v_legato v_glide v_glide_mode v_bend v_oneshot g_quality` and
`vt_sustain vt_damping vt_stiff vt_tension vt_settle vt_settle_t vt_pluck vt_contact vt_strike vt_dynamics vt_veltone
vt_noise vt_pickup vt_pu_width vt_pu_tone vt_drive vt_release vt_level` (30 total). States with version < 3 were
written by the removed engines; they are not reinterpreted (the instance loads preset 1). Macro targets: sustain,
damping, pluck, pickup, contact, strike, drive, settle, tension, pickup tone, contact noise.

## 13. Real-time safety

No allocation (verified by an operator-new counter across 400 blocks of note storms, pedal, bend and patch updates),
no locks, no I/O in `render`/`noteOn`/`noteOff`/`setPatch`. All state is fixed-size arrays inside the engine.

## 14. What was removed

`Source/Engine/ScmeVoice.{h,cpp}`, `ModalBank.{h,cpp}`, `ModalExcitation.h`, `HarmonicState.h`, `Effective.h`,
`Modules.h` (VA ADSR, ADAA-tanh, whole-voice halfband), the classic `Voice` class and its oscillators/texture/sub/filter,
the `g_engine` selector, 23 `sc_*` and 58 VA parameters, the dual voice pools and engine-switch logic, the whole-voice
2× path, `tests/xtests.cpp` (VA) and `tests/scme_tests.cpp`, the SCME/VA render packs, the SCME spec, plan, audit and
gap analysis documents, and the old-vs-new comparison tooling.

## 15. Research basis and honesty notes

The papers named in the specification (Guadagnin 2017, Paiva 2012, Bensa 2003, Tolonen/Välimäki/Karjalainen 2000)
were **not retrieved in this session**. No paper-specific equation or result is used. The laws above are standard
textbook forms (stiff-string dispersion, loss-rate damping, small-slope string elongation, ideal spatial sampling of
modes, second-order LC response, first-order ADAA) that were derived and then verified numerically by the tests.
Constants (settle scale, contact ranges, tension calibration, pickup Q, crossover) are engineering choices calibrated by
measurement, not measured from a real instrument.
