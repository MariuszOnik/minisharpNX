# Plan: MiniSharpNX – MiniSharp na Nintendo Switch

**Ten plik jest źródłem prawdy o stanie prac – czytaj go na początku każdej sesji i aktualizuj na końcu.**
Zlecenie użytkownika: [docs/ZLECENIE.md](docs/ZLECENIE.md). Architektura rdzenia: [docs/ARCHITEKTURA.md](docs/ARCHITEKTURA.md).
Dev log: [docs/DEVLOG.md](docs/DEVLOG.md) (historia MiniSharp2 + wpisy NX od 2026-12-07).

## Zasady pracy

1. Na start sesji przeczytaj ten plik i weź **jeden** punkt z „Następny krok”.
2. Po każdym punkcie: `tools\test.ps1` (testy PC) i `tools\nx_build.ps1` (build `.nro`) przechodzą → odhacz,
   1–3 zdania do DEVLOG, commit i `git push` (GitHub Actions buduje `.nro` i wydanie).
3. Zasada języka bez zmian: **program poprawny w C# działa i u nas** (podzbiór C#, nie dialekt).
4. Każda zmiana języka idzie z testami (`tests/*.cs` + `expected/`, `tests/errors/`) i – gdy jest co opisać –
   z rozdziałem w `sdk/docs/` (przykłady z ` ```wynik ` sprawdza `make test`).
5. Pliki `.cs` bez BOM. Rdzeń (lang/, lib/) bez nagłówków platformy – Switch to tylko `platform/switch` (+ GUI).

## Porównanie: minisharp (v1) i minisharp2 – co bierzemy

| | **minisharp** (`D:\Programowanie\minisharp`, 44 commity) | **minisharp2** (`D:\Programowanie\minisharp2`, 109 commitów) |
|---|---|---|
| Budowa | jeden `src/` (compiler.c 3000+ linii, natives.c jedna tabela) | warstwy `lang/ lib/ platform/ app/ modules/`, rejestracja tabel, kompilator w 6 plikach |
| Język | v2/v3: klasy, dziedziczenie, lambdy, zdarzenia, korutyny, List/Dictionary | wszystko z v1 **plus**: modyfikatory dostępu, `ref`/`out`, parametry domyślne, `int[,]`, `char` = Unicode, `enum`/`struct`, właściwości, przestrzenie nazw z aliasami, `$"..."`, `string.Join`, `Console.ReadLine` (VM się wstrzymuje), Stop, refleksja w C, moduły |
| Testy | ok. 50 grup | **449 sprawdzeń** (język, błędy, projekty, podpowiedzi, printer, terminal, przykłady z dokumentacji) |
| Narzędzia | edytor, terminal, graf A i B, web, Help | edytor tekstu + usługa języka, terminal, menu, Help z `sdk/docs` (19 rozdziałów), `app/ui.h` – UI bez libctru („nowa konsola = nowy `platform/<konsola>`”) |
| Biblioteka | `Audio`, `File`, `Gfx.NewImage`, graf Bolt (`fgraph.c`, `bolt.c`) | brak `Audio` i `File` (zaplanowane), graf jeszcze nieprzeniesiony |

**Decyzja (potwierdzona 2026-12-07): baza = minisharp2** (commit `50d20ec`) – przeniesiony do
tego repo w całości oprócz `platform/3ds`, web i Androida. Z minisharp (v1) bierzemy później, z przeglądem:
`Audio` (wzór `media_3ds.c`), `File.*`, przykłady (`snake`, `particles`, `loch`, `kurs`, `Kosmos`), model grafu Bolt
(`fgraph.c`, `json.c` – logika bez UI) i treść kursu z `sdk/Help.txt`.

## GUI: borealis czy Dear ImGui – rekomendacja

| | **borealis** (XITRIX) | **Dear ImGui** (+ rozszerzenia) |
|---|---|---|
| Język | C++17, układ z XML, NanoVG | C++ (rdzeń ~5 plików), tryb natychmiastowy; z C przez `cimgui` albo cienką warstwę C++ |
| Wygląd | jak menu systemowe Switcha (listy, karty, ustawienia) | narzędziowy (okna, panele, docking) – da się ostylować |
| Edytor kodu | **brak** – trzeba pisać od zera | `ImGuiColorTextEdit` (kolorowanie, kursory, zaznaczanie, undo) – podpinamy naszą usługę języka |
| Edytor grafu (Bolt) | brak | `imgui-node-editor` / `imnodes` – węzły, porty, kable, pan/zoom (lista w *Useful Extensions*) |
| Edytor map / inspektor (PLAN-ISO) | trudny | naturalny (drzewo sceny, inspektor pól z refleksji) |
| Dotyk / pad | pad i dotyk jak w systemie, bardzo dobrze | mysz/klawiatura natywnie; pad przez `ImGuiConfigFlags_NavEnableGamepad`, dotyk = mysz (trzeba dopracować przewijanie palcem i większe kontrolki) |
| Na PC | działa (GLFW) | działa (SDL2/GLFW) – **ten sam edytor na Windows** do pracy i testów |
| Na Switchu | SDL2/GLFW + OpenGL (deko3d eksperymentalnie) | backend SDL2 + OpenGL ES 3 (`switch-sdl2`, `switch-mesa` z dkp-pacman) albo deko3d |

**Rekomendacja: Dear ImGui** dla edytora (kod, graf, inspektor, Help) – borealis jest świetny do „aplikacji jak z
systemu”, ale nie ma niczego, co nam najbardziej potrzebne (edytor tekstu z kolorowaniem i edytor węzłów), a nasza
logika (usługa języka, podpowiedzi, model grafu) i tak jest w C. Z borealisa można ewentualnie wziąć styl
(kolory, fonty, wielkość pól pod palec). Gry rysują przez `GfxBackend` (lib/gfx.h) – ten sam backend SDL2/GL co ImGui,
ale niezależnie od niego. Istniejące `app/` (edytor rysowany przez `ui.h`) zostaje jako zapas i do testów logiki.
**Decyzja użytkownika 2026-12-07: Dear ImGui.**

## Etapy

### N0 – start (2026-12-07)
- [x] Przegląd minisharp i minisharp2, porównanie i rekomendacja GUI (wyżej).
- [x] Repo `D:\Programowanie\minisharpNx` (lokalne git), import minisharp2 `50d20ec` bez 3DS/web/Android.
- [x] gcc z MSYS2 (`mingw-w64-x86_64-gcc`) – `tools\test.ps1`: 449 ok.
- [x] Minimalny host Switcha `platform/switch/main_switch.c` (konsola libnx: A = `main.cs`, X = testy z karty,
      `tests/auto` = testy przy starcie i wyjście, Stop = + i − razem, `Console.ReadLine` przez swkbd), `make switch`
      / `tools\nx_build.ps1` → `build/MiniSharpNX.nro`; `tools/nx_tests.sh prepare|compare <sd>`.
- [x] Testy języka w emulatorze (2026-12-07, yuzu EA 4176: `yuzu-cmd.exe build\MiniSharpNX.nro`, karta
      `%APPDATA%\yuzu\sdmc`): **253 ok, 0 błędów**; 6 testów hosta (`--grid/--hash/--press/--touch`) pominiętych –
      wrócą z ekranem i wejściem (N2). Do sprawdzenia na konsoli: menu, A = `main.cs`, `ReadLine` przez swkbd, Stop.

### N1 – język (najpierw; zasada: poprawny C# działa i u nas)
Kolejność propozycji (od najbardziej potrzebnych do gier i nauki):
1. [x] **Przeciążanie operatorów** (`public static Vector2 operator +(Vector2 a, Vector2 b)`) – zrobione 2026-12-07
       (bez operatorów konwersji `implicit`/`explicit`, `++`/`--`, `true`/`false` i jednoargumentowego `+`).
2. [x] **`Vector2` / `Vector3`** jako `struct` w bibliotece (`lib/vector.c`, napisane w MiniSharpie) – zrobione 2026-12-07
       (bez indeksów `v[0]`, `Equals`/`GetHashCode` i niejawnej zamiany Vector2 ↔ Vector3 – brak w języku).
3. [x] **Wyjątki** – zrobione 2026-12-07: `throw`, `throw;`, `try`/`catch (T e) when (...)`/`finally`, `throw` jako
       wyrażenie (`??`, `?:`, `=>`), klasy w `lib/exception.c` (Exception, ArgumentException, …); błędy VM i funkcji
       wbudowanych to wyjątki do złapania (bez `yield` w try/catch/finally i bez `StackTrace`).
4. [x] **Pliki binarne** – zrobione 2026-12-07 (szczegóły w „Notatki techniczne”) (przesunięte przed generyki – decyzja 2026-12-07): `byte` i `byte[]` (z dawnego punktu 8),
       `File.ReadAllBytes/WriteAllBytes/ReadAllText/WriteAllText/Exists`, `FileStream` (`Seek`, `Position`, `Length`),
       `BinaryReader` (`ReadByte ReadBytes ReadInt16 ReadUInt16 ReadInt32 ReadSingle`, `EndOfStreamException`),
       `BinaryWriter`, `MemoryStream`, `GZipStream` (natywnie: zlib z `lib/third_party/stb_image.h`). Ścieżki względem
       folderu programu/projektu. Na koniec przykład-projekt: czytnik sprajtów Fallout Tactics (archiwa `core/*.bos` to
       ZIP, w środku `.spr` – format w `D:\Programowanie\FreeFT\src\game\sprite_legacy.cpp`, część danych w gzipie),
       klatki zapisane do `.bmp`. W repo i CI tylko sztuczny plik w tym formacie (pliki gry są chronione), prawdziwe
       pliki – test ręczny u użytkownika (`C:\Program Files (x86)\Steam\steamapps\common\Fallout Tactics`).
5. [x] **Własne generyki** (fundament pod LINQ), krokami:
       a. [x] klasy/struktury/interfejsy generyczne (`class Stos<T>`, `Para<K, V>`, `Stos<int>.Pole`, `default(T)`,
          `default`) – zrobione 2026-12-07 (monomorfizacja: `lang/comp_generic.c`; `where` czytane, niesprawdzane);
       b. [x] metody generyczne `T Max<T>(T a, T b)` z wnioskowaniem typów z argumentów (`Max(3, 5)`) i jawnie `Max<int>(...)`
          – zrobione 2026-12-07 (też typ wyniku lambdy: `Mapuj(x => "#" + x)` → `U = string`; bez virtual/interfejsów);
       c. [x] ograniczenia `where T : class / struct / new() / IFoo / Baza` – sprawdzane przy użyciu, `new T()`;
          `IComparable<T>`/`CompareTo` dla `int`, `float`, `string` – zrobione 2026-12-07;
       d. [x] `IEnumerable<T>` (List, tablice, własne klasy z `yield return`) i `Func<T, R>` jako zwykłe typy
          w parametrach metod generycznych – wtedy LINQ to biblioteka w MiniSharpie (`lib/`), jak strumienie.
          Zrobione 2026-12-07 (leniwe iteratory na korutynach; bez `yield` w try i we właściwościach).
6. [x] **Mini LINQ** na `List`/tablicach: `Where Select OrderBy OrderByDescending First FirstOrDefault Any All Count
       Sum Min Max ToList ToArray` – zrobione 2026-12-07, leniwie jak w .NET (`lib/linq.c`, metody rozszerzające;
       bez składni zapytań, `GroupBy`, `Join`, `ThenBy`).
7. [x] **Dopasowanie wzorców**: `case Boss b:`, `case int n when n > 5:`, wyrażenie `switch` (`x switch { ... }`)
       – zrobione 2026-12-07 (też relacyjne, `and/or/not`, wzorce właściwości; bez krotek i list).
8. [x] Typy liczbowe na 64-bitowym Switchu: prawdziwy `double`, `long` – zrobione 2026-12-07 (wariant „łagodny”:
       `Math.*` daje `double`, `Mathf` `float`, literał `0.5` wchodzi do `float`; `V_LONG`/`V_DOUBLE`, `OP_LOP`/`OP_DOP`/`OP_CONV`).
9. [x] Drobne: inicjalizatory obiektów `new X { a = 1 }`, `params`, krotki `(int, int)`, `nameof`, `StringBuilder`,
       `string.Format` i `{x:F2}` w `$""`, `Console.ReadKey`/`CursorVisible`, sortowanie napisów po polsku,
       indeksery `this[int i]`, `object`/`Equals`, operatory konwersji `implicit`/`explicit`.
       Zrobione 2026-12-07: inicjalizatory, `params`, `nameof`, formaty liczb + `string.Format` + `StringBuilder`
       (`lib/format.c`), indeksery, sortowanie po polsku, `ReadKey`/`CursorVisible`, krotki (`lang/comp_tuple.c`),
       `object`/`Equals`/`GetHashCode` (szczegóły w „Notatki techniczne”), operatory konwersji `implicit`/`explicit`.
10. [x] Biblioteka: `Directory`/`Path` – zrobione 2026-12-08 (`Audio` przeniesione do N2 – decyzja 2026-12-07: potrzebuje backendu SDL2).
       Braki: `Path.GetFullPath`, `Directory.GetCurrentDirectory`, `FileInfo`/`DirectoryInfo`, daty plików.

### N2 – platforma Switch (ekran, wejście, dźwięk)
- [x] Menu hosta (konsola tekstowa): lista programów `.cs` i projektów (folderów) z `sdmc:/minisharpnx`
      (`app/files.c`), góra/dół/L/R, A = uruchom, Y = odśwież; `lib/<Nazwa>` = wspólne biblioteki (`using Nazwa;`),
      przy pierwszym starcie przykład `example/` + `lib/Score` – zrobione 2026-12-07.
- [x] Ekran gry w Studio (2026-12-08): `gui/studio_game.cpp` – `GfxBackend` nagrywa polecenia `Draw`, Studio odtwarza je
      przez ImGui (ImDrawList; obrazki = tekstury SDL, trójkąty bez wygładzania) w 1280×720 dopasowanym do okna, Stop/Konsola
      w rogu, + i - razem albo Esc = Stop; `Update` 60/s przez `lib_frame_steps` (też na monitorze 144 Hz); pad i klawiatura
      PC → `Btn.*` (gałka = krzyżak, ZL/ZR osobno od 2026-12-08), dotyk/mysz → `Input.Touch`. Nowe program bez `Gfx.Layout` na
      jednym ekranie = `Layout.Fill` (`layoutKind = -1`, swgfx z dwoma ekranami bez zmian). `Gfx.Triangle`, `Gfx.Quad`
      (`GfxBackend.triangles`, swgfx wypełnia programowo). Moduł **`Iso`** (`modules/iso/iso.c`: `IsoWorld`/`IsoObject`
      w C# nad `__Iso.*`, `DrawBox` = góra + dwie ściany w odcieniach), test `tests/iso_world.cs`, rozdział 30,
      przykład `sdk/examples/IsoMiasto` (wbudowany w `.nro`, zapisywany na kartę, gdy brak folderu). Jeszcze nie: dźwięk.
- [x] Sprajty w iso (2026-12-08): przykład `sdk/examples/IsoMiastoGrafika` – arkusz `miasto.png` (7×8 komórek 132×128,
      składa go `tools/kenney_atlas.py` z paczek Kenney CC0 w `D:\Programowanie\assets`), budynki z parteru + pięter
      (co 36 px) + dachu, auta jeżdżą po ulicach z wyborem skrętu na skrzyżowaniach; `IsoMiasto` (klocki) zostaje jako
      wzorzec. Wbudowane przykłady w `main_switch.c` to tabela `EXAMPLES` (makro `EX_FILE`, też pliki binarne).
- [ ] Backend `GfxBackend` na Switchu i PC: **SDL2 + `SDL_Renderer`** (decyzja 2026-12-07) –
      **jeden ekran** 1280×720 (`Gfx.Layout(Layout.Fill)`; decyzja 2026-12-07: bez dwóch ekranów 3DS i widoków logicznych); czcionka TTF (polskie litery).
- [x] `Audio` (2026-12-08): `lib/audio.c` – własny mikser 48 kHz stereo (31 efektów + kanał muzyki, przeliczanie
      częstotliwości, obcinanie zamiast przepełnienia), WAV 8/16/24/32/float i OGG (stb_vorbis w `lib/third_party`),
      `Audio.Load/Play/PlayLoop/Stop/StopAll/Playing/Length/Volume/Music/StopMusic/Tone` + `Wave.*`. Host daje tylko
      `AudioBackend` (lock/unlock) i woła `lib_audio_mix` – Studio: urządzenie SDL w `studio_game.cpp`; Stop programu
      = `lib_audio_stop_all`, nowy program = `lib_audio_reset` (z `lib_gfx_reset`). Testy `tests/audio.cs`,
      `tests/unit/test_audio.c` (próbki z miksera), sprawdzenie w Studio: `SDL_AUDIODRIVER=disk`. Rozdział 31,
      przykład `Dzwieki` (pianinko na `Audio.Tone`). Jeszcze nie: strumieniowanie długiej muzyki (cała w pamięci).
- [x] `Input` (2026-12-08): `Btn.ZL/ZR/LeftStick/RightStick` (osobne bity, ZL/ZR już nie udają L/R),
      `Input.StickX/StickY/RightStickX/RightStickY` (`lib_input_sticks`, martwa strefa 0.12, strzałki PC = lewa gałka).
- [ ] Testy na PC dalej przez `swgfx` (hash obrazu).

### N3 – edytor (po decyzji GUI)
- [ ] Warstwa GUI (ImGui: `imgui_impl_sdl2` + `imgui_impl_sdlrenderer2` na PC i Switchu), okno kodu z `ImGuiColorTextEdit` + usługa języka
      (`lang/service.h`: kolory, podpowiedzi, sygnatury, błędy z linią), pliki/projekty, Run, terminal, Help z `sdk/docs`.
- [ ] Klawiatura: USB/BT na Switchu, swkbd, ekranowa (dotyk).
- [ ] Edytor grafu Bolt (`imgui-node-editor`), model i generator w C (`graph/`).

## Decyzje użytkownika
- 2026-12-07: **baza minisharp2 potwierdzona**; **kolejność N1 potwierdzona** (operatory → Vector → wyjątki → pliki binarne → generyki → LINQ → wzorce).
- 2026-12-07: repo na GitHubie https://github.com/MariuszOnik/minisharpNX – każdy commit od razu `git push`;
  Actions (`.github/workflows/build.yml`): testy PC, `.nro`, przy pushu na `main` wydanie `build-<nr>` jako najnowsze
  (`/releases/latest`). Po pushu sprawdź, czy build przeszedł (API: `/repos/MariuszOnik/minisharpNX/actions/runs`).

- 2026-12-07: **pliki binarne przed generykami** (nowy punkt N1.4: `byte`, `File`, `FileStream`, `BinaryReader`,
  `MemoryStream`, `GZipStream`, przykład czytnika sprajtów Fallout Tactics); **wybór projektu w menu Switcha** od razu.
  Układ karty: `sdmc:/minisharpnx/<Projekt>/`, pojedyncze programy `*.cs` obok, wspólne biblioteki `lib/<Nazwa>/`.

- 2026-12-07: **`double` – wariant „łagodny” zatwierdzony** (N1.7, realizacja po LINQ): prawdziwy 64-bitowy `double`, `Math.*` zwraca `double` jak w C#, `Mathf`
  zostaje `float`; literał bez `f` przypisany do `float` dalej działa (`float x = 0.5;` – ułatwienie MiniSharpa),
  `float y = Math.Sin(a);` = czytelny błąd z podpowiedzią `(float)` / `Mathf.Sin`. Wypisywanie `double` jak w .NET
  (`0.1 + 0.2` → `0.30000000000000004`) – część testów i przykładów do poprawy.

- 2026-12-07: **GUI = Dear ImGui** (borealis odrzucony): edytor kodu `ImGuiColorTextEdit` + nasza usługa języka,
  graf Bolt na `imgui-node-editor`, backend SDL2 + OpenGL ES (`switch-sdl2`, `switch-mesa` z dkp-pacman) – ten sam
  edytor na PC (Windows) i na Switchu. Gry dalej rysują przez `GfxBackend` (lib/gfx.h), niezależnie od ImGui.

- 2026-12-07: **backend grafiki = SDL2** (`switch-sdl2` z dkp-pacman; raylib-nx i gołe OpenGL odrzucone): okno, pad,
  dotyk, dźwięk i rysowanie 2D przez `SDL_Renderer` za naszym `GfxBackend`; ImGui przez `imgui_impl_sdl2` +
  `imgui_impl_sdlrenderer2` w tym samym oknie (PC i Switch). Shadery/3D kiedyś = drugi backend na OpenGL, bez zmian w `Gfx`.
- 2026-12-07: **Switch = jeden ekran** 1280×720 (N2): bez emulowania dwóch ekranów 3DS jako widoków logicznych.
- 2026-12-07: **logi**: na konsoli `nxlink -s` (`tools\nx_link.ps1`, wyjście na żywo na PC), awaryjnie zawsze plik
  `sdmc:/minisharpnx/log.txt` (dopisywany, `fflush` po każdym wpisie, `log.old.txt` powyżej 512 KB) – zrobione.

- 2026-12-08: **CI**: przy każdym pushu tylko testy PC; `.nro` i wydanie `build-<nr>` tylko z `[release]` w opisie
  commita na `main` albo ręcznie („Run workflow”). **Sprawdzian na prawdziwej bibliotece C# (A\*)** – zatwierdzony jako następny krok.

- 2026-12-08: **zgodność z .NET – trzy decyzje**: (1) komunikaty błędów VM zostają nasze (dokładniejsze niż .NET);
  (2) **bez trybu ścisłego**: `System`, kolekcje i LINQ dalej bez `using`; `using` przestrzeni, której MiniSharp nie
  ma (`System.Net.Http`), przechodzi, błąd dopiero przy brakującej klasie (z nazwą otwartych przestrzeni `System.*`);
  (3) **napisy sortują się jak w C#** – według `CultureInfo.CurrentCulture` (język systemu, program może zmienić).
  Zrobione tego samego dnia (szczegóły w „Stan na koniec sesji”).

- 2026-12-08: **liczby zawsze z kropką** (pisanie i `Parse`), niezależnie od `CultureInfo.CurrentCulture` – kultura
  zmienia tylko kolejność napisów (w .NET pl-PL dałoby `1,5`). Następny krok: JSON.

- 2026-12-08: **zakres języka zamrożony** („drugie Mono” – pytanie użytkownika): ściąga (rozdział 28) = kontrakt;
  nowa rzecz z C# tylko wtedy, gdy blokuje konkretny program użytkownika. `GetType()`/`typeof`, `int?` odłożone.
  **Priorytet: pisanie kodu w edytorze na konsoli jak najszybciej** – N2 zaczyna się od okna SDL2 i przeniesienia
  istniejącego edytora z `app/` (ui.h), ImGui później. Użytkownik nie śledzi już wnętrza kompilatora – każdy krok ma
  kończyć się czymś, czego użyje na konsoli; tłumaczyć efekty, nie mechanizmy.

## Do decyzji użytkownika
- (nic otwartego)

## Stan na koniec sesji 2026-12-08 – JSON
- **`System.Text.Json`** (`lib/json.c`): `JsonSerializer.Serialize<T>` / `Deserialize<T>` + `JsonSerializerOptions`
  (`WriteIndented`, `IncludeFields`, `PropertyNameCaseInsensitive`, `IgnoreReadOnlyProperties`, `AllowTrailingCommas`,
  `ReadCommentHandling`, `PropertyNamingPolicy`/`DictionaryKeyPolicy` = camel/snake/kebab, `DefaultIgnoreCondition`,
  `MaxDepth`, `Converters.Add(new JsonStringEnumConverter())`), `JsonException`, atrybuty `[JsonIgnore]`,
  `[JsonInclude]`, `[JsonPropertyName]`. `tests/json.cs` (z zapisem/odczytem stanu gry) identyczny z .NET bajt w bajt,
  też komunikaty błędów („Path: $.Hp | LineNumber: 0 | BytePositionInLine: 7”). Sprawdzone z GC przy każdej alokacji.
- Jak to działa: C# w `JSON_SRC` (generyczne `Serialize`/`Deserialize` wołają natywne `__Json.Write/Read` z numerem
  typu z wewnętrznej funkcji kompilatora `__TypeId<T>()` – `comp_call.c`, ICONST indeksu `Program.types`). Refleksja
  w `vm.h`: `RtType` (pełny typ: `List<List<int>>`…, `rt_type_id` w `compiler.c`), `RtProp` (właściwości z
  getterem/setterem, selektorem vtable i slotem pola automatycznego, `rt_props`), `RtField.type/attrs/jsonName`.
  Kolejność jak w .NET: klasa najbardziej pochodna najpierw, w klasie właściwości potem pola; typ zadeklarowany
  decyduje (object → typ wartości). Dla natywnych: `ms_new_list/ms_list_add/ms_new_dict/ms_dict_set/ms_new_instance`
  (`vm.c`); `ms_vm_fail_as(vm, "JsonException", ...)` = błąd jako wybrany wyjątek (`VM.failCls`).
- Przy okazji (zgodność z .NET): `float`/`double` wypisywane najkrótszym zapisem jak w .NET (`1f/3` = `0.33333334`,
  wykładnik od 1E+17, float od 1E+09; wcześniej `%.7g` i próg 1E+15) – `fmt_shortest` w `vm.c`; escape'y `\uXXXX`,
  `\xX`, `\UXXXXXXXX`, `\a \b \f \v` w napisach i znakach (`escape_seq` w `parser.c`); bufor błędu VM 1024 znaki;
  host Switcha uruchamia testy z kulturą niezmienną (jak PC). Konsola: 401 ok, 0 błędów; PC: 692 ok.

## Stan na koniec sesji 2026-12-08
- N1.10 `Directory`/`Path` zrobione (`lib/file.c`: natywne + tekst C# `FILE_SRC` z `SearchOption` i przeciążeniami).
- **Sprawdzian A\***: biblioteka roy-t/AStar (MIT, commit 3d57efa, bez `Serialization/`) działa bez zmian –
  `tests/projects/astar/` (pliki spłaszczone, bez BOM, `LICENSE.txt`). Dopisane przy tym (ogólne reguły C#):
  struktura z interfejsami (`assignable`: struct → interfejs = kopia w `coerce`), `IList<T>`/`ICollection<T>`/
  `IReadOnlyList<T>`/`IReadOnlyCollection<T>` = `List<T>` (`comp_types.c`), reguła „Color Color” (składowa nazwana
  jak jej typ: `Distance.Zero` = statyczna składowa typu; `comp_call.c`, `comp_expr.c`), atrybuty bez znaczenia
  pomijane (`IGNORED_ATTRS` w `parser.c`, też `[assembly: ...]`, `[return: ...]`), inicjalizator kolekcji
  `new X { a, b }` / `{ { k, v } }` = `Add` (`E_OBJINIT` z `prefix = 1`), `HashSet<T>` (`lib/collections.c`),
  `List.Sort()` na typach z `CompareTo` (syntetyczna lambda w `comp_call.c`). Test języka: `tests/csharp_compat.cs`.
  Braki: tablica jako `IList<T>`/`IReadOnlyList<T>`; „Color Color” przy przypisaniu do statycznej składowej;
  `Comparer<T>`, `PriorityQueue`, `SortedSet`, `Queue`/`Stack` (sprawdzić).
- **.NET 10 jako wzorzec**: `tools\net_compare.ps1` / `net_survey.ps1` (zob. CLAUDE.md). A* i `csharp_compat`
  identyczne bajt w bajt z .NET. Znane różnice (decyzja użytkownika potrzebna przy komunikatach):
  komunikaty błędów VM są przyjaźniejsze niż w .NET (`index 5 is outside the array (length 2)` zamiast
  `Index was outside the bounds of the array.`), `e.ToString()` bez stosu wywołań, `'Exception'` zamiast
  `'System.Exception'` w domyślnym `Message`; `Path` pisze `/` (Windows .NET `\`), `sdmc:/x` to ścieżka bezwzględna.
  MiniSharp zna `System`, kolekcje i LINQ bez `using` (łagodniej niż C#; nie łamie zasady „poprawny C# działa”).
- `net_survey` (2026-12-08): z 82 testów 43 identyczne z .NET (po poprawkach więcej), 27 nie kompiluje się w .NET
  – prawie wszystkie to biblioteki MiniSharpa (`Gfx`, `Mathf`, `Vector2`, korutyny) albo świadoma łagodność
  (`float x = 0.5`, `(byte)300`, składowa bez modyfikatora publiczna – test `access`, `==` na niezawężonym `T`);
  pozostałe różnice: `\r\n` w .NET na Windows (`AppendLine`, `WriteAllLines`), `\` w `Path`, konsola przy
  przekierowaniu, komunikaty wyjątków, sortowanie po polsku (`sort_pl`). Naprawione dzięki temu: `CompareTo` na
  `byte/sbyte/short/ushort/char` zwraca różnicę jak w .NET, komunikat `switch` bez dopasowania.
- **Sprawdzian 2: Red Blob Games, siatki heksagonalne** (C#, CC0, 666 linii, własne testy): `tests/projects/hexgrid`
  bez zmian – wszystkie jego testy przechodzą jak w .NET (kontrola: zepsuta kopia daje ten sam `FAIL`). Brakowało
  tylko nazw `String`/`Int32`/… z .NET (dopisane w `comp_types.c`).
- **Kultura (2026-12-08)**: `text_compare` w `lang/vm.c` = trzy poziomy jak w Unicode (litera → akcent → wielkość),
  interpunkcja w kolejności Unicode, `æ`/`ß`/`œ` jako dwie litery, odmiana `pl` (ą ć ę ł ń ó ś ź ż osobne litery);
  pozostałe kultury = niezmienna (zgodne z .NET dla en/de/fr…). `ms_set_system_culture` (host: PC – `MS_CULTURE`,
  język Windows, `LANG`; Switch – `setGetSystemLanguage`, w logu `culture: '...'`), każdy program startuje z nią
  (`ms_reset_culture` w `vm_new`). Klasa `CultureInfo` w `lib/convert.c` (`CurrentCulture`, `InvariantCulture`,
  `GetCultureInfo`, `Name`). Testy i `net_compare` ustawiają `MS_CULTURE=invariant`; `sort_pl` sam ustawia pl-PL;
  `tests/sort_culture.cs` (4 kultury) identyczny z .NET.
- Ściąga języka dla użytkownika: `sdk/docs/28-sciaga-jezyka.md` (co działa / czego jeszcze nie ma) – aktualizować
  przy każdej nowej rzeczy w języku.
- Testy wybiórcze: `tools\test.ps1 'paths|bajty'` (zmienna `ONLY` w `tests/run_tests.sh`, kawałki nazw rozdzielone `|`);
  przed commitem zawsze pełny przebieg.

## Stan na koniec sesji 2026-12-07 (notatka dla następnej sesji)
- Repo `D:\Programowanie\minisharpNx`, GitHub `MariuszOnik/minisharpNX`.
- Testy PC: 678 ok (`tools\test.ps1`, N1.9 implicit/explicit). Switch w yuzu: 317 ok, 6 testów hosta pominiętych (`tools/nx_tests.sh`).
- Sloty pól statycznych: najpierw klasy biblioteki (`fromSource`), potem programu (`compiler.c`, pętla pól) – REPL
  dokłada pola do `Repl` z każdą linią i `vm_set_program` zachowuje wcześniejsze sloty.
- **Prawdziwa konsola** (FW 20.3.0, Atmosphère 1.9.3): 386 ok, 0 błędów (2026-12-07, po N1.9 object/Equals); `.nro` i testy przez FTP (`tools/nx_ftp.sh push|pull`,
  tylko zmienione pliki), start przez nxlink (`tools\nx_link.ps1` albo `nxlink -s -a 192.168.1.22`) z logiem na żywo – działa.
- N1.1 operatory zrobione: parser (`lang/parser.c`, słowo kontekstowe `operator` → metoda statyczna o nazwie
  `"operator +"`, `operator_method_name` w `ast.h`), walidacja w `compiler.c` (pary, parametr własnego typu),
  wybór przeciążenia `user_op` w `comp_expr.c` (wołany z `arith`/`bitwise`/`compare_op` i `E_UNARY`).
- N1.2 wektory zrobione: `lib/vector.c` (tekst C# rejestrowany przez `ms_register_source` + ukryta natywna `Mathf.__F2`
  do `ToString` w formacie Unity `(1.00, 2.00)`, `-0.00` → `0.00`). `ci_build` (`lang/codeindex.c`) indeksuje też
  źródła biblioteki; klasa projektu o tej samej nazwie je zasłania (jak w kompilatorze). Testy: `tests/vector.cs`,
  `vector_own.cs`, `ci/ci_vector`, `unit/test_service.c`; dokumentacja `sdk/docs/20-wektory.md`.
- Poprawiony błąd REPL: `replVars` widoczne tylko w klasie `Repl` (`c->replCls`), wcześniej zasłaniały pola innych klas.
- Braki języka zauważone przy wektorach (kandydaci do N1.8): indeksery `this[int i]`, typ `object` i `Equals(object)`,
  operatory konwersji `implicit`/`explicit`.
- N1.3 wyjątki zrobione. VM: tablica handlerów w każdej `Func` ([start, end, handler], najgłębszy pierwszy),
  `throw` szuka w ramkach od góry do `startFp` bieżącego `vm_run` (`ex_unwind`), handler czyści stos do lokalnych.
  Zagnieżdżone uruchomienia (ToString, lambdy Sort/ForEach, korutyny) kończą się z `vm->pendingEx` i `FAILED()`
  rzuca go dalej w pętli wyżej. Błędy `FAIL(...)` i natywnych → wyjątek przez tabelę prefiksów komunikatów
  (`EX_MSGS` w `lang/vm.c`); krytyczne (pamięć, stos, Stop, internal) nie. Kompilator (`compile_try` w
  `comp_stmt.c`): `finally` skompilowany raz jako podprogram (`OP_JIND` + ukryty slot z adresem powrotu),
  `return`/`break`/`continue` przechodzą przez `leave_trys`. Nieobsłużony: „line N (F): Klasa: Message”
  (jak wcześniej dla błędów VM), `throw;` zachowuje linię pierwszego rzutu (ukryte pole `__error`).
  Przy okazji: `base.ToString()` w klasie bez bazy = nazwa klasy (jak `object.ToString()`).
- Menu hosta Switcha: lista programów i projektów z `app/files.c` (pomija `tests docs themes logs lib`); A = uruchom.
  Sprawdzone w yuzu tylko tworzenie przykładu (przyciski menu – do sprawdzenia na konsoli).
- Host Switcha to na razie tylko konsola tekstowa libnx (`platform/switch/main_switch.c`): bez grafiki i wejścia
  dla gier – to etap N2.
- Środowisko: gcc w `C:\msys64\mingw64` (pacman); `gh` nie jest zainstalowany – stan CI przez `curl` do API.
  Ostrzeżenie przy `git push` o `MinecraftCloneNX\...\gh.exe` to stary helper w globalnym gitconfig – niegroźne.

## Następny krok

**STAN 2026-12-14 (tu zacząć następną sesję) – ZASADA: rozwijamy STUDIO (narzędzia), gry iso to tylko poligon.**
Decyzja Mańka 2026-12-14: projekt się rozjeżdżał (studio / gra iso / Gra3D). Odtąd MiniSharpNX = studio i narzędzia;
**każda nowa opcja studia musi mieć test w grze iso** (TestSkryptow). Testy na grafice FT (prywatnie) **i** na darmowych
paczkach Kenney CC0 (isometric-miniature-dungeon, isometric-miniature-prototype – Maniek pobiera zipy do
`D:\Programowanie\assets\kenney\`, bo strona daje link dopiero skryptem; CC0 = wolno do repo i przykładów).
Zrobione dziś: **przeglądarka zasobów [x]** (`gui/studio_assets.cpp`, Menu → „Zasoby”): foldery, archiwa `.bos`/`.zip`
(spis ZIP + inflate ze stb), obrazki `.zar` (FT, własna paleta) i `.png`, podgląd na szachownicy z powiększeniem, stuknięcie =
punkt (czubek kursora; z FT `gui/cursors.cfg` od razu), „Eksportuj” / „Cały folder” → **format neutralny**
`<projekt>/zasoby/<folder źródła>/<nazwa>.png + .json {"Zrodlo","W","H","Punkt":{"X","Y"}}`. Na PC `gui_0.bos` skopiowane do
`build/studio_home/FT/` (jak na karcie; na konsolę trzeba je wgrać do `FT/`, 13,8 MB – zapytać). Zrzuty: `MS_STUDIO_SCREEN=zasoby`,
`MS_STUDIO_ZASOBY="FT|gui_0.bos|gui/cursor/"`, `MS_STUDIO_ZASOBY_SEL=use.zar`, `MS_STUDIO_ZASOBY_EXPORT=1` (cały folder).
Test w grze [x]: TestSkryptow `Zasob.cs` (czyta format neutralny, `Zasob.Wez("zasoby/cursor/use")`, `Rysuj` w punkcie) i
`Kursor.cs` styl 3 „kursory FT + napis” (domyślny, gdy są pliki; tabela ikona → plik; B przełącza style). `zasoby/` w .gitignore.
Na konsoli niesprawdzone (nie wgrane).
**Kolejność dalej (ustalona z Mańkiem 2026-12-14):**
1. **Nowe UI studia na konsoli** – pilot w „Zasoby” ZROBIONY [x] (2026-12-14, PC; konsola czeka na test): `gui/padui.h`
   (`PadUI` – pad ze SDL na ekran, powtarzanie, ZL/ZR = skróty klawiatury; `studio_compact()` = układ konsoli: na Switchu
   zawsze, na PC `MS_STUDIO_KONSOLA=1` – klawisze: strzałki, Enter=A, Backspace=B, X, Y, Q=L, W=R, Tab=−, Esc=+;
   `pad_hints` = pasek podpowiedzi z przyciskami, które da się też stuknąć). Zasoby na konsoli: panele Lista (lista +
   podgląd obok; ↑↓ wybór, ←→ o 8, A otwórz, B wyżej, X eksport, Y cały folder) i Obraz (←→ inny, ↑↓ zoom, Y punkt →
   D-pad przesuwa punkt, A gotowe, B lista); L/R panel, − projekt, + zamknij. Test strzałek przez `keybd_event` wymaga
   kodu skanowania (strzałka w dół: VK 0x28, scan 0x50, EXTENDED). Dalej: ten sam wzorzec w edytorze map i reszcie studia.
   Opis pierwotny: pad najpierw, dotyk pomocniczo (nawigacja ImGui padem z ramką), **jeden
   panel naraz** (L/R przełącza: lista ↔ obrazek ↔ przyciski), akcje pod przyciskami (X eksport, Y punkt…) z paskiem
   podpowiedzi na dole; PC zostaje jak jest. Najpierw w „Zasoby”, potem edytor map i reszta.
2. **Format animacji i import `.spr` ZROBIONE [x] (2026-12-14, PC; konsola czeka)**. Czytniki FT w C++: `gui/ft_formats.cpp`
   (`<zar>` z paletą własną lub z `.spr`, `.spr`: animacje, kolekcje, warstwy, spakowane zlibem). Zasoby: `.spr` na liście
   (zielone), podgląd gra animację (15 kl./s, zdarzenia na pomarańczowo), zielony krzyżyk = punkt na ziemi; PC: animacja
   / kierunek / pauza w pasku; konsola (Obraz): ←→ animacja, ↑↓ kierunek, A pauza. **Format neutralny (jeden dla obrazków
   i animacji)**: `<nazwa>.json` = `{"Zrodlo","Arkusze":[png...],"Ramki":[{"A","X","Y","W","H","PX","PY"}],"Pudlo":{"X","Y","Z"},
   "Animacje":[{"Nazwa","Kierunki","Ramek","Pierwsza","Petla","Skok","Kroki":[{"Klatka","Czas","Zdarzenia":[{"Nazwa","P"}]}]}]}`;
   ramka (k, kierunek d) = `Ramki[Pierwsza + d * Ramek + k]`; obrazek = jedna ramka bez animacji. Zdarzenie FT idzie z klatką
   PO nim; `powtorz`/`skok` → `Petla`/`Skok`; czas 67 ms (15 kl./s). Ramki przycięte do pikseli, arkusze ≤ 2048×2048
   (`_1`, `_2`...). Test w grze [x]: TestSkryptow `Animacja.cs` (`AnimZasob`, `OdtwarzaczAnim` z `NaZdarzenie`, `Stwor :
   MapObject` sortowany jak postać), `skrypty/Pokaz.cs` (szpon śmierci w sali chodzi, obraca się co 2 s, `krok L/P` do
   dziennika); `Zasob.cs` (kursory) czyta ten sam format. `MS_STUDIO_ZASOBY_EXPORT` z `_SEL` = eksport tego jednego.
   **Rozmiar [x] (2026-12-14):** wybór animacji do eksportu (PC: „ta w eksporcie”, Wszystkie/Żadna; konsola: Y przełącza
   bieżącą; test: `MS_STUDIO_ZASOBY_ANIM="Stand,StandWalk,..."`), arkusze osobno na kolekcję w podfolderze sprajta
   (`critters/deathclaw.json` + `critters/deathclaw/<kolekcja>.png`), eksport po kawałku (≤25 ms na klatkę) z paskiem
   postępu. Szpon: wszystkie 71 animacji 30,8 MB → 7 potrzebnych 4,6 MB (bezstratnie). Do decyzji Mańka: stratna paleta
   256 kolorów (~5× mniej). Dalej: lepszy deflate w `lib_png_encode` (ma tylko stałe kody Huffmana, ~15% do zysku);
   `Stwor.Update` woła na razie `Pokaz` (obiekty spoza mapy nie są w `skryptowe`).
   Dalej: reszta GUI FT (okna `gui/back`, przyciski `gui/btn`), PNG w archiwum, paczki Kenney. Opis pierwotny: Dokończyć import: `.spr` w przeglądarce (animacje, kierunki), reszta GUI FT (okna `gui/back`, przyciski `gui/btn` Up/Dn),
   PNG w archiwum, paczki Kenney.
3. **Edytor animacji ZROBIONE [x] (2026-12-14, prototyp PC)**: `gui/studio_anim.cpp`, tryb ekranu Zasoby – `.json` na
   liście (pomarańczowe) albo „Edytuj animacje” przy sprajcie po eksporcie; `MS_STUDIO_ANIM=<ścieżka od appDir>` = start
   w edytorze. Lewa: animacje (nazwa, pętla, skok); środek: podgląd (Graj/Pauza, krok po kroku, kierunek, zoom, punkt);
   dół: linia czasu (szerokość = czas, znacznik zdarzenia nad krokiem, „od” = początek pętli); prawa: krok (klatka, czas,
   „Ten czas wszystkim”, przesuń/powiel/usuń), zdarzenia (lista + własna nazwa, parametry liczbowe). Skróty: Spacja,
   ←→ krok, ↑↓ animacja, E = dodaj zdarzenie, Ctrl+S/Z/Y. Zapis zmienia tylko „Animacje”. Na konsoli nie otwiera
   (decyzja: na PC narzędzia). Test w grze [x]: „krok L” dodany na krok 4 StandWalk → dziennik `Pokaz` L, L, P.
   Dodane [x]: Shift+klik = zakres kroków → „Nowa animacja z kroków” (też wspak; te same ramki sprajta, zdarzenia idą
   z krokami); „Kopiuj zdarzenia do...” (w to samo miejsce czasu, np. chód 12 kroków → bieg 10; opcja „zastąp”);
   przeciąganie prawej krawędzi kroku = czas (co 5 ms, Shift co 1 ms). Sprawdzone myszą + zapis + diff JSON.
   **Dźwięki [x]**: FT `dzwiek` nie ma parametru, plik wynika z nazwy: `dzwieki/game/<stwór><akcja>[N].wav`
   (deathclaw + attack/death/hit/walk/run/fidget/getup/magic; bdc → `babdeathclaw` zgadywane po literach), wariant N
   losowy. Format: zdarzenie `{"Nazwa":"dzwiek","Plik":"deathclawattack"}`; eksport uzupełnia `Plik` i kopiuje warianty
   do `zasoby/dzwieki/` (Zasoby PC: pole „dzwieki stwora” do poprawki ręcznej). Edytor: lista dźwięków projektu + ▶,
   podgląd gra dźwięki kroków. Gra: `Dzwieki.Zagraj` (Animacja.cs), `NaZdarzenie(AnimZdarzenie)`; test `Pokaz`: co 6 s
   atak → „dzwiek: deathclawattack”, „trafienie”, potem chód.
   **Wybierz dźwięk [x]**: okno w edytorze animacji (przycisk „...” przy dźwięku albo „+ dzwiek” przy każdym zdarzeniu,
   też „krok L/P”): foldery od `FT/dzwieki/game` (W górę / Dzwieki projektu / FT), filtr, warianty zgrupowane („x3”),
   klik = odsłuch, „Wybierz” / podwójny klik kopiuje warianty (małe litery) do `zasoby/dzwieki/` i ustawia `Plik`.
   **Eksport do projektu [x]**: na górze paska „Eksportuj do projektu:” (lista, zapamiętana w `<appDir>/zasoby.cfg`)
   + folder docelowy; przycisk „Eksportuj → <projekt>”; „Eksportuj i edytuj”, gdy pliku gry jeszcze nie ma.
   `MS_STUDIO_ZASOBY_PROJ` = projekt tylko na ten przebieg (testy). Drzwi FT: Opening/Closing → `<przedrostek>open/close`
   (jailcelldoor → jailcell), kroki → `<stwór>walk/run`, gdy FT taki ma (szpon nie ma).
   **Kenney [x]**: `Keny grafiki/` (w .gitignore) → `build/studio_home/Kenney` (junction). Zestawy w Zasobach:
   `<nazwa>_N/E/S/W.png` (4 kier., „Obiekt”) i `<nazwa>_<0-7>_<Anim><klatka>.png` (Human: 8 kier., Idle/Pickup/Run) →
   jeden zasób w formacie neutralnym; punkt wspólny = środek rombu szerokości obrazka u dołu (256×512 → 128, 447).
   Wspólny `SheetPacker` (FT i zestawy). Test w grze: `Pokaz` – ludzik Kenney (Skala 0.3) biega obok gracza (piwnica).
   `Stwor.Nowy`: ciało od razu na miejscu (MoveTo z (0,0,0) zatrzymywał się na przeszkodzie).
   **UI PC [x]**: kolumny Zasobów i edytora z przeciąganą granicą (`gui/splitter.h`); na PC styl pod mysz (bez
   ScaleAllSizes 1.4, cienkie paski) i okno 90% pulpitu; konsola bez zmian. Rozmiar liter: Menu → A−/A+ (studio.cfg).
   **Paleta 256 [x]**: opcja eksportu (median cut + k-means, PNG z paletą `lib_png_encode_indexed`), szpon 4,6 → 1,3 MB.
4. Potem `lib/UI` (skórki z wyeksportowanych okien/przycisków) i okno ekwipunku.
5. **ZASTĄPIONE przez [PLAN-3D.md](PLAN-3D.md) (2026-12-14, nowy plan Mańka: studio sprajtów i animacji z 3D) – tam
   zaczynać.** Stara notatka niżej zostaje jako materiał. **Generator sprajtów z 3D** (prośba Mańka 2026-12-14): w studiu model 3D (`.m3d` z modułu M3D – już rysowany procesorem,
   ~1,8 ms/klatkę na PC; potem może `.glb`) → kamera iso jak w mapie → 8 kierunków × klatki animacji → arkusz PNG + JSON
   w formacie neutralnym (z punktami i zdarzeniami z edytora animacji). Bez karty graficznej, działa też na konsoli.
   **NOTATKA NA START (2026-12-14, osobna sesja – tu zacząć):** zakres ustalony z Mańkiem: generator sprajtów z modeli
   3D Kenney, narzędzie PC w Zasobach (na konsoli gramy, na PC projektujemy).
   - Co jest w `Keny grafiki/` (junction `build/studio_home/Kenney`, w .gitignore, CC0): `kenney_space-kit` (153 modele:
     OBJ+MTL, FBX, GLTF/.glb), `kenney_space-station-kit` (97, GLB + wspólna tekstura `Textures/colormap.png`),
     `kenney_modular-space-kit_1.0` (40, GLB + `Textures/`). OBJ ma tylko kolory materiałów (`Kd` w .mtl), bez tekstur.
   - **Żaden .glb nie ma szkieletu ani animacji** (skins 0, animations 0). `astronautA/B.glb` to osobne węzły
     `body/head/armLeft/armRight/legLeft/legRight` → chód da się zrobić proceduralnie (wahadło kończyn wokół stawów).
   - `kenney_space-kit/Isometric/` ma już gotowe rendery iso **8 kierunków** (`<nazwa>_N/NE/E/SE/S/SW/W/NW.png`, 153×8).
     Zasoby rozpoznają dziś tylko zestawy 4-kierunkowe `_N/E/S/W` → szybka wygrana: dodać 8 kierunków w detekcji K_SET
     (gui/studio_assets.cpp, `SetInfo`), zanim powstanie renderer.
   - Do wykorzystania: moduł `modules/m3d/m3d.c` – rasteryzer CPU z kamerą iso FT (30° w dół, osie mapy 45°), z-bufor,
     światło, tekstury, kości; format `.m3d` z Blendera (`SprajtyVoxele/eksport_3d.py`, przykład `gry/Wykrywacz/modele/
     poszukiwacz.m3d`). Plan: czytnik `.glb` (JSON + bufor binarny, węzły z macierzami, materiały baseColor / tekstura
     colormap) i `.obj/.mtl` → ten sam model w pamięci co M3D → render N kierunków × klatki → `SheetPacker` (wspólny
     z FT/Kenney) → arkusz PNG (opcja palety 256) + JSON w formacie neutralnym; punkt PX/PY = rzut środka podstawy.
   - Do ustalenia z Mańkiem na starcie: który pakiet pierwszy (propozycja: space-kit, bo są gotowe rendery do porównania),
     skala (piksele na metr względem kafla mapy FT), tylko obiekty statyczne czy od razu chód astronauty; wygląd ocenia Maniek.
   - Pierwszy krok (prototyp): w Zasobach .glb/.obj jako nowy rodzaj pozycji → podgląd z obrotem myszą → „Eksportuj”
     8 kierunków; test w grze TestSkryptow (zasada: każda opcja studia ma test w grze), potem animacja proceduralna.
6. **Do decyzji: prawdziwe 3D przez `rlgl.h` z `D:\Programowanie\raylib-nx`** (port raylib na Switcha, OpenGL ES 2 przez
   EGL). Wnioski 2026-12-14: całego raylib (rcore_nx) **nie da się** mieć obok SDL – oba chcą mieć własne okno/EGL na
   Switchu. Sam `rlgl.h` to tylko warstwa nad GL i może działać w kontekście GL utworzonym przez SDL
   (`SDL_GL_CreateContext`). Ale studio rysuje dziś przez `SDL_Renderer` (ImGui sdlrenderer2, `Gfx` w studio_game.cpp) –
   mieszanie surowego GL z SDL_Renderer jest kruche (stan GL). Czysta droga: SDL = okno, wejście, dźwięk; GL = rysowanie
   (ImGui backend opengl3 + `Gfx` i 3D na rlgl). To duża przebudowa rysowania – dopiero gdy generator sprajtów i narzędzia
   będą gotowe; najpierw mały prototyp na PC: SDL + kontekst GL + rlgl (kostka 3D) + ImGui opengl3, potem to samo na konsoli.
Niezacommitowane zmiany Mańka (nie ruszane): `skrypty/Automat.cs`, `Skrypty.cs`, mapa `sala`, `edytor.Pomysly.md` (pomysł:
edytor map – D-pad po osiach iso, przyciąganie do pudełka sprajta). Automat się kompiluje (gra startuje).

**STAN 2026-12-13 wieczór (tu zacząć następną sesję) – API skryptów po angielsku, zdarzenia, kursor, gry/TestSkryptow.**
- **Decyzja użytkownika: nazwy API skryptów po angielsku** (komentarze i napisy w grze dalej po polsku). Zmienione:
  `IsoObiekt` → `MapObject`, `SkryptGlobalny` → `GameScript` (+ `Draw()`), `PoUzyciu/Dotkniety/PoPodejsciu/PoOdejsciu/
  PoWejsciu/PoWyjsciu/PoZmianieMapy` → `OnUse/OnTouch/OnNear/OnFar/OnEnter/OnExit/OnMapChanged`, `Widoczny/Widac/Blokuje/
  Zasieg` → `Visible/Shown/Blocks/Range`, `Przesun/PrzesunO/ZmienSprajt/RysujSprajt/Rysuj` → `MoveTo/MoveBy/SetSprite/
  DrawSprite/Draw`, `Wlasciwosc/Wlasciwosci` → `Prop/Props` (klucz w mapa.json zostaje `"Wlasciwosci"`),
  `Mapa.Zdarzenia` → `Mapa.CheckPlayer`; klasa gry `Gra` → `Game` (`Say, Warn, ChangeMap, Set/Get, Player, Map, Scripts,
  RecalcPaths`), `Dzwiek.Graj` → `Sound.Play`. Szablon nowego skryptu i rozpoznawanie `: GameScript` w edytorze też.
  **Jeszcze po polsku:** klasa `Mapa` i jej metody (Rysuj, Wczytaj, Chodzenie, Odleglosc…), pola `Mapa`, `Sprajt`, `Cialo`,
  `Skrypt` w MapObject, generowany `Skrypty.Nowy/Globalne`, kod Wykrywacza – następny krok przemianowania (zapytać).
- **Zdarzenia (emiter) w IsoMapa:** `Events.On(nazwa, d => …)` (numer) / `Events.Off(numer)` / `Events.Emit(nazwa, dane)`
  (ilu słuchało) / `Events.Count`; w skrypcie obiektu `On(nazwa, …)` – wypisuje się sam przy `Mapa.Usun`. Silnik nadaje
  `Ev.Use, Touch, Enter, Exit, MapChanged` (Near/Far i HoverIn/Out usunięte – szum; w obiekcie zostają OnNear/OnFar, OnHoverIn/OnHoverOut) (dane = obiekt / mapa); gra woła `o.Use()` /
  `o.Touch()` zamiast `OnUse/OnTouch`. Własne zdarzenie bez słuchaczy = ostrzeżenie (raz, „literówka?”), wyjątek
  w słuchaczu = ostrzeżenie, reszta słuchaczy słyszy. `Events.Warn` (gra → `Game.Warn`), `Events.Log` (podgląd).
  Test: `tests/projects/isomapa`. Uwaga: słuchacze obiektów z map w pamięci (nieaktywnych) dalej słyszą.
- **Kursor (prośba użytkownika: opisy obiektów pod kursorem):** silnik `Input.HasMouse/MouseX/MouseY` (Studio na PC,
  na konsoli false); IsoMapa `Mapa.Cursor(x, y, on)` → `Mapa.Hovered` + `o.OnHoverIn/OnHoverOut()`; obiekt mówi CO (`Description()`, `CursorIcon()` = właściwość "kursor"), JAK rysuje gra (TestSkryptow `Kursor.cs`: ikony use/look/talk/door/locked/go, B = styl ikona+napis / ikona / napis); TestSkryptow: Wlaz zamknięty na klucz spod Krzesła; MapObject po angielsku: `Map, Body, Sprite, Script, IsVisible, IsShown, IsWalkable` (dawne Blocks odwrotnie), `IsStatic`, `Position, Size, Center, DistanceTo()`; X/Y/Z wolno zmieniać wprost (pudełko dogania); pola silnika z „_” (nie zajmują nazw skryptom); odwołania: `Name` (właściwość "nazwa"), `Map.Find(nazwa)` (ostrzega: brak / dwa), `Map.FindAll(skrypt)`; TestSkryptow: Dzwignia ("cel") → drzwi_wschod; **strefy**: obiekt bez obrazka, `"Pudlo":{"X","Y","Z"}` w mapa.json; edytor: „+ Nowa strefa”, fioletowe pudełko, rozmiar −/+ (krok jak „Krok”), nie koliduje, nie jest podłogą; gra: `Mapa.DodajStrefe`, `IsZone`, poza sortowaniem (niewidoczna, kursor jej nie łapie), OnEnter/OnExit; TestSkryptow: Strefa to już prawdziwa strefa. **Panel właściwości w edytorze [x]** (nazwa – wolna proponowana, ostrzeżenie o powtórce; opis; kursor – przyciski ikon; cel – lista nazw z mapy, ostrzeżenie o braku; inna; na konsoli swkbd; bez Cofnij). **Pomoc: rozdział 35 – poradnik edytora map i skryptów** (przykłady sprawdzone kompilacją). **Zdarzenia i zmienne [x]**: `zdarzenia.json` / `zmienne.json` w projekcie (`{"Zdarzenia":[{"Nazwa","Opis"}]}`), panel „Zdarzenia i zmienne ▼” (gdy nic nie zaznaczone), edytor pisze `skrypty/Nazwy.cs` (`static class Zd` / `Zm`, `strefa_koniec` → `Zd.StrefaKoniec`) przy zmianie listy i przy „Graj”; `map_scripts` pomija Nazwy.cs; właściwość z „zdarzenie”/„zmienna” w kluczu = podpowiedzi z listy + „dodaj do listy”; TestSkryptow używa Zd./Zm. Pomoc: `###`, listy numerowane, wiersze kontynuacji punktu, wielowierszowe „> ”; `MS_STUDIO_HELP=35` (zrzut rozdziału), `MS_STUDIO_MAP_NAMES` (panel list otwarty). TestSkryptow: druga mapa `piwnica` (otwarty właz → `Game.ChangeMap(Prop("mapa"))`, drabina ze skryptem `Wyjscie` – mapa/x/y/z z właściwości – wraca obok włazu); poradnik 35 część 7a. **Czeka na test Mańka (konsola, 2026-12-14):** piwnica, strefy, panel właściwości, listy, kursor, dźwignia, właz, poradnik (rozdział 35). Uwaga: `Automat.cs` Mańka niedokończony – TestSkryptow nie kompiluje się, póki go nie poprawi. **NA 2026-12-14 (decyzja Mańka): po jego testach – `lib/UI` rysowane przez `Gfx` (nie ImGui)**: skórka = PNG + plik wycinków; `Okno9` (9-slice), `Przycisk` (stany Up/Dn), `Slot`, `Pasek`; skórka 1 z FT (`core/gui_0.bos` = zip, 1104 pliki: `gui/back/equip.zar, lequip.zar, rloot.zar, Barter.zar, Pipboy.zar, Skilldex.zar`, `gui/btn/*_Up/_Dn`, `gui/cursor/` 29 kursorów use/speech/loot/climbUp…, `gui/pip/` ikony cech) – najpierw eksport .zar → PNG do `FT/gui` na karcie; skórka 2: Golden UI (opengameart.org/content/golden-ui, CC0); potem okno ekwipunku w TestSkryptow z ikonami `guismall` z .spr przedmiotów i kursory FT w `Kursor.cs`. **Dalej (kolejność ustalona z Mańkiem 2026-12-13):** **animacje obiektów (stany, Anim), dźwięki obiektów, UI gracza** (Maniek: „bardzo brakuje”) → OnLook / OnUseSkill / OnUseItem / Player.Act → nakładka wydajności, inspektor na żywo (podpowiedzi Gemini). dalej po polsku: klasa `Mapa` i jej metody, `Obraz/Arkusz`;
  `MapObject.Description()` (domyślnie właściwość `"opis"`, skrypt może nadpisać).
- **`gry/TestSkryptow`** (junction `build/studio_home/TestSkryptow`): odchudzona kopia Wykrywacza (Postac bez kopania/3D,
  Game, Sound, Drzwi), mapa `mapy/sala` (z bazy; png prywatne), skrypty: Alarm (terminal → `Emit("alarm")`), Lampka
  (komputer, `On("alarm")` mruga, opis z mapy), Krzeslo (zmienny `Description`), Strefa (płyta: `Emit("strefa")`),
  Licznik (`GameScript`: liczy `Ev.Use`, alarmy, strefę; rysuje się w rogu). Na ekranie: dziennik zdarzeń (X / S),
  kursor (mysz / prawa gałka) z opisem. PC: zrzut po starcie OK; **czeka na test użytkownika** (klik terminal → lampka
  mruga, licznik; opisy pod myszą; strefa). `.nro` zbudowane, nie wgrane.
- Dalej wg listy niżej: krok 2 (Gra.Kopiuj/Usun, efekty, dźwięki).

**STAN NA KONIEC 2026-12-13 (popołudnie) – projekty gier i API skryptów.**
Zrobione (lokalne commity c6dc638..745922d, NIC NIE PUSHOWANE, `.nro` niebudowane):
- **Projekt gry = folder obok programów z `Program.cs` + `mapy/`.** Pierwszy: `gry/Wykrywacz` (kod, `skrypty/`, `mapy/`,
  `modele/`, `sprajty/`, `dzwieki/`, `zapis/`; prywatne pliki FT/FNV w jego `.gitignore`). Studio na PC widzi go przez
  junction `build/studio_home/Wykrywacz` → `gry/Wykrywacz`; `build/studio_home/lib/IsoMapa` → `sdk/examples/lib/IsoMapa`
  (też junction – jedna kopia). Stare `sdk/examples/GrajMapa` (wbudowane w .nro) jeszcze zostało.
- Edytor mapy: wybór projektu na liście map, tylko jego mapy, nowa mapa w `<projekt>/mapy`; „Graj” uruchamia kod projektu
  i pisze tylko `Skrypty.cs` (nazwa → klasa + `Globalne()`), `uses.txt` (`skrypty/`), `start.json`.
- Skrypty obiektów wspólne dla projektu (`<projekt>/skrypty`); `class X : SkryptGlobalny` = skrypt całej gry
  (Start/Update/PoZmianieMapy), edytor wykrywa go po `: SkryptGlobalny`.
- `Gra.ZmienMape("gra1"[, x, y, z])` (mapy w pamięci, start ze znacznika edytora), `Gra.Ostrzez` (czerwona linia),
  IsoMapa: `NieznaneSkrypty` (nieznany skrypt z mapy nie jest już cichy), `Mapa.Plik`, `Mapa.MaStart/Start`.
- Podpowiedzi: zwykłe słowo zna członków klasy i klas bazowych; plik w projekcie (też `skrypty/`) widzi cały projekt i biblioteki.
- Zasada (lekcja z bazy, która ignorowała skrypty): jedna „fabryka” skryptów na projekt, błędy głośne, nie ciche.

**NASTĘPNY KROK (decyzja użytkownika 2026-12-13): Wykrywacz odkładamy; nowy projekt testowy do API skryptów**
(np. `gry/TestSkryptow`, małe mapy, każdy element API sprawdzony zrzutem na PC). Kolejność:
1. **Emiter zdarzeń / obserwator** zamiast dopisywania `virtual` (użytkownik woli ten wzorzec): `Zdarzenia.Na(nazwa, Action<object>)`,
   `Nadaj(nazwa, dane)`, `Odpisz`; stałe nazw zdarzeń (podpowiedzi), wypisywanie przy `Mapa.Usun`, ostrzeżenie o zdarzeniu
   bez słuchaczy/literówce. Silnik nadaje swoje zdarzenia (użycie, wejście w strefę, zmiana mapy, kopanie…).
2. Obiekty ze skryptu: `Gra.Kopiuj/Usun`, animacje kafli w grze, efekt (wybuch), dźwięki.
3. **Edycja NPC w edytorze mapy** + **waypointy** (ścieżki patrolu) + **prosta SI** na skryptach (stoi/patrol/goni/ucieka).
4. **UI ekwipunku** (skrypt + proste API okienek).
5. **Podstawy walki turowej** na skryptach.
Zostaje na później: krok 4 porządków – Wykrywacz na kartę Switcha (nowe `.nro` + FTP folderu projektu i `lib/IsoMapa`;
.nro pisze `lib/IsoMapa` na kartę tylko gdy folderu nie ma, więc zmiany biblioteki trzeba wgrać ręcznie), usunięcie
starego `GrajMapa`. Pomysły z Wykrywacza: obóz z ogniskiem nocą, doba z nocą, panel słoneczny przy włazie,
model wykrywacza z moda Mojave Treasure Hunting (kosmetyka, prywatnie).
**STAN NA KONIEC 2026-12-10 (tu zacząć następną sesję):** skrypty i drzwi wypchnięte (4a31652); `.nro`, `IsoMapa.cs` i
`FT/kafle/Drzwi/` są na konsoli (md5 zgodne).
1. Pytanie bez odpowiedzi: czy dopisać „Drzwi” do `FT/kafle/kategorie.json` na karcie (stary jako `.bak`)? Bez tego nie ma ich
   w palecie. Wpis jest w `build/drzwi/FT/kafle/kategorie.json` na PC (gdyby zniknął: `sdk/examples/EksportDrzwi`).
2. Test na konsoli: drzwi, nowy skrypt, start gracza, dachy, przycięcia, prędkość 10/25. Niesprawdzone też na PC: strefa
   („Invisible Tile”, `PoWejsciu`/`PoWyjsciu`) i klikanie w panelu skryptów na żywo.
3. Do decyzji użytkownika: szlam / woda (propozycja: woda blokuje, szlam rani, gdy dojdzie życie).
4. Potem E8 postacie i NPC.

**EDYTOR MAP OD NOWA (ustalone z użytkownikiem 2026-12-10, notatka: `docs/hej musimy przemyslec na nowo edytor map naszego silnika.pdf`).**
Edytor = ekran Studio w C/C++ (`gui/studio_map.cpp`, Menu → Edytor mapy), nie program MiniSharp (`sdk/examples/EdytorMap`
zostaje jako przykład). Powód: szybkość, precyzja padem i „Graj” z edytora. Prototyp najpierw na PC (mysz = dotyk,
strzałki = krzyżak), potem konsola. Dane mission01: podłogi 6×6 (73% na siatce 6), ściany grube 1–2 i często poza
siatką, grunt Z≈127, dachy 138–141; pudełka FT prawie się nie przecinają (1 para na 17 589) → kolizja „bez przecięć” pasuje.
- Decyzje: siatka bazowa 6; krok = wymiar sprajta / 6 / 1; kolizja = dosuwanie do styku (ukryte warstwy też blokują,
  meta-bloki będą wyjątkiem); warstwy w edytorze = tylko filtr widoku (grunt i wysokość per mapa, zapis w `mapa.json` –
  jeszcze nie); w GRZE chowanie dachów/sufitów/pięter przez **przesłony jak FreeFT** (`src/occluder_map.cpp`: grupa
  połączonych obiektów od klikniętego kafla, znika, gdy postać pod nią) – nie stała wysokość warstwy; podziemie = osobna
  mapa albo ujemne warstwy. Krzyżak obrócony o 45° (↑ = +X), kompas w rogu.
- **NOTATKA DLA NOWEJ SESJI (2026-12-10 ok. 12:30): E2 przetestowane przez użytkownika na PC i konsoli – działa
  (paleta, duch, grawitacja, pion, przekrój, przewijanie palcem bez wciskania). `.nro` z commita 5b3c17b jest na konsoli.
  NASTĘPNY KROK (w E2): „Nowa mapa” (nazwa przez swkbd → `FT/mapy/<nazwa>/` lub `mapy/<nazwa>/`, przy niezapisanych
  zmianach pytanie Zapisz/Odrzuć/Anuluj) + rysowanie większych obszarów prostokątem.** Zaproponowane, bez kolejności:
  filtr nazw w palecie, niebieski odcień jaskiń (użytkownik chce jaskinie jak w Fallout 1; w FT jaskinie są brązowe,
  podziemia: mission05 krypta Z 114, missiony31 skała, mission22, bunkry). Później: animacje kafli (wspólny licznik),
  arkusze mapy przy zapisie, `IsoMapa` czyta `"Kafel"`. Uwaga: `mission05`, `missiony05`, `missionz05` to RÓŻNE mapy
  FT (serie mission 22, missiony 42, missionz 26, missiont 4) – to nie duplikaty (fałszywy alarm 2026-12-10).
  Nie przebudowuj UI bez pytania (użytkownik zatrzymał przebudowę panelu).
- **„Nowa mapa” zrobiona 2026-12-10 (PC zrzuty; `.nro` czeka na test na konsoli):** w liście map (Mapa ▼) przycisk
  „+ Nowa mapa”: na konsoli klawiatura systemowa (`askText`), na PC linia w liście. Nazwa: litery bez polskich, cyfry,
  spacja, `_`, `-`; istniejąca = komunikat. Folder `<appDir>/mapy/<nazwa>/` (własne mapy osobno od `FT/mapy`):
  `mapa.json` `{"Katalog":"iso.json","Grunt":0,"Obiekty":[]}` + `iso.json` z geometrią FT (6 / 0.5 / 45 / 7, bez arkuszy –
  kafle z katalogu po nazwie). Przy niezapisanych zmianach najpierw pytanie Zapisz/Odrzuć/Anuluj – folder powstaje
  dopiero po odpowiedzi (Anuluj = nic nie powstaje). Zrzuty PC: `MS_STUDIO_MAP_NEW=<nazwa>`. Spostrzeżenie: na pustej
  mapie podłoga „schodkowała” (0, 1, 2) → **decyzja użytkownika (a)**: na mapach z `"Grunt"` w mapa.json
  (`g_groundFloor`) grunt łapie to, co SPADA z góry (spód ≥ grunt), jak podłoga; co jest pod gruntem (piwnice, Z −),
  nie jest na niego podnoszone; mapy FT bez `"Grunt"` bez zmian (sprawdzone na konsoli).
- **Prostokąt – krok 1 zrobiony 2026-12-10 (PC zrzuty, `.nro` wgrane, czeka na test):** z kaflem w ręce
  „Prostokąt od tu” (klawisz R) = róg w miejscu kafla; przesuwanie kafla rozpina pola wielkości kafla (SX × SY), podgląd
  półprzezroczysty, zielone = wolne, czerwone = kolidują, licznik „a x b = n”, najwyżej 30 × 30. „Postaw prostokąt”
  stawia wolne (każde z grawitacją osobno), kolidujące pomija i podaje ile; jeden krok cofania na cały prostokąt
  (`Undo.group`). Podgląd przeliczany tylko po zmianie (`rect_cells`, klucz). Zrzuty: `MS_STUDIO_MAP_PUT` z `r`.
  Wysokość odłożona: ściany FT to jeden sprajt na piętro (pudło 1×6×12, 6×1×12, 2×6×12…), ścianę rysuje pas 1×N.
- **Animacje kafli w edytorze zrobione 2026-12-10 (PC; `.nro` wgrane, czeka na test):** `Spr.frames` z `"Klatki"`
  (klatki po pierwszej, także z innego arkusza tej kategorii – drugi przebieg w `add_sheets`), wspólny licznik
  `TILE_FPS = 10` (do strojenia), `MS_STUDIO_MAP_ANIM=<n>` = stała klatka do zrzutów. Paleta (miniatury) bez animacji.
  Gra (`IsoMapa`) jeszcze nie – razem z arkuszami mapy.
- **Ustalona kolejność (użytkownik 2026-12-10):** 1) animacje [x] → 2) **analiza ścian w mapach FT** (skrypt po 103
  mapach: co stoi przy końcach każdego sprajta ściany – ciąg dalszy, narożnik, ściana w drugą stronę, drzwi → tabela
  reguł do „obrysu pokoju”) → 3) super tile krok 1: grupy z FreeFT `data/tile_group.xml` (451 kafli, 53 grupy),
  prostokąt stawia losowe odmiany z grupy → 4) super tile krok 2: przejścia na brzegach (`fillHoles`), obrys pokoju.
- **Analiza ścian FT zrobiona 2026-12-10** (`tools/ft_sciany.py`, 103 mapy, 126 744 ścian = nazwa `_Wall_`, SZ ≥ 4):
  nazwy `<zestaw>_Wall_<materiał>_<rodzaj>_<wariant>_<kierunek>`, segmenty 2×6 / 6×2 (wys. 6–12), `CT` = narożnik 2×2.
  Segmenty leżą **okrakiem na linii kratki 6** (od 6k−1 do 6k+1). Wzdłuż X głównie SE (przód), rzadziej NW; wzdłuż Y
  głównie SW, rzadziej NE. 55–65% końców = ciąg dalszy tego samego; narożniki niekonsekwentne (często ściany stykają
  się bez narożnika, `CT` bywa samotnym słupkiem albo w środku ściany). Zestawy z pełnym kompletem (4 kierunki +
  4 narożniki): `Vault_Wall_Metal_VaultSLAB`, `Industrial_Wall_Metal_INDHandRAIL`, `City_Wall_Metal_WireFence`;
  skały `Mountain_Wall_Stone_ROCKruff*` tylko 2 kierunki + osobne zestawy narożne. Wniosek do obrysu pokoju: reguła
  mechaniczna (boki X = SE/NW, boki Y = SW/NE, linia kratki −1, `CT` tylko gdy zestaw ma), zacząć od pełnych zestawów.
- **Grupy FreeFT (`FreeFT/data/tile_group.xml`, GPL 3) obejmują mało:** 451 kafli = śnieg 256, trawa 96, goła ziemia 52,
  maź 47; jednolitych (do wypełniania) tylko 5 grup. Za to **odmiany z nazw FT**: `<nazwa>_<nr>_<kierunek>` → 680 grup
  ≥ 3 odmian, 9 329 z 9 431 podłóg. Decyzja: krok 3 = odmiany liczone z nazw w edytorze (bez pliku FreeFT); grupy
  FreeFT (8 boków) najwyżej później do przejść na brzegach tych 4 terenów.
- **Odmiany w prostokącie zrobione 2026-12-10 (PC; `.nro` wgrane, czeka na test):** przy wczytaniu kategorii podłogi
  (`_Floor_`, `<rdzeń>_<nr>_<NE|NW|SE|SW>`) dostają grupy: `rot` = ten sam numer, inne kierunki (tylko środkowe:
  Centre/Center/Flat/Plain/Patch), `var` = wszystkie numery (brzegowe: tylko ten sam kierunek). Przycisk w bloku
  prostokąta: „Odmiany: obroty (n)” (domyślnie) → „wszystkie” → „nie”. **Numery to często inne odcienie** (SandDirtCentre
  _1 jasny piasek, _2 ciemna ziemia) – „wszystkie” daje szachownicę plam, dlatego domyślnie obroty. Losowanie stałe
  dla pola (podgląd = wynik), nowe po każdym Postaw. Zrzuty: `MS_STUDIO_MAP_VAR=0/1/2`.
- **Przejścia FreeFT dla 4 terenów zrobione 2026-12-10 (PC; `.nro` + `grupy.json` wgrane, czeka na test):**
  `tools/ft_grupy.py` zamienia `FreeFT/data/tile_group.xml` (GPL 3, poza repo) na `FT/kafle/grupy.json` (na karcie:
  `sdmc:/minisharpnx/FT/kafle/grupy.json`). Edytor: kafel w ręce z grupy jednolitej (śnieg 1, ziemia 3, trawa 4, maź 8)
  → w bloku prostokąta „Przejścia: tak (n)”; każde pole czyta brzeg z 8 sąsiadów (mapa + wcześniej policzone pola),
  bok daje 3 miejsca, róg 1, puste między głównymi = główna; pasujący kafel losowany, reszta = losowe z grupy (czyste).
  Własna implementacja pomysłu `TilesEditor::fillHoles`. **Osie: (x, z) FreeFT = nasze (−Y, −X)** – pierwsza wersja
  (X = x, Y = z) dawała obrócone przejścia (użytkownik: „nie wygląda poprawnie”); sprawdzone na mapach FT: przy tym
  przełożeniu brzegi sąsiadów z grup zgadzają się w 99,3% z 640 tys. pól, w pozostałych 7 symetriach 91–95%.
  Zrzut PC po poprawce: płynny, falisty brzeg śniegu wzdłuż ziemi. `MS_STUDIO_MAP_NOTRANS` = bez.
  Test ziemia + maź (oba kierunki) – ciągły brzeg. **Obsługa jak w FreeFT (użytkownik nie znalazł przycisku):** FreeFT ma
  tryby [P] kafel / [R] losowo z grupy (paleta = po 1 kaflu z każdej z 53 grup, suwak „Dirty %”) / [F] Filling holes
  (paleta = tylko 5 jednolitych) – paleta zmienia się z trybem. U nas: na górze „Kategoria ▼” pozycje **„Tereny
  (przejścia)”** (5 z podpisami: śnieg, ziemia, maź, plama, trawa = sucha `DIRTgrass`) i **„Grupy (losowo)”** (53);
  kafel w ręce pamięta tryb (`Ghost.mode` 0/1/2); przyciski Przejścia/Odmiany widać od razu po wzięciu kafla.
  `MS_STUDIO_MAP_CAT=tereny|grupy`. Później: suwak brudnych, zastępowanie (removing obstacles).
  Paleta „Grupy”: na miniaturze liczba kafli w grupie (×n; czerwone ×1 = losowanie nic nie da – użytkownik dostał
  7 × ten sam róg) i rodzaj z nazwy (teren / bok / wyp = róg wypukły / wkl = wklęsły). Grupy FreeFT: 3 po 1 kaflu,
  26 po 2–4, 24 > 4 (śnieg 78, ziemia 24 czystych).
- **Losowa mapa z terenów zrobiona 2026-12-10 (PC; `.nro` wgrane):** w liście map „+ Losowa mapa (tereny)” (nazwa jak
  Nowa mapa) → 40×40 pól (`gen_terrain`). **Model brzegu = rogi:** każda z 53 grup FreeFT to 4 rogi (miejsca 1,3,5,7)
  + boki = ten sam teren gdy oba rogi równe, inaczej 9 (sprawdzone: 53/53). Pełne komplety tylko ziemia(3)–śnieg(1),
  ziemia–trawa(4), ziemia–maź(8) (+ śnieg–skała 2, bez kafla wypełnienia); siodła (rogi po skosie) – brak kafli.
  Generator: rogi siatki = ziemia + losowe plamy (śnieg/trawa/maź, postrzępiony brzeg), pola bez grupy → ich rogi na
  ziemię (powtarzane), kafel = losowy z grupy o tym brzegu (jednolite: grupa z największą liczbą kafli). Wynik: 1600
  kafli, ~400–470 przejść, 0 pól bez kafla. Jedno cofnięcie zdejmuje całość; mapa niezapisana do „Zapisz”.
  `MS_STUDIO_MAP_NEWRAND=<nazwa>`. To zalążek E7 (mapy proceduralne).
- **Rady (ChatGPT, przyjęte przez użytkownika do kroku „przejścia z map”):** pełny układ 8 sąsiadów (nie pary), częstość
  z oryginałów przy losowaniu, **test odtwarzania** (wyciąć fragment mapy FT, dobrać z danych, porównać z oryginałem –
  sprawdzian przed rysowaniem), żółte niepewne pola, ponowne losowanie jednego kafla. Format binarny – dopiero po
  pomiarze. Następne: test analizy dla jednego zestawu ścian, potem przejścia uczone z map.
- Starsza notatka (10:30): katalog kafli (E3) wyeksportowany i NA KONSOLI (Rozpakuj: 201 plików, 0 błędów, 27 s).
  Wtedy: E2 i w nim animacje kafli w edytorze/`IsoMapa` oraz arkusze mapy
  składane przy zapisie. Paczki na kartę: `build/karta_kafle/minisharpnx/Rozpakuj/kafle_01..03.zip` (215 MB) →
  `sdmc:/minisharpnx/Rozpakuj/`, uruchomić Rozpakuj → `sdmc:/minisharpnx/FT/kafle/`.
- E1 [x] PC i konsola (2026-12-10, sprawdzone: 60 kl/s, sort 1,7–2 ms na konsoli). Jest: wczytanie mapa.json + katalogu,
  lista map (przycisk „Mapa: … ▼”, pytanie Zapisz/Odrzuć/Anuluj przy niezapisanych zmianach – NIGDY zapis bez pytania),
  widok Sprajty/Pudła/Oba (obrysy bez płaskich podłóg), warstwy jako filtr (start „wsz.”, bo stała wysokość chowała do 78%
  górzystych map; „Niżej: przyciemnij/schowaj”, zakres Z warstwy w opisie, zaznaczony zawsze widoczny), krzyżak po osiach
  iso + kompas, lewa gałka = kamera, prawa = zoom, „Dotyk: zaznacz/przesuń” (ruch palca z io.MouseDelta jak touch_scroll –
  InvisibleButton gubił przeciąganie na Switchu), zaznaczanie stuknięciem, przesuwanie z kolizją (dosuwanie do styku,
  blokujący obiekt na czerwono + nazwa i warstwa, „Kolizja: tak/nie”), krok „Sprajt” albo 0.1/0.25/0.5/1/2/3/6/12
  (pozycje zaokrąglane do 0.01), Z −/+, cofanie, zapis (`mapa.json.bak`), licznik kl/s.
  Diagnostyka: dziennik `<appDir>/mapa_log.txt` (wczytanie, pominięte, tekstury, 3 klatki po wczytaniu, zapisy);
  zrzuty konsoli: FTP `emuMMC/RAW1/Nintendo/Album/<rrrr>/<mm>/<dd>/`. Zrzuty PC bez pada: `MS_STUDIO_SCREEN=mapa
  MS_STUDIO_MAP=<folder> MS_STUDIO_MAP_VIEW/LAYER/ZOOM/SEL/MOVE/SAVE/THEN`, `MS_STUDIO_MAP_LOG=<plik>` = czasy klatki.
  Naprawione błędy: `g_root` nieczyszczony przy zmianie mapy (parser dopisywał → bunker02 1073 obiektów);
  `imgui_impl_sdlrenderer2.cpp` podaje SDL tylko wierzchołki danego polecenia (350 → 10 ms/klatkę przy setkach poleceń).
  `FT` w `build/studio_home` to dowiązanie do `build/karta/minisharpnx/FT` (PowerShell go nie przechodzi, Python tak).
- E3 [x] **katalog kafli – eksport zrobiony 2026-12-10** (`sdk/examples/EksportKafli`, 39 s na PC): 91 kategorii (2 poziomy
  folderów FT), 29 957 kafli, 31 127 klatek (154 animowane, do 15 klatek), 109 arkuszy (ostatni w kategorii przycięty do
  zajętej wysokości), 210 MB PNG, 0 błędów; `FT/kafle/kategorie.json` + `<kat1>/<kat2>/iso.json` z `Powierzchnia`
  (stone/gravel/metal/wood/water/snow, ~210 kafli spoza listy = null) i `Klatki` (`IsoKlatka`: Plik, PX..PH, kotwica);
  `IsoSprajt.Nazwa` = ścieżka FT jak w misjach. Kategoria wczytuje się w obecnym edytorze (zrzut: Ruined city objects,
  7 arkuszy). Ustalone z użytkownikiem: mapa wskazuje kafel PO NAZWIE; katalog = paleta edytora; przy zapisie/„Graj”
  edytor składa arkusze mapy tylko z użytych kafli (gra nie wczytuje katalogu). Kopiowanie arkuszy z FreeFT odpada
  (FreeFT nie zapisuje arkuszy – `.tile` 1:1 z `.til`, atlas w `TextureCache` w trakcie gry). Drobne na później:
  `Png.Save` ma tylko stały Huffman (zlib -9 dałby 173 zamiast 210 MB). Liczenie rozmiaru: Python, nie w repo.
  Zostało (w E2): paleta na żądanie, animacje (wspólny licznik), arkusze mapy przy zapisie, mapy wskazują katalog.
  Opis pierwotny: **katalog wszystkich kafli FT** – jak FreeFT (`src/convert.cpp` raz zamienia `.til` → `.tile`; edytor
  `preloadTiles` + leniwe tekstury `TextureCache`; użytkownik na Switchu robił „lazy-palette”), ale od razu leniwie:
  narzędzie `EksportKafli` (MiniSharp na PC, czytnik z `sdk/examples/MapaFT/czytnik/FtMapa.cs`) czyta `tiles_0.bos`
  (29 957 `.til`, 116 MB) → `FT/kafle/<kategoria z folderów FT>/` arkusze 2048² + `iso.json`; spis kategorii; paleta
  wczytuje kategorię na żądanie. Szacunek ~30–35 arkuszy, 150–200 MB – NAJPIERW policz i pokaż. **Wszystkie klatki
  animacji** (`<zar>` po pierwszym = animacja; dziś `FtMapa.cs` bierze tylko pierwszy → woda/lawa stoją; FreeFT: jeden
  wspólny licznik klatek, `Tile::setFrameCounter`) + **rodzaj powierzchni** z `.til` (kroki, super tile). Mapy mają potem
  wskazywać wspólny katalog (dziś `load` szuka arkuszy w folderze mapy – do zmiany: ścieżki względem katalogu).
  Na kartę: ZIP-y + `sdk/examples/Rozpakuj`. Dane gry nigdy do repo.
- E2 [~] **prototyp palety 2026-12-10 (PC i konsola – sprawdzone przez użytkownika):** pod widokiem „Kategoria ▼”
  (lista 91 kategorii w miejscu widoku) + pasek miniatur (palec/kółko, rysowane tylko widoczne); stuknięcie = kafel na
  środku widoku… → **po teście na konsoli (użytkownik): kafel „w ręce” (duch)**: stuknięcie w palecie NIE wstawia,
  tylko pokazuje półprzezroczysty podgląd (zielony = wolne, czerwony = koliduje); przesuwa się bez blokady (krzyżak,
  Z −/+, stuknięcie w mapę = tam), kolizja dopiero przy „Postaw” (nie postawi, pokaże przeszkodę); zostaje w ręce do
  następnego, „Anuluj (odłóż)”/Esc chowa, Enter stawia. Zaznaczony obiekt: przełącznik „Przesuw: z blokadą/swobodny”
  (swobodny: przez inne, przy odznaczeniu kolizja → wraca na miejsce wzięcia, kroki znikają z cofania). Prawy panel:
  blok kafla/zaznaczenia i komunikat na górze, cały panel przewijany palcem (na konsoli Z −/+ był pod krawędzią).
  **Grawitacja** (przełącznik, domyślnie tak): po ruchu w bok kafel w ręce / zaznaczony opada na najwyższy wierzch pod
  sobą (wchodzi na rzeczy do CLIMB = 1 wyżej od spodu – podłogi; nie na dachy nad sobą); bez niczego pod spodem
  zostaje na swojej wysokości (grunt NIE jest podłogą – użytkownik: obiekty poniżej 0), pion: „pod spodem nic”;
  kafel w ręce wchodzi na rzeczy do własnej wysokości (pudełko na pudełko), „Postaw” najpierw opuszcza (nigdy w
  powietrzu), po postawieniu podgląd siada na nim (Postaw, Postaw = stos); `MS_STUDIO_MAP_AT="x,y"` = widok tam; Z −/+
  **Przekrój zamiast warstw** (użytkownik: „warstwy przeszkadzają”): ręczne warstwy usunięte z panelu; chowane jest
  to, co zaczyna się > 10 (−/+) nad poziomem pracy = spód kafla w ręce / zaznaczonego / grunt (sufit bunkrów Z 179,
  dachy znikają same; Z + odsłania piętro). **Przewijanie palcem nie wciska przycisku** (na Switchu wciskało przy
  podniesieniu palca): `touch_block_begin/end` w gui/touch.h – obszar wyłączony od początku przewijania do puszczenia.
  ręcznie (podnieś, przesuń nad stół → siada). Grunt: `"Grunt"` z mapa.json, inaczej wyliczony, pusta mapa = 0.
  **Pion**: od środka podstawy kafla w ręce / zaznaczonego linia w dół do pierwszego wierzchu pod nim (albo gruntu),
  tam obrys podstawy („cień”) i odległość „↓ 4”. „Usun” (+ klawisz Delete), cofanie wstawienia/usunięcia. Zapis: nowy kafel w
  mapa.json jako `{"Kafel": "<nazwa FT>", X, Y, Z}`, usunięte wypadają; wczytanie szuka kafla po nazwie w katalogu
  `<appDir>/FT/kafle` (kategoria z nazwy). Gra (`IsoMapa`) jeszcze NIE czyta `Kafel` – przyjdzie z arkuszami mapy.
  Zrzuty PC: `MS_STUDIO_MAP_CAT=<kategoria> MS_STUDIO_MAP_PUT="10,10,x,u"` (numery palety, x usuń, u cofnij).
  Dalej: Nowa mapa (nazwa przez swkbd, wspólny katalog), paleta na dole (kategorie + filtr nazw), wstawianie z kolizją
  i dosuwaniem, usuwanie, cofanie; potem rysowanie prostokątem (podstawa, potem wysokość: wypełnij / meta-blok /
  zaznacz); zapis ustawień warstw w mapa.json.
- E4 [ ] grupy + przesłony (edycja, podgląd „co zniknie”) + prefabrykaty (grupa zapisana do ponownego użycia).
- **KOLEJNOŚĆ (użytkownik 2026-12-10, analiza ścian / przejścia z map odłożone, bo plan się opóźnia):**
  E2-zapis → E5 Graj + gracz → E8 postacie i NPC → E9 encje → E10 dźwięki → skrypty (E5) → E4 przesłony.
- E2-zapis [x] **mapa gotowa do gry (2026-12-10, PC; `.nro` + `lib/IsoMapa` wgrane, czeka na test):** „Zapisz” składa
  użyte kafle katalogu (+ klatki animacji) w `arkusz_N.png` (2048 szer., półki, `build_sheets` w studio_map.cpp) i dopisuje
  je do `iso.json` mapy (stare `arkusz_*` wymieniane, własne arkusze mapy zostają); obiekt w mapa.json: `Kafel` + `Obraz`
  + `Komorka`. Bez nowych kafli arkusze się nie przebudowują. Edytor: `Kafel` z katalogu, gdy go nie ma – `Obraz`
  (mapa działa bez katalogu). Koder PNG wydzielony: `lib_png_encode` (lib/compress.c, deklaracja w lib/image.h).
  Losowa mapa 40×40: 269 kafli, 639 kawałków, 1 arkusz 1,9 MB, 0,3 s na PC. `IsoMapa`: `Mapa.Licznik` (Time.Millis ×
  `KlatkiNaSekunde` = 10) i klatki w `RysujSprajt`; sprawdzone projektem: 1600 obiektów, 206 animowanych, 3090 klatek.
  **Uwaga: Switch nie nadpisuje istniejącego `lib/IsoMapa` na karcie** (`ensure_builtin_examples`) – po zmianie
  biblioteki wgrać `IsoMapa.cs` przez FTP do `/minisharpnx/lib/IsoMapa/`.
- E5-graj [x] „▶ Graj” w edytorze map (2026-12-10): zapis (pyta, gdy zmiany), projekt `GrajMapa/` (Program.cs
  tworzony, póki ma znacznik – użytkownik może go przejąć) + `start.json` (mapa, środek widoku, zoom); Stop wraca do
  edytora. Test: `MS_STUDIO_MAP_PLAY=1`.
- E5-droga **szukanie drogi (wybór użytkownika 2026-12-10, jak FreeFT `navi_heightmap`/`navi_map`, liczone w C):**
  - [x] 1. mapa chodzenia z pudełek (`modules/iso/navi.c`): pole 1 x 1 ma do 16 poziomów (góry podłóg, schodów, dachów,
    ścian; pudełko do 4 nad poziomem kładzie się na nim, wyższe = nowy poziom), obiekty zabierają poziomy; postać a x a
    stoi, gdy sąsiednie pola różnią się najwyżej o 1. Rodzaj z nazwy FT (`_Floor_/_Stair_/_Step_/_Roof_/_Cap_/_Wall_` =
    chodzi się, `_Object_`/`Stone` = blokuje, Invisible/SPECIAL pominięte jak w FreeFT). Edytor: „Chodzenie: postać 3”
    (2/3/4/7 jak FreeFT; zielone = stoi, czerwone = podłoga, ale nie zmieści się), test `MS_STUDIO_MAP_NAVI=3`.
    mission01: 17 580 pudeł, 690 x 785 pól, 6 ms na PC.
  - [x] 2. prostokąty + połączenia + drabiny (`navi_graph` w navi.c, 2026-12-10): pola, gdzie postać stoi, sklejone w
    prostokąty jednej wysokości (najwyżej 24 x 24), połączone, gdy stykają się bokiem z różnicą wysokości ≤ 1; obszary
    (union-find). **Drabiny** (FT je miał, FreeFT nie): stos segmentów `Generic tiles/Ladders` (1x2x1 / 2x1x1, jeden na
    drugim) = jedna drabina; szersza wzdłuż X (NW) stoi przy ścianie od +Y: wchodzi się od −Y, góra za nią na +Y (NE tak
    samo wzdłuż X) – na mapach FT 154/162 stosów ma podłogę przy szczycie; połączenie dół-góra kosztuje 2 x wysokość.
    Edytor: prostokąty w kolorach obszarów, drabiny żółte (fioletowe = nie znalazła końca), w pasku „obszarów, drabin
    n/m”. 25 map FT: drabin 147/152, graf 2–191 ms na PC (do sprawdzenia na konsoli; gdyby za wolno – zapis do pliku
    przy zapisie mapy). Postacie mają `Climb`/`StandClimbup`/`StandClimbdown` (30 z 34), dźwięki `standheavy*ladder*.wav`;
    cecha „drabina” w E11 dla tych 5, gdzie automat nie trafia.
  - [x] 3. A* po prostokątach (`navi_find`, 2026-12-10): przez każdy prostokąt w punkcie najbliższym dotychczasowej
    drodze, drabina od końca do końca; cel w innym obszarze = od razu 0 punktów; prostowanie (punkt wypada, gdy prosta
    obok idzie po prostokątach, końce drabin zostają). Rodzaj kafla i drabiny w C (`navi_kind`, `navi_ladders`), wspólne
    dla edytora i gry. Gra: `IsoWorld.NaviAdd/NaviBuild/FindPath/NaviRegion/NaviPick`, `IsoMapa`: `Chodzenie(postac)`,
    `Droga(skad, dokad)`, `MiejscePod(x, y, out p)`; test `tests/iso_navi.cs`. Edytor: przy „Chodzenie” stuknięcia =
    start / cel, droga na biało (`MS_STUDIO_MAP_WAY="x,y,z,x,y,z"`). mission01: droga przez drabinę 0,04 ms, przez całą
    mapę (42 punkty) 2 ms. Punkty drogi = róg postaci (pole a x a od niego w +X, +Y).
  - [ ] 4. przy walce turowej: Dijkstra z limitem punktów akcji (zasięg ruchu); flow field dopiero przy wielu NPC.
    Roy-T A* z `tests/projects/astar` zostaje przykładem języka.
- E5-gracz [x] **gracz w „Graj” (2026-12-10, PC; `.nro` czeka na test na konsoli):** `sdk/examples/GrajMapa` (Program.cs,
  Postac.cs; edytor ma je w sobie i z `FtSprite.cs` zapisuje do `GrajMapa/`, dopóki Program.cs ma znacznik). Postać
  `leathermale` staje najbliżej środka widoku; stuknięcie = idź, dwa szybkie = bieg, przeciągnięcie / gałka = widok,
  Y = widok na gracza; drabiny (StandClimbup/down), schodki (`IsoWorld.NaviHeight`), dach nad głową nie przechwytuje
  stuknięcia. Kierunek sprajta FT: 0 = +Y mapy, dalej co 45° przez +X; kotwica klatki = najbliższy róg pudełka.
  Dalej: znacznik startu w edytorze, wybór postaci, dźwięk kroków (zdarzenia są w animacji).
- E5-start [x] **znacznik startu (2026-12-10):** pasek edytora „Start gracza: ustaw / zmień” + stuknięcie (piętro: Przekrój
  na nie), mapa.json `"Start": {X, Y, Z}` (róg pola 3 x 3), start.json `"Gracz": true`; test `MS_STUDIO_MAP_START="0,0"`.
- E4-auto [x] **dachy znikają same (2026-12-10):** `iso_roof` (iso_sort.c) – to, co wisi nad głową (≥ 6 nad stopami) albo
  z bliska zasłania postać z przodu, i wszystko, co się z tym styka; `IsoWorld.Roof`, `Mapa.SchowajDach(p, bok)`.
  Ręczne grupy (E4) tylko tam, gdzie automat się myli. Do decyzji: szlam / woda (na razie zwykła podłoga).
- E5-skrypty [x] **skrypty obiektów i drzwi (2026-12-10, PC; na konsoli jeszcze nie sprawdzone):** panel obiektu „Skrypt”
  (Drzwi gotowe / klasy z `<mapa>/skrypty/*.cs` / „+ Nowy skrypt” / „Edytuj kod” → kod z „← Mapa”; Run przy skrypcie = „Graj”).
  „Graj” pisze `GrajMapa/Skrypty.cs` (fabryka) i `uses.txt`. Stuknięcie w obiekt ze skryptem (albo A) = podejdź i `PoUzyciu`;
  też `PoPodejsciu/PoOdejsciu/PoWejsciu/PoWyjsciu` (IsoMapa); strefa = „Invisible Tile” ze skryptem (nie sprawdzona).
  Kafle „Drzwi/…” (robi `sdk/examples/EksportDrzwi`) mają skrypt `Drzwi` od razu; otwarcie przelicza graf chodzenia (mission01: 150 ms).
- E5 [ ] Skrypty, reszta (Nowy skrypt → klasa `: IsoObiekt` w kodzie),
  zmienne globalne, przejścia między mapami, przesłony w `IsoMapa`, `mapa.PokazWarstwy`. **Gracz:** punkt startu
  wstawiany w edytorze (znacznik), w grze postać FT (`FT/sprajty/characters`, animacje z SprajtyFT/AnimacjeFT), ruch
  po polach (A* z `tests/projects/astar`), kamera za graczem.
- E8 [ ] **postacie i NPC w edytorze:** paleta „Postacie” (characters, critters) – wstawianie jak kafel, kierunek
  (8 stron), właściwości (nazwa, skrypt, zachowanie: stoi / chodzi / patroluje punkty); w grze animacja stania i
  chodzenia. Potem walka turowa (stary krok 8).
- E9 [ ] **encje:** drzwi (otwórz/zamknij, blokują), skrzynie (zawartość), przedmioty (`items`), światła (`lights`);
  import encji z map FT (`.mis` poza `<mapManager>`, stary krok 6).
- E10 [ ] **dźwięki:** punkty dźwięku w edytorze (ambient z `FT/dzwieki/ambient`: pętla, zasięg, głośność; podgląd
  odsłuchu), muzyka mapy, w grze kroki wg podłoża (`Powierzchnia` kafla) i zdarzenia animacji (krok/strzał, −40..−45).
- E11 [ ] **meta-pudełka (pomysł użytkownika 2026-12-10):** obiekt dostaje cechy (meta), a edytor rysuje wokół niego
  ramkę-prostopadłościan (izometryczne pudełko z PX..PH i wysokości) w kolorze cechy, żeby od razu było widać, co na
  mapie „żyje”. Proponowane kolory:
  czerwony = interaktywny (skrypt: `PoUzyciu`, A obok obiektu), niebieski = zniszczalny (`Zycie`, obiekt/kafel po
  zniszczeniu, gruz), żółty = blokuje ruch (kolizja dla A*, domyślnie ściany), zielony = wyzwalacz (wejście w pole
  odpala skrypt: przejście między mapami, pułapka, dialog), pomarańczowy = pojemnik (zawartość, E9), fioletowy =
  przesłona (E4), biały = punkt startu / pojawiania się NPC (E8), błękitny = źródło dźwięku (E10).
  - Kilka cech naraz: ramki jedna w drugiej (lekko powiększone) albo pudełko w paski; filtr „Pokaż meta: wszystko /
    jedna cecha / nic” (przy wielu obiektach ramki zasłaniają mapę).
  - Pudełko może być **bez sprajtu** (sama strefa): niewidzialny bloker, strefa wyzwalacza, strefa dźwięku – wstawiane
    prostokątem jak kafle, rozciągane krzyżakiem, wysokość `+`/`-`.
  - Domyślne cechy z katalogu (np. drzwi = czerwony+żółty, beczka = niebieski), w mapie tylko zmiany dla egzemplarza:
    mapa.json `"Meta": {"Interaktywny": true, "Skrypt": "Drzwi1", "Zycie": 30}` (stare mapy bez `Meta` działają).
  - Panel obiektu: przełączniki cech + pola parametrów (skrypt z listy klas `: IsoObiekt`, życie, zawartość).
  - W grze: `IsoMapa` czyta `Meta` (`obj.Ma("Zniszczalny")`, `obj.Meta("Zycie")`), zdarzenia `PoUzyciu`/`PoWejsciu`/
    `PoZniszczeniu` trafiają do skryptu; podgląd pudełek w grze przełącznikiem (debug).
  - Kolejność: razem ze skryptami (po E10), bo czerwony/zielony bez skryptów nic nie robią; żółty (kolizja) można
    wcześniej, przy graczu (E5), żeby A* omijał ściany.
- E6 [ ] super tile (FreeFT `src/editor/tile_group.*` + `tiles_editor.cpp` `fill`/`fillHoles`: grupa = 8 boków z typem
  powierzchni; import `data/tile_group.xml`: 451 kafli, 53 grupy, nazwy = nasze ścieżki FT) + edycja grup.
- E7 [ ] mapy proceduralne (FreeFT nie ma): szum → powierzchnia na polu 6×6 → `fillHoles` brzegi → rozrzut obiektów
  z kolizją i gęstością → prefabrykaty z E4 połączone ścieżkami (A* z `tests/projects/astar`) → ziarno (seed). W C,
  „Generuj obszar” w edytorze i `Mapa.Generuj(ziarno, …)` w grze.
- Potem: własne zdarzenia w skryptach.

**NOTATKA DLA NOWEJ SESJI (2026-12-09 późnym wieczorem) – krok (5) zrobiony na PC, czeka na pomiar na konsoli.**
- Zrobione: `sdk/examples/EksportFT` → `FT/` (mapy PNG+json, sprajty jako oryginalne `.spr`, WAV), przeglądarka
  `sdk/examples/AnimacjeFT` (gra animacje krok po kroku ze zdarzeniami), `Gfx.MakeImage`/`Gfx.FreeImage`.
  Folder do skopiowania na kartę (USB, użytkownik): `build/karta/` (switch/MiniSharpNX.nro + minisharpnx/FT,
  AnimacjeFT, SprajtyFT/czytnik). Gotowy `FT/` leży tylko tam (poza repo).
- **Pomiar na konsoli 2026-12-09** (AnimacjeFT działa, „super”): Switch ~7x wolniejszy niż PC. Otwarcie `.spr`
  130–410 ms, animacja postaci 230–400 ms (rozpakowanie ~45 %, arkusz z mieszaniem warstw ~55 %), długa (22x8)
  ~1,1 s; `MakeImage` 1–6 ms. Na ładowanie mapy / ekwipunek wystarczy; gdyby nie – dekoder `<zar>` + arkusz w C.
  Kopiowanie na kartę: MTP tysięcy plików = godziny → paczki ZIP po 80 MB + `sdk/examples/Rozpakuj` na konsoli
  (24 paczki, 3332 pliki, 175 s, 0 błędów). `Gui.Lista`: przewijanie palcem (touch_scroll) – do sprawdzenia.
- Zdarzenia animacji (`FtFrame`: krok L/P −40/−41, trafienie −42, strzał −43 z (x,y,z) lufy, dźwięk −44,
  podniesienie −45): plik mówi KIEDY; JAKI dźwięk – gra (kroki wg podłoża, strzał wg broni) – mapowanie w kroku (7).
- Stare (przed krokiem 5):
- Stan: etapy 1 (Gui), 3 (MapaFT), 2 (IsoMapa) zrobione i sprawdzone na konsoli. Ostatni commit `bd46d68`.
- Cel (5): narzędzie `sdk/examples/EksportFT` (MiniSharp, uruchamiane na PC: `build\minisharp.exe <folder> --frames 1`,
  pracuj w kopii w `build/studio_home/`, dane gry NIGDY do repo – `.gitignore` ma `*.mis`, `*.bos`,
  `sdk/examples/MapaFT/mission*/`; dopisz wyjście eksportu). Wynik: folder np. `FT/` z podfolderami:
  `mapy/<misja>/` (kafle_N.png + iso.json + mapa.json – kod jest w `MapaFT/Program.cs` `Importuj`, wydziel go),
  `sprajty/` (arkusze animacji + iso.json – kod w `SprajtyFT/czytnik/FtSprite.cs` i `SprajtyFT/Program.cs`),
  `dzwieki/` (WAV kopiowane z `sound_0.bos`, `sound_amb.bos`). MP3 (711) pomijamy (brak dekodera). Najpierw policz
  rozmiar wyniku i pokaż użytkownikowi; na kartę raczej przez czytnik SD niż FTP (GB).
- Gra: `C:\Program Files (x86)\Steam\steamapps\common\Fallout Tactics\core`. Misje luzem:
  `campaigns/missions/core/*.mis` (12) + w `Mis-Main_0.bos`, `mis-core_*.bos`, `mis-tutor_A.bos` (razem 103 .mis).
  Kafle `tiles_0.bos` (29 957 .til, 116 MB), sprajty `spr-*.bos` (918 .spr, 856 MB po rozpakowaniu), `entities_0.bos`
  (1 498 .ent – definicje encji), dźwięki `sound_0.bos`/`sound_amb.bos` (2 044 WAV). `.bos` = zwykły ZIP (deflate).
- Formaty (źródło: FreeFT `D:\Programowanie\FreeFT\src`, użytkownik wskazał go jako wzorzec): `.mis` = `<world>\0` +
  11 B + zlib (NIE gzip) od bajtu 19, `<mapManager>`: nazwy kafli, 33 B/rodzaj, 28 B, regiony `<region>` z instancjami
  56 B (min/max int×3). Róg w IsoWorld = (min0, min2, min1), rozmiar (max0−min0, max2−min2, max1−min1), rzut
  `IsoWorld(6, 0.5f, 45, 7)`, kotwica kafla = (posX, posY) z .til − przesunięcie klatki. `.til`: `<tile>`, `<tiledata>`,
  `<zar>` z własną paletą. Encje (postacie, skrzynie, drzwi) są w `.mis` POZA `<mapManager>` – krok (6), jeszcze nieczytane
  (FreeFT: `src/game/*_legacy*`, `entity_map`?).
- Braki MiniSharpa (obejść w kodzie, język zamrożony): `string.LastIndexOf`, `string.Replace(char, char)`,
  `MemoryStream(byte[], int, int)`, `BitConverter`. `FileStream` trzyma cały plik w pamięci (limit 256 MB, 2026-12-09).
  Limit 256 obrazków `Gfx.LoadImage` na program → kafle pakuj w arkusze 2048² (`FtArkusze` w `MapaFT/czytnik`).
- Biblioteka map: `sdk/examples/lib/IsoMapa/IsoMapa.cs` (na karcie `lib/IsoMapa`, wbudowana w `.nro` w
  `platform/switch/main_switch.c` EXAMPLES). `IsoSprajt` ma opcjonalny prostokąt PX/PY/PW/PH i `Nazwa` (import FT).
- Sprawdzanie wyglądu: `MS_STUDIO_OPEN=<plik projektu> MS_STUDIO_KEYS="{run}|||..." MS_STUDIO_SHOT=x.bmp build\studio.exe build/studio_home`.
- Konsola: `sh tools/nx_ftp.sh nro` + `curl --disable-epsv -T plik ftp://192.168.1.22:5000/minisharpnx/...`;
  użytkownik pisze „ftp on”, gdy ftpd działa. CI: build `.nro` padał na 403 z pkg.devkitpro.org (nie nasz kod).
- Potem: (6) encje z map, (4) edytor map na Gui (wstawianie z `Mapa.Pole`, usuwanie, skrypty, meta-bloki),
  (7) postać (animacje FT, A*, „wszedł na pole”), (8) NPC i walka turowa.

0. **TERAZ (ustalone z użytkownikiem 2026-12-09): edytor map iso ze skryptami obiektów.** Kolejność etapów 1 → 3 → 2 → 4,
   każdy etap = osobny przykład sprawdzony na konsoli.
   Ustalenia wstępne:
   - **ImGui w grze.** `Draw()` gry jest wołane w tej samej pętli klatek i w tym samym wątku co okna Studio
     (`run_frame` w `gui/studio.cpp`), więc natywne funkcje mogą wołać ImGui wprost w trakcie `Draw()`.
   - **Rzut Fallout Tactics.** FreeFT `worldToScreen` (`D:\Programowanie\FreeFT\src\base.cpp`):
     `(6·(x−z), 3·(x+z) − 7·y)` = romb 2:1 pod 45°, ten sam model co nasz `Iso`.
     Kafle i instancje w `.mis` mają w pliku własne pudełka (min/max, `src/game/tile_map_legacy.cpp`), więc nic nie trzeba dopasowywać.

   Architektura:
   - **C:** `Iso` (jest), `Gui` (nowe, ImGui), `Gfx` / `Input`.
   - **`lib/IsoMapa/` (MiniSharp):** runtime mapy.
   - **Gra:** `using IsoMapa;`, klasy `: IsoObiekt`.
   - **Edytor map:** projekt w MiniSharpie na `Gui` + `Iso` + `File` + `IsoMapa`.
   - **Dane:** folder sprajtów + `iso.json` (z ekranu Sprajty iso / IsoObrys) = katalog obiektów.
     `mapa.json` = rzut + lista `{sprajt, komórka, x, y, z, skrypt, właściwości}`.

   (1) [x] **`Gui` – ImGui dla programów MiniSharp** – zrobione 2026-12-09 na PC (zrzut Studio), `.nro` zbudowane.
       Zmiana wobec planu: wywołania `Gui` tylko w nowym hooku **`static void OnGui()`** (co klatkę ekranu, po obrazie
       z Draw) – `run_frame` woła Draw przed `ImGui::NewFrame` i nie w każdej klatce, więc okna z Draw by migały.
       `Gui.Tekst` na Switchu = klawiatura systemu (swkbd), nie OSK Studio. Pliki: `lib/gui.c|h`, `gui/studio_gui.cpp|h`,
       przykład `sdk/examples/Okienka`, rozdział 33, test `tests/gui_stub.cs`.
       [x] sprawdzone na konsoli 2026-12-09 (Okienka): pasek, lista, suwak, swkbd w `Gui.Tekst`, malowanie palcem,
           stuknięcie w okno nie trafia do gry, stemple z szuflady.
       [ ] nawigacja padem po oknach Gui (np. `Gui.Pad(true)` = `NavEnableGamepad`; dziś pad idzie tylko do gry).
       Pierwotny opis:
       - **API:** wąskie, w stylu C#, bez `ref`, wartość wraca z funkcji:
         `if (Gui.Okno("Mapa")) { if (Gui.Przycisk("Zapisz")) …; v = Gui.Suwak("Skala", v, 0.25f, 4); s = Gui.Tekst("Nazwa", s); Gui.Koniec(); }`.
         `Gui.Tekst` otwiera OSK, jak edytor Studio.
       - **Mały ekran od razu:**
         - duże przyciski liczone od rozmiaru czcionki;
         - przewijanie palcem (`touch_scroll`);
         - gotowe układy `Gui.Pasek(prawo, szer.)` i `Gui.Szuflada(dół)`;
         - nawigacja padem;
         - `Gui.ZajmujeDotyk`, żeby gra nie reagowała na stuknięcia w okna.
       - **Testy:** zwykłe testy PC nie mają ImGui, więc tam `Gui` = pusta zaślepka; wygląd sprawdzany zrzutami `studio.exe`.
       - **Przykład:** Loch albo nowy, na Switchu.
   (3) [ ] **Import mapy Fallout Tactics** – 2026-12-09: [x] czytnik + przeglądarka `sdk/examples/MapaFT` (PC: Studio,
       mission01 = 17 671 kafli z 1 836 rodzajów, 2 arkusze 2048², sortowanie `Iso` bez błędów na zrzucie). Gra:
       `C:\Program Files (x86)\Steam\steamapps\common\Fallout Tactics\core` (misje luzem w `campaigns/missions/core/`,
       kafle w `tiles_0.bos`). Import na PC: `build\minisharp.exe build\studio_home\MapaFT --frames 1` (2 s) → folder
       `mission01/` (arkusze + `mapa.json`, poza repo – `.gitignore`). `byte[]` / `File.ReadAllBytes` do 256 MB (było 64).
       [x] na konsoli 2026-12-09: „w miarę ok”; cała mapa naraz (zoom 0.1, 17 671 kafli) przycina – nie będzie tak używana.
           Różowe płyty nad namiotami = `Generic tiles/Invisible Tile` (blokady edytora FT) – chowane, przełącznik „Niewidzialne”.
           [ ] użytkownik widział „kilka miejsc” ze złą kolejnością rysowania – do znalezienia, gdy wróci do map FT.
       [ ] obiekty z sprajtów (`<entity>`/drzwi, skrzynie, postacie) – dziś tylko kafle, jak FreeFT.
       [ ] `FileStream` czytający z dysku kawałkami (dziś cały plik w pamięci: 116 MB `tiles_0.bos` na Switchu?).
       Pierwotny opis: (tylko na użytek użytkownika: dane zostają na karcie, w repo tylko kod czytnika, jak SprajtyFT).
       - **Czytnik w MiniSharpie:**
         - `.bos` (ZIP) → `.mis`: `<world>`, gzip, `<mapManager>`, nazwy kafli, `<tile>` z bbox, regiony, instancje 56 B z pudełkami min/max;
         - kafle `.til` (`Tile::legacyLoad`, podobne do `.spr`) → PNG + `iso.json`;
         - na końcu nasz `mapa.json`.
       - **Najpierw przeglądarka mapy** (przewijanie, zoom): potwierdza format i sortowanie na dużej prawdziwej mapie.
   (2) [x] **`mapa.json` + `lib/IsoMapa`** – zrobione 2026-12-09 (PC). Biblioteka `sdk/examples/lib/IsoMapa/IsoMapa.cs`
       (na karcie `lib/IsoMapa`, wbudowana w `.nro`): `IsoMeta/IsoObraz/IsoSprajt` (iso.json + opcjonalny prostokąt
       PX..PH i `Nazwa`), `MapaPlik/ObiektPlik` (mapa.json), `IsoObiekt` (Start/Update/Dotkniety/Rysuj, Przesun,
       ZmienSprajt, Wlasciwosc, Widoczny), `Mapa` (Nowa/Wczytaj(plik, fabryka)/Zapisz/Dodaj/Usun/Update/Rysuj/Pod/Pole/
       Zoom/Wysrodkuj). Obiekty ze skryptem = ruchome w Iso, reszta sortowana raz; arkusze ładowane przy 1. rysowaniu.
       Przykład `MiastoSkrypty` (wbudowany), `MapaFT` przeszła na iso.json + mapa.json (wczytanie 0,3 s na PC), test
       `tests/projects/isomapa`, rozdział 34. `MS_STUDIO_OPEN=<plik>` = Studio otwiera ten plik na starcie (zrzuty).
       [ ] `Kolizja(inny)` z planu – jeszcze nie (potrzebna przy ruchu postaci).
       [x] na konsoli 2026-12-09: MiastoSkrypty i MapaFT przez IsoMapa – „wszystko ok”.
       Pierwotny opis:
       - **Klasa bazowa:** `class IsoObiekt { virtual Start() / Update() / Dotkniety() / Kolizja(inny) }`
         z pozycją, pudełkiem i właściwościami z mapy (słownik tekstów).
       - **Skrypty bez refleksji:** edytor generuje do projektu `Skrypty.cs` ze `switch (nazwa) { case "Drzwi": return new Drzwi(); }`
         (język zamrożony – bez zmian w kompilatorze).
   (4) [ ] **Edytor map (MiniSharp, na `Gui`).** 2026-12-09: pierwsza wersja `sdk/examples/EdytorMap` (wgrana na
       konsolę, czeka na opinię): wybór mapy (foldery obok z iso.json + FT/mapy), tryby Wstaw/Zaznacz/Usuń, paleta na
       dole (filtr nazw), kursor padem, przeciąganie obiektu po polach, wysokość, krok pola, cofanie (200 kroków),
       panel obiektu (skrypt z klas `: IsoObiekt` w .cs folderu, właściwości), zapis z mapa.json.bak. „Graj” – brak
       (MiniSharp nie umie uruchomić innego programu). `Gui.Lista`: przewijanie palcem, szeroka, nieprzezroczysta.
       - **Ekran:** mapa na cały ekran, z prawej wąski pasek (Wstaw / Przesuń / Usuń / Wysokość / Cofnij),
         na dole szuflada z paletą sprajtów z `iso.json`.
       - **Pad:** krzyżak = kursor po polach, A wstaw, B usuń, L/R poprzedni/następny sprajt.
       - **Dotyk:** stuknięcie = wstaw lub zaznacz, przeciągnięcie = przesuń.
       - **Panel obiektu:** skrypt z listy klas `: IsoObiekt` znalezionych w `.cs` projektu, właściwości.
       - **„Graj”** uruchamia projekt gry z mapą.
       - Pudełka sprajtów dalej w ekranie Sprajty iso.

   Dalej (propozycja 2026-12-09, po etapach 1–3, zakres od użytkownika: „baza do nauki nowej gry”):
   (5) [x] **Eksport zasobów FT** – 2026-12-09 (PC): `EksportFT` → `FT/` 1,7 GB: 103 misje (12 luźnych = kopie z
       archiwów), 918 `.spr` bez zmian (gra rozpakowuje animacje sama: `FtSprite.Open/Decode` + `Gfx.MakeImage`),
       2044 WAV; MP3 pominięte. [ ] pomiar AnimacjeFT na konsoli (`czasy.txt`).
   (6) [ ] **Rzeczy z map FT** (encje w .mis: postacie, skrzynie, drzwi) jako obiekty IsoMapa.
   (4) edytor map – jak wyżej.
   (7) [ ] **Postać**: animacje z arkuszy FT (8 kierunków), ruch po siatce z A* (biblioteka z tests/projects/astar),
       zdarzenie „wszedł na pole” (meta-bloki: `Widoczny = false` + skrypt), `Kolizja`.
   (8) [ ] NPC i walka turowa (logika gry w MiniSharpie).

   Odłożone:
   - port Sceny 01 z `D:\Programowanie\unity-iso-tools` (dane wyciągnięte skryptem `unity_scena.py`, jeszcze nie przeniesione);
   - poprawki rombu w Sprajty iso: pole wyśrodkowane pod pudełkiem, cieńsza linia, przełącznik siatki;
   - ogólna macierz rzutu 2×2 (gdyby kiedyś trzeba było rzutu innego niż obrócony, spłaszczony kwadrat).
0b. **NA JUTRO (ustalone z użytkownikiem 2026-12-08 wieczorem)** – stan: asystent AI i ekran „Sprajty iso” w Studio
   gotowe i wypchnięte (commit 60d1c4e), `.nro` z nimi już na konsoli, folder `SprajtyGra` na SD i w `build/studio_home`.
   (a) **Ekran GitHub w Studio** (Menu → GitHub): szukanie repo (`api.github.com/search/repositories`, ~10/min bez
       logowania), drzewo folderów/plików (`/repos/{o}/{r}/contents/{path}`, 60 zapytań/h bez tokena; opcjonalny token
       w pliku `github.token` obok `openai.key`, w `.gitignore`), podgląd kodu, pobieranie pliku (.cs/.png/.wav) albo
       folderu jako projektu do folderu programów, licencja repo widoczna przy pobieraniu, pobrany `.cs` od razu
       kompilowany + przycisk „Przerób na MiniSharp” (wysyła do asystenta AI). Użyć `http.cpp` + `json_mini.h`.
   (b) **„Dołącz…” w panelu AI**: przykład z `sdk/examples`, rozdział Pomocy albo plik z GitHuba (link
       `github.com/.../blob/...` w pytaniu → Studio pobiera z `raw.githubusercontent.com` i dokleja treść).
   (c) Test na konsoli: panel AI (dotyk, swkbd, sieć; użytkownik wgrywa `sdmc:/minisharpnx/openai.key` przez FTP –
       zapytać, czy mam to zrobić), ekran „Sprajty iso” na `SprajtyGra`.
   Potem: pomysł 6 z `edytor.Pomysly.md` (API ImGui dla programów MiniSharp) – do decyzji użytkownika.
1. ~~Serializacja JSON~~ – zrobione 2026-12-08 (zob. „Stan na koniec sesji 2026-12-08 – JSON”).
   2026-12-08: zrobione `Queue<T>`/`Stack<T>` (`lib/collections.c`) i argumenty po nazwie (`bind_named` w
   `comp_call.c`: kopia wywołania w kolejności parametrów, luka = wartość domyślna; przy zmianie kolejności argumenty
   z efektami ubocznymi najpierw do slotów tymczasowych; funkcje wbudowane i delegaty – czytelny błąd; wnioskowanie
   typów generyków nie zna nazw). Dalej – zob. „Do decyzji użytkownika” (drugie Mono).
   **Wcześniej planowane:** kolejne sprawdziany na prawdziwych bibliotekach C# i braki z rozdziału 28 („Czego jeszcze nie ma”:
   `int?`, `Queue`/`Stack`, argumenty po nazwie, `DateTime`, modyfikator `new`, `GetType()`…); przy JSON-ie zostały:
   odczyt przez konstruktor z parametrami, `HashSet` jako tablica, `Deserialize<object>`.
2. **N2 – TERAZ** (kolejność 2026-12-08): (a) backend SDL2 (`switch-sdl2` z dkp-pacman) + czcionka TTF z polskimi
   literami, okno 1280×720 na Switchu i PC, `UiBackend` (app/ui.h) i `GfxBackend` na nim; (b) istniejący edytor
   `app/` (edytor, terminal, menu, Help) na Switchu: klawiatura USB/BT, swkbd, dotyk – pisanie i Run na konsoli;
   **klawiatura ekranowa z kursorem-cieniem** (wymaganie użytkownika 2026-12-08, wzór: Fuze4 na Switchu):
   półprzezroczysty kursor nad `app/keyboard.c` przesuwany lewą lub prawą gałką, klawisz pod kursorem podświetlony,
   A = wciśnij; lekkie przyciąganie do środka najbliższego klawisza przy wolnym ruchu i rozpędzanie przy dłuższym
   wychyleniu (stałe do strojenia na konsoli); dotyk działa równolegle. Przyciski na start (do poprawy po testach):
   B Backspace, Y spacja, X warstwa, L/R kursor w tekście, ZR Enter, ZL schowaj/pokaż klawiaturę;
   (c) pad i `Audio` dla gier.
   **Zmiana 2026-12-08 (użytkownik): edytor od razu na Dear ImGui**, nie stary `app/`. Zrobione: **Studio**
   (`gui/studio.cpp`, C++: ImGui 1.91.9b + backend SDL2/SDL_Renderer + `ImGuiColorTextEdit` (fork santaclose,
   `std::regex` zamiast boost) + JetBrains Mono z polskimi literami) – lista programów/projektów, edytor C#, Run/Stop,
   wynik i `Console.ReadLine` w panelu, nowy plik/projekt, skok do linii błędu, przycisk „Klawiatura” (swkbd).
   Na PC `tools\studio.ps1`, na Switchu ekran startowy `.nro` (testy z pliku `auto` dalej tekstowo; gdy SDL padnie –
   stare menu tekstowe). Sprawdzone: PC (Run + ReadLine), yuzu (ekran, dotyk). `File.Move`/`Directory.Move`: gdy `rename`
   zawiedzie (yuzu), kopiowanie + usunięcie – testy w yuzu 409/409. Zrobione też: [x] klawiatura ekranowa z kursorem-cieniem
   (`gui/oskbd.cpp`, 3 warstwy, gałka z przyspieszaniem i przyciąganiem, dotyk), [x] panel Pomoc (`gui/studio_help.cpp`,
   rozdziały `sdk/docs` z romfs, „Wypróbuj w edytorze”), [x] chowane panele (pliki, konsola, „Sam kod”).
   Po teście na konsoli (2026-12-08, „działa wszystko”): [x] duże przyciski na przewijanym pasku + Menu (Nowy plik/projekt,
   Kopiuj/Wytnij/Wklej, Sam kod, Wyjdź), [x] Cofnij/Ponów, [x] zoom A−/A+ (czcionka budowana w dokładnym rozmiarze,
   zapis w `studio.cfg`), [x] przewijanie palcem z bezwładnością (`gui/touch.h`; w kodzie przeciągnięcie przewija,
   stuknięcie stawia kursor), [x] krzyżak/L/R przesuwa kursor w kodzie zawsze, [x] klawiatura: duże litery, wysoki kontrast,
   konsola chowa się na czas pisania, [x] Pomoc: zakładki „Spis API” (z tablic funkcji, stałych i klas biblioteki –
   zawsze aktualny, opisy systemów ręczne) i „Słowa kluczowe”.
   [x] podpowiedzi (2026-12-08): po `wyrażenie.` lista członków z `svc_complete` (`gui/studio.cpp`, `sug_*`), filtrowana
   przy pisaniu; dotyk = stuknięcie, pad = krzyżak góra/dół + A lub ZR (B zamyka), PC = strzałki + Enter/Tab (Esc zamyka);
   w nawiasie wywołania sygnatura nad linią (`svc_signature`). W projekcie usługa zna też pozostałe pliki `.cs` folderu.
   Lista otwiera się tylko przy pisaniu (sam ruch kursora jej nie otwiera – krzyżak zostaje wolny). Pomysły użytkownika:
   `edytor.Pomysly.md`.
   [x] przyciski pada do ustawienia (2026-12-08, prośba użytkownika): `PadAct` w `gui/oskbd.h`, ekran Menu → „Przyciski pada”
   (stuknij, wciśnij przycisk; trzymane ZL/ZR = skrót; zajęty przycisk zamienia się miejscami), zapis `pad.<id>=ZL+B`
   w `studio.cfg`. Domyślnie B znak spod kursora, A Enter, X Backspace, Y spacja, L/R kursor, ZL+B shift, ZL+A warstwa,
   ZL+X/Y A-/A+, ZL+L/R cofnij/ponów, ZR+X Menu, ZR+Y klawiatura, ZR+A Run/Stop, ZR+B zapisz. Krzyżak stały (kursor).
   [x] zoom osobno dla paneli (kod, pomoc, konsola, pliki+pasek = `zoom.code/help/out/ui`): A-/A+ działa na panel dotknięty
   ostatnio (żółta ramka), osobna czcionka ImGui dla każdego panelu. Na konsoli jeszcze niesprawdzone (build-62+).
   [x] układ pod mały ekran (2026-12-09, prośba użytkownika): górna linia Menu / Run / Cofnij / Klaw. / Konsola + plik,
   `linia:kolumna`, status; **Menu na cały ekran** (`menu_screen_ui`: kafelki Czynności + zakładka Pliki – pasek plików
   z lewej usunięty); konsola w miejscu klawiatury po Run (pisanie padem = `Osk::wantKeys` przywraca klawiaturę);
   klawiatura 6 rzędów (48% wysokości), zielony rząd kodu `( ) { } [ ] ; = " < > +` na każdej warstwie, cyfry też
   w warstwie `#+=`; kursor widoczny bez fokusu (`mShowCursorAlways`). Podpowiedzi także dla zwykłego słowa od 2. litery
   (`Con` → `Console`), sortowane: zgodna wielkość liter, potem krótsze; tab bierze podpowiedź. Sprawdzian bez pada:
   `MS_STUDIO_KEYS` (zdarzenia klawiatury/pada co 4 klatki), `MS_STUDIO_SHOT` (.bmp), `MS_STUDIO_DUMP` (tekst).
   Menu radialne (ZR + gałka) – może później, tylko na padzie. Rozdział 18 dalej w większości o 3DS – do przepisania.
   **Następne:** zakładki plików, motywy kolorów,
   potem ekran gry (GfxBackend na SDL) i pad dla gier. Dawniej: grafika, dźwięk (`Audio`) i wejście na Switchu (SDL2, jeden ekran 1280×720, pad, dotyk) – szczegóły w sekcji N2 i w decyzjach.
   **Asystent AI (OpenAI) w Studio** (prośba użytkownika 2026-12-08, `edytor.Pomysly.md` pkt 5): [x] warstwa HTTPS
   `gui/http.cpp` (libcurl: PC `mingw-w64-x86_64-curl` z certyfikatami Windows, Switch `switch-curl` = systemowy SSL,
   gniazda tylko na czas zapytania), klucz w `<appDir>/openai.key` (`ai_key_load`, w `.gitignore`), sprawdzian
   `MS_STUDIO_SCREEN=nettest` (PC bez klucza: HTTP 401 = połączenie OK; z kluczem wypisuje modele gpt*).
   [x] panel `gui/studio_ai.cpp` (Menu → Asystent AI): czat, „dołącz mój kod”, instrukcja = ściągi 28 i 19 + `api_text()`
   (~40 tys. znaków, ~11 tys. tokenów na pytanie), wątek SDL z „czekam…” i Stop, [x] Wstaw / Zastąp plik / Kopiuj /
   Zapisz jako, [x] „Napraw błąd” + „Zapytaj AI o błąd” przy konsoli, [x] kompilacja kodu z odpowiedzi (1 automatyczna
   poprawka), [x] wybór modelu (`ai.model` w studio.cfg, domyślnie `gpt-5.4-mini`), [x] licznik tokenów (salda API nie
   daje), sprawdzian bez okna `MS_STUDIO_SCREEN=aitest` (+ `MS_STUDIO_AI_QFILE`). [x] „Obrazek”: `gpt-image-2.6-flare`
   z `background: transparent` → `obrazekN.png` w folderze pliku (zapasowo `gpt-image-2` + tło magenta wycinane w
   Studio, PNG przez zlib), test `MS_STUDIO_SCREEN=imgtest`. [ ] test na konsoli (dotyk, swkbd, sieć);
   później `HttpClient` dla programów MiniSharp
   **Sprajty iso w Studio** (2026-12-08): [x] ekran `gui/studio_iso.cpp` (Menu → Sprajty iso, `MS_STUDIO_SCREEN=iso` +
   `MS_STUDIO_ISO=<folder>`): obrys z uchwytami, pola −/+/klawiatura, miniatury, podgląd 3×3, zapis `iso.json`
   (rozdział 32). [x] SprajtyFT: wszystkie `*.spr`, kotwica z prostokąta klatki. [ ] sprawdzić na konsoli (dotyk, OSK)
   na folderze `SprajtyGra` (prywatne sprajty użytkownika, tylko na SD i w `build/studio_home`, nie w repo).
   Pomysł: API ImGui dla programów MiniSharp (`edytor.Pomysly.md` pkt 6) – wtedy takie narzędzia jako programy.
   (wtedy `http.cpp` do `lib/`).
3. **N3** – edytor (Dear ImGui); w nim też podpowiedzi elementów krotek (`lang/codeindex.c` czyta tekst, krotek jeszcze nie zna).

## Notatki techniczne z etapów (do zajrzenia przy pracy w danym miejscu)
- **N1.9 implicit/explicit (2026-12-07).** Parser: metoda statyczna o nazwie `"operator implicit"`/`"operator explicit"`
   (`OP_IMPLICIT_NAME`, `opTok` = `OPTOK_IMPLICIT`/`OPTOK_EXPLICIT` w `ast.h`); sprawdzanie w `compiler.c` (własny typ,
   bez interfejsu/`object`/bazy, para S→T tylko raz). `conv_op` (`comp_expr.c`) szuka w obu typach i ich bazach
   (parametr przyjmuje źródło, wynik pasuje do celu przez `assignable`; dokładne typy wygrywają); używają go `coerce`
   (przypisania, argumenty, `return`), `E_CAST` (też `(int)x` przez `operator float` + rzutowanie liczby),
   `pick_overload` (`comp_call.c`) i `user_op` (operand przez konwersję; lewy – prawy odkładany do slotu tymczasowego).
   Braki: konwersja przed wbudowanymi operatorami (`metry * 2` bez `operator *`, gdy jest `implicit operator float`),
   do parametrów funkcji natywnych, w `==` i we wnioskowaniu typów generyków.
- **N1.9 object/Equals (2026-12-07).** `object` to nazwa typu w `resolve_typenode` (nie słowo kluczowe; też `Object`
   bez własnej klasy i `System.Object`) → `tObject` (`T_OBJECT`, w `type_isref`). Wartości są tagowane, więc „boxing”
   to zwykle nic; `coerce(→object)`: enum → `OP_OBJ OB_BOXENUM` (instancja klasy enuma, pole 0 = wartość, `ToString`
   daje nazwę), struct → `OP_COPY`. Wyjmowanie: `emit_obj_test` (`comp_expr.c`) = `OP_ISINST` z klasą albo
   `MS_ISINST_BUILTIN(T_*)` (ujemny kod; tryb 0 is / 1 as / 2 rzutowanie z unboxingiem), używa go też `type_test`
   we wzorcach; stała we wzorcu na `object` = `OB_DEFEQ`. `override Equals(object)`/`GetHashCode()` jak `ToString`:
   selektory `c->equalsSel/hashSel`, `ClassRT.equals/hashCode`; VM `value_eq`/`hash_value_` wołają je zagnieżdżenie
   (`vm_call_args`, przed tym `SYNC()`, błąd → `vm->nestedFail` → `NESTED_CHECK()` w OP_LIST/OP_DICT/GETELEM/SETELEM).
   `value_eq` porównuje też typ (1 ≠ 1L). Natywne parametry `T_OBJECT` dalej tylko referencje (`native_obj`).
   `NULLCHK` sprawdza `== V_NULL` (object może trzymać liczbę). `Enumerable.Contains` = `object.Equals`.
   Braki: `GetType()`, `byte`/`short` w `object` nieodróżnialne od `int`, `object == object` z liczbami zawsze false,
   `s.Equals(obj)`/`5.Equals(obj)` z argumentem `object`, `foreach (string s in listaObject)` (niejawne rzutowanie).
- **N1.9 krotki (2026-12-07).** `lang/comp_tuple.c`: typ krotki = `T_STRUCT` z `Type.tup` (liczba elementów),
   `params` (typy), `enames` (nazwy); klasa struktury na każdą listę typów elementów (pola `Item1..`), dopisana za klasami
   programu (`c->classes` ma zapas `TUPLE_CLASSES`), w `finish_tuples` dostaje `ClassRT` i `ToString` w bajtkodzie
   (enumy po nazwie, `ToString` klas). Parser: `TypeNode.base == TK_LPAREN`, `E_TUPLE`, deklaracje w rozkładaniu jako
   `E_OUT` z `op = 2`, `foreach (var (a, b) in xs)` obniżone do ukrytej `$fe<zagnieżdżenie>` (`isDefault` dla drukarki).
   Rozkładanie: `deconstruct` w `comp_expr.c`; `==`: `tuple_compare`; konwersje element po elemencie: `tuple_convert`.
   Braki: wzorce krotek w `switch`, `Equals`/`GetHashCode` na krotce, `Deconstruct` we własnych klasach, podpowiedzi edytora.
- **N1.4 pliki binarne (2026-12-07).** (a) `byte`, `byte[]`; (b) `File`/`Directory`; (c) strumienie,
   `IDisposable`, `using`, `sbyte/short/ushort`; (d) `lib/compress.c`: `GZipStream`/`ZLibStream`/`DeflateStream`
   (rozpakowanie stb_image, pakowanie własnym koderem: LZ77 + stałe kody Huffmana) i `Png.Save/Encode` (RGBA,
   filtr wybierany dla każdego wiersza); (e) przykład `sdk/examples/SprajtyFT` – czytnik sprajtów Fallout Tactics
   (`czytnik/FtSprite.cs` przez `uses.txt`, 4 warstwy z własnymi paletami, RLE `<zar>`), sztuczny `przyklad.spr`
   z `tools/make_ft_sample.py` (Python, niezależnie od MiniSharpa). Sprawdzone na prawdziwych plikach z gry
   (`MutantDog.spr`: 15 animacji × 8 kierunków, ok. 1,6 s na PC). Przykłady z `tests/expected/example_<nazwa>.txt`
   są uruchamiane jak projekty (PC w `build/examples/`, PNG porównane bajt w bajt; Switch jako `example_<nazwa>`).
   Braki zauważone przy N1.4 (kandydaci do N1.8): `using` na klasie bez `IDisposable` kompiluje się;
   `byte/int.ToString("X2")` (formaty liczb); `Directory.GetFiles`; `long`; sumy kontrolne przy rozpakowaniu,
   gzip z kilku członów; czytanie ZIP (`.bos`) wprost – `DeflateStream` już jest, brakuje `ZipArchive`.
- **N1.5 własne generyki (2026-12-07).** Jak działają metody generyczne (N1.5b): szablon = `GTmpl` (`C.gtmpls`, poza `CClass.methods`); `find_call` →
   `gen_cands` wnioskuje typy (`unify` po kształcie TypeNode: `T`, `T[]`, `List<T>`, `Dictionary`, `Func/Action`,
   klasy generyczne i ich bazy; potem lambdy: `peek_lambda` z wynikiem `tInfer`), `pick_overload` (nie-generyczna
   wygrywa remis), `gen_instance` robi instancję „Max<int>” z nowym slotem (`new_func`: `P->funcs` rośnie przez
   realloc, stąd indeksy zamiast wskaźników w `peek_type`/`compile_lambda`), kolejka `C.ginst` kompilowana po
   `compile_static_init`; `C.gm` = instancja, której `T` rozwiązuje `type_param` (przed `T` klasy). `peek_type`
   cofa też instancje zrobione w podglądzie. Błąd w instancji ma dopisek `(in 'Dl<int>')`.
   Znane braki: nieużyty szablon nie jest sprawdzany; printer gubi `where`;
   `IEnumerator.MoveNext/Current` ręcznie nie działa; `new T()` dla `T = int` = błąd; metoda generyczna nie może być
   virtual/abstract ani w interfejsie, ani wartością (`Func<int,int> f = Id<int>;`); `Stos<T>` z `T` metody działa
   tylko, gdy program pisze gdzieś indziej `Stos<int>` (klasy powstają przed kompilacją); edytor nie podstawia `T`
   w typie wyniku (`Narz.Id("a").` nic nie podpowiada).
