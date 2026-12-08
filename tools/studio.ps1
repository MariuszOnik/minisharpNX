# MiniSharpNX Studio na PC: buduje build\studio.exe (make studio) i uruchamia go.
#   powershell -ExecutionPolicy Bypass -File tools\studio.ps1            zbuduj i uruchom (folder build\studio_home)
#   powershell -ExecutionPolicy Bypass -File tools\studio.ps1 -NoRun     tylko zbuduj (log: build\studio.log)
param([switch]$NoRun, [string]$Folder)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$msys = if ($env:MSYS64) { $env:MSYS64 } else { 'C:\msys64' }
$env:Path = "$msys\mingw64\bin;$msys\usr\bin;$env:Path"
Push-Location $root
try {
    $log = Join-Path $root 'build\studio.log'
    New-Item -ItemType Directory -Force build | Out-Null
    & cmd.exe /c "make studio -j8 > `"$log`" 2>&1"
    if ($LASTEXITCODE -ne 0) { Get-Content $log | Select-Object -Last 30; Write-Host "make studio: kod $LASTEXITCODE"; exit $LASTEXITCODE }
    Write-Host "zbudowano build\studio.exe"
    if (-not $NoRun) {
        $args2 = @(); if ($Folder) { $args2 += $Folder }
        & (Join-Path $root 'build\studio.exe') @args2
    }
} finally { Pop-Location }
