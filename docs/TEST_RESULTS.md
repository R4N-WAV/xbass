# Test Results

Status vocabulary (master prompt 3.4): **Designed** · **Implemented, untested** · **Unit-tested** · **Validated (Steinberg validator)** · **Tested in FL Studio** · **Long-session tested**.
Nothing is claimed beyond the level it actually reached.

## Run 2026-12-03 — VANTA engine (X 0.3.0), Linux container (Ubuntu 24.04, Xeon 2.3 GHz ×4, GCC 13.3)

Status: **Unit-tested · Validated (Steinberg validator, Linux)**. Not tested in any DAW. Full details and every measured
value: `Documentation/VALIDATION.md`; CPU: `Documentation/PERFORMANCE.md`. All runs below this section concern the
removed VA/SCME engines and are kept as history only.

## Run 2026-11-30 — Linux container (Ubuntu 24.04, Xeon 2.1 GHz ×4, GCC 13.3), JUCE 9.0.6, VST3 SDK 3.8.1

| Check | Tool | Result |
|---|---|---|
| Engine unit/DSP tests (28 checks) | `xtests` (Release) | **28 / 28 pass** |
| Same tests under AddressSanitizer + UBSan | `xtests` (`-DX_SANITIZE=ON`) | **28 / 28 pass**, no sanitizer reports |
| VST3 build (Linux x86_64), X's own code | CMake + Ninja | builds, **0 warnings** in X sources (`-Wall -Wextra -Wpedantic -Wshadow -Wconversion` on the engine) |
| Steinberg validator, standard | `validator X.vst3` | **47 / 47 pass** |
| Steinberg validator, extensive | `validator -e X.vst3` | **537 / 537 pass** |
| Phase 3 render pack | `xrender` | 8 presets × 44.1/48 kHz + A/B files; metrics in `audio_tests/RENDER_REPORT.md` |

### What the 28 engine checks cover (criteria and reasons are in `tests/xtests.cpp`)
- Sub pitch accuracy at MIDI 16–57 and 44.1/48/96 kHz: < 0.1 cent (measured ≈ 0.0000 cent).
- Sub zero-phase onset (no onset click).
- Deterministic renders.
- **Block-size invariance:** blocks of 1/17/64/256/1024 give bit-identical output.
- Finite and bounded output for every preset × macro extremes × 44.1/96/192 kHz.
- SVF stability under random fast modulation.
- ADAA small-delta branch.
- Glide monotonic and lands within 0.5 cent.
- Legato note change click-free.
- Exact silence when idle.
- Reported latency is honest and identical in Standard and High quality: 16 samples, cross-correlation lag 0.
- Low band mono-safe on the wide Reese (side/mid < −30 dB, measured −32 dB).
- One-shot 808 retriggers (regression test).

### Bugs found by testing and fixed this run
1. **Wide Reese put its fundamental in the stereo side** (low-band side/mid −9 dB). Fix: stereo width is high-passed at 150 Hz, 24 dB/oct. Now −32 dB. Found by `xtests`.
2. **One-shot 808 notes did not retrigger.** Note-off left the voice "held", so the next note glided instead of striking. Fix: `Voice::ungate()`. Found in the spectrogram review; regression test added and confirmed to fail without the fix.
3. **Pluck preset ~10 dB too quiet** relative to the set. Source levels corrected; all 8 presets now sit within ~2 dB short-term loudness (100 ms window max).

### Measured (this machine, one core)
- **Render speed** (full 5.5 s phrase, mono voice): 72–320× real time depending on patch. Lowest is the drive-heavy patches.
- **Alias test** (C5 saw, 24 dB tanh, full-band):
  - Eco: 32.3 dB harmonic-to-alias
  - Standard (ADAA-1): 46.7 dB, 1.1× Eco cost
  - High (ADAA-1 + 2×): 54.1 dB, ~3.5× Eco cost
- **Latency:** 16 samples in every quality mode, a deliberate constant (D-015).

## Run 2026-11-30 — Windows x64, GitHub Actions `windows-latest` (CI run 46514927655)
Toolchain: Visual Studio 18 2026, MSVC 19.52.37029.

| Check | Result |
|---|---|
| X.vst3 x64 Release build (MSVC) | builds |
| Engine tests (`xtests.exe`) | **28 / 28 pass** |
| Steinberg validator on the Windows `X.vst3` | **47 / 47 standard, 537 / 537 extensive** |
| Artifact | `X-vst3-windows-x64`, downloadable from the CI run page |

This is still **not** an FL Studio test. The open items below remain open.

## Run 2026-12-01 — PROJECT X editor (Phase 6), Linux container + Xvfb
| Check | Tool | Result |
|---|---|---|
| Release VST3 incl. editor, Steinberg validator | `validator` | **47 / 47 standard, 537 / 537 extensive** |
| Host state round-trip | `xuitest state` | **7 / 7 pass**: all 70 parameters, macro maps, preset name, **bit-identical audio after restore**, user preset save/load, garbage state ignored |
| Editor/audio soak under **ASan + UBSan** | `xuitest soak 40` | **clean.** 40 editor create/destroy cycles × 6 pages, preset switches, resizes 800–1600 px wide, while an audio thread rendered 35,901 blocks with random notes and host-style automation. No leaks, no UB in X code |
| Same soak under **ThreadSanitizer** (data races between audio and UI) | `xuitest soak 25` | **0 warnings** across 70,137 concurrent audio blocks |
| Visual check of the live editor | `xuitest snap` | `design/ui_screens/*.png`: rendered by the real editor code while notes play |

