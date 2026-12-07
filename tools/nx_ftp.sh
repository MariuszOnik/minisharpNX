#!/bin/sh
# Prawdziwa konsola przez FTP (ftpd na Switchu, adres w CLAUDE.md), bez wyjmowania karty.
#   sh tools/nx_ftp.sh push   [host:port]   wgrywa build/MiniSharpNX.nro do /switch/ i testy (z plikiem auto) do /minisharpnx/tests/
#   sh tools/nx_ftp.sh pull   [host:port]   pobiera /minisharpnx/tests/out/ i log.txt do build/nxsd/ i porównuje wyniki
#   sh tools/nx_ftp.sh log    [host:port]   tylko log.txt z konsoli (na ekran)
# Między push a pull: zamknij ftpd i uruchom MiniSharpNX z Homebrew Menu (testy ruszą same i aplikacja się zamknie),
# albo Homebrew Menu → Y i tools/nx_link.ps1 (to samo, z wyjściem na żywo na PC); potem znowu ftpd.
cd "$(dirname "$0")/.."
cmd=$1; host=${2:-192.168.1.22:5000}
U="ftp://$host"
L=build/nxsd

case $cmd in
push)
    [ -f build/MiniSharpNX.nro ] || { echo "brak build/MiniSharpNX.nro (tools/nx_build.ps1)"; exit 1; }
    rm -rf "$L"; mkdir -p "$L"
    sh tools/nx_tests.sh prepare "$L" > /dev/null
    curl -s -S --ftp-create-dirs -T build/MiniSharpNX.nro "$U/switch/MiniSharpNX.nro" || exit 1
    # stare wyniki precz, żeby pull nie wziął ich za nowe
    for f in $(curl -s --list-only "$U/minisharpnx/tests/out/" 2>/dev/null | tr -d '\r' | sed 's|.*/||'); do    # ftpd podaje pełne ścieżki
        curl -s -Q "DELE /minisharpnx/tests/out/$f" "$U/" > /dev/null
    done
    (cd "$L" && find minisharpnx -type f) | while read -r f; do
        curl -s -S --ftp-create-dirs -T "$L/$f" "$U/$f" || echo "nie wgrano: $f"
    done
    echo "wgrano: /switch/MiniSharpNX.nro i $(cd "$L" && find minisharpnx -type f | wc -l) plikow testow"
    ;;
pull)
    rm -rf "$L/minisharpnx/tests/out"; mkdir -p "$L/minisharpnx/tests/out"
    for f in $(curl -s --list-only "$U/minisharpnx/tests/out/" | tr -d '\r' | sed 's|.*/||'); do
        curl -s -S -o "$L/minisharpnx/tests/out/$f" "$U/minisharpnx/tests/out/$f"
    done
    curl -s -S -o "$L/minisharpnx/log.txt" "$U/minisharpnx/log.txt"
    echo "--- koniec log.txt z konsoli:"; tail -6 "$L/minisharpnx/log.txt"
    sh tools/nx_tests.sh compare "$L"
    ;;
log) curl -s -S "$U/minisharpnx/log.txt" ;;
*) echo "usage: $0 push|pull|log [host:port]"; exit 2 ;;
esac
