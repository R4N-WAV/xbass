# X — bass-first VST3 instrument

**Status (2026-12-04): X 0.4.0 — synth-bass sources.** VANTA now has four sources — **808**, **SUSTAIN** (held subs,
analog-inspired mono basses), **DIGITAL** (original workstation-style spectra) and the 0.3.x **STRING** — and the earlier
**SCME** engine is selectable again. 100 presets (14 808, 9 SUB, 12 ANALOG, 10 DIGITAL, 6 MODAL, 49 string), 85
parameters; 0.3.x projects keep their exact sound. Automated checks pass (engine suites incl. ASan/UBSan, golden
regression, state tests, Steinberg validator on Windows CI). **No DAW test and no human listening review of 0.4.0 yet.**

Previous status — X 0.3.1, the 3D unit: X's interface is now a rendered piece of 1950s–70s style hardware in a
dark room (worn enamel, steel bezels, bakelite knobs, smoked-glass amber readouts, round phosphor CRTs, a backlit VU
meter, and **V-FLUX**, a bronze liquid in a bolted glass dome that moves with what you play). The sound engine is
**VANTA**, an original modal string engine for bass (click the VANTA ENGINE plate in the plugin for a summary).
0.3.1 also adds A4 tuning (400–480 Hz), an octave switch, play-aware dynamics, 49 presets including INIT, softer knobs,
a RELEASE knob on the faceplate, a working power switch on the top cover, and always-High quality.
Automated checks pass (engine tests incl. ASan/UBSan, Steinberg validator, state and UI soak).
**No DAW has been tested yet, and no human listening review of VANTA has happened yet.**

| Area | State |
|---|---|
| Engine | VANTA — `Documentation/VANTA_DSP_ARCHITECTURE.md` (spec: `Documentation/spec/VANTA_DSP_Specification.md`) |
| Validation | `Documentation/VALIDATION.md` (tests, numerical results, what is not tested) |
| Performance | `Documentation/PERFORMANCE.md` |
| Sound | 0.4.0 listening pack `audio_tests/v0.4.0/listening/` (blind pairs + key) and measurements `audio_tests/v0.4.0/`; 0.3.1 renders in `audio_tests/renders/` — **awaiting your listening review** |
| Plugin | VST3 + Standalone, 85 parameters, 100 presets, the 3D unit editor (scene: `design/concepts_031/x_unit.py`, skin: `tools/build_skin.py`) |
| Installer | X Setup (Windows), the same 3D unit (`design/installer/installer_unit.py`), replaces older X versions |
| DAW tests (FL Studio, Reaper, Cubase) | **not done — needs your machine** |

History: `Documentation/CHANGELOG.md`, decisions `docs/DECISIONS.md` (VANTA: D-020 … D-026), runs `docs/TEST_RESULTS.md`.

## Build
- **Windows:** `git submodule update --init --recursive`, then `.\scripts\build.ps1`, then `.\scripts\install_vst3.ps1 -Source build\X_artefacts\Release\VST3\X.vst3`
- **Linux:** `./scripts/build.sh` (engine tests: `./build/tools/xtests`; renders: `./build/tools/xrender audio_tests`; CPU: `./build/tools/xbench`)
- **CI:** every push builds the Windows x64 VST3, runs the tests and the Steinberg validator, and uploads `X.vst3` as an artifact.
