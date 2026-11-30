# X — bass-first VST3 instrument

**Status (2026-11-30):** the sound engine and a working VST3 instrument exist and pass automated tests. The final PROJECT X interface isn't built yet; the plugin currently shows JUCE's generic parameter editor. **Nothing has been tested in FL Studio yet.**

| Phase | State |
|---|---|
| 0 Environment audit | done → `docs/ENVIRONMENT_AUDIT.md` |
| 1 Research + architecture | done → `docs/` |
| 2 Visual direction | layout approved; identity **PROJECT X** (`design/concepts/D_project_x/`), awaiting your sign-off |
| 3 Sonic proof-of-concept | 8 patches rendered + measured (`audio_tests/`). **Awaiting your listening review** |
| 4 Production DSP engine | first version implemented and unit-tested (`Source/Engine/`) |
| 5 Parameters + presets | 70 host parameters with stable IDs, versioned state, 8 of 48 planned presets |
| 6 Native UI | not started (generic editor in place) |
| 7 VST3 integration | Linux VST3 passes the Steinberg validator 47/47 standard and 537/537 extensive; Windows CI configured |
| 8 FL Studio + soak tests | **not started — needs your machine** |
| 9 Packaging | build/install scripts drafted |

Details: `docs/TEST_RESULTS.md`.

## Build
- **Windows:** `git submodule update --init --recursive`, then `.\scripts\build.ps1`, then `.\scripts\install_vst3.ps1 -Source build\X_artefacts\Release\VST3\X.vst3`
- **Linux:** `./scripts/build.sh`
- **CI:** every push builds the Windows x64 VST3, runs the tests and the Steinberg validator, and uploads `X.vst3` as an artifact.
