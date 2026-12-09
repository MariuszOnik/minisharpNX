#!/bin/sh
# Uruchamia testy i porównuje wynik z zapisanym oczekiwanym (tests/expected/*.txt, tests/errors/*.expected).
# Wołany przez `make test` (zmienna BIN = ścieżka binarki testowej). Ostatnia linia: "passed: N, failed: M, waiting: K" (K = testy z tests/czeka.txt).
cd "$(dirname "$0")/.."
BIN=${BIN:-build/minisharp}
export MS_CULTURE=invariant   # kultura jak w tools/net_compare.ps1, niezależnie od języka komputera (sort_pl ustawia pl-PL sam)
[ -f "$BIN" ] || [ -f "$BIN.exe" ] || BIN=
pass=0; fail=0

# Każde uruchomienie binarki: limit 30 s (zapętlony program = FAIL z kodem 124 zamiast zawieszenia całości)
# i wpis do build/test_progress.txt – po zawieszeniu ostatnia linia mówi, na czym utknęło.
mkdir -p build; : > build/test_progress.txt
# ONLY='paths|bajty': tylko testy, których nazwa zawiera któryś z kawałków (wielkość liter ma znaczenie);
# pominięte nie liczą się ani do passed, ani do failed. Przed commitem zawsze pełny przebieg (bez ONLY).
# Na Windows każdy proces (basename, sed, grep, cat) kosztuje ok. 65 ms – stąd sprawdzanie bez nich.
skip() {
    [ -n "$ONLY" ] || return 1
    _o=$ONLY
    while [ -n "$_o" ]; do
        _w=${_o%%|*}; if [ "$_w" = "$_o" ]; then _o=; else _o=${_o#*|}; fi
        case "$1" in *"$_w"*) return 1 ;; esac
    done
    return 0
}
run() { echo "$*" >> build/test_progress.txt; timeout 30 "$@"; }
NL='
'
OPCJE="$NL$(cat tests/opcje.txt)$NL"
CZEKA="$NL$(cat tests/czeka.txt)$NL"
opts() { case "$OPCJE" in *"$NL$1 "*) sed -n "s/^$1 //p" tests/opcje.txt ;; esac; }    # np. --frames 40

wait=0
# tests/czeka.txt: testy czekające na brakującą część biblioteki – ich porażka nie psuje wyniku
waiting() { case "$CZEKA" in *"$NL$1 "*|*"$NL$1	"*) return 0 ;; esac; return 1; }
check() { # nazwa, wynik, plik z oczekiwanym wynikiem
    if [ "$2" = "$(cat "$3")" ]; then
        pass=$((pass+1))
        if waiting "$1"; then fail=$((fail+1)); echo "FAIL: $1 juz przechodzi - usun go z tests/czeka.txt"; fi
    elif waiting "$1"; then wait=$((wait+1))
    else fail=$((fail+1)); echo "FAIL: $1 (wynik: build/fail/$(echo "$1" | tr / _).txt)"
        mkdir -p build/fail; printf '%s\n' "$2" > "build/fail/$(echo "$1" | tr / _).txt"; fi
}

# Testy jednostkowe w C (zmienna UNIT = lista binarek z build/unit): każdy wypisuje swoje FAIL-e, kod 0 = ok.
for u in $UNIT; do
    skip "unit/${u##*/}" && continue
    if r=$(run "$u" 2>&1); then pass=$((pass+1)); else code=$?; fail=$((fail+1)); echo "FAIL: unit/$(basename "$u") (exit code $code)"; echo "$r"; fi
done

if [ -z "$BIN" ]; then
    echo "Brak binarki testowej (nie ma jeszcze hosta platform/pc z main) - 0 testow."
