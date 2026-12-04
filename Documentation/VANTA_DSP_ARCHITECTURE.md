# VANTA — DSP architecture (as implemented)

> VANTA is an original state-evolving modal synthesis engine for expressive, production-ready bass sound.

**Since X 0.4.0** VANTA has four *sources* under one voice, pitch, envelope, drive and gain system: **808** (resonant),
**SUSTAIN** (held sub / analog-inspired), **DIGITAL** (procedural workstation-style) and **STRING** (the modal string of
0.3.x, documented in Part I below and unchanged in sound: all 49 0.3.1 presets render bit-identically). **SCME**, the
X 0.2 modal engine, is restored as a selectable engine (Part III). Part II documents the 0.4.0 generators.
Specification for 0.4.0: `VANTA_DSP_Research_and_Architecture_0.4.0.md` (sections cited as R§). Validation:
`Documentation/VALIDATION.md`; evidence files: `audio_tests/v0.4.0/`, baseline: `audio_tests/baseline_0.3.1/`.

# Part I — STRING source (0.3.x, unchanged)

The STRING source is a *physically informed* model of a plucked electric-bass string, its
excitation and its magnetic pickup — not a complete physical simulation. Every law below is implemented in
`Source/Engine/VantaModel.h` as a pure function and checked by `tests/vanta_tests.cpp` (section numbers refer to
`Documentation/spec/VANTA_DSP_Specification.md`).

The 0.1 VA/subtractive "Classic" engine stays removed. SCME was removed in 0.3.0 and restored in 0.4.0 (Part III).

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

## 12. Host parameters (state version 3; version 4 in Part II §9)

`m_weight m_bite m_motion out_gain v_mode v_poly v_legato v_glide v_glide_mode v_bend v_oneshot g_quality` and
`vt_sustain vt_damping vt_stiff vt_tension vt_settle vt_settle_t vt_pluck vt_contact vt_strike vt_dynamics vt_veltone
vt_noise vt_pickup vt_pu_width vt_pu_tone vt_drive vt_release vt_level` (30 total). States with version < 3 were
written by the removed engines; they are not reinterpreted (the instance loads preset 1). Macro targets: sustain,
damping, pluck, pickup, contact, strike, drive, settle, tension, pickup tone, contact noise.

## 13. Real-time safety

No allocation (verified by an operator-new counter across 400 blocks of note storms, pedal, bend and patch updates),
no locks, no I/O in `render`/`noteOn`/`noteOff`/`setPatch`. All state is fixed-size arrays inside the engine.

## 14. What was removed in 0.3.0 (and what 0.4.0 restored)

Removed in 0.3.0 and **still removed**: the classic VA `Voice` class and its oscillators/texture/sub/filter, the 58 VA
parameters, the `g_engine` selector ID, `tests/xtests.cpp` (VA), the VA render packs.
Removed in 0.3.0 and **restored in 0.4.0** (Part III): the SCME voice (`ScmeVoice`, `ModalBank`, `ModalExcitation`,
`HarmonicState`, the SCME parts of `Modules.h`/`Effective.h`) and its 23 `sc_*` parameters, behind the new selector
`x_engine`.

## 15. Research basis and honesty notes (Part I)

The papers named in the specification (Guadagnin 2017, Paiva 2012, Bensa 2003, Tolonen/Välimäki/Karjalainen 2000)
were **not retrieved in this session**. No paper-specific equation or result is used. The laws above are standard
textbook forms (stiff-string dispersion, loss-rate damping, small-slope string elongation, ideal spatial sampling of
modes, second-order LC response, first-order ADAA) that were derived and then verified numerically by the tests.
Constants (settle scale, contact ranges, tension calibration, pickup Q, crossover) are engineering choices calibrated by
measurement, not measured from a real instrument.


# Part II — VANTA 0.4.0 synth sources (808 / SUSTAIN / DIGITAL)

Code: `Source/Engine/SynthDsp.h` (every law as a pure function or table), `SynthVoice.{h,cpp}` (the voice),
`Engine.{h,cpp}` (dispatch). Tests: `tests/synth_tests.cpp` (`xsynth_tests`, 32 checks). Labels as in R§1:
**E** established DSP, **P** proposed VANTA model (implemented and measured here; not a novelty claim).

