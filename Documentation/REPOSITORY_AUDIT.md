# Repository Audit — Stage 0

**Date:** 2026-12-02 · **Branch audited:** `claude/nifty-noether-iupzhe` at `19e77e8`
**Source of truth for the new work:** `Documentation/spec/X_DSP_Engine_Research_Paper_and_Architecture.md` (SCME) and `Documentation/spec/X_DSP_Engine_Claude_Code_Master_Prompt.md`.

Everything below was read from the code or measured in this container (Ubuntu 24.04, GCC 13.3, Xeon 2.1 GHz). Claims taken from the existing `docs/` and not re-verified here are marked *(per docs/, not re-verified)*.

---

## 1. Existing architecture

The repository is **not empty**. It holds a working VST3 bass instrument built over earlier sessions:

| Layer | Location | What it is |
|---|---|---|
| Engine (no JUCE) | `Source/Engine/` (≈780 lines) | `xe::Engine`, `xe::Voice`, DSP modules, plain-value `Patch`, 8 factory presets |
| Plugin | `Source/Plugin/` | `XAudioProcessor` (APVTS, 70 parameters, state, presets), `AnalysisTap` (audio→UI) |
| Editor | `Source/UI/`, `Source/Plugin/PluginEditor.*` | "PROJECT X" software-rendered JUCE editor over Blender bitmap layers |
| Installer | `Source/Installer/` | Themed Windows setup wizard with install/rollback tests |
| Tools | `tools/xrender.cpp`, `tools/xuitest.cpp` | Offline WAV render + metrics; headless editor snapshot/soak harness |
| Tests | `tests/xtests.cpp` | 28 plain-assert engine checks |
| Design | `design/` | Blender scenes, concept renders, fonts |
| Docs | `docs/` | Architecture, decisions D-001…D-019, risks, test results |

**Sound-generation architecture (the important finding):** the existing engine is a **virtual-analog / subtractive** design, specified in `docs/ARCHITECTURE.md` and implemented in `Source/Engine/Engine.cpp`:

```
Osc A (polyBLEP saw/pulse/tri/sine) ─┐
Osc B (detuned pair, stereo width) ──┼─► TPT SVF (LP12/LP24/BP12/HP12) ─► + transient (noise+click) ─► ADAA drive (split/full-band) ─┐
Texture (PM / phase-dist / fold) ────┘                                                                                                  ├─► × amp ADSR ─► voice sum
Sub (sine/tri/round, mono, never driven) ──────────────────────────────────────────────────────────────────────────────────────────────┘
voice sum ─► (2× halfband decimator | 16-sample delay) ─► 8 Hz DC blocker ─► output gain ─► soft ceiling ─► stereo out
```

This is exactly the "ordinary oscillator followed by a conventional filter and distortion chain" that the master prompt (§1) says X must not be reduced to. **None of the SCME sound-generation mechanisms exist.** Several building blocks SCME needs *do* exist and are good (see §10).

## 2. Build configuration

| Item | Finding | Evidence |
|---|---|---|
| Build system | CMake ≥ 3.22, Ninja/MSBuild | `CMakeLists.txt` |
| Language | C++17 (required) | `CMAKE_CXX_STANDARD 17` |
| Framework | JUCE **9.0.6**, pinned git submodule `external/JUCE` at `654bdbc` | `.gitmodules`, `git submodule status` |
| Submodule state in this container | **not initialised** (`-` prefix). Plugin build needs `git submodule update --init` first; engine/tests build without JUCE | `git submodule status` |
| Engine library | `xengine` static lib, no JUCE; warnings `-Wall -Wextra -Wpedantic -Wshadow -Wconversion`; MSVC `/W4 /fp:fast` | `CMakeLists.txt` L18–24 |
| Formats | VST3 + Standalone; `IS_SYNTH`, MIDI in | `juce_add_plugin` |
| Windows runtime | static CRT (`/MT`), CI fails if `MSVCP140`/`VCRUNTIME140` imported | D-019, `build.yml` |
| Options | `X_BUILD_PLUGIN`, `X_BUILD_TOOLS`, `X_SANITIZE` (ASan+UBSan), `X_BUILD_UI_TEST`, `X_TSAN`, `X_BUILD_INSTALLER` | `CMakeLists.txt` |
| CI | GitHub Actions: Windows x64 MSVC build + tests + Steinberg validator (standard + extensive) + installer tests; Linux ASan/UBSan tests + render pack | `.github/workflows/build.yml` |
| SIMD flags | none. No `-mavx2`/`-msse4`, no dispatch. x86-64 baseline = SSE2 only | `CMakeLists.txt` |
| Note | MSVC uses `/fp:fast` on the engine but GCC does not use `-ffast-math`: float results can differ between platforms. Relevant to the §6.8 scalar/SIMD tolerance work | `CMakeLists.txt` L21 |

