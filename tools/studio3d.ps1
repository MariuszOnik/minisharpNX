# MiniSharpNX Studio 3D (PLAN-3D.md): serwer Node + przegladarka.
#   powershell -ExecutionPolicy Bypass -File tools\studio3d.ps1             serwer i strona http://127.0.0.1:8642/
#   powershell -ExecutionPolicy Bypass -File tools\studio3d.ps1 -NoBrowser  sam serwer (Ctrl+C konczy)
# Pierwsze uruchomienie instaluje three.js (npm install w studio3d/). Pliki: build\studio_home (jak Studio).
param([switch]$NoBrowser, [int]$Port = 8642)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dir = Join-Path $root 'studio3d'
if (-not (Test-Path (Join-Path $dir 'node_modules\three'))) {
    Write-Host 'instaluje three.js (npm install)...'
    Push-Location $dir; try { & npm.cmd install --no-audit --no-fund; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE } } finally { Pop-Location }
}
$home3d = Join-Path $root 'build\studio_home'
if (-not $NoBrowser) { Start-Process "http://127.0.0.1:$Port/" }
& node (Join-Path $dir 'serwer.mjs') $home3d $Port
