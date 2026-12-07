# Plan: MiniSharpNX â€“ MiniSharp na Nintendo Switch

**Ten plik jest ĹşrĂłdĹ‚em prawdy o stanie prac â€“ czytaj go na poczÄ…tku kaĹĽdej sesji i aktualizuj na koĹ„cu.**
Zlecenie uĹĽytkownika: [docs/ZLECENIE.md](docs/ZLECENIE.md). Architektura rdzenia: [docs/ARCHITEKTURA.md](docs/ARCHITEKTURA.md).
Dev log: [docs/DEVLOG.md](docs/DEVLOG.md) (historia MiniSharp2 + wpisy NX od 2026-12-07).

## Zasady pracy

1. Na start sesji przeczytaj ten plik i weĹş **jeden** punkt z â€žNastÄ™pny krokâ€ť.
2. Po kaĹĽdym punkcie: `tools\test.ps1` (testy PC) i `tools\nx_build.ps1` (build `.nro`) przechodzÄ… â†’ odhacz,
   1â€“3 zdania do DEVLOG, commit i `git push` (GitHub Actions buduje `.nro` i wydanie).
3. Zasada jÄ™zyka bez zmian: **program poprawny w C# dziaĹ‚a i u nas** (podzbiĂłr C#, nie dialekt).
4. KaĹĽda zmiana jÄ™zyka idzie z testami (`tests/*.cs` + `expected/`, `tests/errors/`) i â€“ gdy jest co opisaÄ‡ â€“
   z rozdziaĹ‚em w `sdk/docs/` (przykĹ‚ady z ` ```wynik ` sprawdza `make test`).
5. Pliki `.cs` bez BOM. RdzeĹ„ (lang/, lib/) bez nagĹ‚ĂłwkĂłw platformy â€“ Switch to tylko `platform/switch` (+ GUI).

## PorĂłwnanie: minisharp (v1) i minisharp2 â€“ co bierzemy

| | **minisharp** (`D:\Programowanie\minisharp`, 44 commity) | **minisharp2** (`D:\Programowanie\minisharp2`, 109 commitĂłw) |
|---|---|---|
| Budowa | jeden `src/` (compiler.c 3000+ linii, natives.c jedna tabela) | warstwy `lang/ lib/ platform/ app/ modules/`, rejestracja tabel, kompilator w 6 plikach |
| JÄ™zyk | v2/v3: klasy, dziedziczenie, lambdy, zdarzenia, korutyny, List/Dictionary | wszystko z v1 **plus**: modyfikatory dostÄ™pu, `ref`/`out`, parametry domyĹ›lne, `int[,]`, `char` = Unicode, `enum`/`struct`, wĹ‚aĹ›ciwoĹ›ci, przestrzenie nazw z aliasami, `$"..."`, `string.Join`, `Console.ReadLine` (VM siÄ™ wstrzymuje), Stop, refleksja w C, moduĹ‚y |
| Testy | ok. 50 grup | **449 sprawdzeĹ„** (jÄ™zyk, bĹ‚Ä™dy, projekty, podpowiedzi, printer, terminal, przykĹ‚ady z dokumentacji) |
| NarzÄ™dzia | edytor, terminal, graf A i B, web, Help | edytor tekstu + usĹ‚uga jÄ™zyka, terminal, menu, Help z `sdk/docs` (19 rozdziaĹ‚Ăłw), `app/ui.h` â€“ UI bez libctru (â€žnowa konsola = nowy `platform/<konsola>`â€ť) |
| Biblioteka | `Audio`, `File`, `Gfx.NewImage`, graf Bolt (`fgraph.c`, `bolt.c`) | brak `Audio` i `File` (zaplanowane), graf jeszcze nieprzeniesiony |

**Decyzja (potwierdzona 2026-12-07): baza = minisharp2** (commit `50d20ec`) â€“ przeniesiony do
tego repo w caĹ‚oĹ›ci oprĂłcz `platform/3ds`, web i Androida. Z minisharp (v1) bierzemy pĂłĹşniej, z przeglÄ…dem:
`Audio` (wzĂłr `media_3ds.c`), `File.*`, przykĹ‚ady (`snake`, `particles`, `loch`, `kurs`, `Kosmos`), model grafu Bolt
(`fgraph.c`, `json.c` â€“ logika bez UI) i treĹ›Ä‡ kursu z `sdk/Help.txt`.

## GUI: borealis czy Dear ImGui â€“ rekomendacja

| | **borealis** (XITRIX) | **Dear ImGui** (+ rozszerzenia) |
|---|---|---|
| JÄ™zyk | C++17, ukĹ‚ad z XML, NanoVG | C++ (rdzeĹ„ ~5 plikĂłw), tryb natychmiastowy; z C przez `cimgui` albo cienkÄ… warstwÄ™ C++ |
| WyglÄ…d | jak menu systemowe Switcha (listy, karty, ustawienia) | narzÄ™dziowy (okna, panele, docking) â€“ da siÄ™ ostylowaÄ‡ |
| Edytor kodu | **brak** â€“ trzeba pisaÄ‡ od zera | `ImGuiColorTextEdit` (kolorowanie, kursory, zaznaczanie, undo) â€“ podpinamy naszÄ… usĹ‚ugÄ™ jÄ™zyka |
| Edytor grafu (Bolt) | brak | `imgui-node-editor` / `imnodes` â€“ wÄ™zĹ‚y, porty, kable, pan/zoom (lista w *Useful Extensions*) |
| Edytor map / inspektor (PLAN-ISO) | trudny | naturalny (drzewo sceny, inspektor pĂłl z refleksji) |
| Dotyk / pad | pad i dotyk jak w systemie, bardzo dobrze | mysz/klawiatura natywnie; pad przez `ImGuiConfigFlags_NavEnableGamepad`, dotyk = mysz (trzeba dopracowaÄ‡ przewijanie palcem i wiÄ™ksze kontrolki) |
| Na PC | dziaĹ‚a (GLFW) | dziaĹ‚a (SDL2/GLFW) â€“ **ten sam edytor na Windows** do pracy i testĂłw |
| Na Switchu | SDL2/GLFW + OpenGL (deko3d eksperymentalnie) | backend SDL2 + OpenGL ES 3 (`switch-sdl2`, `switch-mesa` z dkp-pacman) albo deko3d |

**Rekomendacja: Dear ImGui** dla edytora (kod, graf, inspektor, Help) â€“ borealis jest Ĺ›wietny do â€žaplikacji jak z
systemuâ€ť, ale nie ma niczego, co nam najbardziej potrzebne (edytor tekstu z kolorowaniem i edytor wÄ™zĹ‚Ăłw), a nasza
logika (usĹ‚uga jÄ™zyka, podpowiedzi, model grafu) i tak jest w C. Z borealisa moĹĽna ewentualnie wziÄ…Ä‡ styl
(kolory, fonty, wielkoĹ›Ä‡ pĂłl pod palec). Gry rysujÄ… przez `GfxBackend` (lib/gfx.h) â€“ ten sam backend SDL2/GL co ImGui,
ale niezaleĹĽnie od niego. IstniejÄ…ce `app/` (edytor rysowany przez `ui.h`) zostaje jako zapas i do testĂłw logiki.
**Decyzja uĹĽytkownika 2026-12-07: Dear ImGui.**

## Etapy

### N0 â€“ start (2026-12-07)
- [x] PrzeglÄ…d minisharp i minisharp2, porĂłwnanie i rekomendacja GUI (wyĹĽej).
- [x] Repo `D:\Programowanie\minisharpNx` (lokalne git), import minisharp2 `50d20ec` bez 3DS/web/Android.
- [x] gcc z MSYS2 (`mingw-w64-x86_64-gcc`) â€“ `tools\test.ps1`: 449 ok.
- [x] Minimalny host Switcha `platform/switch/main_switch.c` (konsola libnx: A = `main.cs`, X = testy z karty,
      `tests/auto` = testy przy starcie i wyjĹ›cie, Stop = + i â’ razem, `Console.ReadLine` przez swkbd), `make switch`
      / `tools\nx_build.ps1` â†’ `build/MiniSharpNX.nro`; `tools/nx_tests.sh prepare|compare <sd>`.
- [x] Testy jÄ™zyka w emulatorze (2026-12-07, yuzu EA 4176: `yuzu-cmd.exe build\MiniSharpNX.nro`, karta
      `%APPDATA%\yuzu\sdmc`): **253 ok, 0 bĹ‚Ä™dĂłw**; 6 testĂłw hosta (`--grid/--hash/--press/--touch`) pominiÄ™tych â€“
      wrĂłcÄ… z ekranem i wejĹ›ciem (N2). Do sprawdzenia na konsoli: menu, A = `main.cs`, `ReadLine` przez swkbd, Stop.

### N1 â€“ jÄ™zyk (najpierw; zasada: poprawny C# dziaĹ‚a i u nas)
KolejnoĹ›Ä‡ propozycji (od najbardziej potrzebnych do gier i nauki):
1. [x] **PrzeciÄ…ĹĽanie operatorĂłw** (`public static Vector2 operator +(Vector2 a, Vector2 b)`) â€“ zrobione 2026-12-07
       (bez operatorĂłw konwersji `implicit`/`explicit`, `++`/`--`, `true`/`false` i jednoargumentowego `+`).
2. [x] **`Vector2` / `Vector3`** jako `struct` w bibliotece (`lib/vector.c`, napisane w MiniSharpie) â€“ zrobione 2026-12-07
       (bez indeksĂłw `v[0]`, `Equals`/`GetHashCode` i niejawnej zamiany Vector2 â†” Vector3 â€“ brak w jÄ™zyku).
3. [x] **WyjÄ…tki** â€“ zrobione 2026-12-07: `throw`, `throw;`, `try`/`catch (T e) when (...)`/`finally`, `throw` jako
       wyraĹĽenie (`??`, `?:`, `=>`), klasy w `lib/exception.c` (Exception, ArgumentException, â€¦); bĹ‚Ä™dy VM i funkcji
       wbudowanych to wyjÄ…tki do zĹ‚apania (bez `yield` w try/catch/finally i bez `StackTrace`).
4. [x] **Pliki binarne** â€“ zrobione 2026-12-07 (szczegĂłĹ‚y w â€žNotatki techniczneâ€ť) (przesuniÄ™te przed generyki â€“ decyzja 2026-12-07): `byte` i `byte[]` (z dawnego punktu 8),
       `File.ReadAllBytes/WriteAllBytes/ReadAllText/WriteAllText/Exists`, `FileStream` (`Seek`, `Position`, `Length`),
       `BinaryReader` (`ReadByte ReadBytes ReadInt16 ReadUInt16 ReadInt32 ReadSingle`, `EndOfStreamException`),
       `BinaryWriter`, `MemoryStream`, `GZipStream` (natywnie: zlib z `lib/third_party/stb_image.h`). ĹšcieĹĽki wzglÄ™dem
       folderu programu/projektu. Na koniec przykĹ‚ad-projekt: czytnik sprajtĂłw Fallout Tactics (archiwa `core/*.bos` to
       ZIP, w Ĺ›rodku `.spr` â€“ format w `D:\Programowanie\FreeFT\src\game\sprite_legacy.cpp`, czÄ™Ĺ›Ä‡ danych w gzipie),
       klatki zapisane do `.bmp`. W repo i CI tylko sztuczny plik w tym formacie (pliki gry sÄ… chronione), prawdziwe
       pliki â€“ test rÄ™czny u uĹĽytkownika (`C:\Program Files (x86)\Steam\steamapps\common\Fallout Tactics`).
5. [x] **WĹ‚asne generyki** (fundament pod LINQ), krokami:
       a. [x] klasy/struktury/interfejsy generyczne (`class Stos<T>`, `Para<K, V>`, `Stos<int>.Pole`, `default(T)`,
          `default`) â€“ zrobione 2026-12-07 (monomorfizacja: `lang/comp_generic.c`; `where` czytane, niesprawdzane);
       b. [x] metody generyczne `T Max<T>(T a, T b)` z wnioskowaniem typĂłw z argumentĂłw (`Max(3, 5)`) i jawnie `Max<int>(...)`
          â€“ zrobione 2026-12-07 (teĹĽ typ wyniku lambdy: `Mapuj(x => "#" + x)` â†’ `U = string`; bez virtual/interfejsĂłw);
       c. [x] ograniczenia `where T : class / struct / new() / IFoo / Baza` â€“ sprawdzane przy uĹĽyciu, `new T()`;
          `IComparable<T>`/`CompareTo` dla `int`, `float`, `string` â€“ zrobione 2026-12-07;
       d. [x] `IEnumerable<T>` (List, tablice, wĹ‚asne klasy z `yield return`) i `Func<T, R>` jako zwykĹ‚e typy
          w parametrach metod generycznych â€“ wtedy LINQ to biblioteka w MiniSharpie (`lib/`), jak strumienie.
          Zrobione 2026-12-07 (leniwe iteratory na korutynach; bez `yield` w try i we wĹ‚aĹ›ciwoĹ›ciach).
6. [x] **Mini LINQ** na `List`/tablicach: `Where Select OrderBy OrderByDescending First FirstOrDefault Any All Count
       Sum Min Max ToList ToArray` â€“ zrobione 2026-12-07, leniwie jak w .NET (`lib/linq.c`, metody rozszerzajÄ…ce;
       bez skĹ‚adni zapytaĹ„, `GroupBy`, `Join`, `ThenBy`).
7. [x] **Dopasowanie wzorcĂłw**: `case Boss b:`, `case int n when n > 5:`, wyraĹĽenie `switch` (`x switch { ... }`)
       â€“ zrobione 2026-12-07 (teĹĽ relacyjne, `and/or/not`, wzorce wĹ‚aĹ›ciwoĹ›ci; bez krotek i list).
8. [x] Typy liczbowe na 64-bitowym Switchu: prawdziwy `double`, `long` â€“ zrobione 2026-12-07 (wariant â€žĹ‚agodnyâ€ť:
       `Math.*` daje `double`, `Mathf` `float`, literaĹ‚ `0.5` wchodzi do `float`; `V_LONG`/`V_DOUBLE`, `OP_LOP`/`OP_DOP`/`OP_CONV`).
9. [ ] Drobne: inicjalizatory obiektĂłw `new X { a = 1 }`, `params`, krotki `(int, int)`, `nameof`, `StringBuilder`,
       `string.Format` i `{x:F2}` w `$""`, `Console.ReadKey`/`CursorVisible`, sortowanie napisĂłw po polsku,
       indeksery `this[int i]`, `object`/`Equals`, operatory konwersji `implicit`/`explicit`.
       Zrobione 2026-12-07: inicjalizatory, `params`, `nameof`, formaty liczb + `string.Format` + `StringBuilder`
       (`lib/format.c`), indeksery, sortowanie po polsku, `ReadKey`/`CursorVisible`, krotki (`lang/comp_tuple.c`). **ZostaĹ‚y: `object`/`Equals`,
       `implicit`/`explicit`.**
10. [ ] Biblioteka: `Directory`/`Path` (`Audio` przeniesione do N2 â€“ decyzja 2026-12-07: potrzebuje backendu SDL2).

### N2 â€“ platforma Switch (ekran, wejĹ›cie, dĹşwiÄ™k)
- [x] Menu hosta (konsola tekstowa): lista programĂłw `.cs` i projektĂłw (folderĂłw) z `sdmc:/minisharpnx`
      (`app/files.c`), gĂłra/dĂłĹ‚/L/R, A = uruchom, Y = odĹ›wieĹĽ; `lib/<Nazwa>` = wspĂłlne biblioteki (`using Nazwa;`),
      przy pierwszym starcie przykĹ‚ad `example/` + `lib/Score` â€“ zrobione 2026-12-07.
- [ ] Backend `GfxBackend` na Switchu i PC: **SDL2 + `SDL_Renderer`** (decyzja 2026-12-07) â€“
      **jeden ekran** 1280Ă—720 (`Gfx.Layout(Layout.Fill)`; decyzja 2026-12-07: bez dwĂłch ekranĂłw 3DS i widokĂłw logicznych); czcionka TTF (polskie litery).
- [ ] `Audio` (logika w `lib/`, dĹşwiÄ™k przez SDL2) â€“ przeniesione z N1.10.
- [ ] `Input`: Joy-Cony / Pro Controller (mapowanie `Btn.*`, `ZL`/`ZR`, gaĹ‚ki), dotyk w trybie przenoĹ›nym.
- [ ] Testy na PC dalej przez `swgfx` (hash obrazu).

### N3 â€“ edytor (po decyzji GUI)
- [ ] Warstwa GUI (ImGui: `imgui_impl_sdl2` + `imgui_impl_sdlrenderer2` na PC i Switchu), okno kodu z `ImGuiColorTextEdit` + usĹ‚uga jÄ™zyka
      (`lang/service.h`: kolory, podpowiedzi, sygnatury, bĹ‚Ä™dy z liniÄ…), pliki/projekty, Run, terminal, Help z `sdk/docs`.
- [ ] Klawiatura: USB/BT na Switchu, swkbd, ekranowa (dotyk).
- [ ] Edytor grafu Bolt (`imgui-node-editor`), model i generator w C (`graph/`).

## Decyzje uĹĽytkownika
- 2026-12-07: **baza minisharp2 potwierdzona**; **kolejnoĹ›Ä‡ N1 potwierdzona** (operatory â†’ Vector â†’ wyjÄ…tki â†’ pliki binarne â†’ generyki â†’ LINQ â†’ wzorce).
- 2026-12-07: repo na GitHubie https://github.com/MariuszOnik/minisharpNX â€“ kaĹĽdy commit od razu `git push`;
  Actions (`.github/workflows/build.yml`): testy PC, `.nro`, przy pushu na `main` wydanie `build-<nr>` jako najnowsze
  (`/releases/latest`). Po pushu sprawdĹş, czy build przeszedĹ‚ (API: `/repos/MariuszOnik/minisharpNX/actions/runs`).

- 2026-12-07: **pliki binarne przed generykami** (nowy punkt N1.4: `byte`, `File`, `FileStream`, `BinaryReader`,
  `MemoryStream`, `GZipStream`, przykĹ‚ad czytnika sprajtĂłw Fallout Tactics); **wybĂłr projektu w menu Switcha** od razu.
  UkĹ‚ad karty: `sdmc:/minisharpnx/<Projekt>/`, pojedyncze programy `*.cs` obok, wspĂłlne biblioteki `lib/<Nazwa>/`.

- 2026-12-07: **`double` â€“ wariant â€žĹ‚agodnyâ€ť zatwierdzony** (N1.7, realizacja po LINQ): prawdziwy 64-bitowy `double`, `Math.*` zwraca `double` jak w C#, `Mathf`
  zostaje `float`; literaĹ‚ bez `f` przypisany do `float` dalej dziaĹ‚a (`float x = 0.5;` â€“ uĹ‚atwienie MiniSharpa),
  `float y = Math.Sin(a);` = czytelny bĹ‚Ä…d z podpowiedziÄ… `(float)` / `Mathf.Sin`. Wypisywanie `double` jak w .NET
  (`0.1 + 0.2` â†’ `0.30000000000000004`) â€“ czÄ™Ĺ›Ä‡ testĂłw i przykĹ‚adĂłw do poprawy.

- 2026-12-07: **GUI = Dear ImGui** (borealis odrzucony): edytor kodu `ImGuiColorTextEdit` + nasza usĹ‚uga jÄ™zyka,
  graf Bolt na `imgui-node-editor`, backend SDL2 + OpenGL ES (`switch-sdl2`, `switch-mesa` z dkp-pacman) â€“ ten sam
  edytor na PC (Windows) i na Switchu. Gry dalej rysujÄ… przez `GfxBackend` (lib/gfx.h), niezaleĹĽnie od ImGui.

- 2026-12-07: **backend grafiki = SDL2** (`switch-sdl2` z dkp-pacman; raylib-nx i goĹ‚e OpenGL odrzucone): okno, pad,
  dotyk, dĹşwiÄ™k i rysowanie 2D przez `SDL_Renderer` za naszym `GfxBackend`; ImGui przez `imgui_impl_sdl2` +
  `imgui_impl_sdlrenderer2` w tym samym oknie (PC i Switch). Shadery/3D kiedyĹ› = drugi backend na OpenGL, bez zmian w `Gfx`.
- 2026-12-07: **Switch = jeden ekran** 1280Ă—720 (N2): bez emulowania dwĂłch ekranĂłw 3DS jako widokĂłw logicznych.
- 2026-12-07: **logi**: na konsoli `nxlink -s` (`tools\nx_link.ps1`, wyjĹ›cie na ĹĽywo na PC), awaryjnie zawsze plik
  `sdmc:/minisharpnx/log.txt` (dopisywany, `fflush` po kaĹĽdym wpisie, `log.old.txt` powyĹĽej 512 KB) â€“ zrobione.

## Do decyzji uĹĽytkownika
- (nic otwartego)

## Stan na koniec sesji 2026-12-07 (notatka dla nastÄ™pnej sesji)
- Repo `D:\Programowanie\minisharpNx`, GitHub `MariuszOnik/minisharpNX`.
- Testy PC: 656 ok (`tools\test.ps1`, N1.9 krotki). Switch w yuzu: 317 ok, 6 testĂłw hosta pominiÄ™tych (`tools/nx_tests.sh`).
- Sloty pĂłl statycznych: najpierw klasy biblioteki (`fromSource`), potem programu (`compiler.c`, pÄ™tla pĂłl) â€“ REPL
  dokĹ‚ada pola do `Repl` z kaĹĽdÄ… liniÄ… i `vm_set_program` zachowuje wczeĹ›niejsze sloty.
- **Prawdziwa konsola** (FW 20.3.0, AtmosphĂ¨re 1.9.3): 293 ok (2026-12-07, N1.4d); `.nro` i testy przez FTP (`tools/nx_ftp.sh push|pull`,
  tylko zmienione pliki), start przez nxlink (`tools\nx_link.ps1` albo `nxlink -s -a 192.168.1.22`) z logiem na ĹĽywo â€“ dziaĹ‚a.
- N1.1 operatory zrobione: parser (`lang/parser.c`, sĹ‚owo kontekstowe `operator` â†’ metoda statyczna o nazwie
  `"operator +"`, `operator_method_name` w `ast.h`), walidacja w `compiler.c` (pary, parametr wĹ‚asnego typu),
  wybĂłr przeciÄ…ĹĽenia `user_op` w `comp_expr.c` (woĹ‚any z `arith`/`bitwise`/`compare_op` i `E_UNARY`).
- N1.2 wektory zrobione: `lib/vector.c` (tekst C# rejestrowany przez `ms_register_source` + ukryta natywna `Mathf.__F2`
  do `ToString` w formacie Unity `(1.00, 2.00)`, `-0.00` â†’ `0.00`). `ci_build` (`lang/codeindex.c`) indeksuje teĹĽ
  ĹşrĂłdĹ‚a biblioteki; klasa projektu o tej samej nazwie je zasĹ‚ania (jak w kompilatorze). Testy: `tests/vector.cs`,
  `vector_own.cs`, `ci/ci_vector`, `unit/test_service.c`; dokumentacja `sdk/docs/20-wektory.md`.
- Poprawiony bĹ‚Ä…d REPL: `replVars` widoczne tylko w klasie `Repl` (`c->replCls`), wczeĹ›niej zasĹ‚aniaĹ‚y pola innych klas.
- Braki jÄ™zyka zauwaĹĽone przy wektorach (kandydaci do N1.8): indeksery `this[int i]`, typ `object` i `Equals(object)`,
  operatory konwersji `implicit`/`explicit`.
- N1.3 wyjÄ…tki zrobione. VM: tablica handlerĂłw w kaĹĽdej `Func` ([start, end, handler], najgĹ‚Ä™bszy pierwszy),
  `throw` szuka w ramkach od gĂłry do `startFp` bieĹĽÄ…cego `vm_run` (`ex_unwind`), handler czyĹ›ci stos do lokalnych.
  ZagnieĹĽdĹĽone uruchomienia (ToString, lambdy Sort/ForEach, korutyny) koĹ„czÄ… siÄ™ z `vm->pendingEx` i `FAILED()`
  rzuca go dalej w pÄ™tli wyĹĽej. BĹ‚Ä™dy `FAIL(...)` i natywnych â†’ wyjÄ…tek przez tabelÄ™ prefiksĂłw komunikatĂłw
  (`EX_MSGS` w `lang/vm.c`); krytyczne (pamiÄ™Ä‡, stos, Stop, internal) nie. Kompilator (`compile_try` w
  `comp_stmt.c`): `finally` skompilowany raz jako podprogram (`OP_JIND` + ukryty slot z adresem powrotu),
  `return`/`break`/`continue` przechodzÄ… przez `leave_trys`. NieobsĹ‚uĹĽony: â€žline N (F): Klasa: Messageâ€ť
  (jak wczeĹ›niej dla bĹ‚Ä™dĂłw VM), `throw;` zachowuje liniÄ™ pierwszego rzutu (ukryte pole `__error`).
  Przy okazji: `base.ToString()` w klasie bez bazy = nazwa klasy (jak `object.ToString()`).
- Menu hosta Switcha: lista programĂłw i projektĂłw z `app/files.c` (pomija `tests docs themes logs lib`); A = uruchom.
  Sprawdzone w yuzu tylko tworzenie przykĹ‚adu (przyciski menu â€“ do sprawdzenia na konsoli).
- Host Switcha to na razie tylko konsola tekstowa libnx (`platform/switch/main_switch.c`): bez grafiki i wejĹ›cia
  dla gier â€“ to etap N2.
- Ĺšrodowisko: gcc w `C:\msys64\mingw64` (pacman); `gh` nie jest zainstalowany â€“ stan CI przez `curl` do API.
  OstrzeĹĽenie przy `git push` o `MinecraftCloneNX\...\gh.exe` to stary helper w globalnym gitconfig â€“ niegroĹşne.

## NastÄ™pny krok
1. **N1.9 â€“ `object`/`Equals`**, potem **`implicit`/`explicit`** â†’ N1.9 zamkniÄ™te.
2. **N1.10** â€“ biblioteka: `Directory`/`Path`.
3. **N2** â€“ grafika, dĹşwiÄ™k (`Audio`) i wejĹ›cie na Switchu (SDL2, jeden ekran 1280Ă—720, pad, dotyk) â€“ szczegĂłĹ‚y w sekcji N2 i w decyzjach.
4. **N3** â€“ edytor (Dear ImGui); w nim teĹĽ podpowiedzi elementĂłw krotek (`lang/codeindex.c` czyta tekst, krotek jeszcze nie zna).

## Notatki techniczne z etapĂłw (do zajrzenia przy pracy w danym miejscu)
- **N1.9 krotki (2026-12-07).** `lang/comp_tuple.c`: typ krotki = `T_STRUCT` z `Type.tup` (liczba elementĂłw),
   `params` (typy), `enames` (nazwy); klasa struktury na kaĹĽdÄ… listÄ™ typĂłw elementĂłw (pola `Item1..`), dopisana za klasami
   programu (`c->classes` ma zapas `TUPLE_CLASSES`), w `finish_tuples` dostaje `ClassRT` i `ToString` w bajtkodzie
   (enumy po nazwie, `ToString` klas). Parser: `TypeNode.base == TK_LPAREN`, `E_TUPLE`, deklaracje w rozkĹ‚adaniu jako
   `E_OUT` z `op = 2`, `foreach (var (a, b) in xs)` obniĹĽone do ukrytej `$fe<zagnieĹĽdĹĽenie>` (`isDefault` dla drukarki).
   RozkĹ‚adanie: `deconstruct` w `comp_expr.c`; `==`: `tuple_compare`; konwersje element po elemencie: `tuple_convert`.
   Braki: wzorce krotek w `switch`, `Equals`/`GetHashCode` na krotce, `Deconstruct` we wĹ‚asnych klasach, podpowiedzi edytora.
- **N1.4 pliki binarne (2026-12-07).** (a) `byte`, `byte[]`; (b) `File`/`Directory`; (c) strumienie,
   `IDisposable`, `using`, `sbyte/short/ushort`; (d) `lib/compress.c`: `GZipStream`/`ZLibStream`/`DeflateStream`
   (rozpakowanie stb_image, pakowanie wĹ‚asnym koderem: LZ77 + staĹ‚e kody Huffmana) i `Png.Save/Encode` (RGBA,
   filtr wybierany dla kaĹĽdego wiersza); (e) przykĹ‚ad `sdk/examples/SprajtyFT` â€“ czytnik sprajtĂłw Fallout Tactics
   (`czytnik/FtSprite.cs` przez `uses.txt`, 4 warstwy z wĹ‚asnymi paletami, RLE `<zar>`), sztuczny `przyklad.spr`
   z `tools/make_ft_sample.py` (Python, niezaleĹĽnie od MiniSharpa). Sprawdzone na prawdziwych plikach z gry
   (`MutantDog.spr`: 15 animacji Ă— 8 kierunkĂłw, ok. 1,6 s na PC). PrzykĹ‚ady z `tests/expected/example_<nazwa>.txt`
   sÄ… uruchamiane jak projekty (PC w `build/examples/`, PNG porĂłwnane bajt w bajt; Switch jako `example_<nazwa>`).
   Braki zauwaĹĽone przy N1.4 (kandydaci do N1.8): `using` na klasie bez `IDisposable` kompiluje siÄ™;
   `byte/int.ToString("X2")` (formaty liczb); `Directory.GetFiles`; `long`; sumy kontrolne przy rozpakowaniu,
   gzip z kilku czĹ‚onĂłw; czytanie ZIP (`.bos`) wprost â€“ `DeflateStream` juĹĽ jest, brakuje `ZipArchive`.
- **N1.5 wĹ‚asne generyki (2026-12-07).** Jak dziaĹ‚ajÄ… metody generyczne (N1.5b): szablon = `GTmpl` (`C.gtmpls`, poza `CClass.methods`); `find_call` â†’
   `gen_cands` wnioskuje typy (`unify` po ksztaĹ‚cie TypeNode: `T`, `T[]`, `List<T>`, `Dictionary`, `Func/Action`,
   klasy generyczne i ich bazy; potem lambdy: `peek_lambda` z wynikiem `tInfer`), `pick_overload` (nie-generyczna
   wygrywa remis), `gen_instance` robi instancjÄ™ â€žMax<int>â€ť z nowym slotem (`new_func`: `P->funcs` roĹ›nie przez
   realloc, stÄ…d indeksy zamiast wskaĹşnikĂłw w `peek_type`/`compile_lambda`), kolejka `C.ginst` kompilowana po
   `compile_static_init`; `C.gm` = instancja, ktĂłrej `T` rozwiÄ…zuje `type_param` (przed `T` klasy). `peek_type`
   cofa teĹĽ instancje zrobione w podglÄ…dzie. BĹ‚Ä…d w instancji ma dopisek `(in 'Dl<int>')`.
   Znane braki: nieuĹĽyty szablon nie jest sprawdzany; printer gubi `where`;
   `IEnumerator.MoveNext/Current` rÄ™cznie nie dziaĹ‚a; `new T()` dla `T = int` = bĹ‚Ä…d; metoda generyczna nie moĹĽe byÄ‡
   virtual/abstract ani w interfejsie, ani wartoĹ›ciÄ… (`Func<int,int> f = Id<int>;`); `Stos<T>` z `T` metody dziaĹ‚a
   tylko, gdy program pisze gdzieĹ› indziej `Stos<int>` (klasy powstajÄ… przed kompilacjÄ…); edytor nie podstawia `T`
   w typie wyniku (`Narz.Id("a").` nic nie podpowiada).