**Measured this session:** `cmake -DX_BUILD_PLUGIN=OFF` Release build of `xengine`, `xtests`, `xrender` — builds, 0 warnings; `xtests` **28 / 28 pass**.

## 3. Existing DSP systems

| Module | File | Assessment |
|---|---|---|
| `Adsr` | `Modules.h` | RC-style exponential ADSR; attack chases 1.3; retrigger restarts from current value (no click). Sound |
| `Svf` | `Modules.h` | TPT SVF (Zavalishin/Simper form), LP/BP/HP from one state. Unit-tested for stability under random modulation. **Directly reusable for SCME §4.9** |
| `Adaa1` | `Modules.h` | First-order ADAA for tanh / asym / clip / sin-fold. Antiderivatives correct; stable log-cosh (`|x| + log1p(exp(-2|x|)) - ln2`) — exactly the formula in research §4.6. Computed in double. Ill-conditioned branch uses `f(midpoint)` at `|d| < 1e-5` (first-order approximation; spec §4.6 also proposes the second-order `f(m) + f''(m)d²/24`). **Reusable**; tanh has no drive parameter `g` (drive is pre-gain, which is equivalent: `tanh(g·x)` with `F = logcosh(g·x)/g`) |
| `HalfbandDecimator` | `Modules.h` | 65-tap Kaiser halfband, 2:1, 16-sample host latency. Correct but uses `% numTaps` on every tap (65 integer modulos per output sample) — a measurable inefficiency, not a bug |
| Oscillators | `Engine.cpp` `oscSample` | polyBLEP saw/pulse, naive triangle, `std::sin` sine; phase in double |
| Sub | `Engine.cpp` | direct sine, double phase, pitch error ≈ 0 cents (tested) |
| Texture | `Engine.cpp` | 2-op PM with feedback, phase distortion, sine fold — **no antialiasing** on PM/fold (fold is a per-sample `sin`) |
| Transient | `Engine.cpp` | filtered noise burst + pitched click |
| Drive | `Engine.cpp` | ADAA shaper, tone LP, mix, "split" route (high-passes the *drive products* at 110 Hz) |
| DC blocker | `Engine.cpp` `render` | one-pole 8 Hz high-pass on the mix |
| Output safety | `Engine.cpp` `render` | soft knee above 0.95 (≈ −0.45 dBFS), `tanh`-based, bounded at 1.0 |
| Oversampling | `Engine.cpp` | "High" quality runs voices at 2× then decimates; Eco/Standard pad 16 samples so latency is constant (D-015) |

## 4. Existing parameter architecture

- 70 host parameters, declared once in a `Spec` table (`Source/Plugin/Parameters.cpp`); stable string IDs with `ParameterID{id, 1}`; IDs documented as permanent (D-008).
- `ParamReader::read` runs on the audio thread every block: 70 relaxed atomic loads into the plain `xe::Patch`. No allocation.
- `Engine::setPatch` is called **every block** and recomputes `Effective` (macro offsets, `pow`/`log2`) plus every active voice's envelope coefficients (`exp`). Cheap at 1–8 voices; not free.
- Macros (Weight/Bite/Motion) are real host parameters mapped internally through per-preset `MacroMap`s (never write other parameters — follows VST3 guidance).
- Smoothing: per-voice one-pole `Smoother`s for cutoff, sub/A/B level, drive; output gain smoothed 20 ms. Not every continuous parameter is smoothed (e.g. resonance, drive tone, texture amount are read raw per sample).
- `stateVersion = 1`; unknown IDs ignored, missing IDs take defaults.

