# X — Architecture Proposal (pre-implementation)

**Status:** DESIGNED ONLY. No engine code exists yet. Every routing choice marked *hypothesis* will be settled by A/B renders in Phase 3 (see the RESEARCH_LOG questions).
**Inputs:** the master prompt, the research dossier (both read in full), and ENVIRONMENT_AUDIT.md.

## 1. Signal flow (per voice)

```
MIDI ─► VoiceManager (mono-first, legato, glide in semitone space, ≤8 poly)
             │  pitch(t) = note + bend + glideCurve + pitchEnv(exp, ±48 st)
             ▼
 ┌──────────── CHARACTER PATH (may be stereo) ─────────────┐   ┌──── FOUNDATION PATH (always mono) ────┐
 │ Osc A  band-limited VA: saw / pulse(PWM) / tri / sine    │   │ SUB: sine │ tri │ "round" (sine + phase-  │
 │ Osc B  same set + detune/unison (upper only), sync       │   │      locked 2nd/3rd partials, level ctl)│
 │ TEXTURE (one of): 2-op PM pair w/ index env │ phase-dist │   │ octave 0/-1/-2, phase: reset│free       │
 │         │ wavefold                                       │   │ optional "warmth": ADAA soft-sat, tiny  │
 │ TRANSIENT: filtered noise burst + pitched click (≤80 ms) │   │                                        │
 │        ▼                                                 │   │                                        │
 │ FILTER  TPT SVF LP/BP/HP 12 & 24 dB  (+ ladder later,    │   │                                        │
 │         only if it wins listening tests)                 │   │                                        │
 │        ▼                                                 │   │                                        │
 │ DRIVE   ADAA tanh / asym / fold, inside 2×│4× oversampler │   │                                        │
 │        ▼                                                 │   │                                        │
 │ SUB-PROTECT HPF on driven path (hypothesis, 60–160 Hz)   │   │                                        │
 └───────────────────────────┬──────────────────────────────┘   └─────────────────┬──────────────────────┘
                             └──────────── Σ × AmpEnv (shared, per-layer level) ──┘
                                                │
GLOBAL:  voice sum ► DC blocker ► OUTPUT gain (smoothed dB) ► safety stage (see D-009) ► meters + analysis tap ► stereo out
```

**The core bet (hypothesis H1):** a *clean, mono, phase-reset sub* summed with a *separately driven character path* beats full-band drive for most bass families. WEIGHT and BITE can then move independently without the sub collapsing. H1 is tested against three alternatives in Phase 3: full-band drive, drive before the filter, and parallel full-band. An "Full-band" routing option stays if some presets (Furnace, Overpressure) sound better that way.

## 2. Voice model

| Aspect | Proposal | Reason |
|---|---|---|
| Default | Mono, last-note priority | Bass lines are monophonic. Glide and legato have to feel exceptional |
| Legato | When legato is on, overlapping notes glide and don't retrigger the envelopes | Standard bass technique |
| Glide | Constant-time, in semitone space; modes *always* / *legato-only* | Gives the same feel at every interval (dossier §7.4) |
| Note-off with held notes | Return to the most recent held note (stack of 16) | Predictable trills |
| Poly | 1–8 selectable, default 1. The final ceiling comes from CPU measurements on the reference machine | Bounded budget |
| Steal | Oldest voice. The stolen voice gets a 3–5 ms fade-out through a duplicate "ghost" slot (pre-allocated) | Avoids clicks |
| Retrigger phase | Sub always starts at 0 phase on a non-legato note-on (sine starts at its zero crossing, so no click). Osc A/B can be *reset* or *free* | Consistent 808 attack, phase-safe layering |
| One-shot | Per-preset flag: the amp env runs its decay and ignores note-off (808 mode) | Dossier §7.3 |

## 3. DSP module choices (first candidates)

| Module | First candidate | A/B against | How it's measured |
|---|---|---|---|
| VA oscillators | Mip-mapped band-limited wavetables (2048 samples, one table per octave, crossfade between levels) | polyBLEP | alias energy at notes 24–84, CPU per voice, PWM/glide artefacts |
| Sub | Direct sine (phase accumulator in double precision) | 2048-sample table + cubic interpolation | THD, frequency error < 0.01 cent |
| PM texture | 2-op phase modulation, ratio 0.5–8, index envelope, optional feedback | — | sideband aliasing at high index, oversampling need |
| Filter | TPT SVF (Zavalishin form, verified against impulse responses) | Huovilainen ladder (Phase 4, optional) | stability at 20 Hz–20 kHz × Q up to self-oscillation × 44.1–192 kHz |
| Drive | First-order ADAA tanh / asym / hard-clip, with 2× oversampling by default | oversampling only; ADAA only | alias SNR with a 1–5 kHz sine and a dense saw, matched loudness |
| Oversampling | `juce::dsp::Oversampling`: polyphase IIR (lower latency) by default, FIR in HQ | — | measured latency reported to the host |
| Envelopes | Exponential segments with analytic curve shapes and a linear-attack option | — | timing within 1 sample, retrigger continuity |

