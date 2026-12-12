---
title: X-bass ("X") — Baseline engineering brief
subtitle: R4N · bass instrument, VANTA engine family · repo xbass · audited commit e7ded83 (claude/clever-knuth-7syfzn) · source version 1.0.0 (was 0.5.2) · PDF r1 · 2026-12-12
status: PARTIAL — no DAW capture, no Windows run, no listening verdict (project README: "no human listening review")
footer: X_Baseline_1.0.0_e7ded83 · R4N plugin baseline audit
---

## Producer summary (one page)

**What it is.** "X" (product name; repo `xbass`; launcher ID `r4n.x`) is a Windows VST3 + Standalone bass instrument. It has 132 factory presets, macros (Weight / Bite / Motion), Width, Release, A4 tuning, a mono/poly switch, and a rendered 3D "unit" with a V-FLUX tube display.

**Which engine is active by default? Verified.**
- The `x_engine` parameter defaults to **VANTA** (choice VANTA | SCME), and the generator defaults to **String**.
- The INIT preset therefore plays the **VANTA modal string voice** (`VantaVoice`, "one string").
- "VANTA" is also the umbrella name for the *synth* generators (808 / Sustain / Digital). Those run in a **different voice class, `SynthVoice`**, not the modal string model.
- The pre-0.3 **SCME** engine is still selectable per patch, and 6 factory presets use it.

**Which patches use which path (from the compiled factory bank, 132 presets).**

| Voice path | Presets | Categories |
|---|---|---|
| **VANTA String — `VantaVoice`** (modal string) | **49** | INIT, FINGER, PICK, SLAP, MUTED, FRETLESS, DRIVEN, POLY, SYNTH |
| VANTA 808 / Resonant — `SynthVoice` | 43 | 808 |
| VANTA Sustain — `SynthVoice` | 23 | SUB (9), ANALOG (12), 808 (2) |
| VANTA Digital — `SynthVoice` | 11 | DIGITAL (10), 808 (1) |
| SCME — `ScmeVoice` (0.2 engine) | 6 | MODAL |

So only **37 %** of the factory library runs the modal-string VANTA model the product is "built around". Every 808 runs `SynthVoice`.

**808 path (from `SynthVoice.h` and the project tests, run here).**
- **Pitch:** f(t) = f_note · 2^((c_fast·e^(−t/tf) + c_slow·e^(−t/ts) + drift)/1200), phase-integrated. Test: within 0.037 cent of the analytic law.
- **Amp:** A = S + (1−S)·√(w·e^(−2·s_p·t) + (1−w)·e^(−2·s_b·t)) with a raised-cosine attack. Test: within 0.008 dB.
- **Sub:** a phase-locked sub octave, with an optional "sub lock" past the filter.
- **Harmonics:** a residual Σ a_k sin(kθ), a_k ∝ k^−β(t), dark → bright over the tone time; drive by Chebyshev projection keeps the fundamental exact. Measured: fundamental within ≤ 0.05 dB from 0–36 dB drive, no aliasing (96.8 dB).
- **Retrigger:** "reset" policy chokes the old note over 4 ms with no click; "free" policy is phase-continuous. Legato glide lands in tune.

**Verified on this build.** xtests 47/47, xsynth_tests 32/32, pluginval strictness 5 SUCCESS, xuitest snapshots OK.

**Main findings.**

| Area | Finding | Severity | Recommendation |
|---|---|---|---|
| Engine identity | "VANTA" names two different voice architectures. The modal-string model drives only 49/132 presets; all 808s use `SynthVoice`. | **Medium** (what "built around VANTA" means) | Owner decides whether 808/Sustain/Digital count as VANTA, and renames internally if not. |

<div class="pagebreak"></div>

**Also noted.**

| Area | Finding | Severity | Recommendation |
|---|---|---|---|
| Legacy | SCME is still shipped and selectable (6 presets), although D-044 says "one engine" (that decision removed the *Engine Model* switch, not SCME). | Low | Decide: keep SCME as a source, or retire it. |
| Compatibility | D-044: **no state migration**. States other than v6 (0.1–0.5.1 projects) load the startup preset instead. | Medium (if anyone used 0.x) | Acceptable before release; from 1.0.0 on, migration is required. |
| Identity | Manufacturer **`XAud`**, plugin `XBss`, bundle `com.r4n.x`. Unlike every other R4N plugin. The README still says 0.4.0. | Low | Keep the codes; update the README. |

## 1. Identity and version ledger

