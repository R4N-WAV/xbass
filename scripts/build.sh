#!/usr/bin/env bash
# Linux build: tools + tests, then VST3 + Standalone. Needs: cmake >= 3.22, ninja, g++ >= 13,
# libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev
set -euo pipefail
cd "$(dirname "$0")/.."
git submodule update --init --recursive
cmake -S . -B build/tools -G Ninja -DCMAKE_BUILD_TYPE=Release -DX_BUILD_PLUGIN=OFF
cmake --build build/tools
./build/tools/xtests
cmake -S . -B build/plugin -G Ninja -DCMAKE_BUILD_TYPE=Release -DX_BUILD_TOOLS=OFF
cmake --build build/plugin --target X_VST3 X_Standalone
echo "VST3: build/plugin/X_artefacts/Release/VST3/X.vst3"
