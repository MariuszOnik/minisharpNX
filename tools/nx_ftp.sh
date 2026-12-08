#!/bin/sh
# Prawdziwa konsola przez FTP (ftpd na Switchu, adres w CLAUDE.md), bez wyjmowania karty.
#   sh tools/nx_ftp.sh push   [host:port]   wgrywa build/MiniSharpNX.nro do /switch/, plik auto i testy zmienione od
#                                           ostatniego push do /minisharpnx/tests/ (push-all: wszystkie testy od nowa)
#   sh tools/nx_ftp.sh pull   [host:port]   pobiera /minisharpnx/tests/out/ i log.txt do build/nxsd/ i porównuje wyniki
#   sh tools/nx_ftp.sh log    [host:port]   tylko log.txt z konsoli (na ekran)
#   sh tools/nx_ftp.sh nro    [host:port]   tylko build/MiniSharpNX.nro (bez testów, bez auto): po starcie od razu Studio
# Między push a pull: zamknij ftpd i uruchom MiniSharpNX z Homebrew Menu (testy ruszą same i aplikacja się zamknie),
# albo Homebrew Menu → Y i tools/nx_link.ps1 (to samo, z wyjściem na żywo na PC); potem znowu ftpd.
cd "$(dirname "$0")/.."
cmd=$1; host=${2:-192.168.1.22:5000}
U="ftp://$host"
L=build/nxsd

case $cmd in
nro)    # tylko aplikacja (bez testów i bez pliku auto): po uruchomieniu od razu Studio
    [ -f build/MiniSharpNX.nro ] || { echo "brak build/MiniSharpNX.nro (tools/nx_build.ps1)"; exit 1; }
    curl --disable-epsv -s -S --ftp-create-dirs -T build/MiniSharpNX.nro "$U/switch/MiniSharpNX.nro" || exit 1
    curl --disable-epsv -s -Q "DELE /minisharpnx/tests/auto" "$U/" > /dev/null 2>&1
    echo "wgrano: /switch/MiniSharpNX.nro (bez testow)"
    ;;
push|push-all)
    [ -f build/MiniSharpNX.nro ] || { echo "brak build/MiniSharpNX.nro (tools/nx_build.ps1)"; exit 1; }
    rm -rf "$L"; mkdir -p "$L"
    sh tools/nx_tests.sh prepare "$L" > /dev/null
    curl --disable-epsv -s -S --ftp-create-dirs -T build/MiniSharpNX.nro "$U/switch/MiniSharpNX.nro" || exit 1
    # stare wyniki precz, żeby pull nie wziął ich za nowe
    for f in $(curl --disable-epsv -s --list-only "$U/minisharpnx/tests/out/" 2>/dev/null | tr -d '\r' | sed 's|.*/||'); do    # ftpd podaje pełne ścieżki
        curl --disable-epsv -s -Q "DELE /minisharpnx/tests/out/$f" "$U/" > /dev/null
    done
    # tylko pliki zmienione od ostatniego push (sumy w build/nxftp.sums; 'push-all' wysyła wszystko od nowa)
    S=build/nxftp.sums
    [ "$cmd" = push-all ] && rm -f "$S"
    touch "$S"
    (cd "$L" && find minisharpnx -type f ! -name auto | sort | xargs md5sum) > "$S.new"
    sent=0
    for f in $(grep -vxF -f "$S" "$S.new" | sed 's/^[0-9a-f]* [ *]//'); do
        if curl --disable-epsv -s -S --ftp-create-dirs -T "$L/$f" "$U/$f"; then sent=$((sent+1))
        else echo "nie wgrano: $f"; sed -i "\#  $f\$#d" "$S.new"; fi      # następny push spróbuje znowu
    done
    mv "$S.new" "$S"
    curl --disable-epsv -s -S --ftp-create-dirs -T "$L/minisharpnx/tests/auto" "$U/minisharpnx/tests/auto"
    echo "wgrano: /switch/MiniSharpNX.nro, plik auto i $sent zmienionych plikow testow (z $(wc -l < "$S"))"
    ;;
pull)
    rm -rf "$L/minisharpnx/tests/out"; mkdir -p "$L/minisharpnx/tests/out"
    for f in $(curl --disable-epsv -s --list-only "$U/minisharpnx/tests/out/" | tr -d '\r' | sed 's|.*/||'); do
        curl --disable-epsv -s -S -o "$L/minisharpnx/tests/out/$f" "$U/minisharpnx/tests/out/$f"
    done
    curl --disable-epsv -s -S -o "$L/minisharpnx/log.txt" "$U/minisharpnx/log.txt"
    echo "--- koniec log.txt z konsoli:"; tail -6 "$L/minisharpnx/log.txt"
    sh tools/nx_tests.sh compare "$L"
    ;;
log) curl --disable-epsv -s -S "$U/minisharpnx/log.txt" ;;
*) echo "usage: $0 push|push-all|pull|log [host:port]"; exit 2 ;;
esac