## 1. Architecture (R§4)

```
MIDI -> shared voice manager (mono/legato/poly, glide, stack, pedal, one-shot, play-aware velocity)
     -> pool chosen by the patch: STRING (VantaVoice) | SYNTH (SynthVoice: 808/SUSTAIN/DIGITAL) | SCME (ScmeVoice @ 2x)
SynthVoice:
  pitch    semitones (glide, smoothed bend, tuning, drift) -> f = 440 2^{(s-69)/12 + c(t)/1200}
  phase    y[n] = sin(2 pi phi[n]),  phi[n+1] = phi[n] + (f[n] + f[n+1]) / (2 fs)            (R§5.2, midpoint)
  source   b = sin(theta)                                         fundamental, always exact
           + 808 residual   sum_k a_k(t) sin(k theta), k <= 24      (additive, complex recurrence from e^{j theta})
           + table residual (SUSTAIN / DIGITAL: mip-mapped single-cycle tables of k >= 2, frame crossfade)
           + detuned residual layer (own phase, never the fundamental) + phase-locked sub octave
           + drive residual A sum_k T_k(gA) basis_k(theta), k <= 16 (projection, R§8.2)
  amp      A(t) = S + (1 - S) sqrt(w e^{-2 s_p t} + (1-w) e^{-2 s_b t}), attack ramp, release / one-shot / choke
  filter   off | TPT SVF LP12 | 4-stage ladder with bounded tanh feedback | SVF BP; Sub Lock routes b + sub around it
  click    808/SUSTAIN: damped tone pulse (900-3500 Hz, 1.5 ms); DIGITAL: seeded band-passed contact noise (4 ms)
engine: sum -> 16-sample pad (synth) | delayed bus (string High, SCME) -> 5 Hz DC blocker -> output -> ceiling
```
A preallocated pool per source; a pool with no sounding voice runs no loop. Control rate: 16 samples counted from the
strike (renders are bit-identical for host blocks 1/17/64/256/1024). Shared tables (wave bank ~5.2 MB, drive table) are
built once at `prepare()`, never in `render()`.

## 2. 808 (RESONANT) — R§5

| Law | Implementation | Evidence (xsynth_tests) |
|---|---|---|
| Dual-time pitch (P) | `c(t) = c_f e^{-t/tf} + c_s e^{-t/ts}` cents; recurrence `c *= e^{-1/(fs tau)}` per sample; Pitch Drop 0-36 st, Drop Time 1-80 ms, Tail Bend 0-100 ct, Tail Time 20-400 ms | per-period frequency vs an independent 64x phase integral (through the same output stage): worst **0.037 cent** (12 st/8 ms + 40 ct/90 ms, A1). Without the output's 5 Hz DC blocker in the reference: 2.87 cent — the blocker's phase moves with frequency; inaudible, documented |
| Energy reservoir (P) | `A = sqrt(w e^{-2 s_p t} + (1-w) e^{-2 s_b t})`, s = ln1000/T60; A(0) = 1 for every w | envelope vs windowed closed form: worst **0.008 dB** (0.02-0.9 s) |
| Held vs triggered | gated: `A = S + (1-S) A_dec` (Hold Level S; never re-excited). One-shot: decaying part rings on, floor fades with Release. Gated release: whole envelope x release decay | held 20 s sub: **0.00000 dB** change 2 s -> 19 s |
| Harmonic residual (P) | `a_k = 0.6 Growl k^{-beta(t)} W(k f/fs) / n_ref`, beta: 2.6 (dark) <- beta_b = 2.6 - 1.9 (BrightAtk+1)/2 over Tone Time; n_ref fixed per strike at beta_b (energy falls as it darkens); parity from Wave (Tri/Square: odd only); alternating (saw) sign | harmonic k vs formula at 1.2 s: worst **0.016 dB**; k4 re fundamental -20.3 dB at 50 ms -> -27.5 dB at 1.2 s |
| Taper (E) | W(u) = 1 to 0.40 fs, raised cosine to 0 at 0.48 fs, per partial, per control block | driven 808: harmonic-to-rest **96.9 dB** |
| Retrigger (R§5.5) | Phase **Reset** (default): a new strike always takes a fresh voice at phase 0; the old one is choked over 4 ms. Phase **Free**: in-place restart, phase continuous, envelope from its current level (1.5 ms slew). Legato overlap: glide, no strike | repeats: max sample step = single strike (0.0039), repeat level within **0.35 dB**; free retrigger steps <= 1.6x held |
| Click | damped sine, fc = clamp(10 f0, 900, 3500) Hz, 1.5 ms decay, 0.25 ms raised-cosine onset; Click dB (-60 = off) | bounded test |

