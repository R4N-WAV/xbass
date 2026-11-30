# Installs X.vst3 into the Windows VST3 folder, backing up any existing copy first.
# Usage (elevated PowerShell for the system folder):
#   .\scripts\install_vst3.ps1 -Source .\build\X_artefacts\Release\VST3\X.vst3
#   .\scripts\install_vst3.ps1 -Source .\X.vst3 -User        # per-user folder, no admin needed
param(
    [Parameter(Mandatory = $true)][string]$Source,
    [switch]$User
)
$ErrorActionPreference = "Stop"

if (-not (Test-Path $Source)) { throw "Source not found: $Source" }
$destRoot = if ($User) { Join-Path $env:LOCALAPPDATA "Programs\Common\VST3" } else { "C:\Program Files\Common Files\VST3" }
New-Item -ItemType Directory -Force -Path $destRoot | Out-Null
$dest = Join-Path $destRoot "X.vst3"

if (Test-Path $dest) {
    $stamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $backupDir = Join-Path $destRoot "_X_backups"
    New-Item -ItemType Directory -Force -Path $backupDir | Out-Null
    $backup = Join-Path $backupDir "X.vst3.$stamp"
    Move-Item -Path $dest -Destination $backup
    Write-Host "Backed up previous build to $backup"
}

Copy-Item -Path $Source -Destination $dest -Recurse
$built = (Get-Item $Source).LastWriteTime
Write-Host "Installed X.vst3 -> $dest (source built $built)"
Write-Host "In FL Studio: Options > Manage plugins > Find more plugins (or Start scan), then add X from the instrument list."