## 4. Parameters (stable IDs — frozen once the first preset ships)

String IDs use `juce::ParameterID{id, 1}`. **IDs are never renamed or reused.** New parameters get a new ID and a higher version hint.

| Group | ID | Name | Range / values | Default | Mapping | Smoothing |
|---|---|---|---|---|---|---|
| Macro | `m_weight` | Weight | 0–100 % | 50 | linear | 20 ms |
| Macro | `m_bite` | Bite | 0–100 % | 30 | linear | 20 ms |
| Macro | `m_motion` | Motion | 0–100 % | 0 | linear | 20 ms |
| Output | `out_gain` | Output | −24…+6 dB | 0 | linear in dB → `10^(dB/20)` | 30 ms |
| Voice | `v_mode` | Voice mode | Mono / Poly | Mono | discrete | at note boundary |
| Voice | `v_poly` | Voices | 1–8 | 4 | discrete | at note boundary |
| Voice | `v_legato` | Legato | off/on | on | bool | — |
| Voice | `v_glide` | Glide time | 0–2000 ms | 0 | skewed (centre 150 ms) | — |
| Voice | `v_glide_mode` | Glide mode | Always / Legato | Legato | discrete | — |
| Voice | `v_bend` | Bend range | 0–24 st | 2 | integer | — |
| Voice | `v_oneshot` | One-shot | off/on | off | bool | — |
| Osc A | `a_wave` | Wave | Sine/Tri/Saw/Pulse | Saw | discrete | crossfade 5 ms |
| Osc A | `a_oct` / `a_semi` / `a_fine` | Oct / Semi / Fine | −3…+3 / ±12 / ±100 ct | 0 | linear | pitch path |
| Osc A | `a_level` | Level | −inf…0 dB | −6 | dB skew | 10 ms |
| Osc A | `a_pw` | Pulse width | 5–95 % | 50 | linear | 10 ms |
| Osc A | `a_phase` | Phase | Reset / Free | Reset | discrete | — |
| Osc B | `b_*` | as Osc A, plus `b_detune` (0–50 ct), `b_width` (0–100 %), `b_sync` | | | | |
| Texture | `t_mode` | Texture | Off/PM/PhaseDist/Fold | Off | discrete | crossfade |
| Texture | `t_ratio` / `t_amount` / `t_env` / `t_fb` | Ratio / Amount / Env amt / Feedback | 0.5–8 / 0–100 % / ±100 % / 0–100 % | 2 / 0 / 0 / 0 | ratio stepped + free | 10 ms |
| Sub | `s_wave` | Sub wave | Sine / Tri / Round | Sine | discrete | crossfade |
| Sub | `s_oct` | Sub octave | 0 / −1 / −2 | −1 | discrete | at note-on |
| Sub | `s_level` | Sub level | −inf…+6 dB | 0 | dB skew | 10 ms |
| Sub | `s_harm` | Sub harmonics | 0–100 % | 0 | linear | 10 ms |
| Transient | `x_level` / `x_decay` / `x_tone` / `x_pitch` | Level / Decay / Tone / Pitch click | −inf…0 dB / 2–80 ms / 0–100 % / 0–100 % | −inf / 12 / 50 / 0 | skewed | — |
| Filter | `f_type` | Type | LP12/LP24/BP12/HP12 | LP24 | discrete | crossfade |
| Filter | `f_cutoff` | Cutoff | 20 Hz–20 kHz | 2 kHz | log | 5 ms (audio rate) |
| Filter | `f_res` | Resonance | 0–100 % | 10 | skewed | 5 ms |
| Filter | `f_env` / `f_key` | Env amount / Key track | ±96 st / 0–100 % | 0 / 50 | linear | — |
| Env ×3 | `ea_*`, `ef_*`, `em_*` | Amp / Filter / Mod ADSR | A 0–5 s, D 1 ms–10 s, S 0–100 %, R 1 ms–10 s, curve | — | time skew | — |
| Pitch env | `ep_amt` / `ep_time` / `ep_curve` | Amount / Time / Curve | ±48 st / 1–1000 ms / 0–100 % | 0 / 60 / 70 | linear / skew | — |
| LFO | `l_rate` / `l_sync` / `l_shape` / `l_amt` / `l_dest` / `l_retrig` | | 0.01–40 Hz or note values | | | |
| Drive | `d_type` / `d_amount` / `d_tone` / `d_mix` | Type / Drive / Tone / Mix | Tanh/Asym/Clip/Fold, 0–48 dB, … | Tanh / 0 / 50 / 100 | dB | 20 ms |
| Drive | `d_route` | Routing | Split (sub clean) / Full-band | Split | discrete | crossfade 10 ms |
| Global | `g_quality` | Quality | Eco 1× / Std 2× / HQ 4× | Std | discrete | latency change reported |

