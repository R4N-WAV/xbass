# X / VANTA — engineering brief for version 0.5.0

## 0. Read this first: who you are in this project, and what to deliver

**Hello ChatGPT.** This is a new session, so here is the full context. Everything you need is in this message.

**The project.** X is a bass-first software instrument (VST3 plugin) made by its owner under the vendor name R4N. Its
sound engine is called **VANTA**. The owner wants VANTA to become the best DSP bass engine they can make: heavy, clean
low end; great 808s, subs, analog and digital basses; realistic instrument basses as well.

**The team and the workflow.** The same loop has built every version so far:
1. **The owner** sets the direction, does the listening and makes the decisions. They currently test on a **phone with
   earbuds** (keep that in mind: earbuds barely reproduce 30–45 Hz, so test material must also work an octave up).
2. **You, ChatGPT,** are the project's **researcher, DSP engineer, data gatherer and master-prompt author**. You study the
   problem, research and verify the techniques and literature, derive the mathematics, design the architecture and the
   experiments, and write the instructions for the implementer.
3. **Claude Code** is the **implementer**. It works directly in the code repository in a Linux container: it reads the
   code, builds, writes and runs tests, renders and measures audio, runs CI (Windows MSVC build + the Steinberg VST3
   validator via GitHub Actions), commits and pushes, and reports back with evidence. It cannot hear audio and has no DAW;
   the owner's ears are the only listening judge.
4. The owner brings Claude Code's report back to you, and the loop repeats.