| Item | Value | Source |
|---|---|---|
| Public name | "X" — PRODUCT_NAME `X`, display "PROJECT X" / VANTA ENGINE plate | `CMakeLists.txt:79-100`; UI |
| Alias resolution | Brief name **X-bass** = repo **xbass** = product **X** = launcher **r4n.x** | manifest, CMake |
| Repo / branch / commit | R4N-WAV/xbass · `claude/clever-knuth-7syfzn` · **e7ded83** (2026-12-06). Contains all 7 other branches. 86 commits from 2026-11-30. | git |
| Version | Source **1.0.0** (was **0.5.2** at a454f9e). Built, published and moduleinfo all 1.0.0 (CID `ABCDEF019182FAEB5841756458427373`). README header still says 0.4.0. | CMake diff; release; README |
| Release commit | v1.0.0 manifest → e7ded83 | manifest |
| Framework | JUCE **9.0.6** (submodule 654bdbc). Engine is JUCE-free (`xengine`). | `.gitmodules`, `CMakeLists.txt` |
| Formats | VST3 + Standalone (Windows); own setup app (`Source/Installer`) | CMake |
| Installed / FL | **Unknown**. README: "DAW tests (FL Studio, Reaper, Cubase): not done". Last TEST_RESULTS on the main line: "awaiting FL Studio confirmation". | README, `docs/TEST_RESULTS.md` |
| Engine revision | VANTA spec + decisions D-020…D-044; state version 6 | `Documentation/`, `docs/DECISIONS.md` |
| UI design number | "3D unit" (0.3.1); Blender layout **052** (966e51b); 200 % skin passes (43fa23f) | git |
| Screenshot ID | X-B1-init / X-B1-808 (audit reference) | – |
| PDF revision | r1 | – |

## 2. What the musician does

**Example.**
1. Load X in FL Studio as an instrument.
2. Open the 808 category and choose CLEAN 808.
3. Play E1, then slide to E3 in MONO (legato glide).
4. Raise WEIGHT for more body and decay, BITE for drive, MOTION for movement.
5. Set RELEASE (up to 12 s).
6. Width plus Width Cutoff keeps everything below the cutoff mono.
7. Render.

**Controls.** 113–114 host parameters (state v6). Main faceplate: Preset, Note, A4 Tune (400–480 Hz), Mono/Poly, Weight, Bite, Motion, Release, Output, Width, Width Cutoff, Advanced pages. The engine choice (`x_engine`) and generator (`vt_gen`) are per patch.

**Presets.** 132 factory presets in 14 categories with a search box; user presets with Factory / User filters.

## 3. What it was built on