**Sanitizer note:** UBSan reports signed-shift UB inside JUCE's bundled **libjpeg** (`juce_graphics/image_formats/jpglib`), which decodes the chassis JPEGs. That is long-standing upstream libjpeg behaviour, not X code. It is suppressed for that directory only (`tools/ubsan.supp`), and every other check stays active.

## Run 2026-12-01 — Windows x64 CI with the PROJECT X editor (run 46592673008)
- **Toolchain:** MSVC (Visual Studio 18 2026).
- **Results:** engine tests 28 / 28. Steinberg validator on the Windows `X.vst3` (with editor) **47 / 47 standard, 537 / 537 extensive**.
- **Artifact:** `X-vst3-windows-x64`.
- **Build issue found and fixed:** MSVC rejected a `SafePointer` created inside a nested lambda that GCC accepted. Commit "Fix MSVC build".

## Run 2026-12-02 — X Setup (themed installer wizard), Linux container
| Check | Result |
|---|---|
| `X Setup --test-install` | **8 / 8 pass**: fresh install, version check against payload, Standalone installed, progress reported, reinstall backs up, two installs in one second get distinct backups, **cancel rolls back to the previous build**, uninstall removes plugin and app |
| `X Setup --snap` | all 8 pages rendered (welcome, licence, destination, components, installing, complete, failed, remove) |

Bugs found by the installer test and fixed:
1. Backup-name collision for two installs within one second.
2. Cancel used to leave no plugin at all. It now restores the previous build.

**Windows CI (run 46845281479):** `X Setup.exe` builds with MSVC.
- `--test-install` exited 0 on Windows, meaning all 8 checks passed. A Windows GUI-subsystem exe has no console, so the per-check lines aren't printed there; the exit code is the result.
- Artifact: `X-Setup-windows-x64`.

**Not yet tested:**
- the real UAC elevation prompt on Windows
- the Apps & Features uninstall entry
- installing into FL Studio's scanned folder on your machine

## Run 2026-12-02 (b) — installer fixes after user report
- **Bug (user-reported): ALL USERS installed to `C:\Common Files\VST3`** instead of `C:\Program Files\Common Files\VST3`.
  - **Cause:** the path used `getSiblingFile("Common Files")` on `C:\Program Files`, which yields `C:\Common Files`.
  - **Why tests missed it:** they only installed into scratch folders, and no test asserted the real system path.
  - **Fix:**
    - the path is now taken from `%CommonProgramW6432%` / `%CommonProgramFiles%` + `\VST3`
    - setup removes the misplaced copy on the next ALL USERS install (and on uninstall)
    - Windows CI now asserts the path with `--check-paths "C:\Program Files\Common Files\VST3"`
- **Change (user request):** the install is paced to about 4 s, with staged steps and a running log.
  - `--timed-install` drives the real wizard flow: **4372 ms, PASS** (CI requires 3–6 s).
- Linux: `--test-install` 8 / 8, `--check-paths` OK, `--timed-install` PASS.
- **Windows CI run 46856972024: all pass.**
  - Install test passes.
  - `--check-paths` reports `system=C:\Program Files\Common Files\VST3`.
  - The timed install falls in 3–6 s.
  - Validator 47/47 + 537/537.
  - (The first attempt, run 46855131484, failed to compile on MSVC: implicit lambda capture. Fixed.)

## Run 2026-12-03 — user report "X does not appear in FL Studio"
- **Evidence:** the previous Windows `X.vst3` imported `MSVCP140.dll`, `VCRUNTIME140.dll` and `VCRUNTIME140_1.dll`. It was built by MSVC 19.52, which requires an equally new runtime on the PC or in the host.
- **Fix:** static CRT (D-019).
- **Windows CI run 46980599312:**
  - The dumpbin guard passes for `X.vst3` and `X Setup.exe`.
  - The installer's new host-style load test passes on Windows.
  - Validator 47/47 + 537/537.
- **Independent check of the downloaded artifact** (`llvm-readobj`): no MSVCP/VCRUNTIME/api-ms-win-crt imports; exports `GetPluginFactory`, `InitDll`, `ExitDll`.
- **Status:** the fix is *likely* but **not yet confirmed on the user's PC / FL Studio**.

## NOT yet tested — required before any release claim
| Item | Why not yet | Plan |
|---|---|---|
| **FL Studio** (scan, piano roll, automation, save/reopen, presets, render, multi-instance, 30-min session) | Needs your machine | Checklist in master prompt 8.3; you run it, I log the results here |
| Steinberg Plug-in Test Host (GUI) | GUI host on Windows/macOS | your machine |
| Polyphony CPU at 8 voices, worst patch, HQ | Not measured yet | Add an `xrender --bench` mode |
| Editor in a real host (FL Studio: open/close, resize, DPI 100–200 %, multiple instances) | Needs your machine | headless soak passed (above); real-host check pending |
| Listening review | I can't hear audio in this environment | You listen to `audio_tests/renders/48000/*.wav`; notes in `audio_tests/LISTENING_NOTES.md` |