The phase-reset choke leaves a subsonic settling of the 5 Hz DC blocker (the truncated half-cycle): monotone, no
oscillation, **27.4 dB** below the note at 10-100 ms (measured; same mechanism as the 0.3.1 string steal fade).

## 3. SUSTAIN (sub / analog-inspired) — R§6

* **Spectral families** (P, E Fourier series, R§6.1): H1 = 1 (exact sine, generated outside the tables) and a residual
  vector per frame. Three frames per family, ordered soft -> classic -> edgy; Shape x (0-1) with `s = x^2 (3 - 2x)`
  positions 0/0.5/1 on the frames (Shape 50 % = the textbook wave). Families: **Sine** (pure / +h2 0.18 h3 0.06 /
  +h2..h5 support), **Tri** (1/k^2.6, triangle 1/k^2 alternating, 1/k^1.5 tri->saw), **Saw** (beta 1.6/1.0/0.8),
  **Square** (odd 1/k^1.5, odd 1/k, + 0.15/k even), **Pulse** (duty 50/30/12 %, a_k = sin(pi k d)/(k sin(pi d)),
  phase (1-k) pi/2 so the fundamental stays sin(theta) in every frame). Residual RMS bounded at 2x the fundamental.
* **Spectral flow** (P, R§6.2): position = Shape + ShapeEnv e^{-t/ToneTime}; frames crossfade linearly (they share
  phases, so no cancellation beyond the signed values themselves).
* **Tables** (E): level j holds harmonics 2 .. 2^{j+1} (j = 0..8, up to 512), N = 4096 samples (k/N <= 1/8 at the top
  level), raised-cosine taper over the top quarter of each level, built by inverse FFT at prepare. Two levels are
  crossfaded by log2(0.45 fs / f) so every partial stays below 0.45 fs and the bandwidth never steps. 4-point Hermite.
  Measured: saw harmonics k = 2..24 at 1/k within **0.009 dB**; bright saw at notes 84/96/103: harmonic-to-rest
  **91.8 / 94.2 / 94.5 dB**.
* **Layers**: detuned residual layer (0-50 ct, own seeded phase) — the fundamental is never doubled, so a "two
  oscillator" bass does not beat in the sub; phase-locked sub octave; drift = two one-poles at 0.7 Hz on seeded noise,
  log frequency, control rate (never per-sample jitter).
* **Envelope**: the same law as the 808 (punch share + decay to Sustain), attack ramp, release. Held notes never decay.

## 4. DIGITAL (procedural workstation-style) — R§7

Five original spectral families, four frames each (F0 attack ... F3 sustain) on a timeline 0 / 8 / 40 / 120 ms scaled
by ToneTime/40 ms; Shape holds the sustain on a brighter frame (pos <= 3 - Shape). **Hollow** (odd-dominant, formant
k 9 -> 3), **Wood** (knock formant k 11 -> 2, steep roll-off), **Nasal** (strong formant k 6-8), **Glass** (octave
partials 2/4/8/16 emphasised), **Keys** (bright k~12 attack decaying to h2/h3 only). Formants are on the harmonic index,
so coloration follows pitch (the "pitch-dependent coloration" of R§7). Schroeder-type phase offsets -pi k(k-1)/32
(identical in every frame of a family) lower the attack crest factor: e.g. *Bright Keys Bass* riff peak at matched
loudness -1.21 -> **-4.29 dBFS**. **Color**: key-tracked bandwidth `fc = fref (f/110 Hz)^0.5`, fref 16 kHz -> 1.5 kHz,
2-pole TPT low-pass on the residual only. Contact click: seeded band-passed noise. No sampled, extracted or proprietary
material is used; every table is computed from the formulas in `makeFrame()`.

## 5. Character: harmonic-projection drive — R§8.2 (chosen) vs split drive (rejected for synth sources)

