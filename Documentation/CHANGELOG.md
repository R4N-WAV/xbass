# Changelog

Earlier history (VA engine, PROJECT X editor, installer) is in git log and `docs/`.

## 2026-12-03 — vendor R4N, versioned downloads
- Vendor (VST3 vendor, installer company, Apps & Features publisher) is **R4N**. The 4-character manufacturer/plugin
  codes are unchanged so hosts keep recognising X as the same plugin.
- The installer is built as `X Setup <version>.exe`; CI downloads are `X-Setup-<version>-windows-x64.zip`,
  `X-VST3-<version>-windows-x64.zip` and `X-render-pack-<version>.zip`. The version comes from `project(X VERSION …)`.

## 2026-12-03 — VANTA replaces both previous engines
- **One engine.** The VA/subtractive "Classic" voice and the SCME modal voice are removed, with the `g_engine`
  selector, all `sc_*` and VA parameters, the dual voice pools, the whole-voice 2x path, their tests, render packs,
  specs and plans. No compatibility mode: state version 3; older states load preset 1.
- **VANTA engine** (`Source/Engine/Vanta*`): stiff-string modes with loss rate sigma0 + sigma2 f^2 and cancellation-free
  coefficients; excitation (pluck/strike, contact width, contact release) separate from magnetic sensing (exact
  velocity, position, Gaussian aperture, pickup LC resonance); 3 independent excitation layers per voice with
  per-layer settle and exact merging; amplitude-dependent tension; LR4 split-band drive at 130 Hz with exact ADAA and
  selective 2x in High; strike loudness calibration; constant 16-sample latency. See `VANTA_DSP_ARCHITECTURE.md`.
- **Plugin:** 30 parameters (18 `vt_*`), STRING / EXCITE / PICKUP / VOICE / DRIVE pages, quality Eco/Normal/High,
  8 new factory presets levelled by measurement.
- **Tests/tools:** `tests/vanta_tests.cpp` (44 checks), `xrender` (render pack + report, `--level`, `--crossover`,
  `--sensing`), `xbench`; xuitest state tests for VANTA. Results: `VALIDATION.md`, `PERFORMANCE.md`.

## 2026-12-02 — SCME Stage 0 and Stage 1
- **Stage 0:** added `REPOSITORY_AUDIT.md`, `GAP_ANALYSIS.md`, `IMPLEMENTATION_PLAN.md`. Copied the SCME research paper and master prompt into `Documentation/spec/` as the technical source of truth.
- **Stage 1:** added `xe::ModalBank` (`Source/Engine/ModalBank.{h,cpp}`): stiff-string frequency law, index-based T60 law with floor, damped complex recurrence, Nyquist fade/limit, additive excitation, per-mode weight ramps, silence flush. Not wired into the plugin; the shipped sound is unchanged.
- Recurrence evaluated as `z + a·z` (plan P11) after the plain float form failed two tests (measured cause in `VALIDATION.md`).
- Added `xscme_tests` (19 checks), registered with CTest and run by both CI jobs.
- Added `DSP_ARCHITECTURE.md`, `VALIDATION.md`, `PERFORMANCE.md` (benchmarks NOT TESTED), this changelog; README points here.

## 2026-12-02 — X 0.2.0: SCME engine (Option A) + X Setup that replaces old versions
- SCME Stages 2–6: excitation, harmonic-state controller, shared ADAA nonlinearity, TPT filter, envelope; `ScmeVoice`.
- Engine: two voice pools behind one voice manager; CC64 sustain pedal (both engines); SCME poly portamento.
- Plugin: `g_engine` + 23 `sc_*` parameters; state version 2 with v1 → Classic migration; new instances start on SCME;
  six level-matched SCME presets (MODAL chip); engine-aware detail pages and macro targets.
- Classic engine bit-identical to 0.1.0 (32 golden renders).
- X Setup 0.2.0: backups outside every VST3 folder; old in-folder `_X_backups` moved out; X in the other standard
  VST3 folder retired; warnings shown if anything can't be removed. `install_vst3.ps1` follows the same rules.
- `xrender --compare`: level-matched old-vs-new pairs and the R§13.7 ablation set (`audio_tests/scme_compare/COMPARE.md`).
