# Installs X.vst3 into the Windows VST3 folder and makes it the only X a host can find.
#  - The previous build is backed up OUTSIDE the VST3 folders (%ProgramData%\X\Backups, or %APPDATA%\X\Backups with -User):
#    hosts scan VST3 folders recursively, so a backup inside one could be loaded as a second, old X.
#  - Old "_X_backups" folders that earlier versions of this script/setup left inside VST3 folders are moved out.
#  - An X.vst3 in the other standard VST3 folder (system vs per-user) is retired to the backups too.
# Usage (elevated PowerShell for the system folder):
#   .\scripts\install_vst3.ps1 -Source .\build\X_artefacts\Release\VST3\X.vst3
#   .\scripts\install_vst3.ps1 -Source .\X.vst3 -User        # per-user folder, no admin needed
param(
    [Parameter(Mandatory = $true)][string]$Source,
    [switch]$User
)
$ErrorActionPreference = "Stop"

if (-not (Test-Path $Source)) { throw "Source not found: $Source" }
$systemRoot = Join-Path $env:CommonProgramW6432 "VST3"
if (-not $env:CommonProgramW6432) { $systemRoot = "C:\Program Files\Common Files\VST3" }
$userRoot = Join-Path $env:LOCALAPPDATA "Programs\Common\VST3"
$destRoot = if ($User) { $userRoot } else { $systemRoot }
$otherRoot = if ($User) { $systemRoot } else { $userRoot }
$backupDir = if ($User) { Join-Path $env:APPDATA "X\Backups" } else { Join-Path $env:ProgramData "X\Backups" }
New-Item -ItemType Directory -Force -Path $destRoot, $backupDir | Out-Null
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"

$dest = Join-Path $destRoot "X.vst3"
if (Test-Path $dest) {
    Move-Item -Path $dest -Destination (Join-Path $backupDir "X.vst3.$stamp")
    Write-Host "Backed up previous build to $backupDir\X.vst3.$stamp"
}
Copy-Item -Path $Source -Destination $dest -Recurse

$old = Join-Path $otherRoot "X.vst3"
if (Test-Path $old) {
    try { Move-Item -Path $old -Destination (Join-Path $backupDir "X.vst3.$stamp-retired"); Write-Host "Retired older X from $otherRoot" }
    catch { Write-Warning "An older X is still in $otherRoot and could not be moved (run elevated, or delete it): your DAW may list X twice." }
}
foreach ($root in @($destRoot, $otherRoot)) {
    $legacy = Join-Path $root "_X_backups"
    if (Test-Path $legacy) {
        Get-ChildItem $legacy -Directory | ForEach-Object { Move-Item $_.FullName (Join-Path $backupDir $_.Name) -ErrorAction SilentlyContinue }
        Remove-Item $legacy -Recurse -Force -ErrorAction SilentlyContinue
        Write-Host "Moved old backups out of $root"
    }
}
Get-ChildItem $backupDir -Directory -Filter "X.vst3.*" | Sort-Object Name | Select-Object -SkipLast 3 | Remove-Item -Recurse -Force

$built = (Get-Item $Source).LastWriteTime
Write-Host "Installed X.vst3 -> $dest (source built $built)"
Write-Host "In FL Studio: Options > Manage plugins > Find more plugins (or Start scan), then add X from the instrument list."