For b = A sin(theta) and shaper f (tanh; asymmetric `tanh(x+0.6) - tanh 0.6`), `f(a sin t)` has sin(k t) terms for
odd k and cos(k t) for even k. `T_k(a) = B_k(a)/B_1(a)` is tabulated (160 points, a = 0.04 (2^u - 1) up to 80;
1024-point trapezoidal quadrature at build; table vs 4096-point quadrature: max error 4e-5). The voice adds
`A sum_{k=2..16} T_k(g A) W(k f/fs) basis_k(theta)` with g = 10^{Drive/20} - 1 (plus velocity tone): the output has
the harmonic structure of a saturated sine **while the fundamental stays exactly b** and every partial is band-limited.
Asymmetry mixes the two coefficient sets. Harmonic content falls as the envelope decays (a = g A).

`xrender --character` (`audio_tests/v0.4.0/character.txt`), matched source / note / drive:

| source | drive | A: projection — fund. change / h2-16 re fund | B: 0.3.1 split drive (LR4 130 Hz, 2x ADAA) |
|---|---|---|---|
| 808 sine E1 | 6 / 18 / 36 dB | **0.000 dB** / -23.5 / -8.5 / -6.9 dB | +0.001..+0.13 dB / **-104 / -99 / -61 dB** (fundamental below the crossover: nothing to drive) |
| 808 sine E2 | 36 dB | 0.000 dB / -7.0 dB | -0.73 dB / -32.6 dB |
| SUSTAIN saw E2 | 36 dB | 0.000 dB, harmonic-to-alias 93.2 dB | -1.09 dB, **72.3 dB** (aliasing) |

Decision: A for all synth sources (exact fundamental, no aliasing, works on a pure sine, cheaper). Rejected for synth:
B (above), and oversampled waveshaping of the full signal (would move the fundamental and costs latency). The STRING
source keeps B (its measured 0.3.x behaviour). Note-aware split for strings (`splitRho`, internal ablation):
rho 1.8 lowers the worst fundamental change at 36 dB drive 1.39 -> 1.06 dB at equal upper density (+39.7 dB);
rho 2.5: 0.76 dB but -1.7 dB density. **Not adopted** (changes every string preset; no listening yet).

## 6. Filters — R§6.4

* **TPT SVF** (E, Zavalishin/Simper form, the existing `vanta::Svf`): LP12 and BP (normalised to unity peak, k·bp).
  Resonance 0-100 % -> k = 2 - 1.92 r (Q 0.5 .. 12.5). Cutoff = Cutoff Hz + Env Amount e^{-t/EnvDecay} (st)
  + KeyTrack (pitch - C2), clamped 20 Hz .. 0.45 fs, g interpolated per sample within a control block.
* **Ladder** (P): four TPT one-poles `y = G x + (1-G) s, s' = 2y - s`, feedback solved per sample:
  `u + K tanh(G^4 u + S) - x = 0` (monotonic, derivative >= 1), Newton inside the bracket [x-K, x+K] (<= 8 steps),
  states committed once; K = 3.9 Resonance (just below the linear self-oscillation limit 4; tanh bounds the loop
  anyway), make-up sqrt(1+K). This is a bounded feedback-saturation filter, **not** an emulation of any analog circuit.
  Runs at the host rate: with drive +24 dB and resonance 70 % its harmonic-to-alias ratio equals the 384 kHz render's
  (93.1 dB) — no oversampling needed (measured, `alias.md`).
* **Sub Lock** routes b and the sub octave around the filter (resonance and envelope sweeps never move the low end).

## 7. Gain staging and latency

Synth voice gain 0.22 (a full-velocity sine sits near -16 dBFS short-term before the preset trim). Velocity:
`A = v^{2 Dynamics}` (shared with the string). Preset trims from `xrender --level` (target -16 dBFS short-term max on
the riff) **capped so the riff peak stays <= -3.0 dBFS**, written by `tools/apply_levels.py`; no 0.3.1 preset is
affected by the cap. The synth bus is padded by 16 samples; latency stays 16 samples for every source.

## 8. Performance (this machine: Xeon 2.10 GHz shared VM, GCC 13.3 -O3, x86-64 baseline ISA)

