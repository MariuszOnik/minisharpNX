# Dev log MiniSharp2

Co sesję 1–3 zdania: co zrobione, co postanowione, na co uważać. Najnowsze na dole. Stan prac i kolejne kroki: [PLAN.md](../PLAN.md).

- 2026-11-12: decyzja użytkownika – MiniSharp ma być podstawą niezależną od gier; nowe repo z czystą historią,
  przenoszenie z przeglądem, tylko 3DS (PC do testów). Zrobiony przegląd starego kodu i szkic architektury.
- 2026-11-12: web jednak zostaje (rdzeń w C → wasm, różni się tylko platforma); zasada: logika edytora tylko w C.
- 2026-11-13: edytor grafu B („Bolt jak w Unity”). Historia języka przejrzana: proponowana baza `931ad08` (`jezyk-v4`).
- 2026-11-13: terminal zostaje, `printer.c` zostaje (graf → AST → kod, „Formatuj kod”). Repo przeniesione do
  `E:\MiniSharp2` (nowa nazwa folderu na prośbę użytkownika), dodany `CLAUDE.md` dla nowych sesji.
- 2026-11-13: baza przenoszenia potwierdzona: `931ad08`. Różnica do `toee-3d` w rdzeniu języka jest mała
  (compiler +158, parser +87, vm +80 linii, 4 commity); większość późniejszych zmian to gry (`gfx3d.c`, `natives.c`).
- 2026-11-13: repo na GitHubie (`minisharp2`), każdy commit wypychany. Workflow `build.yml`: testy PC, 3DS, APK
  (Android dochodzi jako platforma: web w WebView); joby pomijają części, których jeszcze nie ma.
- 2026-11-13: architektura zatwierdzona; doszedł folder `graph/` (fgraph/json poza `app/` i `lang/`). Etap 0 zamknięty.
- 2026-11-13: szkielet repo: `Makefile` (`make test` buduje `build/minisharp` z `lang/ lib/ graph/ platform/pc`, TMP w `build/tmp`),
  `tests/run_tests.sh` (testy `tests/*.cs` + `expected/`, `errors/`), `tools/test.ps1` (log w `build/test.log`).
  `platform/3ds` i `platform/web` celowo jeszcze nie istnieją – ich foldery włączają buildy w Actions.
- 2026-11-13: `lang/`: `ast.h`, `parser.c`, `vm.c`, `disasm.c` z `931ad08`. `ms.h` = publiczne API (wartości, obiekty, `NativeDef`,
  nieprzezroczyste `Program`/`VM`, akcesory `ms_entry`, `ms_vm_error`, `ms_vm_fail`…), `vm.h` = wnętrze (bajtkod, `Program`, `VM`).
  `vm.c` nie zna już platformy: reset grafiki/Iso/FPS przez hooki `ms_on_vm_new`, zegar `ms_set_clock`; `ms_natives` to na razie
  pusty wskaźnik (wypełni `ms_register`). Parser sprawdzony lokalnie: 158 plików `.cs` starego repo OK, 18 błędów = `.expected`.
  Uwaga: testy `.cs` potrzebują `main` – do kroku „testy języka” trzeba minimalnego hosta PC (Console), nie czekać na etap 3.
- 2026-11-13: `compiler.c` z `931ad08` + przestrzenie nazw (`a350c5e`, też w `parser.c`/`ast.h`), podzielony na `compiler.h`,
  `comp_types.c`, `comp_expr.c`, `comp_call.c`, `comp_lambda.c`, `comp_stmt.c`, `compiler.c` (ogólne nazwy przemianowane:
  `op`→`emit_op`, `expr`→`compile_expr`, `call`→`compile_call`…). Sprawdzone: bajtkod i komunikaty błędów 213 programów
  (testy, przykłady, 13 projektów z `a350c5e`) identyczne przed i po podziale. Odłożone do swoich funkcji wbudowanych:
  `T_INTARR` (`File`, `ff4efc5`), `T_FLTARR` (Gfx3D) i `ms_require_entry` (API osadzania `6ab15e9`). Testy przestrzeni nazw
  (`namespaces.cs`, `project_ns`, `errors/ns_*`) brać z `a350c5e`, nie z `931ad08`.
- 2026-11-13: `lang/register.c`: `ms_register`/`ms_register_consts` (+ makra `MS_REGISTER(tabela)`) dopisują tabele do jednej
  rosnącej listy (kolejność = indeksy w bajtkodzie i kolejność przeciążeń; ta sama tabela drugi raz nic nie robi; wpis bez funkcji
  odrzucany), `ms_native_count`/`ms_native_at` dla Help i katalogu węzłów grafu. Doszły testy jednostkowe w C (`tests/unit/*.c`,
  linkowane bez hosta): `test_register.c` kompiluje i uruchamia program na zarejestrowanych tabelach.
- 2026-11-13: testy języka przeniesione: 32 programy `tests/*.cs` + 111 błędów `errors/` z `931ad08`, przestrzenie nazw z `a350c5e`.
  Minimalny host `platform/pc/main_pc.c` (plik `.cs`, `--frames`, zegar 60 kl./s) i `lib/console.c` (Console; wyjście ustawia
  host przez `lib_set_output`, `lib_register_all`). Wynik: 132 przechodzi, 13 czeka (`tests/czeka.txt`: Math, string… – etap 2;
  App, Gfx – etap 3); argumenty testów w `tests/opcje.txt`.
- 2026-11-13: `lib/`: `math.c` (Math, Mathf), `random.c`, `strings.c`, `convert.c` (int/float/char), każdy swoją tabelą;
  wspólne pomocnicze w `lib/libvalue.h`. W `ms.h` doszło `ms_vm_push_root`/`ms_vm_pop_root` (zamiast `vm->stack` w `Split`).
  Poprawki przenośności: `Mathf.FloorToInt` itp. nasycają jak `(int)` w VM (zwykłe rzutowanie C daje inny wynik na x86 i ARM),
  `int.Parse` przez `strtoll` z błędem poza zakresem (`long` ma 32 bity na 3DS, 64 na Switch). Testy: 141 ok, 6 czeka (etap 3).
- 2026-11-13: poprawione ostrzeżenie gcc w `compiler.c` (rozmiar `calloc` z `int`). Dziennik przeniesiony z PLAN.md tutaj.
  Ruszyła dokumentacja języka `sdk/docs/` (format w `sdk/docs/README.md`, rozdział 1 „Pierwszy program”); przykłady
  z dokumentacji sprawdza `make test` (`doc/*`).
- 2026-11-13: `lang/project.c` z `toee-3d` (`uses.txt` + `using X;` → `../x/lib` lub `../lib/X`, pliki rozdzielone bajtem 0x1C,
  błędy mapowane na „Plik.cs line N”); host PC przyjmuje folder. 12 testów projektów w `tests/projects/` (162 ok z przykładami dokumentacji, 6 czeka);
  `project_ns` przepisany bez ToEE. Dokumentacja: rozdział 2 „Zmienne i typy”. W planie etapu 4 zakładka „Opcje” edytora.
- 2026-11-13: rdzeń bez pętli gry: kompilator zna tylko `Main`; `Update`/`Draw` rejestruje host (`ms_register_hook`, `ms_hook`),
  on też zgłasza brak punktu wejścia; dokładana na sztywno klasa `Node` zastąpiona ogólnym `ms_register_source`.
  Test `tests/unit/test_hooks.c`; 163 ok. W planie kolejność: modyfikatory dostępu → `repl.c` → `printer.c` → `codeindex.c`.
- 2026-11-13: dokumentacja: rozdział 3 „Rachunki” (6 przykładów sprawdzanych przez `make test`; 169 ok).
- 2026-11-13: modyfikatory dostępu (wersja łagodna): `protected`/`internal` mają własne tokeny, AST pamięta `access`
  (też `private set;` i `static class`); kompilator sprawdza je przy użyciu pola, właściwości, metody, delegata i konstruktora
  (`can_access`/`check_access`, przeciążenia tylko spośród dostępnych). Bez słówka – dostęp wszędzie jak dotąd. Test `access.cs`
  + 24 testy błędów; dokumentacja: rozdział 4 „Warunki: if i else”, uwaga o `public` w rozdziale 1 (202 ok).
- 2026-11-13: `lang/repl.c` (terminal) z `931ad08`, bez nagłówka platformy; nowe wejście w kilku liniach (`repl_incomplete`),
  host PC `--repl`, test `repl` (bez `Gfx`). Dokumentacja: rozdział 5 „Pętle”. Wyszły braki: przecinek w `for`, `char` jako bajt
  (polskie litery w `foreach`). W planie etapu 3 wygląd terminala (fosfor, scanlines, klawiatura rysowana kodem). 211 ok.
- 2026-11-13: pierwszy build na 3DS (wcześniej niż w planie): `platform/3ds` z konsolą tekstową libctru, `make 3ds`
  (wspólne warstwy `lang lib graph` kompilują się pod devkitARM bez zmian), tryb testów z wynikami na karcie
  i porównanie na PC (`tools/3ds_tests.sh`). Azahar: 177 ok, 6 czeka; build wysłany na konsolę jako
  `/3ds/MiniSharp-20261113-1610.3dsx`. Dokumentacja: „Uruchamianie na 3DS” w rozdziale 1.
- 2026-11-13: testy na prawdziwej konsoli (`tools/3ds_tests.sh fetch` przez FTP): 177 ok, 6 czeka – ułamki i stos bez
  różnic względem PC.
- 2026-11-13: `repl.c`/`repl.h` przeniesione z `lang/` do `app/` – terminal to narzędzie na języku, nie rdzeń.
  `app` dopisane do `SRCDIRS` (PC) i `SOURCES` (3DS); testy PC 211 ok, build 3DS przechodzi.
- 2026-11-13: `tools/3ds_send.sh tests` wysyła tylko nowe i zmienione testy (sumy md5 w `build/3ds_sent.md5`),
  `tests all` – wszystko od nowa. Wcześniej za każdym razem szło 206 plików.
- 2026-11-13: `printer.c` w `lang/` (AST → kod, `ms_format`, host `--print`) z dostępem, `static class`, `const`/`readonly`
  i `namespace`; test jednostkowy przepuszcza przez wydruk 202 pliki, a `print/*` sprawdza, że wydrukowany program
  działa tak samo. Pułapka MinGW: `return ms_parse(...)` jako wywołanie ogonowe zabiera ramkę `setjmp` i `longjmp`
  kończy się `0xC0000028`. Rozdział 6 „Metody”.