| Layer | What | Evidence |
|---|---|---|
| Language | C++20 | CMake |
| Engine | `xengine` static library (Engine, VantaVoice, VantaModalBank, VantaNonlinear, SynthVoice, Scme/*, ReleaseLaw) | `CMakeLists.txt:22-33` |
| Plugin | JUCE 9.0.6, VST3 + Standalone | CMake |
| UI | Blender 3D scene → skin bitmaps (`design/`, `tools/build_skin.py`) | README |
| Spec | `Documentation/spec/VANTA_DSP_Specification.md`, `VANTA_DSP_ARCHITECTURE.md` | repo |

```
cmake -S src/xbass -B build/xbass -G Ninja -DCMAKE_BUILD_TYPE=Release -DX_BUILD_UI_TEST=ON -DX_BUILD_INSTALLER=OFF
cmake --build build/xbass --target X_VST3 xtests xsynth_tests xrender xuitest      # ok (LTO)
xtests          # 47 passed, 0 failed
xsynth_tests    # 32 passed, 0 failed
xuitest snap <png> {0|49}          # INIT and CLEAN 808
pluginval --strictness-level 5 --validate-in-process --skip-gui-tests X.vst3   # SUCCESS
g++ tools/xbass_presets.cpp libxengine.a   # audit: preset → voice path table
```

## 4. Signal path and ownership

```dot
digraph G { rankdir=TB; nodesep=0.3; ranksep=0.25; node [shape=box, style="rounded,filled", fillcolor="#f4ece0", fontname="DejaVu Sans", fontsize=11]; edge [fontname="DejaVu Sans", fontsize=9];
midi [label="MIDI note / velocity / wheel / pressure", fillcolor="#e8e8e8"];
patch [label="Patch (preset + macros Weight/Bite/Motion) → Effective values per path"];
sel [label="Engine::poolFor(patch): engine == SCME → ScmeVoice; else generator == String → VantaVoice; else → SynthVoice"];
v1 [label="VantaVoice (49 presets): modal string — excitation, modal bank, nonlinear coupling, sensing; 4× IIR halfband AA", fillcolor="#e3eee0"];
v2 [label="SynthVoice (77): 808 / Sustain / Digital — pitch law, sine fundamental + residual harmonics, phase-locked sub, Chebyshev drive, amp law, SVF/ladder, click"];
v3 [label="ScmeVoice (6): 0.2 State-Coupled Modal Excitation at 2× rate"];
pol [label="Voice policy: mono/poly, reset (4 ms choke) or free (phase-continuous) retrigger, legato glide, 12 s release law"];
out [label="Width (mono below cutoff) · Output · V-FLUX analysis tap → host", fillcolor="#e8e8e8"];
midi -> patch -> sel; sel -> v1; sel -> v2; sel -> v3; v1 -> pol; v2 -> pol; v3 -> pol; pol -> out;
}
```
<p class="foot">Figure 1 — Traced from <code>Source/Engine/Engine.h:63-67</code> (Pool selection), <code>Engine.cpp</code> (note on/off L344-426, release times L180-200), <code>SynthVoice.h</code> (header law block) and <code>VantaVoice.h</code>. Preset counts come from the audit tool over <code>makeFactoryPresets()</code>.</p>

| Stage | File | Implementation | Provenance | Confidence |
|---|---|---|---|---|
| Path selection | `Engine.h:63-67` | by engine and generator | Project-specific | High |
| Modal string | `VantaVoice.cpp`, `VantaModalBank.h`, `VantaNonlinear.h` | spec-driven modal synthesis | Project-specific algorithm | High (code + tests) |
| 808 / synth | `SynthVoice.cpp`, `SynthDsp.h` | analytic pitch/amp laws, residual harmonics, projection drive | Project-specific algorithm | High; laws verified to 0.04 c / 0.008 dB |
| SCME | `Source/Engine/Scme/*` | modal excitation engine from 0.2 | Project-specific (legacy) | High |
| Release | `ReleaseLaw.h` | role-based 12 s law, truthful tails | Project-specific | High |

## 5. Actual UI

<figure><img src="../out/X-bass/shots/x_808.png"><figcaption>Figure 2 — Editor with factory preset 49, CLEAN 808 (808 category, SynthVoice path), note A0, A4 440 Hz. Capture: <b>xuitest snap</b> (project harness: plays a phrase through the real processor, opens the editor, advances the live views). Linux build of e7ded83, JUCE 9.0.6, xvfb, 1600×1000. Audit ID X-B1-808.</figcaption></figure>

<figure><img src="../out/X-bass/shots/x_init.png" style="max-width:70%"><figcaption>Figure 3 — INIT preset (VANTA String path), same harness and build. Audit ID X-B1-init.</figcaption></figure>

**Missing.** FL Studio capture at 100 % and 200 % (the skin has 200 % passes), the Advanced pages, and the VANTA ENGINE plate summary.

## 6. Engineering status

| Topic | Status | Evidence |
|---|---|---|
| Identity | **`XAud` / `XBss`**, bundle `com.r4n.x` (CMake comment: "unchanged on purpose") | `CMakeLists.txt` |
| State | APVTS plus `stateVersion` = 6; other versions are not migrated (load the startup preset) | `PluginProcessor.cpp:220,246`; D-044 |
| Determinism | Block-size invariant and bit-identical across 808 / Sustain / Digital / SCME (test) | xsynth_tests |
| Tests | 47 + 32 engine checks, pluginval (here); CI also runs ASan/UBSan, golden renders, Steinberg validator | `out/X-bass/*.log` |
| Listening | Project packs exist (`audio_tests/v0.4.0/listening`, 0.5.2 before/after) — **no human review recorded** | README |

**Rename must preserve.**
- `XAud`/`XBss` (they set the VST3 CID).
- Parameter IDs (from 1.0.0 on they carry a compatibility promise; before that, D-044 waived it).
- State v6.
- Launcher ID `r4n.x` and the setup app's uninstall identity.
- Product file `X.vst3`: renaming changes the file, so the installer must remove the old bundle.

## 7. Decision page

| Track | Finding | Severity | Next action |
|---|---|---|---|
| **Naming** | Single-letter product, the repo says "xbass", and "VANTA" covers two architectures. | Medium | Owner: product name and what "VANTA" means. Keep the codes. |
| **UI** | Finished 3D unit; harness captures OK. | Info | Keep; FL capture. |
| **Engine** | Default = VANTA String, verified. 808s run `SynthVoice`, with laws verified to spec. | – | **Keep.** Decide on SCME. **Insufficient evidence** for any rebuild until the first human listening review. |

**FL Studio listening test (≈15 min).**
1. INIT and five FINGER/PICK presets (modal string): realism, low-end definition.
2. CLEAN 808 and four 808s: E1 → E3 glide, repeated hits (reset policy), long release.
3. SUB / ANALOG: held 20 s note with no decay.
4. MODAL (SCME): compare with the VANTA string patches. Keep or retire?
5. Weight / Bite / Motion sweeps on one patch per path.
6. Run the project's blind pairs in `audio_tests/v0.4.0/listening/` and record preferences.

**Pending owner decisions.**
1. Is VANTA the modal string only, or the whole family?
2. Retire SCME?
3. A migration policy from 1.0.0 on.
4. Product name ("X").

## 8. Evidence index

| Claim | Evidence (e7ded83) | Kind |
|---|---|---|
| Default engine VANTA / String | `Source/Plugin/Parameters.cpp:42-43,203`; `Params.h:89-90` | Verified (code) |
| Preset → path counts | `work/out/X-bass/presets_paths.tsv` (`tools/xbass_presets.cpp`) | Verified (this build) |
| 808 pitch/amp/harmonics/retrigger/sub | `SynthVoice.h` header; `work/out/X-bass/xsynth_tests.log` | Verified |
| No state migration | `docs/DECISIONS.md` D-044 | Verified (doc + code) |
| Tests, pluginval | `work/out/X-bass/*.log` | Verified (Linux) |
| Version 0.5.2 → 1.0.0 | `git diff a454f9e e7ded83 -- CMakeLists.txt` | Verified |
| Sound quality | README: no human listening review | Unknown |