## 5. Existing voice management

| Feature | Status | Evidence |
|---|---|---|
| Mono, last-note priority, 16-note stack | implemented, tested (glide, legato) | `Engine::noteOn/noteOff`, xtests 8, 9 |
| Legato / glide (semitone space, always/legato) | implemented, tested | xtests 8 |
| Poly 1–8, oldest-voice steal with 4 ms fade + pending note | implemented, **not unit-tested** | `findVoiceFor`, `beginStealFade` |
| One-shot (808) | implemented, regression-tested | xtests 13 |
| Pitch bend (0–24 st) | implemented, not unit-tested | `setPitchBend` |
| Mod wheel → Motion | implemented | `setModWheel` |
| **Sustain pedal (CC64)** | **missing** — no handler anywhere | `grep` of `PluginProcessor.cpp`, `Engine.cpp` |
| Portamento in poly mode | missing (glide is mono-only; poly `start` passes `glideMs = 0`) | `Engine::noteOn` |
| Mono re-trigger from note stack | uses a hard-coded velocity 0.8 instead of the held note's velocity | `Engine::noteOff` |
| Max polyphony | 8 (compile-time) | `Engine::maxVoices` |

## 6. Existing plugin lifecycle

- `prepareToPlay` → reads params, `setPatch`, `prepare(fs)`, `setLatencySamples(16)`, `tap.prepare`. All allocation-free storage is `std::array` inside the engine — **nothing is heap-allocated by the engine**.
- `processBlock`: `ScopedNoDenormals`; returns early on 0-sample blocks; macro hand-off via `SpinLock` **try-lock** on the audio thread (never blocks); sample-accurate MIDI by splitting render segments at event offsets; 512-sample stack scratch for mono output.
- Quality change re-prepares all voices from inside `setPatch` on the audio thread → **sounding notes are cut** (documented as intended).
- Programs: factory presets exposed as VST3 programs; loading deferred to the message thread with an alive-token guard (D-017).
- State: APVTS XML + macro maps + preset name + program index.
- *(per docs/, not re-verified)*: Steinberg validator 47/47 + 537/537 on Linux and Windows; state round-trip bit-identical audio; TSan soak 0 warnings.

## 7. Existing UI architecture

- Software-rendered JUCE editor, one 30 Hz timer, Blender chassis bitmaps + native controls (D-007, D-018).
- `DetailPanel` builds its pages from parameter IDs listed in code (`DetailPanel.cpp`), looking each up in the `Spec` table — so **new parameter groups can be exposed with a few lines**, no new widgets needed.
- Visualisers (membrane, scope, spectrum) are driven only by `AnalysisTap`: measured band envelopes and raw samples. They reflect real audio, but nothing in them represents modal state (there is none yet).
- UI status: identity "PROJECT X" implemented; user sign-off pending (README).

## 8. Existing tests

| Suite | Count | Covers |
|---|---|---|
| `xtests` | 28 checks (13 test groups) | sub pitch < 0.1 cent at 3 rates, zero-phase onset, determinism, **block-size invariance (bit-identical across 1/17/64/256/1024)**, finite/bounded output all presets × macro extremes × 44.1–192 kHz, SVF stability, ADAA small-Δ, glide, legato click, idle silence, latency honesty, low-band mono, one-shot retrigger |
| `xuitest` | state round-trip 7/7, editor soak (ASan/UBSan/TSan) *(per docs/)* | |
| `X Setup --test-install` | 8/8 *(per docs/)* | |
| Framework | none — plain `check()` + exit code; wired into CTest | `tests/xtests.cpp` |

**Not covered by any test:** poly voice stealing, pitch bend, aliasing as a pass/fail criterion (measured only in `xrender`), CPU/polyphony benchmarks (listed NOT TESTED in `docs/TEST_RESULTS.md`), any host (FL Studio/Cubase/Reaper).

## 9. Identified technical weaknesses (with evidence)

