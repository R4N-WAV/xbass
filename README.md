# X — bass-first VST3 instrument

**Status (2026-12-03): X 0.3.0 — the sound engine is VANTA**, an original state-evolving modal synthesis engine for
expressive, production-ready bass sound: a physically informed plucked-string model with separate excitation and
magnetic-pickup sensing, independent excitation layers, frequency-dependent damping, amplitude-dependent tension and a
sub-preserving split-band drive. It replaces both earlier engines (VA "Classic" and SCME); there is no engine selector.
Automated checks pass (44 engine tests incl. ASan/UBSan, Steinberg validator 47/47 + 537/537, state, UI soak, TSan).
**No DAW has been tested yet, and no human listening review of VANTA has happened yet.** Screenshots: `design/ui_screens/`.

| Area | State |
|---|---|
| Engine | VANTA — `Documentation/VANTA_DSP_ARCHITECTURE.md` (spec: `Documentation/spec/VANTA_DSP_Specification.md`) |
| Validation | `Documentation/VALIDATION.md` (tests, numerical results, what is not tested) |
| Performance | `Documentation/PERFORMANCE.md` |
| Sound | render pack + measurements in `audio_tests/` (`RENDER_REPORT.md`, `renders/riff_*.wav`) — **awaiting your listening review** |
| Plugin | VST3 + Standalone, 30 parameters, 8 VANTA presets, PROJECT X editor (`docs/UI_IMPLEMENTATION.md`) |
| Installer | X Setup (Windows), replaces older X versions |
| DAW tests (FL Studio, Reaper, Cubase) | **not done — needs your machine** |

History: `Documentation/CHANGELOG.md`, decisions `docs/DECISIONS.md` (VANTA: D-020 … D-026), runs `docs/TEST_RESULTS.md`.

## Build
- **Windows:** `git submodule update --init --recursive`, then `.\scripts\build.ps1`, then `.\scripts\install_vst3.ps1 -Source build\X_artefacts\Release\VST3\X.vst3`
- **Linux:** `./scripts/build.sh` (engine tests: `./build/tools/xtests`; renders: `./build/tools/xrender audio_tests`; CPU: `./build/tools/xbench`)
- **CI:** every push builds the Windows x64 VST3, runs the tests and the Steinberg validator, and uploads `X.vst3` as an artifact.
