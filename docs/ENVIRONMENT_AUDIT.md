# Environment Audit — Phase 0

**Date:** 2026-11-30  **Author:** Claude Code (principal engineer role)
**Status:** Measured in the coding container. Windows/FL Studio items are *not yet verified*. They need the user's machine.

## 1. Two different machines

X has to be built and tested on the user's **Windows x64 + FL Studio** machine. This session runs in a **Linux cloud container** instead. Every fact below says which machine it applies to.

| | Coding container (this session) | User's production machine (historical, unverified) |
|---|---|---|
| OS | Ubuntu 24.04.5 LTS, Linux 6.18 x86_64 | Windows 10 22H2, build 19045.7846 |
| CPU | Intel Xeon @ 2.10 GHz, 4 vCPU | Intel i5-11600K |
| RAM | 15 GiB | unknown |
| GPU | none (software only; lavapipe/SwiftShader Vulkan ICDs present) | unknown |
| DAW | none | FL Studio 25.2.3.5171 64-bit |
| Compiler | GCC 13.3.0, Clang 18.1.3 | Visual Studio / MSVC: **unknown** |
| CMake / Ninja | 3.28.3 / 1.11.1 | unknown |
| Blender | `bpy` 5.3.0 (PyPI wheel, headless, Cycles CPU) | unknown |

## 2. Recorded tool versions (container)

```
uname:    Linux 6.18.44 x86_64 GNU/Linux
os:       Ubuntu 24.04.5 LTS
g++:      13.3.0 (Ubuntu 13.3.0-6ubuntu2~24.04.1)
clang++:  18.1.3
cmake:    3.28.3
ninja:    1.11.1
git:      2.43.0
python3:  3.13.18
ffmpeg:   6.1.1
bpy:      5.3.0  (venv: /home/user/.venv-blender, `uv pip install bpy==5.3.0 numpy pillow`)
fonts:    Inter, Inter Display, JetBrains Mono (Debian packages fonts-inter, fonts-jetbrains-mono; both SIL OFL 1.1)
```

## 3. Network findings (container)

| Host | Reachable | Consequence |
|---|---|---|
| github.com (git) | yes | JUCE and VST3 SDK can be cloned and pinned by tag |
| raw.githubusercontent.com | yes | used to read upstream LICENSE/README at the pinned tags |
| PyPI | yes | Blender is installed as the `bpy` wheel |
| download.blender.org and its mirrors | **blocked** (proxy 403) | no standalone Blender app. `bpy` 5.3.0 is the same Blender core as a Python module, which is enough for scripted scenes and Cycles renders |

The core plugin build must not need the internet at build time. Plan: pin JUCE and the VST3 SDK as git submodules at exact tags (see DECISIONS D-003).

## 4. Upstream dependency facts (verified today, not from memory)

| Dependency | Latest tag found | Facts read from upstream at that tag |
|---|---|---|
| JUCE | `9.0.6` | C++17 minimum. CMake ≥ 3.22. Windows needs **Visual Studio 2019+** and Windows 10 1607+. Modules are dual-licensed under **AGPLv3 or the commercial JUCE 9 EULA** |
| Steinberg VST3 SDK | `v3.8.1_build_84` | **MIT** licence (© 2026 Steinberg). Ships the Plug-in Test Host and the command-line **validator**. Windows 8.1/10 supports MSVC 2019/2022. Linux supports Ubuntu 24.04 + GCC ≥ 13.3, so the **validator can run in this container** |

## 5. Project folder

The repository `r4n-wav/xbass` was **empty**: no commits, branch `claude/loving-gauss-1usyqy`. There was no earlier work to keep, back up or migrate. The two brief documents live outside the repo, as uploads. They are referenced, not copied in.

## 6. What this means for the plan

1. **What this container can do:** DSP development, an offline render harness, unit and DSP tests, a Linux VST3 build and the Steinberg validator, all Blender design work, and the docs.
2. **What it cannot do:** the Windows x64 `.vst3` build with MSVC, the FL Studio acceptance tests, and checking the Windows GPU/OpenGL behaviour. The proposed path:
   - Add a **GitHub Actions `windows-latest` job** that builds the x64 VST3 with MSVC and runs the Steinberg validator. This gives a reproducible Windows binary without the user's machine. It is still *not* an FL Studio test.
   - The **FL Studio tests stay manual on the user's machine**. I will provide `scripts/install_vst3.ps1` and a test checklist.
3. **Things the user needs to confirm** (historical values above are unverified): Windows build, FL Studio version, installed Visual Studio version, Blender desktop version (only if they want to edit the `.blend` files locally; Blender 5.3 or newer opens them).
