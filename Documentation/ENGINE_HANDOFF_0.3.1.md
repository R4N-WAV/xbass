# X 0.3.0 → 0.3.1: what changed that matters to the engine

For whoever continues the VANTA engine. Baseline is X 0.3.0, commit `4ac1515`, which is VANTA as implemented from
`VANTA_DSP_Specification.md` and `VANTA_Master_Prompt_Claude_Code.md`. Most of 0.3.1 is the new 3D interface and
installer. Those changes are listed at the end only so they can be skipped. Everything else here touches the engine,
the parameters, the presets, or the plugin code around the engine.

## 1. Engine changes (`Source/Engine/`)

### 1.1 Bug fix: repeated notes jumped in level (the most important change)
- **Symptom in 0.3.0.** Repeating a note right after its note-off came out up to **+11 dB louder** and drove the
  saturator harder.
- **Cause.** The per-strike loudness calibration (`earlyLoudness`) used the voice's loss rates `sigma[k]` while the
  release ("finger") mute from the previous note-off was still active. That made the calibration see a short, quiet
  strike, so it boosted the new one.
- **Fix** (`VantaVoice::strike`):
  - The calibration now uses the string's own loss only: `stringSigma[k] = max(1e-6, sigma[k] - muteSigma)`.
  - A new strike lifts the mute immediately (`muteSigma = 0.0`). Before, a still-fading mute also damped the new
    strike by about -1.4 dB.
  - A non-fresh voice calls `updateTables(p, e)` at the strike, so the losses no longer include the mute.
- **Result.** Repeated notes stay within 1.6 dB of the first strike. Regression test: *"repeated notes keep their
  level"* (fails if the worst strike is ≥ 2 dB away).

### 1.2 New: play-aware dynamics (`Engine::playAwareVelocity`, used in `Engine::noteOn`)
- **When it applies.** Only for sources with no real velocity (e.g. a computer keyboard). It starts after **3
  identical incoming velocities in a row** (`sameVelStreak >= 2`). Any change in incoming velocity switches it off
  at once.
- **What it does.**
  - Fast repeats get up to **-1.5 dB**: full at a gap ≤ 50 ms, fading to 0 at 250 ms.
  - A note after a pause gets up to **+1 dB**: from 0 at 0.5 s to full at 2 s.
- **How the level is converted to velocity.** It goes through the amplitude law `A = v^(2·dynamics)`:
  `v' = v · 10^(dB / (40·dynamics))`, clamped to [0.02, 1]. It does nothing when `dynamics < 0.01`.
- **New engine state:**
  - `samplePos` counts samples and is advanced in `render()`.
  - `lastOnSample`, `lastVelIn` and `sameVelStreak` are new members.
  - All four are reset in `prepare()`.
- **Test:** "play-aware dynamics" checks the dB bounds and that a varied velocity passes through unchanged.

### 1.3 New: global tuning (`Patch::tuningSemis`)
- `tuningSemis` is concert pitch in semitones relative to A4 = 440 Hz. The plugin sets it as
  `12·log2(g_tune/440)`, with `g_tune` from 400 to 480 Hz.
- It is added to the pitch in both `VantaVoice::updateTables` (f0) and `VantaVoice::strike` (the mode-count limit).
- **Test:** "Tune: A4 = 432 Hz plays 432 Hz" (within 0.05 cent).

### 1.4 Quality is always High
- The `g_quality` parameter is removed, and `Patch::quality` now defaults to `Quality::high`.
- The `Quality` enum and the Eco/Normal paths still exist for tests and measurements; the plugin never selects them.
- Latency stays at a constant 16 samples.

### 1.5 Used from outside the engine (keep these working)
- `Engine::allNotesOff(true)` is now also called by the plugin's power switch when X is switched off.
- `Engine::currentNote()` feeds the NOTE readout and the V-FLUX display (through `AnalysisTap`).
- The band envelopes and transient value in `AnalysisTap` drive V-FLUX. They are computed in the tap from the output
  signal, not inside the engine.

## 2. Parameters and state (`Source/Plugin/Parameters.*`, `PluginProcessor.*`)
- **Parameter count is now 31**: `g_quality` removed, `g_tune` and `g_octave` added.
  - `g_tune`: "Tune (A4)", 400–480 Hz, default 440.
  - `g_octave`: "Octave", −2…+2, default **−1** (key C5 plays C4).
- **Global parameters.** `g_tune` and `g_octave` belong to the project. Presets never write them
  (`xp::isGlobal(id)`; `applyPreset` skips them).