**Macros (deliberately not "magic"):** a macro is a real host parameter. Each preset stores a *mapping table*: up to 4 targets, each with a min, a max and a curve. The DSP applies `target_effective = base + macroCurve(m) * (max − min)` **internally**. It never writes to the target's host parameter, which follows the VST3 rule against one automated parameter silently changing another. The UI shows the active mapping (Concept C demonstrates this). MOTION = 0 always gives a static patch.

## 5. State and presets

- **Host state** = APVTS ValueTree: all parameters, the macro mapping tables, `stateVersion`, and the preset name and ID. UI-only state (scroll position, filter, favourites list) lives in a separate per-user settings file. It is never written into the host DSP state.
- **Factory presets:** versioned JSON compiled into the binary (BinaryData). The format is `{id, name, category, tags[], description, version, params{id: plainValue}, macros{...}}`. Unknown IDs are ignored. Missing IDs fall back to the parameter default. Both cases are logged in a debug build.
- **User presets:** the same JSON in `%APPDATA%/X/Presets/` (Windows), written only on the message thread.
- **Preset load:** on the message thread, set each parameter with `setValueNotifyingHost` *without* begin/end gesture, so the host shows the new values but doesn't record them as user automation. A `presetEpoch` atomic tells the audio thread to run a 10 ms output duck/crossfade, so the many parameter changes don't click. There is no "program" parameter in v1, which avoids the automation ambiguity VST3 warns about.

## 6. Thread model and audio→UI transport

| Thread | Owns | Never does |
|---|---|---|
| Audio | voices, DSP state, analysis tap (fixed buffers) | allocate, lock, log, touch UI, file I/O |
| Message / UI | editor, preset DB, file I/O, FFT on copied samples | touch DSP objects directly |

**Analysis contract** (audio → UI, single-producer/single-consumer, `juce::AbstractFifo` over pre-allocated storage):
1. Raw mono samples, decimated to ≤ 12 kHz, into a 16 k-sample ring. The UI copies them out and runs the FFT itself (YIN pitch estimate later).
2. Per-block atomics: peak L/R, RMS, sub-band RMS (< 120 Hz, a 2-pole LP on the audio thread), upper-band RMS, amp-env level, active voice count, current note and Hz from the voice manager (exact, no estimation).
3. `editorOpen` atomic: when false, the audio thread skips items 1 and 2 except the meters the host needs (none in v1).

The editor polls at 30–60 Hz from a `juce::VBlankAttachment`/Timer and never blocks the producer. If the FIFO is full, samples are dropped, never waited on.

## 7. Editor and graphics strategy (after the design gate)

- **Base layer:** pre-rendered Blender PNG layers at 1× and 2×, chosen by host scale. Software-rendered JUCE `Graphics` compositing is the **default, always-available path**.
- **Hero visual:** built first in software (the CPU path). It is driven only by the analysis contract. An OpenGL hero renderer is a *later, optional* add-on behind a `GraphicsBackend` interface. It needs a runtime fallback and has to pass the FL Studio open/close/resize stress tests before it's turned on by default (KNOWN_RISKS R-01).
- **Text, controls and lists:** native JUCE components with accessibility handlers. Nothing interactive is baked into bitmaps.

## 8. Test plan (summary — full matrix goes in TEST_PLAN.md in Phase 3)

1. **Unit:** MIDI→Hz across notes 12–72, phase accumulator drift over 10 minutes, glide monotonicity, envelope timing, ADAA small-Δ branch, SVF coefficient validity at the extremes.
2. **DSP renders:** an offline harness (`xrender`) renders deterministic MIDI phrases to WAV at 44.1, 48, 88.2 and 96 kHz. Metrics: peak/RMS/DC, alias SNR, mono-fold low-band loss, click detector (2nd-derivative spike detection on note/preset boundaries).
3. **VST3:** Steinberg validator in CI (Linux + Windows). The Plug-in Test Host runs manually on Windows.
4. **FL Studio:** the master prompt §8.3 checklist, run by the user with scripted steps, results logged in TEST_RESULTS.md.
5. **Sanitizers:** ASan/UBSan builds of the render harness on Linux. Optional TSan on a stress harness that simulates editor open/close while audio runs.
