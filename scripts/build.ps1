# Windows build: Release (default) or Debug VST3 + tests. Requires Visual Studio 2022 or newer (MSVC x64; CMake picks the installed one) and CMake >= 3.22.
#   git submodule update --init --recursive
#   .\scripts\build.ps1                 # Release
#   .\scripts\build.ps1 -Config Debug
param([ValidateSet("Release", "Debug")][string]$Config = "Release")
$ErrorActionPreference = "Stop"
cmake -S . -B build -A x64
cmake --build build --config $Config --target X_VST3 X_Standalone xtests xrender --parallel
& "build\$Config\xtests.exe"
if ($LASTEXITCODE -ne 0) { throw "engine tests failed" }
Write-Host "VST3: build\X_artefacts\$Config\VST3\X.vst3"