- **Octave is applied in the processor, not the engine.** A per-key map, `soundingFor[128]`, stores the transposed
  note at note-on. Note-off releases exactly that note, so changing the octave while a key is held cannot leave a
  stuck note (test: "octave change while a key is held leaves no stuck note").
- **State version is still 3.** States older than version 3 load the startup preset.
- **The power switch is not a parameter.** It is an atomic in the processor, saved as the `power` attribute by
  `getStateInformation`/`setStateInformation`.
  - Presets don't carry it, and loading a preset never switches X back on.
  - When off: the buffer is cleared, MIDI is ignored, and the tap peaks are set to 0.
  - On the transition to off: `engine.allNotesOff(true)` is called.
  - Four tests in `xuitest state` cover it.
- **Knob feel is UI only** (half drag speed, Shift = fine). It does not touch the parameter ranges.

## 3. Presets (`Source/Engine/FactoryPresets.h`)
- **The table format changed.** Presets are now rows of `presetdata::kSpecs[]` (`Spec` struct: name, category,
  description, then sustain … velTone, flags, glideMs, out). `makeFactoryPresets()` builds the `Patch` objects from
  those rows.
- **49 presets**: INIT, then FINGER ×10, PICK ×6, SLAP ×4, FRETLESS ×4, MUTED ×4, DRIVEN ×4, POLY ×3, SYNTH ×13.
  - The **SYNTH** family uses the string model synthetically: a harmonic string, strike excitation, and a fast
    settle that acts like a synth's filter pluck. Examples: Square Pluck, Saw Pluck.
  - Real **808s, held subs and sustained Minimoog-style mono basses are not possible with VANTA as it is**. They
    need a synth source; the plan was to add one with the **0.4.0 engine**. This was a user request, and it is
    still open.
- **Levels are measured, not set by hand.** `xrender --level` measures each preset's untrimmed short-term loudness
  on the reference riff, and `tools/apply_levels.py` writes the trim into the `out` column. The trim is applied as
  the preset's Level (`v.levelDb`), not as Output: trims above +6 dB went past the Output range.
  - The current set peaks at ≤ −3.3 dBFS.
  - **Re-run both tools after any engine change that alters loudness.**
- **Presets are looked up by name**, never by index: `presetIndex(all, "Foundation")` and `kStartupPreset =
  "Foundation"`. INIT is first in the list, but new instances still start on Foundation (the user confirmed this).
  Tests and tools use `presetPatch(name)`.

## 4. Tests and tools
- `tests/vanta_tests.cpp`: **47 checks**, all passing on Linux (including ASan/UBSan) and on Windows MSVC.
  - New in 0.3.1: repeated-note level, play-aware dynamics, Tune 432 Hz, and the "finite & bounded" check across all
    49 presets.
  - `defaultPatch()` is Foundation.
- **MSVC stack.** An `Engine` is about 125 kB. On the stack in tests and tools it overflowed MSVC's 1 MB stack
  (`0xC00000FD`), so tests and tools now allocate it on the heap. Keep doing that.
- **`xrender`**: `--level` measures untrimmed presets; the default render pack uses Foundation, looked up by name.
- **`xuitest state`**: state round-trips, octave and tune, old-state rejection, and power. CI runs everything,
  including the Steinberg validator (47/47 standard).

## 5. A file to keep in step with the engine
- `Source/UI/VantaAbout.h` holds the short overview and specs list shown when a player clicks the VANTA ENGINE plate
  in the plugin.
  - Update it in the same commit as any engine change that alters what it says: synthesis method, string, excitation,
    pickup, drive, dynamics, voices, latency, tuning.
  - `Documentation/VANTA_DSP_ARCHITECTURE.md` remains the long form.

## 6. Not engine-related (safe to skip)
- **The 3D interface.** The editor is a rendered hardware unit (`design/concepts_031/x_unit.py`) with a native live
  layer (`Source/UI/*`, `PluginEditor.cpp`, `SkinGeometry.h`, `tools/build_skin.py`) and the V-FLUX liquid display.
  It is fed only by `AnalysisTap` and parameters.
- **The rest of the interface work:** the X Pantograph font, new installer visuals, vendor R4N, versioned download
  names, design renders.
- **Interface work that touches the processor** (both covered above): the power switch, and the macro double-click,
  which returns to the preset's own macro value via `macroDefault()` (as in 0.3.0).
