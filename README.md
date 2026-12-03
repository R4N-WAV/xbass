# X — bass-first VST3 instrument

**Status (2026-12-01):** the sound engine, the VST3 instrument and the **PROJECT X interface** are implemented and pass automated tests: validator, sanitizers, a thread-race soak and state round-trip. **Nothing has been tested in FL Studio yet.** Screenshots: `design/ui_screens/`.

| Phase | State |
|---|---|
| 0 Environment audit | done → `docs/ENVIRONMENT_AUDIT.md` |
| 1 Research + architecture | done → `docs/` |
| 2 Visual direction | layout approved; identity **PROJECT X** (`design/concepts/D_project_x/`), awaiting your sign-off |
| 3 Sonic proof-of-concept | 8 patches rendered + measured (`audio_tests/`). **Awaiting your listening review** |
| 4 Production DSP engine | first version implemented and unit-tested (`Source/Engine/`) |
| 5 Parameters + presets | 70 host parameters with stable IDs, versioned state, 8 of 48 planned presets |
| 6 Native UI | **PROJECT X editor implemented**: Blender chassis layers + native controls, live membrane/scope/spectrum, preset browser, detail pages (`docs/UI_IMPLEMENTATION.md`) |
| 7 VST3 integration | Linux VST3 passes the Steinberg validator 47/47 standard and 537/537 extensive; Windows CI configured |
| 8 FL Studio + soak tests | **not started — needs your machine** |
| 9 Packaging | build/install scripts drafted |

Details: `docs/TEST_RESULTS.md`.

## SCME engine work (from 2026-12-02)
The new sound engine, **State-Coupled Modal Excitation**, is specified in `Documentation/spec/` and tracked in `Documentation/`: `REPOSITORY_AUDIT.md`, `GAP_ANALYSIS.md`, `IMPLEMENTATION_PLAN.md`, `DSP_ARCHITECTURE.md`, `VALIDATION.md`, `PERFORMANCE.md`, `CHANGELOG.md`. **X 0.2.0** ships two engines: **SCME** (new, default for new instances) and **Classic** (the earlier engine, bit-identical; projects saved before 0.2.0 load on it). Install with **X Setup**, which replaces any older X so your DAW sees exactly one. Old-vs-new listening files: `xrender --compare audio_tests/scme_compare` (see `audio_tests/scme_compare/COMPARE.md`). FL Studio / Cubase / Reaper: **not tested yet**.

## Build
- **Windows:** `git submodule update --init --recursive`, then `.\scripts\build.ps1`, then `.\scripts\install_vst3.ps1 -Source build\X_artefacts\Release\VST3\X.vst3`
- **Linux:** `./scripts/build.sh`
- **CI:** every push builds the Windows x64 VST3, runs the tests and the Steinberg validator, and uploads `X.vst3` as an artifact.
