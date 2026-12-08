# Wszystkie tests/*.cs (z oczekiwanym wynikiem, bez rt_*) przez tools\net_compare.ps1: która część testów daje w .NET
# ten sam wynik. Podsumowanie w build\net\survey.txt (IDENTYCZNE / ROZNICE / .NET nie kompiluje).
#   powershell -ExecutionPolicy Bypass -File tools\net_survey.ps1
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'build\net\survey.txt'
New-Item -ItemType Directory -Force (Split-Path $out) | Out-Null
$lines = @()
foreach ($f in Get-ChildItem (Join-Path $root 'tests\*.cs')) {
    $n = $f.BaseName
    if ($n -like 'rt_*' -or -not (Test-Path (Join-Path $root "tests\expected\$n.txt"))) { continue }
    $null = & powershell -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'net_compare.ps1') $f.FullName 2>&1   # cały potok: kod wyjścia
    $code = $LASTEXITCODE
    $tag = if ($code -eq 0) { 'IDENTYCZNE' } elseif ($code -eq 1) { 'ROZNICE' } else { 'NET-NIE-KOMPILUJE' }
    $lines += "$tag $n"
}
$lines | Sort-Object | Set-Content -Encoding ascii $out
$lines | Group-Object { $_.Split(' ')[0] } | ForEach-Object { "$($_.Name): $($_.Count)" }