**What you deliver: two Markdown files** (the same pattern as 0.4.0, which used
`X_0.4.0_Claude_Code_Master_Prompt.md` + `VANTA_DSP_Research_and_Architecture_0.4.0.md`):
- **`X_0.5.0_Claude_Code_Master_Prompt.md` — the master prompt.** Short and imperative (0.4.0's was ~60 lines): mission,
  priorities, the implementation sequence, the gates, the deliverables, the non-negotiables. It tells Claude Code to read
  the data pack completely and to *execute*, not just plan.
- **`VANTA_DSP_Research_and_Architecture_0.5.0.md` — the data pack.** The technical companion: research with references,
  equations with units and limiting cases, reference C++ kernels (scalar oracles), architecture, the regression ledger,
  the validation and listening-test designs, acceptance targets. Label every item **E** (established DSP / published),
  **B** (baseline measured by Claude Code — take these numbers from this brief), **P** (proposal to implement and test)
  or **G** (acceptance goal).

**How to use this brief.** Sections 1–9 are the state of X 0.4.0 as built and measured by Claude Code (code map, exact
signal flow, measurements, the owner's listening results, known weaknesses, the regression ledger). Section 10 is Claude
Code's *suggested* 0.5.0 plan and section 11 suggested gates: you own the research and design, so challenge them, improve
them, replace what you can do better, and verify the literature yourself. You do not have the repository; this brief is
your view of it. Name files, functions and parameter IDs as they appear here so Claude Code can act without guessing.

**What worked in the 0.4.0 prompt pair (keep doing it):**
- E/B/P/G evidence labels; "proposals are hypotheses: implement a scalar reference, test against closed forms, compare
  against the current method, keep only if it wins".
- An explicit regression ledger and "do not modify unrelated code / do not redesign the UI".
- Reference kernels with exact equations (pitch trajectory, energy reservoir, ADAA divided difference, TPT SVF, ladder
  feedback solve): they were implemented and matched their closed forms to 0.04 cent / 0.008 dB.
- "Never fabricate a build, benchmark or audition"; "report blockers precisely".

**What to do better this time (lessons from 0.4.0):**
- **Design the listening tests for the owner's real setup** (phone + earbuds): every low-note test also gets an
  octave-up twin, clips keep their real preset level, **one variable per A/B pair** (0.4.0 had one pair that changed drive
  method *and* drive position, so it could not decide anything), a hidden identical pair, short rounds (≤ 12 minutes),
  answers exported as text.
- **Specify metrics precisely.** The historical alias metric (Hann window) has a ~57 dB floor even at 384 kHz and cannot
  rank anything; specify the window (4-term Blackman-Harris), band, harmonic tolerance and reference rate.
- **Low end is the owner's first criterion.** Every proposal must state what it does to the fundamental and to the
  sub band, and include a gate for it.
- **Give exact targets with today's baseline** (from this brief), so "better" is measurable.
- Repository facts: work continues on the branch named in this brief, or on the branch the owner names; state the
  version bump (0.4.0 → 0.5.0 in `CMakeLists.txt`).
- Claude Code's environment limits: no audio playback, no DAW, Linux container (Windows only through CI). Building some
  downloaded third-party SDKs locally may not be permitted, so CI is the validator path. It *can* publish interactive web
  pages for the owner (it built the phone listening test that way), so ask for listening tests in that form.

**Your goal for this session:** read sections 1–11, research what will make each weakness in section 7 better than the
state of the art you can verify, then write the two files above for X 0.5.0. Before the files, list any questions for the
owner. Then give the master prompt and the data pack as separate, complete Markdown documents.

---

**Purpose of the rest of this document.** It is the complete hand-over from the 0.4.0 work: what the engine is, exactly
how it works, what was measured, what a human heard, what is weak, what must never regress, and a suggested plan with
acceptance gates. Everything stated as a result below was produced by an actual run (tests, renders, CI) or by the
owner's own listening. Hypotheses are labelled as such.

**Date:** 2026-12-04. **Repository:** `github.com/R4N-WAV/xbass`, branch `claude/new-session-mfp44g`, head `b3438ad`
(0.4.0 + listening test + this brief). Baseline before 0.4.0: commit `fc0b8ac` (X 0.3.1).

**Ambition and honesty.** The owner wants "the best DSP bass engine ever". Treat that as a direction, not a claim:
nobody can verify "best ever". Make it concrete: every change must beat the current engine on a named measurement *and*
in a blind listening comparison, without breaking anything in the regression ledger (section 8). Never report a build,
test, benchmark or listening result that was not actually run. Do not market proposed models as scientifically novel.
Use no sampled, extracted or proprietary material (no ROM samples, no copied source code, no copied presets).

---

## 1. Product in one page

- **X** is a bass-first VST3 instrument (plus Standalone) by R4N, Windows x64 primary (FL Studio is the owner's DAW),
  built with JUCE (submodule `external/JUCE`) and CMake. Linux builds the engine, tools and plugin for testing.
- **Engines.** VANTA (default) and SCME (the earlier 0.2 modal engine, restored and selectable in 0.4.0). No third engine.
- **VANTA sources (0.4.0).** `808` (resonant), `SUSTAIN` (held sub / analog-inspired), `DIGITAL` (procedural
  workstation-style), `STRING` (modal electric-bass string; the 0.3.x engine, sound unchanged).
- **Priorities (owner):** true 808s, sustained subs, analog mono bass, digital/workstation bass, then realistic
  instrument bass. Low end must stay heavy and clean; it must still read on phone speakers.
- **Interface:** a rendered 3D hardware unit (Blender artwork + native JUCE live layer). Do not redesign it, regenerate
  artwork or change fonts unless the owner asks. Five chassis keys are baked into the artwork with the captions
  STRING / EXCITE / PICKUP / VOICE / DRIVE; in 0.4.0 their pages show controls of the selected source.
- **Fixed contracts:** 16-sample latency for every source, always-High quality, power switch semantics, Foundation
  start-up preset, global Tune (A4 400–480 Hz) and Octave (−2…+2, default −1) never written by presets.
- **Status:** all automated gates pass (section 5). **No DAW test has been done. One partial human listening round on a
  phone with earbuds** (section 6). Not production-validated.

---

## 2. Code map (all engine code is JUCE-free and real-time safe after `prepare()`)

| File | Lines | Role |
|---|---|---|
| `Source/Engine/Params.h` | 163 | Plain-unit patch model: `VantaParams` (string), `SynthParams`, `ScmeParams`, `Generator`, `EngineKind`, macro `Target` enum (append-only) |
| `Source/Engine/Engine.{h,cpp}` | 108 / 431 | Voice manager over three preallocated pools (string, synth, SCME), effective-value computation, buses, latency pad, DC blocker, safety ceiling |
| `Source/Engine/VantaModel.h` | 277 | String laws as pure functions (mode frequencies, loss, excitation, pickup, loudness calibration, velocity, saturator + ADAA) |
| `Source/Engine/VantaModalBank.h` | 71 | SIMD-across-modes complex modal kernel |
| `Source/Engine/VantaVoice.{h,cpp}` | 129 / 367 | String voice: 3 excitation layers, settle, tension, pickup sensing, split drive |
| `Source/Engine/VantaNonlinear.h` | 190 | TPT SVF, LR4 crossover, ADAA saturator, 33-tap halfband 2x up/down, split-band drive |
| `Source/Engine/SynthDsp.h` | 377 | Synth laws: pitch trajectory, energy reservoir, taper, drive projection table, spectral frames, mip-mapped wave bank, ladder |
| `Source/Engine/SynthVoice.{h,cpp}` | 106 / 370 | Synth voice (808 / SUSTAIN / DIGITAL) |
| `Source/Engine/Scme/*` | ~900 | SCME restored from commit `db0549b`, namespace `xe::scme`, DSP unchanged |
| `Source/Engine/FactoryPresets.h` | 253 | Three preset tables: `kSpecs` (string), `kSynthSpecs`, `kScmeSpecs` |
| `Source/Plugin/Parameters.{h,cpp}` | | 85 host parameters, `ParamReader` (audio thread, no allocation), state version 4 |
| `Source/Plugin/PluginProcessor.*` | | MIDI (sample-accurate splitting), octave map `soundingFor[128]`, power, state, presets, AnalysisTap |
| `Source/UI/*`, `Source/Plugin/PluginEditor.cpp` | | Editor; `Source/UI/VantaAbout.h` = About text (keep in step with the engine) |
| `tests/vanta_tests.cpp` | 784 | `xtests`: 47 string checks |
| `tests/synth_tests.cpp` | 491 | `xsynth_tests`: 32 checks for synth sources, SCME, transitions |
| `tools/xrender.cpp` | 653 | Render / measurement harness (modes listed in section 9) |
| `tools/xcallback.cpp`, `tools/xbench.cpp` | | Callback-time percentiles; kernel benchmarks |
| `tools/xuitest.cpp` | | Headless plugin state tests (28) and editor soak |
| `tools/apply_levels.py`, `tools/golden_compare.py` | | Write preset trims; compare golden hashes |
| `Documentation/VANTA_DSP_ARCHITECTURE.md` | | Long-form architecture (Parts I–V) — read it |
| `Documentation/VALIDATION.md`, `docs/DECISIONS.md` (D-001…D-034), `docs/KNOWN_RISKS.md` (R-01…R-20) | | Evidence, decisions, risks |

---

## 3. How VANTA works today (0.4.0)

### 3.1 Engine level
- One voice manager (mono with 4 voices for fret changes / legato glide / poly 1–8, oldest steal with 4 ms fade,
  note stack, sustain pedal CC64, one-shot, pitch bend ±24 st smoothed, mod wheel → MOTION macro, play-aware velocity
  for fixed-velocity input) drives the pool chosen by the patch: STRING, SYNTH or SCME.
- Switching pool (or synth generator) ends the old pool's voices within a bound: string fret-mute ≤ 40 ms, synth/SCME
  4 ms choke. Inactive pools run no inner loop.
- Control rate: 16 samples counted from each strike, so output is bit-identical for any host block size.
- Output: buses → 16-sample pad for paths without internal delay → 5 Hz one-pole DC blocker → output gain (smoothed) →
  safety ceiling (identity below 0.95, soft knee bounded at 1.0) → L = R (mono by design).
- Macros WEIGHT / BITE / MOTION offset up to 4 targets each (per preset maps, `effective = base + lerp(min,max,macro)`).

### 3.2 STRING source (0.3.x, untouched in 0.4.0)
- Modal string: `f_k = k f0 sqrt((1+Bk²)/(1+B))` (fundamental exactly f0), loss `σ(f) = σ0 + σ2 f²` from Sustain
  (T60 at f→0) and Damping, plus mute (release = finger mute, never an amplitude envelope) and a per-layer decaying
  "settle" loss. Complex modal state `z += a z`, coefficients built in double without cancellation, float state,
  SIMD across modes (8 lanes). Up to 128 modes, all below 0.45 fs, raised-cosine fade from 0.40 fs.
- Three independent excitation layers per voice (repeat notes add a layer; old tails continue; merge policy never
  re-brightens). Excitation: pluck position, strike/pluck mix, contact width (Gaussian), finite release time
  (2nd-order roll-off `1/(1+(fT/0.73)²)`), velocity-dependent. Per-strike loudness calibration using the string's
  intrinsic loss only (fix for the 0.3.0 repeated-note +11 dB jump).
- Pickup: position, aperture, magnetic sensing (velocity) through an LC resonance (Q 1.5).
- Tension pitch rise from smoothed modal energy (≤ ~+18 cents at full depth). Seeded contact noise.
- Drive: LR4 crossover at 130 Hz; low band clean; high band through algebraic sigmoid `x/sqrt(1+(gx)²)` with exact
  first-order ADAA at 2x (33-tap halfbands, 16 samples latency).

### 3.3 SYNTH sources (new in 0.4.0) — `SynthVoice`
```
pitch    f = 440·2^((semis−69)/12 + c(t)/1200),  c(t) = c_fast e^{−t/τf} + c_slow e^{−t/τs}   (+ drift)
phase    y[n] = sin(2π φ[n]),  φ[n+1] = φ[n] + (f[n] + f[n+1]) / (2 fs)
source   b = sin θ  (fundamental, always exact)
         808:     + Σ_{k=2..24} a_k(t) sin kθ,  a_k = 0.6·Growl·k^{−β(t)}·W(kf/fs)/n_ref,  β: β_bright → 2.6 over Tone Time
         SUSTAIN: + residual tables (family Sine/Tri/Saw/Square/Pulse, 3 frames, Shape + ShapeEnv·e^{−t/ToneTime})
         DIGITAL: + residual tables (Hollow/Wood/Nasal/Glass/Keys, 4 attack frames at 0/8/40/120 ms × ToneTime/40 ms)
         + detuned residual layer (never the fundamental) + phase-locked sub octave
drive    + A Σ_{k=2..16} T_k(gA) basis_k(θ)   (projection: harmonics of tanh(a sin θ) relative to its fundamental)
amp      A = S + (1−S)·sqrt(w e^{−2σp t} + (1−w) e^{−2σb t}),  attack ramp (min 0.5 ms), release, one-shot, 4 ms choke
filter   off | TPT SVF LP12 | 4-stage ladder, feedback u + K tanh(G⁴u + S) − x = 0 (Newton in bracket), K = 3.9·Reso | BP
         Sub Lock: b + sub bypass the filter
click    808/SUSTAIN damped tone (900–3500 Hz, 1.5 ms); DIGITAL seeded band-passed noise (4 ms)
```
- Tables: residual (k ≥ 2) single-cycle tables, N = 4096, 9 mip levels (level j holds harmonics ≤ 2^(j+1), max 512),
  built by inverse FFT at `prepare()` (~5.2 MB shared), two levels crossfaded by log2(0.45 fs/f), 4-point Hermite.
  DIGITAL families use phase offsets −πk(k−1)/32 to reduce crest factor.
- Drive table: 160-point grid of `a`, harmonics 2–16, symmetric tanh and asymmetric `tanh(x+0.6) − tanh 0.6`;
  drive gain `g = 10^(Drive/20) − 1` plus velocity tone. Shares Drive, Release, Level, Dynamics, Velocity Tone with the
  string.
- Retrigger: Phase **Reset** (new voice at phase 0, old choked over 4 ms) or **Free** (in-place, phase-continuous,
  1.5 ms slew). Legato overlap = glide (linear in semitones, constant time).
- Gain: synth voice 0.22; presets trimmed to −16 dBFS short-term (100 ms RMS) on a reference riff, capped so the riff
  peak ≤ −3.0 dBFS.

### 3.4 SCME (restored)
- 0.2 State-Coupled Modal Excitation: unit-energy pluck × pickup excitation of up to 32 modes, harmonic-state tilt
  controller (attack tilt → body tilt over Transient Time, +24 dB cap), shared tanh with ADAA, TPT SVF, ADSR.
- Runs at 2x with a 65-tap halfband decimator. 0.4.0 fixed its latency from 15.5 to exactly 16 samples
  (decimator pairing).
- Restored output measured against the original 0.2 build: identical within 0.1 dB in attack and body brightness, and
  partial 20 identical.

### 3.5 Parameters (85; IDs append-only; state version 4)
0.3.1 (31): `m_weight m_bite m_motion out_gain v_mode v_poly v_legato v_glide v_glide_mode v_bend v_oneshot g_tune
g_octave vt_sustain vt_damping vt_stiff vt_tension vt_settle vt_settle_t vt_pluck vt_contact vt_strike vt_dynamics
vt_veltone vt_noise vt_pickup vt_pu_width vt_pu_tone vt_drive vt_release vt_level`.
0.4.0 (54): `x_engine vt_gen sy_wave sy_table sy_shape sy_shape_env sy_tone_t sy_drop sy_drop_t sy_tail sy_tail_t
sy_punch sy_punch_t sy_decay sy_sustain sy_attack sy_click sy_asym sy_filter sy_cutoff sy_reso sy_fenv sy_fdecay sy_key
sy_lock sy_detune sy_layer sy_sub sy_drift sy_phase sy_color` and 23 SCME IDs `sc_modes … sc_level` (0.2 IDs).
Migration: a state of version 3 gets every absent parameter written with its default before `replaceState`, because
JUCE keeps an absent parameter at its *current* value. States < 3 load Foundation.

### 3.6 Factory presets (100)
- **STRING (49, unchanged from 0.3.1):** INIT; FINGER Foundation, Low Authority, Round Wound, Flat Wound, Jazz Neck,
  Jazz Bridge, Motown Thumb, Deep Pocket, Studio Upright, Hard Fingers; PICK Bridge Pick, Punk Pick, Clean Pick, Felt
  Pick, Steel Key, Muted Pick; SLAP Thumb Strike, Pop Line, Muted Slap, Funk Thumb; FRETLESS Fretless Glide, Mwah,
  Singing Slide, Dark Fretless; MUTED Palm Mute, Foam Mute, Dead Thump, Staccato Pick; DRIVEN Grind, Fuzz Rail, Tube
  Growl; POLY Six Strings, Chord Strings, Octave Harp; SYNTH (string used synthetically) Square Pluck, Saw Pluck,
  Classic Mono Pluck, Rubber Pluck, Glass Pluck, Analog Stab, Snap Bass, Sub Pluck, Mono Lead Bass, Wire Pluck,
  Wooden Synth, Brass Pluck, Retro Mono.
- **808 (14):** Clean 808, Long 808, Short Punch 808, Soft Round 808, Vintage Boom, Glide 808, Phone Growl 808,
  Crunch 808, Clipped 808, Asym Knock 808, Double Body 808, Held 808, Square Knock 808, Distant 808.
- **SUB (9):** Sine Sub, Warm Sub, Fat Sub, Deep Pulse Sub, Rounded Tri Sub, Legato Sub, Octave Sub, Pluck Sub,
  Reese Sub.
- **ANALOG (12):** Warm Saw, Hollow Pulse, Ladder Growl, Filtered Tri, Detuned Saw, Elastic Pluck, Acid Line, Square
  Mono, Brass Mono, Round Ladder, Bite Saw, Stab Bass.
- **DIGITAL (10):** Hollow Digital, Wood Keys, Nasal Lead Bass, Glass Octave, Keyboard Sub, Workstation Pick, Lo-Fi
  Digital, Bright Keys Bass, Digital Slap, Soft Digital.
- **MODAL / SCME (6):** Modal Finger, Steel Pick, Thumb Pop, Fretless Line, Muted Dub, Iron Strings.
- All 51 new presets were designed **without listening**, from measurements only.

---

## 4. Measured results (0.4.0)

| Item | Result |
|---|---|
| 808 pitch trajectory vs independent phase integral | worst 0.037 cent per period (vs a reference without the 5 Hz DC blocker: 2.87 cent; the blocker's phase moves with frequency) |
| 808 envelope vs closed form | worst 0.008 dB |
| 808 residual harmonics vs formula | worst 0.016 dB; growl k4 −20.3 dB (50 ms) → −27.5 dB (1.2 s) re fundamental |
| Held 20 s E1 sub | 0.00000 dB change |
| Saw table vs 1/k (k 2–24) | worst 0.009 dB |
| Tuning | A4 432 Hz exact; static f0 within 0.0001 cent, notes 23–72 × 44.1/48/96 kHz |
| Drive on 808 (0–36 dB) | fundamental change 0.0000 dB; harmonic-to-rest 96.9 dB |
| Same-sample note-off/on restrike | > 1 kHz content −29.9 dB (808) / −32.3 dB (SUSTAIN) vs a fresh onset −30.2 / −34.0 dB |
| 4 ms choke of a low note | no oscillation after; subsonic DC-blocker settling 27.4 dB below the note |
| Drive comparison, E1 sine (`xrender --character`) | projection h2–16 at −23.5 / −8.5 / −6.9 dB re fundamental (6/18/36 dB drive); split drive −104 / −99 / −61 dB (fundamental below its 130 Hz crossover) |
| Drive comparison, saw E2 at 36 dB | projection: fundamental 0.000 dB, harmonic-to-alias 93.2 dB; split: −1.09 dB, 72.3 dB |
| String note-aware crossover (ablation, not shipped) | ρ 1.8: worst fundamental change 1.06 dB vs 1.39 dB (fixed 130 Hz) at equal density |
| Alias, bright A4 +24 dB, Blackman-Harris (44.1 / 48 / 384 kHz ref) | STRING 59.6 / 71.5 / 92.0 dB (**real aliasing in the string drive**); 808 96.5 / 93.5 / 98.0; SUSTAIN saw 93.8 / 93.2 / 94.7; saw + ladder 70 % 92.8 / 93.1 / 93.1; 12 % pulse 93.1 / 92.9 / 94.1; DIGITAL glass 94.8 / 93.0 / 96.0; SCME 90.8 / 92.1 / 92.5 |
| Historical alias metric (Hann) | floor-limited at ~57 dB even at 384 kHz → useless for ranking; do not use it alone |
| Callback, 8 voices, 48 kHz, 64-sample blocks (Xeon 2.1 GHz VM, GCC -O3) | p50 / p99: 808 56 / 75 µs; Sine Sub 41 / 64; Warm Saw 84 / 112; Ladder Growl 106 / 177; Hollow Digital 53 / 123; SCME 96 / 166; STRING ~250 / ~420 µs. At 96 kHz / 64 samples the string's 8-voice p99 approaches the deadline on this VM |
| Small-speaker band (150–1000 Hz share, E1) | Clean 808 −44.2 dB, Phone Growl 808 −23.1, Crunch −17.4, Clipped −11.3, Fat Sub −21.4, Sine Sub −110.7 |
| Held-key level stability (all SUB / ANALOG / DIGITAL) | −0.15 … +2.5 dB from 0.5 s to 1.75 s |

---

## 5. Automated gates (all currently passing)

- `xtests` 47/47 (Release, ASan/UBSan, Windows MSVC).
- `xsynth_tests` 32/32 (Release, ASan/UBSan; MSVC in CI).
- Golden regression: all 49 0.3.1 string presets bit-identical to the 0.3.1 baseline (riff + held E1 + A2 float
  hashes), Release and sanitizer builds, locally and on GitHub's runner (`tools/golden_compare.py`, in CI).
- `xuitest state` 28/28: 85 parameters round-trip, v3 → v4 migration (bit-identical audio), presets keep Tune / Octave /
  power, all 100 presets load and play in bounds.
- Editor soak (pages rebuilt while audio runs): pass. ThreadSanitizer soak: 0 warnings.
- Windows CI: MSVC build, static-CRT check, Steinberg VST3 validator 47/47 standard + 537/537 extensive, installer tests.
- Real time: 0 allocations during note storms on every source and engine switches. Block sizes 1/17/64/256/1024
  bit-identical. Finite and bounded at 44.1 and 192 kHz at parameter extremes.

---

## 6. What the human heard (listening round 1, owner, phone + earbuds)

Blind, level-matched (−16 dBFS short-term), sides shuffled, sample-synchronous A/B switching.

| Pair | Result | Owner's words / interpretation |
|---|---|---|
| Driven saw (Warm Saw, 30 dB): projection drive vs 0.3.1 split drive | **split strongly preferred (+2)** | Projection side "lacking BASS, sounds wonky"; split side "a little too subby". **Confounded test:** projection drive sat *before* the resonant ladder (pushing it harder), split drive was applied *after* the voice. Still a real finding: drive into the resonant ladder loses low end |
| Sub Lock on vs off (Ladder Growl) | **Sub Lock on strongly preferred (+2)** | The fundamental going through the resonant ladder sounded "very hollow and thin; not like a bass". The ladder's bass loss with resonance is a product problem |
| String fixed 130 Hz vs note-aware crossover | no difference (0) | "Very much the same"; maybe slightly less low end on one, unsure |
| VANTA Bridge Pick vs SCME Steel Pick | SCME a bit better (+1) | "Sounds more like a synth bass"; SCME has "a weird bell, really bright pluck on each note". Not a bug: identical to 0.2 (bright +16 dB/oct attack tilt over 20 ms on stretched partials) |
| Control (identical files) | no difference (0) | Listener reliable |
| 808 drive, VANTA vs SCME fingerstyle, punch model, tail bend | not answered | |

Behaviour checks: held sub **pass**; drive sweep **fail**; slides, repeats, low range, detuned layer **unsure**; phone
not answered; no preset ratings yet.
**Test flaws found afterwards (mine):** the drive-sweep clip was rendered without the preset trim, so the E1
fundamental was only −31 dBFS (measured: identical in all four segments, harmonics rising). Earbuds barely reproduce
31–41 Hz, so every check built on E1/B0 is unreliable on a phone. Next tests must provide octave-up versions of low
clips, keep preset trims, and never mix two changes in one pair.

**Conclusions the owner's ears support so far:** (1) low-end weight beats everything; anything that thins the
fundamental loses. (2) The resonant ladder as implemented thins bass. (3) A pure 808 sine is not enough on earbuds;
upper harmonics that *track* the bass matter, but must not cost weight. (4) The owner likes synth-like plucks and
dislikes strongly "bell"-like inharmonic attacks.

---

## 7. Known weaknesses (ranked) — the 0.5.0 work list comes from here

1. **Ladder filter bass loss (measured).** Linear 4-pole ladder DC gain is 1/(1+K); makeup is only sqrt(1+K).
   Measured on the engine (saw E1, cutoff 400 Hz, key track 0, Sub Lock off): fundamental −13.40 dBFS at Resonance 0 %,
   −16.09 at 30 %, −18.04 at 60 %, −19.32 at 90 % — i.e. **−2.7 / −4.6 / −5.9 dB**. Sub Lock defaults off. This is the
   measured cause of the owner's "hollow and thin, not like a bass".
2. **Drive is applied before the filter in SYNTH**, and the drive amount is mapped as raw gain: high drive makes the
   residual harmonics strong relative to a fixed fundamental, and after loudness matching the sound reads as
   "less bass". There is no post-filter saturation option and no loudness/weight-preserving drive law.
3. **Projection drive is harmonics 2–16 only.** At E1 that ends at 660 Hz: limited bite on small speakers, and a
   "different" character from real saturation (no intermodulation between existing partials).
4. **STRING drive aliases** at high drive (59.6 dB at 44.1 kHz, Blackman-Harris, +24 dB). Fixing it needs more
   oversampling or better antialiasing inside the 16-sample latency budget.
5. **Presets unvalidated by ears.** 51 new presets, 0 rated. Several were designed with Sub Lock off and resonant
   ladders (likely thin: Warm Saw, Ladder Growl, Acid Line, Elastic Pluck, Square Mono, Round Ladder, Stab Bass, Brass
   Mono, Hollow Pulse, Filtered Tri).
6. **No modulation beyond envelopes**: no LFO/vibrato, no velocity → filter, no aftertouch, no mod-matrix. Glide is
   linear in semitones with constant time only.
7. **808 model gaps:** the body is a perfect sine; no amplitude-dependent pitch (real analog bass drums and many
   producers' 808s detune slightly with level), no "saturated body" option (distorting the decaying sine itself,
   as hardware-style 808 processing does), click is a simple damped tone.
8. **DIGITAL formants are on the harmonic index**, so they move with pitch; real workstation timbres often have
   fixed-frequency resonances. Only 5 families, frames static apart from the timeline.
9. **Choke residue** (subsonic DC-blocker settling ~27 dB below the note after a 4 ms choke of a low note).
10. **Performance:** string 8 voices at 96 kHz / 64 samples p99 near the deadline on the test VM.
11. **UI:** chassis captions are artwork; RELEASE knob does not drive SCME; host tail reported as 10 s although
    one-shot decays can be longer.
12. **No DAW validation** of 0.4.0 (85 parameters, state v4). FL Studio + one more DAW required.

---

## 8. Regression ledger — must never break

1. Repeated notes keep their level (< 2 dB): string loudness calibration uses intrinsic loss only, the mute is lifted
   on a new strike, tables refresh.
2. Stable complex-increment modal coefficients (built in double without cancellation); fundamental pinned to f0;
   independent strike layers; per-strike calibration applied to output, not state.
3. Sample-accurate MIDI splitting, constant 16-sample latency for every source (SCME 2x path exactly 16).
4. No allocation, lock or I/O in the audio callback; heavyweight `Engine` (~125 kB+) on the heap in tests/tools (MSVC
   stack).
5. Play-aware dynamics only after 3 identical velocities; any varied velocity passes through unchanged.
6. `soundingFor[128]` note-off mapping (octave change while held never leaves a stuck note).
7. Global Tune and Octave never written by presets; power is not a parameter, saved with the project, never switched
   on by a preset; power-off clears audio, ignores MIDI, zeroes tap peaks, calls `allNotesOff(true)`.
8. Parameter IDs append-only, never reused (g_quality and g_engine stay retired). State migration must write defaults
   for absent IDs (JUCE `replaceState` pitfall). Old states (v3) open with their exact old sound.
9. Presets looked up by name; INIT first, Foundation the start-up preset; preserve existing names/categories.
10. Golden pack: the 49 0.3.1 string presets stay bit-identical **unless** a change is deliberately adopted after a
    blind A/B — then re-baseline explicitly and record why.
11. Block-size invariance (bit-identical for 1/17/64/256/1024), determinism after `prepare()` (a used engine renders
    exactly like a fresh one).
12. Re-run `xrender --level` + `tools/apply_levels.py` after any sound change; riff peak ≤ −3 dBFS.
13. Keep `Source/UI/VantaAbout.h` and `Documentation/VANTA_DSP_ARCHITECTURE.md` in step with the engine.
14. Shipping quality is always High; AnalysisTap, currentNote, macro reset, V-FLUX unchanged.

---

## 9. Tools and commands

```
git submodule update --init --depth 1 external/JUCE
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DX_BUILD_PLUGIN=OFF && cmake --build build
./build/xtests && ./build/xsynth_tests
./build/xrender --golden > g.csv && python3 -I tools/golden_compare.py audio_tests/baseline_0.3.1/golden.csv g.csv
./build/xrender --level | --character | --alias | --crossover | --sensing
./build/xrender --listen <dir> [subset]          # listening pack
./build/xrender --listentest docs/listening_test   # the phone listening test's audio + manifest
./build/xcallback csv [preset]                     # callback p50/p95/p99/max
cmake -S . -B build-asan -DX_SANITIZE=ON ...       # ASan/UBSan
cmake -S . -B build-plugin -DX_BUILD_UI_TEST=ON -DX_BUILD_INSTALLER=OFF && cmake --build build-plugin --target X_VST3 X_Standalone xuitest
xvfb-run -a ./build-plugin/xuitest_artefacts/Release/xuitest state | soak 60
```
Linux packages for the plugin: libasound2-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libxi-dev
libfreetype-dev libfontconfig1-dev libgl1-mesa-dev. CI: `.github/workflows/build.yml` (Windows MSVC + validator +
installer; Linux sanitizers + golden + render pack).

---

## 10. Claude Code's suggested 0.5.0 plan (you own the final design)

Work in this order. Each item: hypothesis → minimal scalar reference → tests against closed forms → controlled renders
and metrics → **blind A/B on headphones and on a phone (with octave-up versions of low clips)** → keep only if it wins
and passes section 8.

### P0-A  Low-end integrity everywhere (the owner's strongest signal)
- **Ladder bass compensation.** Replace the `sqrt(1+K)` makeup with proper passband compensation. Candidates
  (compare all three):
  1. Input gain compensation: `u = (1 + c·K)·x − K·tanh(y4)` with c ≈ 1 (restores DC gain to ~1 in the linear case;
     derive the exact c that keeps DC gain at 1 for the TPT form and check resonance peak height).
  2. Feedback high-pass: feed back `HP_fc_low(y4)` (one-pole at ~0.5–1× key-tracked fundamental) so resonance does not
     subtract the lows.
  3. Parallel low-band restoration: add `(1 − LP_ladder_lin(DC))·LP2(x)` crossfaded by resonance.
  Gate: fundamental of a saw at E1, cutoff 400 Hz, Resonance 0–100 %: change ≤ 1 dB (today −2.7 / −4.6 / −5.9 dB at
  30 / 60 / 90 %);
  self-oscillation behaviour unchanged; alias ratio ≥ 90 dB (Blackman-Harris); blind A/B vs Sub Lock on.
- **Sub Lock default on** for every ANALOG/SUB preset with a resonant filter, unless a blind A/B says otherwise per
  preset. Consider making Sub Lock a crossover (fundamental + a key-tracked low band) rather than "fundamental only",
  so the 2nd harmonic of low notes also keeps its weight; evaluate both.
- **Weight-preserving drive law.** Today `g = 10^(dB/20) − 1` grows the residual without bound relative to the fixed
  fundamental. Define drive so that (a) the fundamental stays exact, and (b) the ratio of sub energy (< 120 Hz) to
  total stays ≥ a target, e.g. by limiting residual energy to a curve (soft-knee on Σ T_k²) or by mapping Drive to
  "harmonic share" in dB directly. Gate: sub fraction at 36 dB drive ≥ −6 dB on Crunch 808 (measure today's value
  first); blind A/B "heavier and grittier" against 0.4.0.
- **Drive position.** Add Pre / Post filter (post = after the filter, still fundamental-protected). Default Post for
  resonant patches. Redo the drive A/B fairly (both sides with the filter off, then both post-filter).

### P0-B  A better drive core (synth)
- Keep projection for the fundamental-protected part, but extend it:
  1. Harmonics up to `min(48, 0.45 fs / f)` instead of 16 (table or Chebyshev recurrence; same exact-fundamental
     property). Gate: share 150–1000 Hz at E1 for Phone Growl 808 ≥ −20 dB without losing weight.
  2. Optional **true waveshaping of the residual band** (everything except the fundamental): `y = b + N(h)` with ADAA
     (first order, the exact rational divided difference already in `VantaModel.h`) at 2x inside the 16-sample budget,
     giving the intermodulation "glue" real saturation has, while the fundamental stays exact.
  3. A "tube/tape" asymmetric mode whose even harmonics fall with level (bias that tracks the envelope).
  Blind-compare: projection-only vs projection+residual-shaping vs 0.3.1 split, three drive levels, filter off.

### P0-C  Presets driven by ears
- Finish round 1, then a short phone-friendly round 2 (8–12 minutes): each check with an octave-up twin, trims kept,
  one variable per pair, a hidden identical pair, presets per category.
- Re-voice every preset rated ≤ 3 or flagged "thin low end"/"harsh". Delete rather than keep weak presets: quality over
  count. Re-measure levels afterwards.

### P1-A  808 that competes with the best production 808s
- **Saturated body option:** shape the decaying body itself (`N(A·sinθ)` through the projection table, so harmonics
  fade naturally with the decay) — distinct from the growl residual.
- **Amplitude-dependent pitch** (small, bounded, e.g. +x cents ∝ A²) as an option: proposed, verify by listening.
- **Better transient:** short pitched noise burst + very fast pitch chirp (separate from the body), with its own level
  and tone; keep phase-0 starts (no click unless asked).
- **Glide curves:** exponential (log-frequency smoothing) and "808 slide" with overshoot-free constant-rate option;
  glide time vs interval modes. Test: lands in tune within 0.1 cent, phase-continuous.
- **Overlap behaviour:** choose per preset between choke, legato slide and layered retrigger, and test same-sample
  note-off/on.

### P1-B  STRING quality
- **Fix drive aliasing:** options inside 16 samples: 4x with polyphase IIR halfbands (minimum-phase, low latency),
  or 2x + second-order ADAA, or band-limited ramp (BLAMP) corrections. Gate: ≥ 85 dB Blackman-Harris at 44.1 kHz,
  bright A4 +24 dB, latency 16, CPU ≤ +25 %. Re-baseline the golden pack only after a blind A/B.
- **Note-aware crossover** (ρ ≈ 1.8): no audible difference in round 1; keep shipping 130 Hz unless a drive-heavy A/B
  favours it.
- **Finger realism:** bounded velocity-correlated variation of release time and pluck position, two alternating
  finger states (deterministic), release noise distinct from attack noise. Gate: blind A/B against 0.4.0 on a
  fingerstyle riff, no repeated-note level regression.

### P1-C  Expression and modulation (currently missing)
- Velocity → filter envelope amount and cutoff; mod wheel and aftertouch routable (drive, cutoff, vibrato, growl);
  one LFO per voice (sine/tri, key-sync, delay/fade) for vibrato and filter. Keep sample-accurate and block-invariant.
- Consider MPE-lite (per-note pitch bend) only if the owner wants it.

### P1-D  DIGITAL realism
- Add fixed-frequency formant resonances (2–3 resonant peaks independent of pitch) on top of the harmonic-index
  spectra, as an option per family; more families from the owner's references (described in words, never sampled).
  Gate: distinctness (centroid / band-share separation) and blind preference.

### P2  Performance, UI and host
- Profile at function level before any SIMD. Target: string 8 voices at 96 kHz / 64 samples p99 < 50 % of the
  deadline on the reference machine.
- RELEASE knob per engine; host tail from the longest active decay; chassis captions only if the owner commissions new
  artwork through the Blender pipeline.
- FL Studio + Reaper (or Ableton) tests on the owner's machine: load, state reload of 0.3.x and 0.4.0 projects,
  automation of new parameters, offline bounce = realtime render.

---

## 11. Suggested acceptance for calling 0.5.0 "better"

- Every section-8 item still true (tests green, golden pack unchanged or deliberately re-baselined with an A/B record).
- Blind A/B (owner, headphones **and** phone): 0.5.0 preferred over 0.4.0 in ≥ 70 % of decision pairs, no pair where
  0.5.0 loses on low-end weight; control pair answered "no difference".
- Every factory preset rated ≥ 4 by the owner or removed.
- Alias ≥ 85 dB (Blackman-Harris) for every source at +24 dB drive, 44.1 kHz.
- Low end: no preset loses > 1 dB of fundamental across its macro range; sub fraction targets met.
- CPU: p99 < 50 % of the deadline for 8 voices at 48 kHz / 64 samples on the reference machine for every source.
- DAW: FL Studio + one more host pass the load / state / automation / bounce checklist.
- Documentation (architecture, validation, decisions, About plate) updated in the same change.

---

## 12. Literature pointers (for verification and deeper work; not required to start)
Werner, Abel & Smith 2014 (TR-808 bass drum circuit model, DAFx); Parker, Zavalishin & Le Bivic 2016 (continuous-time
antialiasing of waveshaping, DAFx); Bilbao, Esqueda, Parker & Välimäki 2017 (antiderivative antialiasing, IEEE SPL);
Zheleznov & Bilbao 2024 (interpolation filters for ADAA, DAFx); Välimäki & Huovilainen 2006 (VA oscillators and
filters, CMJ); Välimäki, Pekonen & Nam 2012 (band-limited waveforms, JASA); Zavalishin, *The Art of VA Filter Design*
(TPT, ladder feedback); Bensa et al. 2003 (string dispersion/loss, JASA). Read licences before reusing any code.
