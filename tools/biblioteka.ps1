# MiniSharpNX Studio PC (PLAN-STUDIO.md, krok 1): uklada Biblioteke = <studio_home>\Assets (tylko do odczytu w Studiu).
#   powershell -ExecutionPolicy Bypass -File tools\biblioteka.ps1 [-Folder build\studio_home]
# Mozna uruchamiac wiele razy: niczego nie nadpisuje (istniejace pliki i dowiazania zostaja).
#   Assets\Grafika\Kenney   -> dowiazanie (junction) do paczek Kenney (CC0)        <home>\Kenney
#   Assets\Kafle\FT         -> dowiazanie do kafli FT wyeksportowanych na karte    <home>\FT\kafle
#   Assets\Dzwieki\FT       -> dowiazanie do dzwiekow FT                            <home>\FT\dzwieki
#   Assets\Animacje\FT\...  <- kopie sprajtow FT wyeksportowanych dotad do TestSkryptow\zasoby (critters, drzwi)
#   Assets\Grafika\FT\cursor <- kursory FT (TestSkryptow\zasoby\cursor)
#   Assets\Animacje\Kenney\... <- wyniki Studia 3D i eksport Human (TestSkryptow\zasoby\3d, Human)
#   Assets\zrodla.json      licencje zrodel (FT: tylko lokalnie, nigdy do repo; caly build\ jest poza repo)
param([string]$Folder)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$home_ = if ($Folder) { (Resolve-Path $Folder).Path } else { Join-Path $root 'build\studio_home' }
$A = Join-Path $home_ 'Assets'
$gra = Join-Path $root 'gry\TestSkryptow\zasoby'

function Nowy-Folder($p) { if (-not (Test-Path -LiteralPath $p)) { New-Item -ItemType Directory -Force -Path $p | Out-Null } }
function Dowiaz($link, $cel) {
    if (Test-Path -LiteralPath $link) { Write-Host "jest: $link"; return }
    if (-not (Test-Path -LiteralPath $cel)) { Write-Host "BRAK zrodla (pomijam): $cel"; return }
    $real = (Get-Item -LiteralPath $cel).FullName
    $t = (Get-Item -LiteralPath $cel).Target
    if ($t) { $real = @($t)[0] -replace '^\\\?\?\\', '' }
    Nowy-Folder (Split-Path -Parent $link)
    & cmd.exe /c mklink /J "$link" "$real" | Out-Null
    Write-Host "dowiazanie: $link -> $real"
}
function Kopiuj($z, $do) {           # plik albo folder; istniejacych plikow nie nadpisuje
    if (-not (Test-Path -LiteralPath $z)) { Write-Host "BRAK (pomijam): $z"; return }
    if ((Get-Item -LiteralPath $z).PSIsContainer) {
        Nowy-Folder $do
        foreach ($e in Get-ChildItem -LiteralPath $z) { Kopiuj $e.FullName (Join-Path $do $e.Name) }
    } elseif (-not (Test-Path -LiteralPath $do)) {
        Nowy-Folder (Split-Path -Parent $do)
        Copy-Item -LiteralPath $z -Destination $do
        Write-Host "kopia: $do"
    }
}
function Zasob($folderZ, $nazwa, $folderDo) {   # <nazwa>.json + arkusze z jego "Arkusze" + <nazwa>.3d.json (nic wiecej)
    $j = Join-Path $folderZ "$nazwa.json"
    if (-not (Test-Path -LiteralPath $j)) { Write-Host "BRAK (pomijam): $j"; return }
    Kopiuj $j (Join-Path $folderDo "$nazwa.json")
    $d = [IO.File]::ReadAllText($j, [Text.Encoding]::UTF8) | ConvertFrom-Json
    foreach ($a in $d.Arkusze) { Kopiuj (Join-Path $folderZ $a) (Join-Path $folderDo $a) }
    $u = Join-Path $folderZ "$nazwa.3d.json"
    if (Test-Path -LiteralPath $u) { Kopiuj $u (Join-Path $folderDo "$nazwa.3d.json") }
}

foreach ($f in 'Grafika', 'Kafle', 'Animacje', 'Dzwieki', 'Modele', 'Prefaby') { Nowy-Folder (Join-Path $A $f) }

Dowiaz (Join-Path $A 'Grafika\Kenney') (Join-Path $home_ 'Kenney')
Dowiaz (Join-Path $A 'Kafle\FT') (Join-Path $home_ 'FT\kafle')
Dowiaz (Join-Path $A 'Dzwieki\FT') (Join-Path $home_ 'FT\dzwieki')

if (Test-Path -LiteralPath $gra) {
    foreach ($c in 'bdc', 'deathclaw') { Zasob (Join-Path $gra 'critters') $c (Join-Path $A 'Animacje\FT\critters') }
    Zasob (Join-Path $gra 'jail doors') 'jailcelldoor' (Join-Path $A 'Animacje\FT\doors\jail doors')
    Kopiuj (Join-Path $gra 'cursor') (Join-Path $A 'Grafika\FT\cursor')
    foreach ($m in 'astronautA', 'rover') { Zasob (Join-Path $gra '3d') $m (Join-Path $A 'Animacje\Kenney\space-kit') }
    Zasob (Join-Path $gra 'Human') 'Human' (Join-Path $A 'Animacje\Kenney\isometric-miniature-prototype')
} else { Write-Host "brak $gra - pomijam kopie eksportow" }

$zr = Join-Path $A 'zrodla.json'
if (-not (Test-Path -LiteralPath $zr)) {
    $t = "{`"Wersja`":1,`"Zrodla`":[`n" +
         " {`"Nazwa`":`"Kenney`",`"Licencja`":`"CC0 (www.kenney.nl) - wolno uzywac i rozpowszechniac`",`"Foldery`":[`"Grafika/Kenney`",`"Animacje/Kenney`"]},`n" +
         " {`"Nazwa`":`"FT`",`"Licencja`":`"Fallout Tactics - tylko lokalnie, nigdy do repo ani do paczek publicznych`",`"Foldery`":[`"Kafle/FT`",`"Dzwieki/FT`",`"Animacje/FT`",`"Grafika/FT`"]}`n" +
         "]}`n"
    [IO.File]::WriteAllText($zr, $t, (New-Object Text.UTF8Encoding($false)))
    Write-Host "zapisano $zr"
}
Write-Host "Biblioteka: $A"
