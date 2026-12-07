#!/bin/sh
# Testy języka na Switchu (konsola albo emulator), porównane z tests/expected/ tak jak w run_tests.sh.
#   sh tools/nx_tests.sh prepare <sd>   kopiuje testy do <sd>/minisharpnx/tests/ (+ plik "auto": aplikacja sama je uruchomi)
#   sh tools/nx_tests.sh compare <sd>   porównuje <sd>/minisharpnx/tests/out/*.txt z oczekiwanymi wynikami
# <sd> = katalog karty SD emulatora (yuzu: "$APPDATA/yuzu/sdmc" albo user/sdmc obok yuzu.exe w wersji przenośnej).
# Na Switchu: MiniSharpNX.nro z Homebrew Menu, X = testy (albo plik auto – testy od razu przy starcie i wyjście).
cd "$(dirname "$0")/.."
cmd=$1; sd=$2
[ -n "$sd" ] || { echo "usage: $0 prepare|compare <sd-root>"; exit 2; }
T="$sd/minisharpnx/tests"

if [ "$cmd" = prepare ]; then
    rm -rf "$T"; mkdir -p "$T/errors" "$T/projects" "$T/input"
    cp tests/*.cs tests/opcje.txt "$T/"
    cp tests/input/*.txt "$T/input/"
    cp tests/errors/*.cs "$T/errors/"
    cp -r tests/projects/* "$T/projects/"
    for d in sdk/examples/*/; do      # przykłady z oczekiwanym wynikiem = projekty example_<nazwa>
        n=$(basename "$d"); [ -f "tests/expected/example_$n.txt" ] && cp -r "$d" "$T/projects/example_$n"
    done
    [ -d tests/assets ] && cp -r tests/assets "$T/"
    : > "$T/auto"
    echo "testy skopiowane do $T"
    exit 0
fi
[ "$cmd" = compare ] || { echo "unknown command $cmd"; exit 2; }

O="$T/out"
pass=0; fail=0; wait=0; miss=0; skip=0
waiting() { grep -q "^$1[[:space:]]" tests/czeka.txt; }
# testy hosta PC: potrzebują opcji, których host Switcha (jeszcze) nie ma – siatka konsoli, zrzut ekranu, wejście z linii poleceń
host_only() { grep -qE "^$1 .*--(grid|hash|press|touch|ppm)" tests/opcje.txt; }
check() { # nazwa, plik wyniku, plik oczekiwany, filtr (all|err)
    if host_only "$1"; then skip=$((skip+1)); return; fi
    if [ ! -f "$2" ]; then miss=$((miss+1)); echo "BRAK: $1"; return; fi
    if [ "$4" = err ]; then got=$(grep -E '^(compile|runtime) error:|^cannot read' "$2" | tr -d '\r' | sed 's|sdmc:/minisharpnx/||g')
    else got=$(tr -d '\r' < "$2" | sed 's|sdmc:/minisharpnx/||g'); fi    # ścieżki na karcie jak na PC
    if [ "$got" = "$(cat "$3")" ]; then pass=$((pass+1))
    elif waiting "$1"; then wait=$((wait+1))
    else fail=$((fail+1)); echo "FAIL: $1"; diff "$3" "$2" | head -6; fi
}
for f in tests/*.cs; do
    n=$(basename "$f" .cs); [ -f "tests/expected/$n.txt" ] || continue
    case $n in rt_*) check "$n" "$O/$n.txt" "tests/expected/$n.txt" err ;;
               *)    check "$n" "$O/$n.txt" "tests/expected/$n.txt" all ;; esac
done
for d in tests/projects/*/; do
    n=$(basename "$d"); [ -f "tests/expected/$n.txt" ] || continue
    check "$n" "$O/$n.txt" "tests/expected/$n.txt" all
done
for d in sdk/examples/*/; do
    n=example_$(basename "$d"); [ -f "tests/expected/$n.txt" ] || continue
    check "$n" "$O/$n.txt" "tests/expected/$n.txt" all
done
for f in tests/errors/*.cs; do
    n=$(basename "$f" .cs)
    check "error/$n" "$O/error_$n.txt" "tests/errors/$n.expected" err
done
echo "Switch: passed: $pass, failed: $fail, waiting: $wait, missing: $miss, host-only skipped: $skip"
[ $fail -eq 0 ] && [ $miss -eq 0 ]