| # | Weakness | Evidence | Severity |
|---|---|---|---|
| W1 | Sound generation is VA/subtractive; SCME absent | §1 | **Blocks the master objective** |
| W2 | Per-sample transcendental math in the voice: `noteToHz` (`pow`) per sample, cutoff `pow`+`tan` per sample, `onePoleCoef` (`exp`) per sample in the transient and drive tone, `tan(π·110/fs)` per sample in split drive | `Voice::tick` | Medium (CPU) |
| W3 | Halfband decimator: 65 `%` operations per output sample | `HalfbandDecimator::process` | Low (CPU) |
| W4 | PM texture and sine-fold are not antialiased | `Voice::tick` | Medium (aliasing at high index) |
| W5 | No sustain pedal; no poly portamento; hard-coded 0.8 velocity on mono stack return | §5 | Medium (musical) |
| W6 | Quality change on the audio thread hard-resets voices | `Engine::setPatch` | Low (documented) |
| W7 | No SIMD backend, no CPU feature detection, no benchmark harness | `CMakeLists.txt`, `docs/TEST_RESULTS.md` | Required by spec §9 |
| W8 | Engine correctness under denormals relies on the host's FTZ (`ScopedNoDenormals` in `processBlock`); offline tools run without FTZ. A long-decaying modal bank would expose this | `PluginProcessor.cpp`, `tools/RenderUtil.h` | Will matter for SCME |
| W9 | Some continuous parameters are not smoothed (resonance, drive tone/mix, texture amount) | `Voice::tick` | Low (zipper risk under automation) |
| W10 | No host testing at all (FL Studio, Cubase, Reaper) | `docs/TEST_RESULTS.md` | Release-blocking, needs the user's machine |

## 10. Reusable components

| Component | Reuse for SCME |
|---|---|
| `Svf` (TPT SVF) | Output filter (spec §4.9) — as is |
| `Adaa1` + stable `logCosh` | Shared nonlinearity + ADAA (spec §4.6) — as is; extend small-Δ branch to second order after measurement |
| `HalfbandDecimator` | 2× oversampling path for the nonlinearity (spec §4.10); fix W3 |
| `Adsr`, `Smoother`, `Rng`, `dbToGain`, `noteToHz` | Amp/release envelope, parameter smoothing |
| Note stack, mono/legato/glide, steal-with-fade | Voice management (spec §10.3) — reuse the logic, add sustain pedal |
| DC blocker, output gain, safety ceiling, constant-latency scheme | Output management (spec §4.9 of master prompt) |
| `Spec`-table parameters, `ParamReader`, APVTS state, macro maps | New SCME parameters with new stable IDs |
| `RenderUtil.h` (renderPhrase, WAV writer, FFT, metrics, harmonic-to-alias) | SCME render tests, aliasing measurements, ablation renders |
| `xtests` check style, CTest wiring, CI | New SCME test executable |
| `DetailPanel` | Exposing SCME parameter groups with minimal UI work |

## 11. Missing components (relative to SCME)

Modal bank · modal excitation (pluck/pickup) · frequency-dependent modal damping · inharmonicity · harmonic-state controller · shared post-summation nonlinearity on a *modal* sum · sustain pedal · poly portamento · SIMD backends (SSE2/AVX2) + CPU dispatch · benchmark harness · ablation-render configurations · `Documentation/DSP_ARCHITECTURE.md`, `VALIDATION.md`, `PERFORMANCE.md`, `CHANGELOG.md`.

## 12. Compatibility risks

| Risk | Detail |
|---|---|
| C1 State/preset compatibility | Saved projects and the 8 factory presets reference the 70 existing parameter IDs. Removing or repurposing any ID breaks them. **New SCME parameters must take new IDs**; existing IDs stay |
| C2 Latency | Hosts already compensate 16 samples. SCME oversampling must keep 16 (2× halfband) or raise latency once, deliberately; 4× oversampling would change it |
| C3 Block-size invariance | An existing test requires bit-identical output across block sizes. SCME's control-rate harmonic-state updates must run on an **internal fixed control block**, not on host block boundaries |
| C4 Cross-platform float | MSVC `/fp:fast` vs GCC strict: scalar/SIMD tolerances must be defined per platform, not bit-exact |
| C5 Host testing | FL Studio, Cubase and Reaper are not available in this container; Windows only through CI. Host results can only come from the user |
| C6 Licence | JUCE 9 AGPLv3/commercial — user decision outstanding (D-001) |
