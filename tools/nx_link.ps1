# Wysyła build\MiniSharpNX.nro na konsolę przez Wi-Fi (nxlink z devkitPro) i pokazuje na żywo wyjście programu.
# Na Switchu: otwórz Homebrew Menu i naciśnij Y (czeka na nxlink). Konsola i PC w tej samej sieci.
#   powershell -ExecutionPolicy Bypass -File tools\nx_link.ps1              (adres konsoli szukany automatycznie)
#   powershell -ExecutionPolicy Bypass -File tools\nx_link.ps1 192.168.1.50  (gdy automatyczne szukanie nie działa)
# Wyjście trafia też do sdmc:/minisharpnx/log.txt na karcie. Ctrl+C kończy podgląd.
param([string]$Address)
$root = Split-Path -Parent $PSScriptRoot
$nro = Join-Path $root 'build\MiniSharpNX.nro'
if (-not (Test-Path $nro)) { Write-Host "brak $nro - najpierw tools\nx_build.ps1"; exit 1 }
$nxlink = 'C:\devkitPro\tools\bin\nxlink.exe'
if ($Address) { & $nxlink -s -a $Address $nro } else { & $nxlink -s $nro }
exit $LASTEXITCODE