`xcallback` (`audio_tests/v0.4.0/callback.csv`), 64-sample blocks at 48 kHz, 8 voices, p50 / p99 per callback and p99
as % of the 1333 us deadline: Clean 808 56 / 75 us (5.6 %), Warm Saw 84 / 112 us (8.4 %), Ladder Growl 106 / 177 us
(13.3 %), Hollow Digital 53 / 123 us (9.2 %), SCME Modal Finger 96 / 166 us (12.4 %), STRING Foundation ~250 /
~420 us (unchanged vs 0.3.1: interleaved runs of a 0.3.1 build, medians 248 vs 253 us, within VM noise).
No SIMD work was done for the synth voice: the callback timings show it is ~4-5x cheaper than a string voice, so the
string modal kernel (already SIMD across modes, D-024) remains the bottleneck. The synth voice was not profiled at
function level; per sample it evaluates one sin, one cos, one exp2 and <= 24 complex multiplies (by construction).

## 9. Parameters (state version 4) and migration

Appended after the 31 parameters of 0.3.1 (IDs are append-only; nothing renamed or reused):
`x_engine` (VANTA|SCME), `vt_gen` (String|808|Sustain|Digital), `sy_wave sy_table sy_shape sy_shape_env sy_tone_t
sy_drop sy_drop_t sy_tail sy_tail_t sy_punch sy_punch_t sy_decay sy_sustain sy_attack sy_click sy_asym sy_filter
sy_cutoff sy_reso sy_fenv sy_fdecay sy_key sy_lock sy_detune sy_layer sy_sub sy_drift sy_phase sy_color` and the 23
SCME IDs of X 0.2 (`sc_modes` ... `sc_level`) = **85 parameters**. Shared with the string: Drive, Release, Level,
Dynamics, Velocity Tone, voice parameters, macros, Output, Tune, Octave.
Migration: states of version 3 (0.3.x) get every absent parameter written with its default before `replaceState`
(JUCE keeps an absent parameter at its *current* value otherwise), so a 0.3.x project opens on VANTA / String with
its 0.3.x sound — verified bit-identical over instances that were on an 808, SCME or SUSTAIN preset before.
States < 3 still load Foundation. Macro target numbers are append-only (new targets: synth cutoff, shape, decay, drop,
punch, resonance; SCME tilts, ring, drive, pluck, cutoff). Presets never write Tune, Octave or power.

## 10. Rejected / deferred alternatives

* Additive synthesis of every SUSTAIN partial: up to ~500 partials per low note (serial recurrence) — rejected for
  cost; tables reproduce the additive oracle within 0.009 dB (k <= 24).
* A wavetable per time step of beta(t): replaced by frame crossfades (exact linear morph of coefficient vectors).
* ADAA inside the ladder feedback (R§6.4 warning): not used; the solve is exact per sample and measured alias-free.
* Coupled modal energy exchange for strings (R§9.6): not implemented (no audible-benefit evidence).
* String refinements (R§9.5 finger variation, note-aware split): no change without listening A/B; the string is
  bit-identical to 0.3.1.

# Part III — SCME (restored)

Source: `Source/Engine/Scme/` = the X 0.2 SCME (commit db0549b) in namespace `xe::scme`, DSP unchanged: unit-energy
pluck x pickup excitation, harmonic-state tilt controller G_k = 10^{(tilt log2 k + parity)/20} with a +24 dB cap,
32-mode bank, shared tanh ADAA, TPT SVF, ADSR, 0.2 macro conventions and its six MODAL presets.
Integration: SCME voices run at **2x** (its 0.2 High path) through the 65-tap Kaiser halfband decimator. The 0.2
engine fed the decimator (even, odd) pairs, which put the output on the odd 2x instant: **15.5** host samples, not the
16 it reported (measured: impulse peak tied between samples 15 and 16). 0.4.0 pairs (previous odd, even), so the
centre tap lands on the host instant: exactly **16** samples, aligned with VANTA. Under the shared voice manager SCME
keeps its 0.2 behaviour: one mono voice restarted in place (additive excitation, envelope from its level), glide
"Always" from the current pitch, a repeated poly note takes a new voice. SCME's Modal Level sits before its saturator,
so its preset trims are the Output (as in 0.2), re-measured to -16 dBFS. The faceplate RELEASE knob is bound to
the VANTA release; SCME's is "Modal Release" on its pages.