- 2026-11-13: Skrócony inicjalizator tablicy `int[] t = { 1, 2 };` dla zmiennej, pola i właściwości (parser → `new int[] { … }`,
  printer zachowuje krótki zapis); `var t = { … }` i `{ … }` dla nie-tablicy to czytelne błędy. Rozdział 6: przykład
  tablicy przekazanej do metody.
- 2026-11-13: Brak `return` na jakiejś drodze metody, `get` albo lambdy z wynikiem to teraz błąd kompilacji (jak CS0161
  w C#): analiza osiągalności końca instrukcji w `comp_stmt.c`, stałymi warunkami są tylko literały `true`/`false`.
  `OP_NORET` w VM zostaje jako zabezpieczenie. Rozdział 6: opis, które drogi kompilator sprawdza.
- 2026-11-13: Parametry z wartością domyślną (`int b = 10`): wartość musi być stałą (także `const` i człon enuma), jest
  zamieniana na literał przy rejestracji metod, więc wołający kompiluje ją bez zależności od swoich zmiennych. Działa
  w metodach, konstruktorach i `base(...)`; printer drukuje `= wartość`. Rozdział 6: sekcja „Parametr z wartością domyślną”.
- 2026-11-13: `ref` i `out` we własnych metodach: zmienna przekazana tak żyje w komórce (ten sam mechanizm co zmienne
  z lambd), więc `ref` działa też razem z lambdami i przy przekazaniu parametru dalej. `out` musi dostać wartość na każdej
  drodze (prosta analiza jak CS0177). `int.TryParse` / `float.TryParse` bez zmian w VM: dwie ukryte funkcje natywne.
  Rozdział 6: sekcja „ref i out”.
- 2026-11-13: `codeindex.c` w `lang/` (podpowiedzi edytora po kropce, typ nazwy z deklaracji, dziedziczenie, przestrzenie
  nazw) z testami `tests/ci/*` przez host `--ci`. Nowość: nie podpowiada `private`/`protected` spoza klasy (`ci_access`).
  Ustalona szybsza ścieżka do pisania na konsoli: własna klawiatura + terminal, potem edytor, na przemian z rdzeniem.
- 2026-11-13: `app/ui.h` – rysowanie i wejście aplikacji przez tabelę funkcji platformy (`UiBackend`), pierwsza
  implementacja `platform/3ds/ui_3ds.c` na citro2d. Klawiatura dotykowa przeniesiona do `app/keyboard.c` bez libctru,
  ze skalowalnym obszarem i testem na PC (`test_keyboard`); na 3DS Y w menu otwiera test klawiatury. Rozdział 7 „Tablice”
  (przy nim wyszły dwa braki względem C#: przypisanie do zmiennej `foreach`, `int[,]`).
- 2026-11-13: Przycisk Stop: `ms_set_interrupt(check)` – VM pyta hosta co ~65 tys. skoków wstecz (to samo miejsce, co
  limit czasu terminala). 3DS: przytrzymane START+SELECT (funkcja sama woła `hidScanInput`, bo w `Main` z `while (true)`
  nikt inny nie czyta przycisków), PC: Ctrl+C. Rozdział 5: opis Stop przy nieskończonej pętli.
- 2026-11-13: Terminal w `app/terminal.c` na `ui.h` (bez libctru): logika linii, historii, podpowiedzi i przewijanego
  wyjścia testowana na PC (`test_terminal`, też układ na jeden ekran). Na 3DS Y w menu otwiera terminal; host z przyciskiem
  Stop wyłącza limit 5 s (`repl_set_time_limit`). Rozdział 1: sekcja „Terminal na 3DS”.
- 2026-11-13: Usługa języka `lang/service.c`: kolory linii, podpowiedzi w miejscu kursora i sygnatura wywołania
  z numerem argumentu – wszystko na tekście (`codeindex` + tabele wbudowanych), więc działa na kodzie z błędami.
  Uzupełnianie słów terminala przeniesione z `app/repl.c` do usługi: jedna logika dla terminala i edytora.
- 2026-11-13: Bufor tekstu edytora `app/textbuf.c` (bez rysowania i bez wiedzy o języku): kursor po znakach UTF-8,
  zaznaczanie, automatyczne wcięcia, cofanie/ponawianie (pisanie i kasowanie z rzędu = jeden krok), znacznik
  „zmieniony” zgodny z cofaniem do zapisanego stanu. Test `test_textbuf`.
- 2026-11-13: Edytor kodu `app/editor.c` na `ui.h`: tekst w `textbuf`, kolory, podpowiedzi i sygnatury z usługi języka,
  uruchamianie przez funkcję hosta i skok do linii błędu. Na 3DS przycisk B w menu. Testy z konsoli po poprzednich
  zmianach: 207 ok, 0 błędów. Rozdział 1: sekcja „Edytor na 3DS”.
- 2026-11-13: Przypisanie do zmiennej pętli `foreach` (`=`, `+=`, `++`, `ref`/`out`, też w lambdzie i dla słownika) to
  teraz błąd kompilacji jak CS1656 w C#. Rozdział 7 pokazuje komunikat.
- 2026-11-13: Przecinek w `for` (`for (i = 0, j = 5; i < j; i++, j--)`): nowy węzeł `E_SEQ` tylko w pierwszej
  i ostatniej części, kompilowany jak kolejne instrukcje; inne funkcje przechodzące po drzewie nie wymagały zmian.
  Test `forcomma`, rozdział 5: dopisek „Dla zaawansowanych”.
- 2026-11-13: Rozdział 8 „Napisy” – 6 sprawdzanych przykładów (sklejanie, `$"..."`, znaki, metody, `Split` z `int.Parse`).
- 2026-11-13: `char` to punkt kodowy Unicode (decyzja użytkownika): napisy zostają w UTF-8, a `Length`, `s[i]`,
  `Substring`, `IndexOf` liczą znaki jak C#; liczba znaków liczona raz, przy pierwszej potrzebie, a pętla po `s[i]`
  korzysta z zapamiętanej pozycji. Wielkie/małe litery i `char.IsLetter` także dla polskich liter, greki i cyrylicy.
  Przy okazji wyszła awaria przy wielu kompilacjach z błędem w jednym procesie – zapisana w „Do decyzji” do naprawy.
- 2026-11-13: Naprawiona losowa awaria (0xC0000005) przy błędzie kompilacji na 64-bitowym Windows: `setjmp` z MinGW
  zapamiętuje ramkę dla rozwijania stosu SEH i `longjmp` czasem się na tym wywracał (ok. 3% procesów, zależnie od
  układu pamięci – stąd niestabilny `test_hooks`). `lang/msjmp.h` włącza zwykły skok (`__USE_MINGW_SETJMP_NON_SEH`).
  Sprawdzone: 0 awarii na 200 procesów po 200 kompilacji z błędem i na 150 przebiegów `test_hooks`. 3DS i Linux bez zmian.
- 2026-11-13: Tablice prostokątne `T[,]` (decyzja użytkownika): elementy wiersz po wierszu w zwykłym `ObjArray`
  z liczbą wierszy i kolumn, a `t[i, j]` kompiluje się do `IDX2` (oba indeksy sprawdzone osobno) i zwykłego
  `GETELEM`/`SETELEM` – przypisania, `+=`, `++`, `Length` i `foreach` działają bez osobnego kodu. Rozdział 7: plansza
  jako `char[,]`, tablica tablic jako dopisek.
- 2026-11-13: Lista programów i projektów przed edytorem (`app/files.c`, test `test_files`): w folderze głównym
  projekty (foldery z `.cs`) i pojedyncze programy, w projekcie jego `.cs` i `uses.txt`; nowy plik i nowy projekt z nazwą
  wpisaną na klawiaturze (plik dostaje klasę z `Main` albo pustą klasę w projekcie). Na 3DS B w menu → lista → edytor,
  START w edytorze wraca do listy, a Run pliku z projektu uruchamia cały folder.
- 2026-11-13: `Console.ReadLine()` przez wstrzymanie VM: funkcja wbudowana prosi o linię, `vm_call` wraca z
  `MS_WAIT_INPUT` ze stosem i ramkami nietkniętymi, a `vm_resume_input` kładzie odpowiedź na stos i jedzie dalej – bez
  blokowania, więc nada się też do wasm. Nie wolno tego w wywołaniach zagnieżdżonych (lambda w `Sort`, `ToString`,
  korutyna) – czytelny błąd. PC czyta stdin, terminal bierze odpowiedź z następnej linii, rozdział 9 z blokiem `wejscie`.
- 2026-11-13: Rozdział 10 „Klasy i obiekty” – 8 sprawdzanych przykładów (pola, konstruktor, `this`, lista obiektów,
  dwie zmienne na jeden obiekt, `static`, właściwości, `private` z dokładnym komunikatem błędu).
- 2026-11-14: Rozdział 11 „Dziedziczenie” – 10 sprawdzanych przykładów (klasa bazowa, `base(...)`, `virtual`/`override`,
  lista potworów, `base.Metoda()`, `ToString`, `protected`, `abstract`, `is`/`as`, interfejsy). Sesja z telefonu,
  praca w chmurze na Linuksie; ostrzeżenie z `compiler.c:330` już nie występuje w gcc na Linuksie.
- 2026-11-14: Edytor zna cały projekt: `ed_set_project` wczytuje pozostałe pliki folderu (i bibliotek z `uses.txt`)
  do usługi języka, więc `s.` podpowiada metody klasy z innego pliku, a sygnatura wywołania też ją zna. Edytowany
  plik dalej idzie z bufora (tekst 0), inne z karty – karty plików przyjdą osobno.
- 2026-11-14: Usuwanie na liście plików: SELECT pyta („SELECT again: delete …”), drugi SELECT na tej samej pozycji
  usuwa, każdy inny przycisk lub zmiana wyboru odwołuje. Projekt (folder) znika tylko pusty, więc jedno złe naciśnięcie
  nie skasuje całej pracy.
- 2026-11-14: Rozdział 12 „List i Dictionary” (11 przykładów) i przy okazji `string.Join`: kompilator zamienia go na
  pętlę z ukrytymi zmiennymi, więc każdy element zamienia się w tekst tak jak w `"" + x` (także przez `ToString`
  obiektu), bez nowej instrukcji VM. Wyszło, że usuwanie z listy w `foreach` nie daje błędu jak w C# – w „Braki”.
- 2026-11-14: Zaznaczanie i schowek w edytorze: X przełącza tryb zaznaczania, w którym D-pad zaznacza, a pasek
  narzędzi zmienia się w Copy / Cut / Paste / All. Schowek jest wspólny dla plików, więc można przenieść kod między
  plikami projektu.
- 2026-11-14: Rozdział 13 „Lambdy” – 8 sprawdzanych przykładów: od `x => x * 2` przez `Find`/`RemoveAll`/`Sort`
  na listach po licznik pamiętający zmienną i zdarzenia z `+=`/`-=`. Wszystko działało bez zmian w języku.
- 2026-11-14: Rozdział 14 „enum i struct” – 7 przykładów; najważniejsze porównanie: struktura kopiowana przy
  przypisaniu obok klasy dzielonej przez dwie zmienne.
- 2026-11-14: Lista plików ma czwarty przycisk „Delete” dla rysika – działa jak SELECT: pierwsze dotknięcie pyta
  („Delete?” na czerwono), drugie usuwa.
- 2026-11-14: Help na konsoli: `app/help.c` czyta rozdziały `sdk/docs` w tym samym małym Markdownie, zawija akapity
  do szerokości ekranu, pokazuje kod i wynik na ciemnym tle, a dopiski „Dla zaawansowanych” z paskiem. Rozdziały jadą
  w `.3dsx` jako romfs, więc Help działa bez kopiowania plików na kartę (R w menu).
- 2026-11-14: Help łączy rozdziały z karty i wbudowane (pytanie użytkownika): wcześniej jeden rozdział na karcie
  chował wszystkie wbudowane. Teraz plik z karty zastępuje wbudowany o tej samej nazwie, a nowe pliki się dokładają.
- 2026-11-14: Zmiana listy w jej własnym `foreach` daje błąd jak w C#: lista ma licznik zmian, pętla zapamiętuje go
  na starcie i porównuje przed każdym krokiem (jedno porównanie na obrót). Wyjście z pętli zaraz po zmianie (`break`)
  i pętla po kopii dalej działają. Rozdział 12 opisuje błąd i trzy wyjścia z sytuacji.
- 2026-11-14: Help otwiera się też z edytora – piąty przycisk na pasku narzędzi; edytor nie zna Help, woła tylko
  `EditorHost.help`, a host 3DS uruchamia tę samą pętlę Help co z menu, bez przełączania ekranów.
- 2026-11-14: Rozdział 15 „Przestrzenie nazw” (5 przykładów). Przy okazji: ostrzeżenie gcc ARM w `compiler.c` (kopiowanie
  nazw hooków) usunięte – build 3DS jest bez ostrzeżeń; wyszło też, że alias `using G = Gra;` jest po cichu pomijany.
- 2026-11-14: Aliasy `using G = Gra;` (wcześniej po cichu pomijane): alias zastępuje pierwszy człon nazwy przy szukaniu
  klasy, więc działa w typach, `new`, wywołaniach statycznych i enumach bez osobnego kodu w każdym miejscu.
- 2026-11-14: Karty w edytorze: wszystkie pliki projektu są otwarte naraz (L + X / L + Y), podpowiedzi widzą
  niezapisane zmiany w innych kartach, Run zapisuje wszystko, a błąd kompilacji w innym pliku przełącza na jego kartę
  i linię. Pasek tytułu pokazuje karty z gwiazdką przy zmienionych.
- 2026-11-14: Przycisk „Copy” w Help: przykład widoczny na ekranie trafia do schowka edytora, więc można go wkleić
  (X, Paste) i od razu uruchomić. Help nie zna edytora – dostaje tylko funkcję kopiowania od hosta.
- 2026-11-14: `foreach` po słowniku: błąd tylko przy dodaniu nowego klucza – sprawdzone w źródłach .NET, że od
  .NET Core 3.0 `Remove`, `Clear` i nadpisanie wartości w trakcie pętli są dozwolone, więc u nas też.
- 2026-11-14: Siatka znaków pod `Console` (`lib/textgrid.c`): sama logika, bez rysowania – platforma czyta komórki.
  Pełny wiersz zawija się dopiero przy następnym znaku, więc 50 znaków i `\n` na ekranie 50×30 to jedna linia, nie dwie.
- 2026-11-14: `Console.Clear`, `SetCursorPosition`, `ResetColor` na siatce znaków; host PC dostał `--grid 20x6`, który na
  końcu wypisuje zawartość siatki – tak testujemy programy rysujące tekstem (ramki, plansze roguelike'a).
- 2026-11-14: Kolory konsoli jak w C# (`Console.ForegroundColor = ConsoleColor.Red`). Zamiast dokładać do kompilatora
  „właściwości funkcji wbudowanych”, klasa ze źródła o nazwie wbudowanej klasy ją rozszerza – właściwości i enum są
  napisane w MiniSharpie, a błąd w nich wskazuje linię użytkownika, nie linię ukrytego źródła.
- 2026-11-14: Program uruchomiony na 3DS (A w menu, Run w edytorze) pisze do siatki `Console` na górnym ekranie,
  z kolorami, a `Console.ReadLine` wreszcie działa poza terminalem: pole i klawiatura na dolnym ekranie. Ekran odświeża
  się co 50 ms podczas pisania i co klatkę w pętli `Update`; konsola tekstowa libctru zostaje tylko dla testów (X).
- 2026-11-14: Buildy z Actions da się rozróżnić: plik w wydaniu nazywa się `MiniSharp-<nr przebiegu>.3dsx`, a ten sam
  numer widać w Homebrew Launcherze i w menu.
- 2026-11-14: Etap 3, grafika 2D: API `Gfx`/`Input`/`Time`/`App` napisane raz w `lib/gfx.c`, platforma daje tylko kilka
  funkcji rysujących. Host PC rysuje w pamięci i umie „nacisnąć” przyciski w wybranych klatkach, więc gry da się
  testować w CI po skrócie obrazu. Pięć testów czekających od początku na Gfx/Input/App wreszcie przechodzi.
- 2026-11-14: Obrazki: `Gfx.LoadImage` + `Image`/`ImagePart`/`ImageRot` z odbiciem, skalą i przezroczystością; PNG dekoduje
  `stb_image`. Na 3DS tekstury układam ręcznie w kafelki 8×8 (porządek Mortona, wiersze od dołu) – do sprawdzenia na
  konsoli. Przy okazji wyszło, że program z samym `Draw()` nie dostawał klatek, a test grafiki porównywał czarny ekran.
- 2026-11-14: Rozdział 16 „Pierwsza gra”. Sprawdzając grę z rozdziału zrzutem ekranu z hosta PC wyszło, że po
  `Gfx.Screen(Screen.Bottom)` następna klatka rysowała dalej na dolnym ekranie – teraz każda klatka zaczyna od górnego.
- 2026-11-14: Rozdział 17 „Obrazki i sprite'y”; gra z monetami z rozdziału sprawdzona na hoście PC z wygenerowanymi
  obrazkami (zrzut ekranu: kręcące się monety, odbity gracz, licznik).
- 2026-11-14: Dwie gry przykładowe (Gwiazdki, Monety) w aplikacji – kopiują się na kartę przy pierwszym starcie, więc
  grafikę i obrazki można sprawdzić na konsoli od razu: B w menu, folder projektu, Run.
- 2026-11-14: Ekrany logiczne (`Gfx.Layout`) i stałe tempo gry: `Update` 60 razy na sekundę na każdym urządzeniu,
  `Draw` co odświeżenie albo świadomie rzadziej (`Gfx.FrameRate(30)`). Rytm klatek przyciąga się do vsync, żeby
  drgania zegara nie dawały na przemian 0 i 2 kroków.
- 2026-11-14: Edytor: wielkość kodu 9–24 px (A-/A+, L + A / L + B) i schematy kolorów z plików `themes/*.txt` (Col
  przełącza; trzy wbudowane). Ustawienia zostają w `editor.txt`. Nowy rozdział 18 opisuje aplikację i format schematu.
- 2026-11-14: `Time.Millis()` to teraz prawdziwy czas (zegar urządzenia), także bez klatek – benchmark w `Main` na 3DS
  pokazywał same zera, bo liczył zegar gry. Aplikacja na 3DS ma własny folder `sdmc:/minisharp2` (stary przemianowany
  na `oldMinisharp`), a każde uruchomienie pisze osobny log `logs/<program>_<czas>.txt` z pamięcią przed / po.
- 2026-11-14: Graficzne menu (`app/menu.c`): kafelki na dotyk, ostatnie pliki z edytora, opis i linia stanu na górnym
  ekranie. Host 3DS nie przełącza już ekranów między konsolą tekstową a citro2d (poza testami X).
- 2026-11-14: Dwa błędy obrazków na konsoli: tekstura 3DS była wgrywana z odwróconymi wierszami (każdy obrazek do góry
  nogami), a ujemna skala (`Gfx.Image(img, x, y, -3)`) odbijała też w pionie. Teraz minus odbija tylko w poziomie,
  jak opisuje rozdział 17; test `gfx_image` ma nowy hash.
- 2026-11-14: Odbity obrazek przeskakiwał o swoją szerokość: biblioteka przesuwała go w prawo, a backendy i tak rysują
  ujemną szerokość od `x`. Teraz `x` to zawsze lewy brzeg, odbity czy nie (sprawdzone na pikselach z `--ppm`).
- 2026-11-14: Osobny plan silnika izometrycznego (PLAN-ISO.md): moduł iso na bazie unity-iso-tools i starego `iso.c`,
  scena z hierarchią, prefaby, skrypty `IsoBehaviour` z inspektorem, fizyka lite i edytor map w menu hosta. Do języka
  dojdzie refleksja (podzbiór `System.Reflection`); modele 3D i pełna fizyka odłożone.
- 2026-11-14: PLAN-ISO dopracowany: każda mapa to niezależna scena, obiekty z prefabu albo jednorazowe, flagi
  Statyczny/Ruchomy, Widoczny, Aktywny, lista skryptów w inspektorze. Tabela „co złe w Unity” (wg Hipple'a): typowane
  odwołania zamiast GetComponent, sygnały zamiast singletonów, stała kolejność Update, testy bez okna. Podłoga sortowana, w prototypie sprawdzimy scalanie kafelków.
- 2026-11-14: Refleksja po stronie C (PLAN-ISO I2a): kompilator zostawia w programie opis klas – pola z typami,
  konstruktor bez parametrów, metody – a host może z nazwy klasy zrobić obiekt, ustawić mu pola z kontrolą typu, zawołać
  jego `Update` i trzymać go poza stosem bez obawy o GC. Na tym stanie loader sceny i inspektor; test `test_reflect`.
- 2026-11-14: Moduły w C (PLAN-ISO I0): moduł rejestruje funkcje, stałe i klasy C# pod jedną nazwą, a program włącza go
  zdaniem `using Iso;`. Bez tego klas modułu nie ma, a kompilator podpowiada, czego brakuje. Folder `modules/` wchodzi do
  buildów PC i 3DS sam; na razie bez żadnego modułu – pierwszy będzie iso.
- 2026-11-14: Sortowanie izometryczne przeniesione do `modules/iso/iso_sort.c` – ten sam algorytm co w starym `iso.c`,
  ale stan w strukturze, więc edytor będzie mógł mieć mapę i podgląd prefabu naraz. Test na mieście 24×24 z ludzikami:
  kolejność zgodna z testem wszystkich par, a na klatkę sprawdza się ~970 par zamiast 242 tysięcy.
- 2026-11-16: Funkcje natywne mogą brać parametr `T_OBJECT` (w podpowiedziach „object”): skrypt podaje swój obiekt,
  tablicę albo listę, a host dostaje samą referencję, nie tekst z `ToString` jak przy `T_ANY`. Prośba z 3dsOpenworld
  (hooki NPC z dwoma obiektami); liczby nie pasują do `object`, test `test_object`.
- 2026-11-17: Rozdział 19 Help „Ściąga: grafika i przyciski” – wszystkie funkcje `Gfx`/`Input`/`Time`/`App` z `lib/gfx.c`
  w jednym miejscu (m.in. dotąd nieopisane `TextWidth`, `Lerp`, `TouchScreen`). Testy na konsoli: 253 ok, 6 różnic tylko
  w testach zależnych od ekranów i nagranych klawiszy PC.

## MiniSharpNX (Nintendo Switch)

- 2026-12-07: nowe repo `minisharpNx` z MiniSharp2 `50d20ec` (bez 3DS/web/Android); gcc z MSYS2, testy PC 449 ok.
  Host Switcha na konsoli libnx (`platform/switch`), `.nro` w yuzu EA: 253 testy języka zgodne z PC, 6 testów hosta
  pominiętych. Rekomendacja GUI: Dear ImGui (edytor kodu i węzłów gotowe), borealis odrzucony do edytora.- 2026-12-07: N1.1 przeciążanie operatorów: `public static T operator +(T a, T b)` (też `- * / % == != < > <= >= & | ^
  << >>`, jednoargumentowe `- ! ~`) jako statyczna metoda `"operator +"`; kandydaci z obu typów operandów, działa też
  `+=`, struktury kopiowane jak w zwykłym wywołaniu (bez kopii, gdy operator nie zmienia parametru). Reguły C#: pary
  `==`/`!=`, parametr własnego typu, `public static`. Testy PC 460 ok, yuzu 262 ok; rozdział 14 „Własne operatory”.
- 2026-12-07: Decyzja: backend grafiki SDL2 (`SDL_Renderer` + ImGui `sdlrenderer2`). Host Switcha: log sesji
  `sdmc:/minisharpnx/log.txt` dopisywany i od razu zapisywany (awaryjnie po crashu), przy starcie przez `nxlink -s`
  to samo idzie na żywo na PC (stderr; ekran zostaje) – `tools\nx_link.ps1`. Yuzu 262 ok.
- 2026-12-07: Pierwszy test na prawdziwej konsoli (FW 20.3.0, Atmosphère 1.9.3) przez FTP (`tools/nx_ftp.sh`): 262 ok,
  jak w yuzu. Start przez nxlink: połączenie z PC się nie udało, a host nie zamykał wtedy gniazd – przy wyjściu padł
  systemowy bsdsocket (2162-0002). Poprawka: `socketExit` zawsze, gdy nxlink nie połączył; log mówi o braku połączenia.
- 2026-12-07: Druga próba przez nxlink po poprawce: log na żywo na PC, aplikacja i konsola zamykają się czysto,
  wyniki z konsoli przez FTP 262 ok. `nx_ftp.sh push` wysyła tylko zmienione testy (2 s zamiast 50 s).
- 2026-12-07: N1.2 `Vector2`/`Vector3` jak w Unity: struktury napisane w MiniSharpie (`lib/vector.c`, `ms_register_source`),
  operatory, `magnitude normalized Normalize Set Dot Distance Lerp MoveTowards ClampMagnitude Angle Min Max Scale Reflect`
  (+ `Cross Project` w 3D, `SignedAngle Perpendicular` w 2D), `ToString` jak Unity `F2` (ukryta natywna `Mathf.__F2`).
  Podpowiedzi edytora widzą teraz klasy ze źródeł biblioteki (własna klasa projektu o tej samej nazwie je zasłania).
  Poprawka starego błędu: zmienne terminala (`var x`) zasłaniały pola `x` we wszystkich klasach, nie tylko w `Repl`.
  Testy PC 469 ok, yuzu 264 ok; rozdział 20 „Wektory”.
- 2026-12-07: Decyzja: pliki binarne (`byte`, `File`, `BinaryReader`, `GZipStream`) przesunięte przed generyki (N1.4),
  z przykładem czytnika sprajtów Fallout Tactics. Menu hosta Switcha: lista programów i projektów z `sdmc:/minisharpnx`
  (`app/files.c`, który teraz pomija też `lib/`), A uruchamia, Y odświeża; przy pierwszym starcie przykład `example/`
  i biblioteka `lib/Score` (`using Score;`). Testy PC 469 ok; w yuzu sprawdzone tworzenie przykładu.
- 2026-12-07: N1.3 wyjątki: `try`/`catch`/`finally`, `throw`, `throw;`, `catch ... when`, `throw` w `??`/`?:`/`=>`;
  klasy wyjątków w MiniSharpie (`lib/exception.c`), błędy VM i funkcji wbudowanych rzucane jako wyjątki (tabela
  komunikatów), przez Sort/ForEach/ToString/korutyny. VM: tablice handlerów w funkcjach (bez kosztu, gdy nic nie leci),
  `finally` jako podprogram (`OP_JIND`). Terminal czeka na `catch` po `try { }`. Testy PC 495 ok, yuzu 282 ok,
  wydajność bez zmian; rozdział 21 „Wyjątki”.
- 2026-12-07: N1.4a typ `byte` (w VM zwykły int; `(byte)` i `b += x`/`b++` zostawiają 8 bitów, arytmetyka daje `int`,
  literał 0..255 bez rzutowania, `byte.Parse/MaxValue/MinValue`) i zwarta tablica `byte[]` (nowy obiekt `O_BYTES`,
  1 bajt na element, do 64 MB). Rozdział 22 „Bajty i pliki” (na razie bajty).
- 2026-12-07: N1.4b `File` (Read/WriteAllBytes, Read/Write/AppendAllText, Read/WriteAllLines, Exists, Delete) i
  `Directory` (Exists, CreateDirectory, Delete) w `lib/file.c`; ścieżki względem folderu programu (`lib_set_dir`, wspólne
  z `Gfx.LoadImage`, teraz ustawiane też na Switchu); błędy jako `FileNotFoundException`/`DirectoryNotFoundException`/
  `IOException`. yuzu: Directory.Delete kasował pełny folder, więc pustość sprawdzamy sami.
- 2026-12-07: N1.4c strumienie (`lib/stream.c`, w MiniSharpie + kilka natywnych pomocników): Stream, MemoryStream,
  FileStream, BinaryReader/Writer, StreamReader/Writer, Encoding, `IDisposable`, `Array.Copy`; typy `sbyte/short/ushort`;
  instrukcja `using (...)` i `using var` (parser obniża do try/finally). Poprawka: sloty pól statycznych biblioteki idą
  przed polami programu – inaczej nowa zmienna terminala przesuwała je i gubiła wartości. Testy PC 517 ok, yuzu 292 ok;
  rozdział 22 o strumieniach i `using`.
- 2026-12-07: N1.4d – `GZipStream`, `ZLibStream`, `DeflateStream` (`lib/compress.c`): rozpakowanie przez zlib z stb_image,
  pakowanie własnym prostym koderem deflate (stałe kody Huffmana); wyjście sprawdzone Pythonem. Sprajty Fallout Tactics
  to zlib (`78 9C`), nie gzip – prawdziwy blok z gry rozpakowuje się identycznie. `MemoryStream.CanRead` po zamknięciu = false.
  Testy PC 520 ok, yuzu 293 ok.
- 2026-12-07: N1.4e – `Png.Save/Encode` (RGBA z alfą) i przykład `sdk/examples/SprajtyFT`: czytnik sprajtów Fallout
  Tactics w MiniSharpie (prawdziwy `MutantDog.spr` → 15 arkuszy PNG). Pułapka formatu: każda warstwa ma własną
  paletę, a kolor cienia (RLE rodzaj 3) jest z nagłówka obrazka tylko przy jego własnej palecie, inaczej kolor 0.
  `tools/nx_ftp.sh`: `md5sum` w Git Bashu daje `*ścieżka` – push nie wysyłał nowych testów; poprawione,
  plus `--disable-epsv`. Prawdziwa konsola: 293 ok. Testy PC 527, yuzu 295.
- 2026-12-07: N1.5a – własne klasy generyczne (`class Stos<T>`, `struct`, interfejsy, kilka parametrów, `where`
  czytane bez sprawdzania, `Stos<int>.Pole`, `default(T)` i samo `default`). Monomorfizacja jak w C#: `lang/comp_generic.c`
  przed `collect` zbiera każde użyte `Nazwa<argumenty>` (także wewnątrz instancji) i dokłada klasę „Stos<int>”, która
  dzieli AST z szablonem; `T` rozwiązuje `resolve_typenode` przez `CClass.targs` klasy w zasięgu. Edytor podpowiada
  składowe `Stos<int>` (bez podstawiania `T` w typach zwracanych). Testy PC 544 ok; rozdział 23.
- 2026-12-07: N1.5b – metody generyczne (`T Max<T>(T a, T b)`, `Zamien<T>(ref T a, ref T b)`, w klasach generycznych
  też), wnioskowanie typów z argumentów (tablice, `List`, `Dictionary`, `Func`, klasy generyczne; dwa typy → ten,
  do którego da się zamienić drugi) i z wyniku lambdy (`Mapuj(x => "#" + x)`), jawnie `Max<int>(...)`. Instancje
  odkrywane przy kompilacji wywołań, w kolejce po zwykłych metodach; `P->funcs` rośnie dynamicznie. Testy PC 561 ok,
  yuzu 317 ok; rozdział 23 „Metody generyczne”.
- 2026-12-07: N1.5c – ograniczenia `where T : class / struct / new() / unmanaged / notnull / Baza / IFoo / U`
  zapisane w AST (`TpCons`), sprawdzane dla każdej instancji klasy (po `collect`) i metody (kandydat w `gen_cands`
  odpada z komunikatem); `new T()` wymaga `new()` (dla `int` = 0, `List`/`Dictionary` = nowa kolekcja);
  `IComparable<T>`/`IEquatable<T>` w bibliotece, `CompareTo`/`Equals` dla `int`, `float`, `char`, `bool`, `string`,
  `string.Compare`. Printer wypisuje `where`. Testy PC 572 ok.
- 2026-12-07: N1.5d – `IEnumerable<T>` / `IEnumerator<T>` jako typy wbudowane (`T_SEQ`/`T_ITER`): lista, tablica,
  `byte[]`, napis i iterator (`yield return x` w metodzie zwracającej `IEnumerable<T>`) – leniwie, na istniejących
  korutynach (`Y_VALUE`, `ObjCoro.current`); każdy `foreach` kopiuje szablon iteratora (`OP_ITER IT_BEGIN`), listy
  i tablice przez nowy obiekt `ObjIter`. Własne kolekcje `: IEnumerable<T>` z `GetEnumerator()`, jawna implementacja
  `IEnumerable.GetEnumerator` pomijana, kowariancja `IEnumerable<Kot>` → `IEnumerable<Zwierze>`, `MoveNext/Current`,
  wnioskowanie `T` z `IEnumerable<T>`, rzutowanie `(List<int>)x`. Testy PC 582 ok.
- 2026-12-07: N1.6 – LINQ (`lib/linq.c`: klasa `Enumerable` w MiniSharpie, leniwe `Where/Select/OrderBy/Take/Skip/...`
  na iteratorach, `First/Any/Count/Sum/Min/Max/Average/Aggregate/ToList/ToArray/ToDictionary/MinBy/MaxBy`, `Range`,
  `Repeat`, `Empty`). Metody rozszerzające (`this` przy 1. parametrze, klasa `static`; własna metoda typu wygrywa),
  `new[] { ... }`, `string.Join` z `IEnumerable<T>`, grupy metod w wnioskowaniu typów; przeciążenia z lambdą wybierane
  po typie jej wyniku (`try_peek_lambda`: próbna kompilacja z `setjmp` i przywróceniem stanu). Testy PC 595 ok; rozdział 24.
- 2026-12-07: N1.7 – dopasowanie wzorców (`lang/comp_pattern.c`, węzeł `E_PAT`): typ z nazwą (`case Boss b`),
  stałe, `null`, relacyjne (`> 5`), `and/or/not`, `var x`, `_`, wzorce właściwości (`{ X: 0, Y: > 0 } p`, zagnieżdżone),
  `when`; `is` używa tych samych wzorców (`is null` nie woła przeciążonego `==`). Wyrażenie `x switch { ... => ... }`
  (wspólny typ ramion, `throw` w ramieniu, brak dopasowania = `InvalidOperationException`). `switch` jako instrukcja
  sprawdza sekcje po kolei, zmienne wzorca widać tylko w swojej sekcji, działa na każdym typie. Testy PC 606; rozdział 25.

- 2026-12-07 N1.8: prawdziwe 64-bitowe `double` i `long` (wartości `V_DOUBLE`/`V_LONG` w tej samej 16-bajtowej `Value`, opkody `OP_LOP`/`OP_DOP` z podoperacją i `OP_CONV`). Literał `0.5` to `double`, który może wejść do `float` (ukryty typ `tDoubleLit`); `Math.*` daje `double`, `double` wypisywany jak w .NET (`0.30000000000000004`, `1E+15`), LINQ `Average` z intów daje `double`.

- 2026-12-07 N1.9 (część 1): inicjalizatory obiektów `new X { A = 1 }` (`E_OBJINIT`: DUP + przypisanie przez `E_STACK`), `params T[]` (postać rozwinięta pakowana do tablicy w `args_for_m`, przy remisie wygrywa zwykła przeciążona metoda) i `nameof`.

- 2026-12-07 N1.9 (część 2): formaty liczb jak w .NET (niezmienna kultura) – `{x,5:F2}` w `$""` (parser zamienia dziurę na `string.__Fmt`), `x.ToString("X2")`, `string.Format` z `{0,-5:N0}`; `StringBuilder` jako klasa C# w `lib/format.c`.

- 2026-12-07 N1.9 (część 3): indeksery `this[...]` (1–2 parametry, get/set, `=>`, virtual/override, w interfejsach, `base[i]`). Parser robi z nich metody `get_Item`/`set_Item` (flaga `indexer` – drukarka składa je z powrotem), kompilator `LV_INDEXER`.

- 2026-12-07 N1.9 (część 4): porównywanie napisów w kolejności polskiej (`coll_weight` w `lang/vm.c`: ą po a, ł po l, ż na końcu, małe przed wielkimi) – `Sort`, `CompareTo`, `OrderBy`; `Console.ReadKey` (na razie pierwszy znak linii od hosta), `ConsoleKey`, `ConsoleKeyInfo`, `CursorVisible`.

- 2026-12-07 N1.9 (część 5): krotki – `(int, string)`, nazwane elementy, metody zwracające krotki, `var (a, b) = t`, `(a, b) = (b, a)`, `_`, `foreach (var (a, b) in xs)`, `==`/`!=`, konwersje element po elemencie, krotki w listach, tablicach i kluczach słownika (`lang/comp_tuple.c`, rozdział `sdk/docs/26-krotki.md`). Przy okazji: limit 30 s na program w testach i zapis wyniku nieudanego testu w `build/fail/`.

- 2026-12-07 N1.9 (część 6): typ `object` – przypisanie dowolnej wartości (enum pamięta swój typ, struktura jest kopiowana), `(int)o`/`(string)o`, `as`, `is`/`switch` na `object`, `Equals`/`GetHashCode`/`ReferenceEquals` i ich nadpisywanie, z których korzystają `List.Contains/IndexOf/Remove`, klucze `Dictionary` i LINQ `Contains`/`Distinct` (nowy `OP_OBJ`, `OP_ISINST` dla typów wbudowanych). Rozdział `sdk/docs/27-object-i-equals.md`.

- 2026-12-07 N1.9 (część 7, koniec N1.9): operatory konwersji `public static implicit/explicit operator T(S x)` – w przypisaniu, argumentach (wybór przeciążeń), `return`, tablicach, przy przeciążonych operatorach (`d += 4`) i w rzutowaniach (`(int)metry` przez `operator float`); błędy jak w C# (własny typ, interfejs/`object`/baza, para implicit+explicit). `conv_op`/`emit_conv_op` w `lang/comp_expr.c`, rozdział w `sdk/docs/14-enum-i-struct.md`. Konsola (Homebrew Menu → Y + nxlink): 386 ok przed zmianą.

- 2026-12-08 N1.10: `Path` (`Combine`, `Join`, `GetFileName`, `GetFileNameWithoutExtension`, `GetExtension`, `GetDirectoryName`, `ChangeExtension`, `HasExtension`, `IsPathRooted`, separatory – czyta `/` i `\`, pisze `/`), `Directory.GetFiles/GetDirectories/Enumerate*` z wzorem `*`/`?` i `SearchOption.AllDirectories` (posortowane po nazwie), `Directory.Delete(path, true)`, `Directory.Move`, `File.Copy/Move` (`lib/file.c`, test `tests/paths.cs`, rozdział w `sdk/docs/22-bajty-i-pliki.md`). Testy: `tools\test.ps1 <wzór>` uruchamia tylko pasujące, a `run_tests.sh` nie odpala już `basename`/`sed`/`grep` przy każdym teście (na Windows proces ≈ 65 ms – to on, a nie MiniSharp, wydłużał przebieg do ponad 5 min).

- 2026-12-08 Sprawdzian na prawdziwym kodzie: biblioteka A* roy-t/AStar (MIT, ~1000 linii, generyki z `IComparable<T>`, przeciążone operatory, `IEquatable<T>`, LINQ, przestrzenie nazw) działa bez żadnej zmiany (`tests/projects/astar`). Brakowało ogólnych rzeczy z C#, teraz są: struktury z interfejsami, `IList<T>`/`IReadOnlyList<T>`, reguła „Color Color”, pomijanie atrybutów bez znaczenia (`[Serializable]`, `[assembly: InternalsVisibleTo]`…), inicjalizatory kolekcji dla własnych klas, `HashSet<T>`, `List.Sort()` na typach z `CompareTo` (test `tests/csharp_compat.cs`, rozdziały 12 i 14).

- 2026-12-08 Prawdziwy .NET 10 jako wzorzec: `tools\net_compare.ps1` uruchamia ten sam program w .NET i w MiniSharpie (A* i `csharp_compat` – identyczne bajt w bajt), `tools\net_survey.ps1` przegląda wszystkie testy. Pierwsza znaleziona różnica poprawiona: `switch` bez dopasowania ma w komunikacie „Unmatched value was 5.”. Nowy rozdział pomocy `28-sciaga-jezyka.md` – co z C# działa i czego jeszcze nie ma.

- 2026-12-08 Przegląd wszystkich testów przez .NET (`net_survey`) znalazł prawdziwy błąd: `CompareTo` na `byte`/`short`/`char` zwraca w .NET różnicę, nie −1/0/1 – poprawione. Drugi sprawdzian: biblioteka siatek heksagonalnych z Red Blob Games (C#, CC0) działa bez zmian i przechodzi swoje testy (`tests/projects/hexgrid`); dopisane nazwy typów z .NET (`String`, `Int32`, `Double`…). W ściądze nowa sekcja „Czym MiniSharp różni się od C#”.

- 2026-12-08 Napisy sortują się jak w C#: według `CultureInfo.CurrentCulture` (język systemu; program może ustawić `new CultureInfo("pl-PL")`) – porównanie trójpoziomowe (litera, akcent, wielkość) z polską odmianą, wynik identyczny z .NET w czterech kulturach (`tests/sort_culture.cs`). Komunikaty błędów zostają nasze, `using` dalej niewymagane; brakująca klasa po `using System.Net.Http;` dostaje podpowiedź z nazwą przestrzeni.

- 2026-12-08 JSON: `JsonSerializer.Serialize` / `Deserialize<T>` z opcjami (wcięcia, polityki nazw, pola, enumy jako nazwy, komentarze) i atrybutami `[JsonIgnore]`/`[JsonInclude]`/`[JsonPropertyName]` – stan gry zapisuje się jednym wywołaniem, wynik i komunikaty `JsonException` identyczne z .NET 10. Przy okazji `float`/`double` wypisują się jak w .NET (`0.33333334`), działają escape'y `\u0105` w napisach; na konsoli 401 testów bez błędu.

- 2026-12-08 `Queue<T>` i `Stack<T>` (C# w `lib/collections.c`, kolejka na buforze cyklicznym) oraz argumenty po nazwie `Ruch(dy: 1, dx: 2)` – z przeciążeniami, konstruktorami, `base(...)`, `out`, `params`, metodami rozszerzającymi; argumenty liczą się w kolejności zapisu jak w C#. Oba testy identyczne z .NET. `GetType`/`typeof` i `int?` wstrzymane do decyzji użytkownika (pytanie o „drugie Mono”).

- 2026-12-08 N2 start: **MiniSharpNX Studio** – edytor kodu na Dear ImGui (SDL2), ten sam na PC (`tools\studio.ps1`) i na Switchu (ekran startowy `.nro`): lista programów, edytor z kolorowaniem C#, Run, wynik i `Console.ReadLine` w panelu, skok do linii błędu. Zakres języka zamrożony (decyzja użytkownika); klawiatura ekranowa z kursorem na gałce – następny krok.

- 2026-12-08 Studio: klawiatura ekranowa z kursorem-cieniem sterowanym gałką (przyspieszanie, lekkie przyciąganie do klawiszy, A = wciśnij, warstwy liter/symboli kodu/polskich znaków, dotyk), panel Pomoc z rozdziałami dokumentacji i przyciskiem „Wypróbuj w edytorze”, chowane panele plików i konsoli („Sam kod”). `File.Move`/`Directory.Move` mają zapas kopiuj+usuń, więc w yuzu przechodzi 409/409 testów.

- 2026-12-08 Studio pod palec i słaby wzrok: duże przyciski na przewijanym pasku i Menu, Cofnij/Ponów, zoom A−/A+ zapamiętywany w `studio.cfg`, przewijanie palcem z bezwładnością we wszystkich oknach (w kodzie przeciągnięcie przewija), krzyżak zawsze przesuwa kursor w kodzie, klawiatura z dużymi kontrastowymi literami. Pomoc dostała „Spis API” budowany z tego, co naprawdę jest zarejestrowane, oraz „Słowa kluczowe”.

- 2026-12-08 Studio: podpowiedzi w edytorze – po wpisaniu `Console.` (lub kropki po dowolnym wyrażeniu) pojawia się lista metod i właściwości, zawężana przy pisaniu; wybór palcem, padem (krzyżak + A/ZR, B zamyka) albo klawiaturą (strzałki + Enter/Tab). W nawiasie wywołania nad linią widać sygnaturę, np. `void WriteLine(object) (+1)`.

- 2026-12-08 Studio: przyciski pada do ustawienia (Menu → „Przyciski pada”: stuknij czynność i wciśnij przycisk, trzymane ZL/ZR = skrót); domyślnie pad służy do pisania (B znak spod kursora klawiatury, A Enter, X Backspace, Y spacja), a ZL/ZR + przycisk to skróty (A-/A+, Menu, Run, klawiatura…). Każdy panel ma własny rozmiar tekstu – A-/A+ zmienia panel dotknięty ostatnio (żółta ramka).

- 2026-12-08 Pierwsza grafika na Switchu: gry z `Update`/`Draw` rysują w Studio na pełnym ekranie 1280×720 (przycisk Stop w rogu, pad i dotyk jako `Input`), `Update` zawsze 60 razy na sekundę. Doszły `Gfx.Triangle`/`Gfx.Quad` i moduł `Iso` (`using Iso;`: `IsoWorld`, `IsoObject`, sortowanie głębokości z unity-iso-tools); przykład `IsoMiasto` – miasto 24×24 z 60 chodzącymi ludźmi, ~680 obiektów, ~500 par na klatkę.

- 2026-12-08 Przykład `IsoMiastoGrafika`: miasto z prawdziwych obrazków (darmowe paczki Kenney, CC0) – kafelki ulic i skrzyżowań, budynki składane z parteru, pięter i dachu, taksówki, karetki i radiowozy jeżdżące po pasach i skręcające na skrzyżowaniach; wszystko w jednym arkuszu `miasto.png`, ~480 obiektów przy 60 kl/s. Pierwszy przykład z klockami zostaje jako wzorzec.

- 2026-12-08 Dźwięk: `Audio` z własnym mikserem (WAV i OGG, efekty z głośnością i wysokością, pętle, muzyka w tle na osobnym kanale, tony bez plików `Audio.Tone` z pięcioma kształtami fali) – Studio gra przez SDL na PC i Switchu. `Input` ma osobne `Btn.ZL`/`ZR`, wciśnięcia gałek i analogowe `Input.StickX/StickY` (+ prawa gałka). Rozdział 31 i przykład `Dzwieki` (pianinko). Z grafiką, obrazkami, Iso, przyciskami i dotykiem to minimum do robienia gier.

- 2026-12-08 `Gfx.Anchor(ax, ay)`: punkt zaczepienia obrazka dla `Image`/`ImagePart` (0..1, np. środek dołu), trwały do następnej zmiany, z odbiciem i skalą; test porównuje hash z rysowaniem z ręcznie liczonych rogów.

- 2026-12-08 Przykład `Loch`: roguelike z liter na 1280×720 – pokoje i korytarze, pole widzenia z mgłą, 6 potworów zależnie od głębokości, mikstury/złoto/broń/zbroja, poziomy postaci, Amulet na poziomie 8, dźwięki z `Audio.Tone`, krzyżak/gałka/palec. Sprawdzony botem przez `--press` (runner zna teraz `ZL`/`ZR`).

- 2026-12-08: asystent AI, krok 1 – HTTPS w Studio (`gui/http.cpp`, libcurl na PC i Switchu), klucz z `openai.key`, sprawdzian `MS_STUDIO_SCREEN=nettest`.
- 2026-12-08: IsoMiastoGrafika – miganie kafelków i auta „pod drogą”: pudełka sortowania nie obejmowały obrazków (płyta kafelka 34 px w dół miała wysokość 0, płaskie pudełka nie mają między sobą kolejności). Teraz płyty od z = -34/36, drzewa 1.3 w górę, auto 0.5 kafelka; log diagnozy: 677 złych kolejności aut → 0, 110 zamian kafelków → 0. `iso_sort.c` = MiniSharp2 1:1.
- 2026-12-08: przykład IsoObrys – narzędzie do pudełek sortowania sprajtów iso (obrys pudełka na komórce arkusza, kotwica, kopiuj/wklej, podgląd 3×3, zapis `<arkusz>.iso.json`); wbudowany w `.nro`.
- 2026-12-08: IsoObrys dla dowolnego rzutu (kąt, proporcja), pojedyncze obrazki i arkusze z folderu, meta dane w `iso.json`; gotowy `iso.json` dla miasta; SprajtyFT czyta pudełko z `.spr` i zapisuje `iso.json`; Pomoc: rozdział 32 „Sprajty izometryczne i ich pudełka”.
- 2026-12-08: Studio – ekran „Sprajty iso” (`gui/studio_iso.cpp`, Menu → Sprajty iso): obrys pudełka z uchwytami, pola z −/+ i klawiaturą, miniatury komórek, podgląd 3×3, zapis `iso.json`; IsoObrys zostaje jako przykład. SprajtyFT: wszystkie `*.spr` z folderu, kotwica z prostokąta klatki.
- 2026-12-08: asystent AI w Studio (`gui/studio_ai.cpp`, Menu → Asystent AI): czat z modelem OpenAI znającym MiniSharp (ściągi + lista klas), kod z odpowiedzi kompilowany od razu z jedną automatyczną poprawką, Wstaw/Zastąp/Zapisz jako, „Napraw błąd”; wspólny `gui/json_mini.h`. Test bez okna: `MS_STUDIO_SCREEN=aitest`.
- 2026-12-08: asystent AI rysuje obrazki (przycisk Obrazek: gpt-image-2.6-flare, przezroczyste tlo, PNG w folderze programu); brak srodkow = jasny komunikat (insufficient_quota).
- 2026-12-08: asystent AI: kod dolaczany tylko na wyrazne zyczenie (raz), pytanie z klawiatury ekranowej Studio (bez systemowej), zaznaczanie i kopiowanie kawalka kodu z odpowiedzi, tryb zwarty przy klawiaturze; w instrukcji dla modelu rozdzial 30 (Iso) zawsze, 32 gdy rozmowa o iso/sprajtach; spis klas z using Iso; i bez pol prywatnych (sig w codeindex 160 znakow).
- 2026-12-09: Studio – kursor w kodzie nie znika po stuknięciu w klawiaturę ekranową (np. Enter): edytor rysuje go bez fokusu ImGui, gdy pisze klawiatura lub pad (`mShowCursorAlways`); kursor grubszy (≥2 px, ~9% wysokości linii).
- 2026-12-09: Studio pod mały ekran: cienka górna linia, Menu na cały ekran (kafelki + Pliki), konsola w miejscu klawiatury po Run, klawiatura z zielonym rzędem znaków C# na każdej warstwie; podpowiedzi także dla zwykłego słowa (`Con` → `Console`), krótsze wyżej, tab bierze; sprawdzian bez pada `MS_STUDIO_KEYS`/`SHOT`/`DUMP`.
- 2026-12-09: błąd `Console.BackgroundColor(ConsoleColor.Blue)` (właściwość wywołana jak metoda) mówi wprost: „'BackgroundColor' is a property of 'Console', not a method: set it with Console.BackgroundColor = value;” – także dla obiektów; testy `tests/errors/prop_called_as_method*`.
- 2026-12-09: lista podpowiedzi: `()` przy metodach i typ po prawej (`svc_detail` w `lang/service.c`, `ci_member_detail` w codeindex) – widać, że `Console.BackgroundColor` to właściwość typu `ConsoleColor`; test w `tests/unit/test_service.c`.

- 2026-12-09: IsoMiastoGrafika – porównanie z działającą wersją C# (silnik `iso_sort.c` = 1:1): piętro 33 px, nie 36 (rozjechane gzymsy), dach 2 px wyżej; auta migały z drogą, bo obrazek wystawał z pudełka 0.5×0.5 i przy dole auta równym wierzchowi drogi (z 0 = 0) para nie miała kolejności – teraz pudełko 0.64×0.5×0.7 wzdłuż jazdy (0 pikseli poza nim w 4 kierunkach), kotwica Y 70, dół z = −0.02, pasy 0.25/0.75, odstęp 0.7; symulacja: 85 par bez kolejności → 0. `iso.json` z jednostką Z 33.
- 2026-12-09: IsoMiastoGrafika – karetki dalej migały: pudełko liczone tylko dla taksówki, a karetka jest dłuższa, wyższa i niżej w komórce (146–458 px poza pudełkiem). Teraz pudełko i kotwica według typu auta (karetka: połowa długości 0.34, wysokość 1.0, kotwica Y 77), odstęp na pasie z długości obu aut; wszystkie 12 komórek aut: 0 px poza pudełkiem.
- 2026-12-09: Studio – ekran „Sprajty iso” od nowa pod mały ekran: sprajt na cały ekran, wąski pasek dużych przycisków; piksele obrazka poza pudełkiem na czerwono i licznik „poza: N px”; **Dopasuj** liczy kotwicę Y, najniższą wysokość i w razie potrzeby dłuższą podstawę (otoczka wypukła pikseli), **Dopasuj wszystkie** dla arkusza; Komórki (kafelki z zieloną kropką albo czerwoną liczbą), Liczby i Podgląd 3x3 zamiast obrazka na żądanie; krzyżak lewo/prawo = komórka; `Skala` obrazka w `iso.json` (także IsoObrys, rozdział 32). Sprawdzian bez pada: `MS_STUDIO_ISO_CELL/FIT/MODE`.
- 2026-12-09: `App.ShowButtons(false)` – gra chowa przyciski Stop i Konsola Studio (zasłaniały pasek w Lochu); Stop dalej: + i − razem, Esc na PC; każdy program zaczyna z widocznymi; test `tests/unit/test_showbuttons.c`, Loch z tego korzysta.
- 2026-12-09: Klasa `Gui` dla programów (etap 1 edytora map): `lib/gui.c` (natywne nad `GuiBackend`, bez ekranu = zaślepka), w Studio ImGui (`gui/studio_gui.cpp`). Wywołania w nowym hooku `static void OnGui()` – co klatkę ekranu, bo `Draw()` nie idzie w każdej (FrameRate 30, ekrany >60 Hz); okna niezamknięte przez błąd zamyka Studio. Okno / Pasek (prawo, pod Stop) / Szuflada (dół), Przycisk, Suwak int/float, Zaznacz, Tekst (Switch: swkbd), Lista, Obrazek (obrazek z `Gfx.LoadImage`), Obok, Linia; dotyk zaczęty na oknie nie trafia do gry (`Gui.ZajmujeDotyk`). Stop/Konsola w osobnych małych oknach zawsze na wierzchu. Przykład `Okienka`, rozdział 33, test `gui_stub`.
- 2026-12-09: Import mapy Fallout Tactics (etap 3): `sdk/examples/MapaFT` – czytnik w MiniSharpie (ZIP `.bos` ze spisu na końcu + `DeflateStream`, misja `.mis` = zlib + `<mapManager>` jak w FreeFT, kafel `.til` + obrazek `<zar>`), kafle pakowane w arkusze 2048², `mapa.json`; przeglądarka na `IsoWorld(6, 0.5f, 45, 7)` z paskiem `Gui` (zoom, pudełka). mission01: 17 671 kafli, import 2 s na PC, sortowanie poprawne. Róg pudełka instancji w IsoWorld = `(min0, min2, min1)` z pliku, kotwica obrazka = `(posX, posY) − przesunięcie klatki`. `byte[]` i `File.ReadAllBytes` do 256 MB (archiwum kafli ma 116 MB).
- 2026-12-09: Etap 2 – biblioteka `IsoMapa` (w MiniSharpie, `lib/IsoMapa`): mapa z `mapa.json` + katalog `iso.json`, obiekty ze skryptami (klasy `: IsoObiekt`, fabryka `Func<string, IsoObiekt>` = switch po nazwie, bez refleksji), Update/Dotkniety/Rysuj, zapis. Przykład `MiastoSkrypty` (domy zmieniają wygląd po stuknięciu, auta jeżdżą), `MapaFT` czyta mission01 przez `IsoMapa`. Braki MiniSharpa obejdzione w kodzie: `string.LastIndexOf`, `Replace(char, char)`, `MemoryStream(byte[], int, int)`, `BitConverter`.
- 2026-12-09: Krok 5 – eksport zasobów FT: narzędzie `sdk/examples/EksportFT` (PC) robi folder `FT/` (1,7 GB): 103 misje jako `mapy/<misja>/` (IsoMapa, 742 MB; import wydzielony do `MapaFT/czytnik/FtImport.cs`), 2044 WAV (141 MB), 918 sprajtów jako **oryginalne `.spr`** (859 MB) – PNG wychodziły ~2× większe (słaby enkoder PNG, RGBA zamiast palety). Gra rozpakowuje tylko potrzebne animacje: `FtSprite.Open` + `Decode(c)` (PC: 40–125 ms na animację postaci), nowe `Gfx.MakeImage(bajty, w, h)` i `Gfx.FreeImage` (numery wracają, limit 256 nie przeszkadza; test `gfx_makeimage`). Czytnik czyta kroki animacji ze zdarzeniami (krok L/P, strzał z pozycją lufy, dźwięk, trafienie) – `FtAnimation.Steps`. Przeglądarka `sdk/examples/AnimacjeFT` (na Switcha, log czasów `czasy.txt`). `byte[]`/plik do 1 GB na PC (Switch dalej 256 MB).
- 2026-12-10: Edytor map od nowa jako ekran Studio (`gui/studio_map.cpp`, Menu → Edytor mapy), prototyp E1: widoki sprajty / pudełka / oba, warstwy (filtr widoku), krzyżak po osiach iso z kompasem, zaznaczanie i przesuwanie z kolizją pudełek (dosuwanie do styku), cofanie, zapis. Backend `imgui_impl_sdlrenderer2` podaje SDL tylko wierzchołki danego polecenia – klatka z setkami poleceń i 190 tys. wierzchołków spadła z 350 do ~10 ms. W grze dachy i piętra będą chowane przesłonami jak w FreeFT, nie stałą wysokością warstwy.
- 2026-12-10 (cd.): Edytor map E1 sprawdzony na konsoli (60 kl/s): lista map z pytaniem o niezapisane zmiany, dotyk z io.MouseDelta + tryb przesuń/zaznacz, gałki (kamera, zoom), krok 0.1–12, widoczny obiekt blokujący i „Kolizja tak/nie”, dziennik `mapa_log.txt`. Naprawiony błąd: przy zmianie mapy zostawał poprzedni `mapa.json` (parser dopisywał). Ustalone dalej: E3 katalog kafli (z animacjami i rodzajem powierzchni), E2 wstawianie, E6 super tile z FreeFT, E7 mapy proceduralne.
- 2026-12-10 (E3): Katalog wszystkich kafli FT – narzędzie `sdk/examples/EksportKafli` (PC, 39 s): 91 kategorii (2 poziomy folderów), 29 957 kafli z wszystkimi 31 127 klatkami (ogień, roztopiony metal, pompy – do 15 klatek) i rodzajem powierzchni, 109 arkuszy, 210 MB. `IsoSprajt` dostał opcjonalne `Powierzchnia` i `Klatki` (`IsoKlatka`), czytnik `FtCzytnik.Klatki` czyta wszystkie `<zar>`, `FtBos.Pisownia` daje oryginalną wielkość liter. Mapa wskazuje kafel po nazwie; arkusze mapy będą składane z katalogu przy zapisie (tylko użyte kafle).
- 2026-12-10 (E2, prototyp): Edytor map dostał paletę z katalogu kafli: wybór kategorii, pasek miniatur, wstawianie na środek widoku z kolizją (najbliższe wolne pole, na podłodze), usuwanie i cofanie; nowe kafle zapisane w mapa.json po nazwie FT (`Kafel`) i wczytywane z katalogu.
- 2026-12-10 (E2, po teście na konsoli): Kafel z palety najpierw „w ręce” (półprzezroczysty podgląd, zielony/czerwony), przesuwany bez blokady, kolizja dopiero przy „Postaw”; przełącznik swobodnego przesuwu zaznaczonych obiektów (kolizja przy odznaczeniu → powrót); prawy panel przewijany palcem, przyciski kafla na górze.
- 2026-12-10 (E2): Grawitacja w edytorze map: po ruchu w bok obiekt opada na najwyższą powierzchnię pod sobą albo na grunt (perspektywa iso nie pozwala ocenić wysokości); grunt z `Grunt` w mapa.json, pusta mapa = 0.
- 2026-12-10 (E2): Edytor map: automatyczny przekrój (chowa sufity/dachy nad poziomem pracy) zamiast ręcznych warstw; przewijanie palcem na Switchu już nie wciska przycisku pod palcem (`touch_block_begin/end`).
- 2026-12-10 (E2): Użytkownik sprawdził edytor map na PC i konsoli – działa. Zgłoszone „duplikaty misji” to różne serie map FT (mission05 / missiony05 / missionz05), nie błąd. Następny krok: „Nowa mapa” i rysowanie prostokątem.
- 2026-12-10: Edytor map – „Nowa mapa” (nazwa z klawiatury systemowej / linii na PC → `mapy/<nazwa>/`, przy niezapisanych zmianach pytanie Zapisz/Odrzuć/Anuluj przed utworzeniem folderu).
- 2026-12-10: Grunt jako podłoga na mapach z `"Grunt"` (nowe mapy): łapie spadające z góry, piwnic pod gruntem nie podnosi.
- 2026-12-10: Edytor map – rysowanie prostokątem (róg, podgląd z kolizjami, wypełnienie wolnych pól, jedno cofnięcie na całość).
- 2026-12-10: Edytor map – animacje kafli (klatki z katalogu, wspólny licznik 10 kl/s).
- 2026-12-10: Edytor map – odmiany podłóg w prostokącie z nazw FT (domyślnie obroty tego samego kafla; numery różnią się odcieniem).
- 2026-12-10: Edytor map – przejścia na brzegach prostokąta jak w FreeFT (grupy 8 brzegów z `tile_group.xml`, 4 tereny).
- 2026-12-10: Edytor map – paleta „Tereny (przejścia)” i „Grupy (losowo)” jak tryby [F]/[R] edytora FreeFT.
- 2026-12-10: Edytor map – „+ Losowa mapa (tereny)”: rogi siatki = tereny, kafle z grup FreeFT dobrane do rogów (płynne przejścia); w palecie Grupy liczba kafli i rodzaj.
- 2026-12-10: Edytor map – zapis składa arkusze mapy z użytych kafli (gra czyta mapę bez katalogu); IsoMapa animuje kafle (wspólny licznik).
- 2026-12-10: Edytor map – „▶ Graj”: zapisuje mapę, tworzy projekt `GrajMapa` z `start.json` i uruchamia grę w miejscu widoku; Stop wraca do edytora.
- 2026-12-10: Mapa chodzenia z pudełek (`modules/iso/navi.c`, jak FreeFT NaviHeightmap: poziomy, schodek 1, rozmiar postaci); w edytorze „Chodzenie: postać N” na zielono/czerwono.
- 2026-12-10: Graf chodzenia: prostokąty jednej wysokości, połączenia, obszary i drabiny FT (stos segmentów, dół od strony przeciwnej do ściany); 147/152 drabin na mapach FT.
- 2026-12-10: A* po prostokątach z drabinami i prostowaniem drogi (`navi_find`); gra dostaje `Mapa.Chodzenie/Droga/MiejscePod`, edytor pokazuje drogę między dwoma stuknięciami.
- 2026-12-10: Gracz w „Graj”: postać FT chodzi i biega po stuknięciu (A*), wspina się po drabinach, kamera za nią; pliki gry w `sdk/examples/GrajMapa`, wbudowane w Studio (`.incbin`).
- 2026-12-10: „Graj” bez przycięć przy przewijaniu: obrazki mapy i animacje wczytane na starcie (`Mapa.WczytajObrazy`), rysowanie kafli bez śmieci dla GC (mission04 na PC: najdłuższa klatka 523 → 7 ms); chód 10 i bieg 25 pól/s jak we FreeFT.
- 2026-12-10: Znacznik startu gracza w edytorze (mapa.json `Start`) i automat dachów w grze (`iso_roof`, `Mapa.SchowajDach`): dach nad postacią znika z całym piętrem, po wyjściu wraca.
- 2026-12-10: Skrypty w edytorze map: wybór i tworzenie skryptu obiektu, „Graj” je uruchamia (stuknięcie = podejdź i użyj); pierwszy gotowy: `Drzwi` z animacją FT; błąd w skrypcie pokazuje plik i linię.
- 2026-12-11: „Graj”: poszukiwacz z wykrywaczem metalu (`poszukiwacz.spr`, robiony w `D:\Programowanie\SprajtyVoxele`, opis w jego NOTATKA.md), X albo stuknięcie w postać = kopanie; niewidzialna `Podkladka`, żeby podłoga nie zasłaniała tego, co wystaje poza pudełko postaci. Na konsoli niesprawdzone.
- 2026-12-11: „Graj”, gra o poszukiwaczu: `GrajMapa/Znaleziska.cs` – 12 ukrytych rzeczy w losowych miejscach, do których da się dojść, pikanie (`Audio.Tone`) i pasek sygnału tym mocniejsze, im bliżej cewki; kopanie wyciąga znalezisko. Losowość: numer gry w `gra.txt`, bo zegar liczy od startu programu.
- 2026-12-11: „Graj”: podziemna baza (`GrajMapa/Baza.cs`) – właz koło startu, drabina z powrotem, trzy grządki: wykopane nasiona sadzi się, rosną minutę, dają plony i nasiona; stan w `baza.txt` obok gry. Mapa i grafika w `FT/baza` (poza repo, robi je `SprajtyVoxele/zrob_baze.py`), bez nich gra działa jak dotąd. Kopanie tylko X. Na konsoli niesprawdzone.
- 2026-12-11: Moduł `M3D` (`modules/m3d`, smoke test): postać 3D ze szkieletem i ruchami (`.m3d` z `SprajtyVoxele/eksport_3d.py`) rysowana przez procesor do obrazka kamerą FT, z cieniem; w „Graj” B (klawisz Z) przełącza 3D / sprajt. Rozmiar sprajta FT, ~6 tys. trójkątów: ok. 1,8 ms na PC; na Switchu niesprawdzone. Nowe kopanie: ruch łopaty z ręki (IK), nie z Mixamo.
- 2026-12-13: API skryptów po angielsku (`MapObject`, `GameScript`, `OnUse`…, `Game.Say`…); emiter zdarzeń `Events.On/Emit/Off` + zdarzenia silnika `Ev.*` (ostrzeżenie o zdarzeniu bez słuchaczy); kursor: `Input.HasMouse/MouseX/MouseY`, `Mapa.Cursor` → `Hovered`, `Description()`. Nowy projekt `gry/TestSkryptow` (mapa `sala`, terminal → alarm → lampka, licznik, strefa, dziennik zdarzeń na ekranie); test użytkownika czeka. Potem: kursor z ikoną (`CursorIcon`, `OnHoverIn/Out`), `MapObject` całkiem po angielsku (`Position`, `DistanceTo`, `IsWalkable`…), odwołania `Map.Find/FindAll` (dźwignia → drzwi) i strefy – puste pudełka z edytora (`"Pudlo"`), poza sortowaniem. Edytor map: panel właściwości (Prop) z podpowiedziami; pomoc: rozdział 35, obszerny poradnik edytora map i skryptów z kilkunastoma przykładami zdarzeń. Na koniec dnia: listy zdarzeń i zmiennych projektu (`zdarzenia.json`, `zmienne.json` → stałe `Zd.` / `Zm.` w `skrypty/Nazwy.cs`), podpowiedzi we właściwościach, lepsze Markdown w pomocy. TestSkryptow: przejście właz → piwnica → drabina z powrotem (jeden skrypt `Wyjscie` z właściwości).
- 2026-12-14: Decyzja: rozwijamy studio, gry iso są poligonem (każda opcja z testem w grze). Nowy ekran studia „Zasoby”: przegląda foldery i archiwa `.bos` FT, pokazuje obrazki `.zar`/`.png`, punkt kursora (z `cursors.cfg`), eksport do neutralnego PNG + JSON w projekcie. TestSkryptow rysuje kursory FT z tego eksportu (`Zasob.cs`, styl 3 w `Kursor.cs`).
- 2026-12-14: Zasoby czytają sprajty FT `.spr` (czytniki w C++: `gui/ft_formats.cpp`), podgląd gra animacje z kierunkami i zdarzeniami. Wspólny format neutralny dla obrazków i animacji (arkusze PNG + JSON: ramki z punktem, animacje, kroki z czasem i zdarzeniami). TestSkryptow: szpon śmierci z eksportu chodzi w sali, zdarzenia `krok L/P` z klatek trafiają do dziennika; kursory czytają ten sam format. Układ konsoli w Zasobach (pad, panele, pasek podpowiedzi).
- 2026-12-14: Zasoby – wybór animacji do eksportu, arkusze na kolekcję w podfolderze sprajta, eksport po kawałku z paskiem postępu; szpon 30,8 MB → 4,6 MB (7 animacji), gra czyta nowy układ.
- 2026-12-14: Paleta 256 kolorów jako opcja eksportu (szpon 1,3 MB) i edytor animacji (linia czasu, czasy kroków, zdarzenia przy kroku, zapis do JSON); test: zdarzenie dodane w edytorze widać w dzienniku gry.
- 2026-12-14: Edytor animacji: nowa animacja z zaznaczonych kroków (też wspak), kopiowanie zdarzeń do innych animacji (po czasie), czas kroku przeciąganiem krawędzi.
- 2026-12-14: Dźwięki zdarzeń: eksport FT uzupełnia „Plik” po nazwach FT i kopiuje WAV-y, edytor z odsłuchem, gra gra losowy wariant (test: atak szpona). UI PC: przeciągane kolumny, mniejszy styl, większe okno.
- 2026-12-14: Zasoby: wybór projektu „Eksportuj do”, „Eksportuj i edytuj”, dźwięki drzwi; zestawy Kenney (4 kierunki / postać 8×3 animacje) eksportowane do formatu neutralnego, ludzik Kenney w grze.
- 2026-12-14: Edytor animacji: okno „Wybierz dźwięk” – dowolny WAV z dysku (FT/dzwieki, filtr, warianty, odsłuch) pod dowolne zdarzenie, kopiowany do zasoby/dzwieki projektu.
- 2026-12-14: Długie nagrania (FT walk = 16 s, cały chód) nie zaczynają się od nowa co krok i cichną przy zmianie animacji (gra i edytor); edytor cichnie przy pauzie i zamknięciu okna wyboru, okno pokazuje długość dźwięku.
- 2026-12-14: `Gfx.Text(tekst, x, y, kolor[, rozmiar])` – druga kolejność argumentów (jak `Gfx.Image`: co, potem gdzie; jak raylib/LÖVE/canvas), stara `Gfx.Text(x, y, tekst, …)` zostaje; kompilator wybiera po typie 1. argumentu. Test `gfx_text_order` (skrót obrazu = ten sam co ze starą kolejnością). Szablon nowego projektu Studia PC pisze już nową kolejność.
- 2026-12-14: PLAN-STUDIO krok 2: „Eksportuj grę” w Studiu PC (sprawdzenie z listą BRAK – pliki spoza projektu z ostatniego ▶ Graj i z kodu; paczka `.zip` z `gra.json`, projektem i bibliotekami; FTP na konsolę) i odtwarzacz gier na Switchu zamiast starego Studia (lista, rozpakowanie, Graj, Usuń; „−” = stare Studio). Gra uruchamiana wspólnym `gui/game_run.cpp`. Yuzu: TestSkryptow z paczki 600 klatek bez błędu.
- 2026-12-14: krok 2 potwierdzony przez Mańka na konsoli. Dopisane po jego uwagach: „Dołącz” (pliki spoza projektu z ▶ Graj do paczki, lista zapamiętana), „Testuj paczkę na PC”, paczki zmian (`pliki.txt`, wysyłka tylko różnic, odtwarzacz wgrywa i kasuje `.zip`), odbiór paczek przez Wi-Fi w odtwarzaczu (port 5100, bez ftpd), „▶ Graj na konsoli” + zakładka „Konsola Switch” na żywo (błędy klikane do VS Code, Stop), skrypty w VS Code, A/B i X/Y na Switchu wg napisów.
- 2026-12-14: PLAN-STUDIO krok 3 (przetestowany przez Mańka): edytor map w panelach Studia PC – Scena (mapa + paleta, pasek kontekstowy: w ręce / zaznaczony / wstawianie, widok, krok, kolizja…), Hierarchia (sceny projektu + obiekty sceny: szukanie, ukrywanie w edytorze, przewijanie do zaznaczonego), Inspektor (obiekt / kafel w ręce / scena: start gracza, strefy, zdarzenia i zmienne). Cofnij + nowe Ponów (też dla skryptu i właściwości obiektu), Zapisz scenę z gwiazdką, pytanie o niezapisane zmiany przed Graj / zmianą sceny / zamknięciem. ▶ Graj = otwarta scena, Graj stąd = gracz w klikniętym miejscu (start.json gry tylko na czas gry, potem wraca). Widok gry: Maksymalizuj, Dopasuj / 1:1, F11.
- 2026-12-31: Studio działa na Anbernic RG DS Plus (BananaOS, Linux ARM64) bez zmian w rdzeniu: `platform/rgds/`
  (build krzyżowy w WSL, kafelek w menu). Renderer programowy na dwóch ekranach dawał 3,5 FPS, GPU (`kmsdrm`) 60 FPS
  na jednym, dolnym ekranie. Dodane: `MS_STUDIO_SIZE`, `MS_PAD_MAP`, Menu → Skala −/+, układ `dual_ui` na przyszłość.
