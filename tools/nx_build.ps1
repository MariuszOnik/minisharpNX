# Build dla Switcha z PowerShell (Windows): build\MiniSharpNX.nro, log w build\nx.log
#   powershell -ExecutionPolicy Bypass -File tools\nx_build.ps1          (clean = najpierw make clean w platform/switch)
param([string]$Action)
$root = Split-Path -Parent $PSScriptRoot
$bash = 'C:\devkitPro\msys2\usr\bin\bash.exe'
$unix = '/' + $root.Substring(0,1).ToLower() + $root.Substring(2).Replace('\','/')
New-Item -ItemType Directory -Force (Join-Path $root 'build') | Out-Null
$pre = "cd '$unix'; export DEVKITPRO=/opt/devkitpro DEVKITA64=/opt/devkitpro/devkitA64;"
if ($Action -eq 'clean') { & $bash -lc "$pre make -C platform/switch TOPDIR='$unix' clean" | Out-Null }
& cmd.exe /c "`"$bash`" -lc `"$pre make switch`" > `"$root\build\nx.log`" 2>&1"
$code = $LASTEXITCODE
Get-Content "$root\build\nx.log" | Where-Object { $_ -match 'error|warning|\.nro' }
exit $code