# Part IV — Engine / source switching, power and state

* A patch that moves new notes to another pool ends the old pool's voices within a bound: string fret mute <= 40 ms,
  synth and SCME 4 ms choke (also when only the synth generator changes). Measured: a held string is > 60 dB down
  50 ms after a switch; 808 -> SCME leaves no oscillation after 4 ms.
* `allNotesOff(true)` (power off) hard-resets every pool, the pad and the SCME decimator. Power, AnalysisTap,
  currentNote, macro reset, Tune/Octave, Foundation start-up and High-only quality are unchanged from 0.3.1.
* Fix (0.3.1 bug found by the 0.4.0 state tests): `prepare()` did not restart the strike counter that seeds contact
  noise, so a second offline bounce after `prepareToPlay` could differ from the first. Fresh engines are unaffected
  (all 0.3.1 golden renders unchanged).

# Part V — Honesty notes (0.4.0)

The proposed laws (dual-time pitch, energy reservoir, beta(t) residual, spectral flow, projection drive) are
engineering models built from standard DSP; they are implemented, measured against their own closed forms and
compared to alternatives here — not claimed as novel, and not measurements of any hardware. The literature in R§2 was
not re-read in this session; no paper-specific equation is used. **No human listening and no DAW test of 0.4.0 has
happened**; the listening pack is in `audio_tests/v0.4.0/listening/` (blind pairs + key) and CI artifacts.

---

# Part VI — 0.5.0 candidates (internal; shipping path unchanged)

All candidates are selected by `Patch::syInternal` (`SynthInternal`, `Source/Engine/Params.h`). Defaults reproduce
0.4.0 bit for bit (`audio_tests/v0.4.0/golden.csv`, 100/100). Specification: `VANTA_DSP_Research_and_Architecture_0.5.0.md`.

## 1. Ladder makeup (`SynthDsp.h`: `LadderCandidate`, `ladderSolveBisect`)
- Linear cascade P(z) = [g(1+z⁻¹)/((1+g)+(g−1)z⁻¹)]⁴, P(1) = 1; loop transfer mP/(1+KP).
- `ladderComp` 0 legacy: `Ladder::tick · sqrt(1+K)` (DC −20 log₁₀ sqrt(1+K)). 1 A: D = (1+K)x. 2 B: feedback
  tanh(Hh(y4 − q)), Hh = 1/(1+tan(π fh/fs)), fh = ratio·f0 (default 0.75), q committed once after convergence.
  3 C: out = y4 + K/(1+K)·LP1(LP1(x)) at ratio·f0 (default 2, advanced 8), clamped < 0.45 fs.
- Solve u + K tanh(h(G⁴u + S − q)) = D by bounded Newton (8 iterations, bracket [D−K, D+K]); bisection oracle
  agrees to 1e-10 (xlab_tests). f0 for B/C is the voice's block frequency (pitch drop included).

## 2. Drive (`SynthVoice::control`, `DriveTable48`, `feasibleGain`, `asymForLevel`, `lockWeight`)
- `driveHarm` 48: projection table to H48 by 4096-point midpoint quadrature (8192 vs 16384 agree to 2e-15; H2–16 agree
  with the 0.4.0 oracle to 2e-13), taper 1 → 0 between 0.40 and 0.45 fs. Built once at `prepare()` (~0.1 s per process).
  Basis recurrence extends to k = 48 only when a candidate needs it.
- `drivePlace` 1 (post): the drive bank A·Σ dₖ basisₖ is added after the filter (oscillator-synchronous injection,
  not waveshaping of the filtered signal); with the filter off pre and post null exactly.
- `shareCapDb` < 0 (808 only): per control block, bins (fundamental, sub, residual k as v; drive k as d) give
  q(λ) = Σ w|v+λd|²/2, w = 1_[20,120) − η; the largest feasible λ ∈ [0,1] scales the drive bank.