else
    # Programy z tests/*.cs, które mają plik tests/expected/<nazwa>.txt; argumenty z tests/opcje.txt, rt_* = tylko stderr.
    for f in tests/*.cs; do
        [ -f "$f" ] || continue
        n=${f##*/}; n=${n%.cs}
        skip "$n" && continue
        [ -f "tests/expected/$n.txt" ] || continue
        args=$(opts "$n")
        in=/dev/null; [ -f "tests/input/$n.txt" ] && in="tests/input/$n.txt"   # odpowiedzi dla Console.ReadLine
        case $n in
            rt_*) check "$n" "$(run "$BIN" "$f" $args <"$in" 2>&1 >/dev/null)" "tests/expected/$n.txt" ;;   # błąd wykonania: tylko stderr
            *)    check "$n" "$(run "$BIN" "$f" $args <"$in" 2>&1)" "tests/expected/$n.txt" ;;
        esac
    done
    # Projekty: tests/projects/<nazwa>/ (folder = wszystkie jego .cs + biblioteki z uses.txt / 'using X;') z plikiem
    # tests/expected/<nazwa>.txt; stdout i stderr razem. Foldery bez expected to biblioteki używane przez projekty.
    for d in tests/projects/*/; do
        n=${d%/}; n=${n##*/}
        skip "$n" && continue
        [ -f "tests/expected/$n.txt" ] || continue
        args=$(opts "$n")
        check "$n" "$(run "$BIN" "tests/projects/$n" $args </dev/null 2>&1)" "tests/expected/$n.txt"
    done
    # Podpowiedzi edytora (codeindex): tests/ci/<nazwa>/ to projekt ze znacznikami /*?*/; --ci wypisuje, co edytor
    # podpowie w każdym znaczniku (typ przed kropką i pierwsze 8 nazw) = tests/expected/<nazwa>.txt
    for d in tests/ci/*/; do
        n=${d%/}; n=${n##*/}
        skip "$n" && continue
        check "$n" "$(run "$BIN" --ci "tests/ci/$n" 2>&1)" "tests/expected/$n.txt"
    done
    # Przykładowe projekty wbudowane w aplikację (sdk/examples/<nazwa>/): muszą się kompilować
    for d in sdk/examples/*/; do
        [ -d "$d" ] || continue
        n=${d%/}; n=${n##*/}
        skip "example/$n" && continue
        [ "$n" = lib ] && continue          # lib/<Nazwa> = biblioteki przykładów (using IsoMapa;), sprawdzane przez nie
        if r=$(run "$BIN" "$d" --check 2>&1); then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: example/$n: $r"; fi
    done
    # Przykłady z oczekiwanym wynikiem tests/expected/example_<nazwa>.txt: uruchomione w kopii (build/examples/,
    # bo zapisują pliki obok siebie); PNG, które zapisały, porównane z tests/expected/example_<nazwa>_*.png
    rm -rf build/examples; mkdir -p build/examples
    for d in sdk/examples/*/; do
        n=${d%/}; n=${n##*/}
        skip "example_$n" && continue
        [ -f "tests/expected/example_$n.txt" ] || continue
        cp -r "$d" build/examples/
        check "example_$n" "$(run "$BIN" "build/examples/$n" </dev/null 2>&1)" "tests/expected/example_$n.txt"
        for p in tests/expected/example_"$n"_*.png; do
            [ -f "$p" ] || continue
            if cmp -s "$p" "build/examples/$n/${p#tests/expected/example_${n}_}"; then pass=$((pass+1))
            else fail=$((fail+1)); echo "FAIL: example_$n: ${p#tests/expected/example_${n}_} differs from $p"; fi
        done
    done
    # Printer AST: program wydrukowany przez --print działa tak samo jak oryginał (print/<nazwa>; bez rt_*,
    # bo ich komunikaty mają numery linii, które po wydruku są inne)
    rm -rf build/print; mkdir -p build/print
    [ -d tests/assets ] && cp -r tests/assets build/print/    # obrazki testów (Gfx.LoadImage szuka obok programu)
    for f in tests/*.cs; do
        n=${f##*/}; n=${n%.cs}
        skip "print/$n" && continue
        [ -f "tests/expected/$n.txt" ] || continue
        case $n in rt_*) continue ;; esac
        args=$(opts "$n")
        run "$BIN" --print "$f" > "build/print/$n.cs" 2>&1
        in=/dev/null; [ -f "tests/input/$n.txt" ] && in="tests/input/$n.txt"
        check "print/$n" "$(run "$BIN" "build/print/$n.cs" $args <"$in" 2>&1)" "tests/expected/$n.txt"
    done
    # Terminal: tests/repl.txt podane na stdin hosta --repl (echo wejścia po "> ", wyniki, błędy, #complete)
    skip repl || check repl "$(run "$BIN" --repl < tests/repl.txt 2>&1)" tests/expected/repl.txt
    # Przykłady z dokumentacji (sdk/docs/*.md): blok ```cs = cały program; po nim ```wynik = oczekiwane wyjście.
    # Przykład bez bloku wynik musi się przynajmniej skompilować. Blok ```wejscie (między cs a wynik) = linie wpisane
    # przez użytkownika dla Console.ReadLine; host z --echo wypisuje je w wyniku jak konsola.
    rm -rf build/doc; mkdir -p build/doc
    for md in sdk/docs/[0-9]*.md; do
        [ -f "$md" ] || continue
        awk -v out="build/doc/$(basename "$md" .md)" '
            /^```cs[[:space:]]*$/    { n++; f = out "_" n ".cs";  printf "" > f; inb = 1; next }
            /^```wejscie[[:space:]]*$/ { f = out "_" n ".in"; printf "" > f; inb = 1; next }
            /^```wynik[[:space:]]*$/ { f = out "_" n ".txt"; printf "" > f; inb = 1; next }
            /^```/ && inb            { inb = 0; close(f); next }
            inb                      { sub(/$/, ""); print > f }' "$md"
    done
    for f in build/doc/*.cs; do
        [ -f "$f" ] || continue
        n=${f%.cs}; b=doc/${n##*/}
        skip "$b" && continue
        if [ -f "$n.in" ]; then check "$b" "$(run "$BIN" "$f" --echo <"$n.in" 2>&1)" "$n.txt"
        elif [ -f "$n.txt" ]; then check "$b" "$(run "$BIN" "$f" </dev/null 2>&1)" "$n.txt"
        elif r=$(run "$BIN" "$f" --check 2>&1); then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: $b: $r"; fi
    done
    # Błędy kompilacji: tests/errors/<nazwa>.cs -> komunikat na stderr = tests/errors/<nazwa>.expected
    for f in tests/errors/*.cs; do
        [ -f "$f" ] || continue
        n=${f##*/}; n=${n%.cs}
        skip "error/$n" && continue
        check "error/$n" "$(run "$BIN" "$f" 2>&1 >/dev/null)" "tests/errors/$n.expected"
    done
fi

echo "passed: $pass, failed: $fail, waiting: $wait"
[ $fail -eq 0 ]