- `asymEnvMax` ≥ 0: asymmetric share b = bmax·L²/(L²+A50²), L = envelope × velocity amplitude (the shaper's input level).
- `lockPolicy` 1 (Lock on, filter on, not DIGITAL): k = 2, 3 weighted 1 at ≤ 90 Hz → 0 at 150 Hz (raised cosine) move
  to the bypass: 808 from its analytic residual, SUSTAIN from the table's own frame coefficient × mip taper.

## 3. Host tail (`Engine::tailSeconds`) and RELEASE binding
- Synth/SCME: 100/60 × T60 to −100 dB (one-shot: body/punch T60; SCME release reaches −40 dB at its displayed time, so
  2.5×); string: 160/60 × T60 (layers retire at −140 dB energy); + latency, 4 ms choke, decimator drain, 50 ms margin.
  The processor reports the maximum over the session (atomic, set on the audio thread).
- Faceplate RELEASE: `vt_release` (VANTA) / `sc_release` (SCME), rebound in the editor timer when no gesture is open.

## 4. Not implemented in this candidate
True residual waveshaping with ADAA at 2x (and its latency alignment), the 808 protected body law, level-coupled bend,
transient burst, glide curves, STRING second-order ADAA / 4x, finger variation, modulation (velocity→filter, LFO,
pressure), DIGITAL fixed-frequency formants, choke envelope. See `Documentation/RELEASE_STATUS_0.5.0.md`.

---

# Part VII — 0.5.1 (shipping)

Host parameters (state v5, IDs 85–113) map onto the Part VI switches and the new features:
`x_model` (0.4 | 0.5: H48 projection, STRING 4x IIR, smooth choke, model-1 mip detune), `sy_ladder` (Classic | Hold =
LadderComp C at 8 f0), `sy_lock_mode` (Fundamental | Low Band), `sy_drive_pos` (Pre | Post), `sy_drive_type`
(Harmonic | Saturate), `sy_asym_mode` (Static | Dynamic: b = asym·L²/(L²+0.25²)), `sy_body` (body law: drive
coefficients × ((1−s) + s·B1(a)/(a f'(0)))), `sy_lvl_bend` (cents d·(A²−S²), A = pre-attack reservoir incl. hold level,
clamped ≥ 0), `sy_trans*` (2–8 ms burst: raised-cosine on/off quarters, e^(−n/(L/2)), 0.6 BP noise + 0.4 sine sweeping
2·tone → tone), `v_glide_curve` (Linear; Ease u' = expm1(−4u)/expm1(−4); Constant Rate T = |Δp|/12 × glide time),
`sy_vel_cut` (st × (2v−1)), `sy_vel_fenv` (env × max(0, 1 + d(2v−1))), `m_lfo_*` (per-voice, block-rate, key sync on
strikes only, delay then linear fade; pitch cents, cutoff st, growl, drive dB), `m_press_*` (channel / poly pressure,
10 ms smoothing), `m_wheel` (Motion | Vibrato +50 ct·wheel; Vibrato never moves MOTION), `sy_formant` (two RBJ peaking
sections on table + layer residual, DIGITAL only), `vt_finger` (sign by strike parity: pluck ± 0.008(0.3+0.7v),
contact release × (1 ± 0.04)), `vt_rel_noise` (release burst, duration 0.25·T60_mute in 3–40 ms).

Saturate path: `high` (residual + layer + pre drive) → 2x FIR up → N(x) = x/√(1+g²x²) with exact ADAA1 → 2x FIR down →
× makeup; `low` (fundamental + sub + locked harmonics) through a 16-sample delay; post drive, transient and click through
a second 16-sample delay; the voice sits on the engine's delayed bus (latched per strike) and drains 64 samples before
retiring. Filter coefficients run 16 samples ahead of the delayed audio (documented, inaudible at control rate).

STRING model 1 (`SplitBandDrive::aa = 5`): host-rate IIR 2x up → IIR 2x up (one filter at 2x, time order) → ADAA1 at 4x →
IIR down → IIR down → 11-sample pad (low-frequency delay 15.73 vs 16 on the low band). Design: 8 coefficients,
transition 0.04 (elliptic polyphase halfband); research paths `aa` 1 (0.4.0), 2 (FIR + ADAA2), 3 (IIR 2x), 4 (IIR + ADAA2).

Factory library: `makeFactoryPresets()` applies `applyEngine051` and the `kTrims051` table; `makeFactoryPresets (true)`
is the 0.4.0 library (`xrender --golden-legacy` must equal `audio_tests/v0.4.0/golden.csv`).
