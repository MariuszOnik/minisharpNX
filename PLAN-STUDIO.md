# PLAN-STUDIO: nowe Studio na PC (układ jak w Unity) + odtwarzacz gier na konsoli

Gałąź **`studio-pc`** (założona 2026-12-14 od `main`, commit 400d90c). Decyzje Mańka z rozmowy 2026-12-14.
**Jak pracujemy:** jeden krok = jedna sesja czatu. Na koniec kroku: test na **TestSkryptow** (projekt wzorcowy),
lokalny commit na `studio-pc` (bez pusha), uzupełniona sekcja „Stan” i **notatka na start** następnego kroku.
Nowa sesja zaczyna od tego pliku: „Stan” → pierwszy krok bez [x] → jego „Na start”.

---

## Stan (aktualizuj na końcu każdej sesji)

- 2026-12-14: plan napisany, gałąź `studio-pc`.
- 2026-12-14 (krok 0): T1–T4 rozstrzygnięte (wszystkie wg rekomendacji, niżej). Szkielet `build/studio_pc.exe`
  (`gui/pc/studio_pc.cpp`, `make studio_pc`, `tools\studio_pc.ps1`): ekran startowy (Nowy projekt, lista projektów
  z Edytuj / Graj), okno projektu (Hierarchia: projekt + sceny z `mapy/`, Scena, Inspektor: projekt/scena/plik,
  dół: Zasoby projektu = drzewo plików, Biblioteka = zaślepka, Konsola z Console.ReadLine), przegrody przeciągane,
  układ i ostatni projekt w `<home>/studio_pc.cfg`. ▶ Graj = Program.cs projektu w panelu Scena (Gui.* nad obrazem),
  ■ Stop / Esc. Sprawdzone zrzutem: TestSkryptow gra w panelu Scena; stare `studio.exe` dalej się buduje.
  Maniek przetestował: działa – **krok 0 [x]**. **Następny: krok 1.**
- 2026-12-14: decyzja 9 (poprawiona z Mańkiem): scena jest ogólna jak w Unity – co to za program, decydują
  skrypty i komponenty (gra iso, platformówka, roguelike, edytor dialogów). Iso/2D/Ekran to tylko **ustawienia
  widoku** sceny, nie typ projektu; wymaganie 11, kroki 10–11 = projekty wzorcowe.
- 2026-12-14 (krok 1 **[x]**, Maniek przetestował: dodawanie, kopiowanie ścieżek, Przywróć z Biblioteki): Biblioteka `build/studio_home/Assets/` układana skryptem
  `tools\biblioteka.ps1` (można powtarzać, niczego nie nadpisuje): `Grafika/Kenney`, `Kafle/FT`, `Dzwieki/FT` =
  dowiązania (junction) do źródeł, bez kopiowania 360 MB; `Animacje/FT/critters` (bdc, deathclaw), `Animacje/FT/doors`,
  `Grafika/FT/cursor`, `Animacje/Kenney/space-kit` (astronautA, rover ze Studia 3D),
  `Animacje/Kenney/isometric-miniature-prototype` (Human) = kopie eksportów z TestSkryptow; `zrodla.json` (licencje).
  Studio PC: `gui/pc/pc_assets.cpp` (+ `pc_files.h`): zakładki „Zasoby projektu” i „Biblioteka” = drzewo folderów
  + kafelki z miniaturami, 11 typów (rozpoznawanie po polach .json: Arkusze+Ramki, Obrazy+Kafel…; x1.wav, x2.wav = jeden
  dźwięk), filtr typu, szukanie w podfolderach, rozmiar kafelków. Inspektor zasobu: podgląd, animacje (zwinięte),
  kafle, pliki, pola JSON (drzewo), treść tekstu/skryptu, „Edytuj animacje” wyszarzone (krok 7). „Dodaj do projektu”
  (folder do zmiany) z pytaniem, gdy nadpisuje inną wersję. **Sprajt i dźwięk to osobne zasoby** (Maniek: ciche
  powiązania są niebezpieczne): sprajt kopiuje się bez dźwięków; inspektor sprajtu pokazuje „Dźwięki animacji”
  (`"Plik"` ze zdarzeń) – w projekcie „jest” / „BRAK” w `<folder>/../dzwieki/` (tam szuka gra) z przyciskiem „Dodaj
  z Biblioteki” (klika użytkownik), w Bibliotece – czy są w `Assets/Dzwieki`; zdarzenia bez dźwięku („krok L/P”) to
  znaczniki dla skryptów (gra ich nie potrzebuje, kroki gracza liczy `Postac.cs` z drogi). Do decyzji (krok 7?):
  usunąć ciche sięganie gry po kroki do `FT/dzwieki/game` (`Game.cs`), żeby brak był widoczny; pochodzenie i sumy w `<projekt>/biblioteka.json`; w projekcie znaczek „B”,
  stan (zgodny / zmieniony w projekcie / nowszy w Bibliotece) i „Przywróć z Biblioteki” z pytaniem.
  Studio 3D: „Wypal” zapisuje do `Assets/<folder>/<nazwa>` (pole „Biblioteka”, podpowiedź z modelu:
  `Kenney/kenney_space-kit/…` → `Animacje/Kenney/space-kit`), `.3d.json` czytany stamtąd; serwer pisze tylko w prawdziwym
  `Assets/` (nie przez dowiązania do Kenney/FT, nie do projektów) – sprawdzone na próbnym folderze.
  Sprawdzone (próbny projekt w scratchpadzie, nie TestSkryptow): dodanie deathclaw = 24 pliki z dźwiękami, zmiana kopii
  wykryta, suma pliku w Bibliotece bez zmian; po zmianach: deathclaw = 7 plików (json + 6 arkuszy z `"Arkusze"`; stare `<nazwa>_N.png` nie należą do zasobu – Maniek: tylko to, co zasób wskazuje; skrypt Biblioteki też kopiuje tylko arkusze), bez dźwięków. Zmienne do zrzutów: `MS_STUDIO_PC_TAB`, `MS_STUDIO_PC_LIBDIR`,
  `MS_STUDIO_PC_PROJDIR`, `MS_STUDIO_PC_PICK`, `MS_STUDIO_PC_ADD` (opis w `pc_assets.cpp`). Przy dodawaniu do
  TestSkryptow zasoby, które już tam są i są takie same, dostają tylko wpis w `biblioteka.json` (nic się nie kopiuje).
- 2026-12-14 (przy kroku 1): prawy klik na zasobie = kopiuj nazwę / ścieżkę do kodu / ścieżkę / pełną ścieżkę,
  Pokaż w Eksploratorze; klik na ścieżkę w inspektorze kopiuje; „Edytuj skrypt” wyszarzony (krok 6). Szablon nowego
  projektu poprawiony; w bibliotece gry nowa kolejność **`Gfx.Text(tekst, x, y, kolor[, rozmiar])`** obok starej
  (test `gfx_text_order`, 746 testów PC + build Switcha OK). Dopisane do planu: szablony projektu (kroki 4–5),
  „Dodaj” z listą zależności (krok 8), widok gry Maksymalizuj / F11 / 1:1 (krok 3), edytor sprajtów (krok 12).
  **Następny: krok 3.**
- 2026-12-14 (krok 2 [x], **Maniek potwierdził na konsoli**: gra rusza ze Studia, A/B dobrze): **Paczka gry** – Studio PC: przycisk „Eksportuj grę” (pasek)
  i Plik → „Eksportuj grę...” (`gui/pc/pc_export.cpp`): okno ze sprawdzeniem – kompilacja (z błędem nie eksportuje),
  pliki paczki (liczba, rozmiar, największe, pominięte: `*.bak`, `.*`), biblioteki z `using` spoza projektu
  (`lib/IsoMapa`), a jako **BRAK** (zasada „bez cichych powiązań”): ścieżki spoza projektu, po które gra sięgała przy
  ostatnim ▶ Graj (hak `lib_set_path_watch` w `lib/file.c` – File, Directory, Gfx.LoadImage, Audio), napisy w kodzie
  z `"../"`, `"sdmc:"`, `"C:/"`, `uses.txt` poza projektem. Paczka `<home>/eksport/<Nazwa>.zip` (`gui/game_pack.cpp`,
  zlib): `gra.json` (Nazwa, Wersja = data eksportu, Data, ScenaStartowa), `projekt/…`, `lib/<X>/…`; PNG/WAV bez
  kompresji. „Wyślij na konsolę” = FTP (libcurl, w wątku, pasek postępu) do `sdmc:/minisharpnx/gry/<Nazwa>.zip`
  (najpierw `.part`, potem podmiana – przerwane wysyłanie nie psuje starej paczki); adres w `eksport/konsola.txt`.
  **Dopiski po uwagach Mańka (14.12):** pole „Dołącz” – pliki spoza projektu z ostatniego ▶ Graj idą do paczki tam,
  gdzie szuka ich kod (`../FT/x` → `FT/x` obok `projekt/`; bezwzględne zostają BRAK); „Testuj paczkę na PC” =
  `build/player.exe` w `eksport/test_pc` (tylko paczka, `auto.txt` = `<Nazwa> graj`); w oknie: data paczki, „STARSZA
  niż projekt”, co jest na konsoli (`eksport/<Nazwa>.wyslano.txt`). **Paczki zmian:** każda paczka ma `pliki.txt`
  (crc, rozmiar, nazwa – spis całej gry); „Wyślij” czyta przez FTP `gry/<Nazwa>/pliki.txt` z konsoli i wysyła tylko
  różnice (`pack_copy`; pole „całą” = wszystko); odtwarzacz `pack_apply`: brakuje czegoś (spis + rozmiar na karcie) =
  odmowa, nic nie rusza; inaczej wypakowuje, usuwa pliki spoza nowego spisu i **kasuje `.zip`** (gra = folder).
  **Decyzja Mańka: zapisy gier osobno** – `sdmc:/minisharpnx/zapisy/<Nazwa>/` (paczki i Usuń ich nie ruszają);
  jeszcze nie zrobione (gra dziś nie ma jak wskazać tego folderu – do zrobienia, gdy gra zacznie zapisywać).
  **Wysyłka bez ftpd:** odtwarzacz na liście gier słucha na porcie 5100 (`gui/player_net.cpp`: PING, GET spisu,
  PUT paczki; Switch – sockety libnx zamykane przed wyjściem, PC – tylko 127.0.0.1); „Wyślij na konsolę” najpierw
  próbuje odtwarzacza, potem ftpd pod adresem z pola.
  **Zdalnie przez Wi-Fi:** „▶ Graj na konsoli” na pasku Studia (paczka → wysyłka zmian → PLAY w odtwarzaczu), zakładka
  „Konsola Switch” (`gui/pc/pc_remote.cpp`: log odtwarzacza i wyjście gry na żywo, „plik.cs line N” → klik otwiera
  VS Code w tej linii, Stop gry na konsoli); skrypty: „Edytuj skrypt” / dwuklik = VS Code (`gui/pc/pc_open.cpp`, do
  kroku 6). Lista „Dołącz” rośnie z każdym ▶ Graj i jest zapamiętana (`eksport/<Nazwa>.dolaczone.txt`); paczka
  zmian, która usunęłaby z konsoli dołączony plik, jest wstrzymana z wyjaśnieniem. A/B i X/Y na Switchu wg napisów.
  **Pomysły Mańka na później:** ekran ładowania gry (najpierw pomiar w logu: kompilacja / Start / 1. klatka, potem
  ewentualnie `Game.Ladowanie(postęp)` z korutyny); „Zapisz scenę” + gwiazdka + zapis przed Graj (krok 3); nowe
  `.nro` przez kanał odtwarzacza (bez ftpd); sterowanie grą z klawiatury PC.
  **Odtwarzacz** (`gui/player.cpp`, wspólny dla `.nro` i `build/player.exe` – `make player`, folder
  `build/player_home`): na Switchu startuje zamiast starego Studia; lista gier z `gry/` (paczki i rozpakowane foldery,
  wersja, rozmiar, stan „nowa / nowsza paczka / gotowa”), A = Graj (rozpakowanie wg T2 do `gry/<Nazwa>/` przy
  pierwszym razie albo nowszej paczce – pole `Data`; gra z `gry/<Nazwa>/projekt`, biblioteki w `gry/<Nazwa>/lib`),
  X = Usuń (z pytaniem), Y = Odśwież, − = stare Studio (hibernuje, ale działa), + = wyjście; w grze + i − razem = Stop,
  potem ekran „Koniec gry / Błąd” z wyjściem gry. Uruchamianie gry wyjęte ze Studia PC do `gui/game_run.cpp` (ten sam
  kod w Studiu i odtwarzaczu). Test bez pada: `gry/auto.txt` = `"<Nazwa> [klatek]"` (albo `-studio`), wynik w logu.
  Sprawdzone: paczka TestSkryptow 139 plików / 55 MB (`zipfile.testzip` OK), odtwarzacz PC i **yuzu**: rozpakowanie
  (yuzu 1,2 s) + 600 klatek bez błędu; przejście odtwarzacz → stare Studio w yuzu działa (drugi `SDL_Init`); FTP na
  lokalny serwer (pyftpdlib): podmiana starej paczki, suma zgodna. 746 testów PC, build Switcha OK.
  **Wykryte BRAKI TestSkryptow** (do decyzji Mańka): postać gracza `leathermale.spr` i drzwi z `../FT` /
  `sdmc:/minisharpnx/FT` (`SprajtFT.cs:34`), kroki z `FT/dzwieki/game` (`Game.cs`) – bez FT gra pokazuje „tylko
  podgląd mapy”; na konsoli zadziała tylko, jeśli na karcie jest `minisharpnx/FT`. W paczce są też stare
  `zasoby/critters/bdc_N.png`, `deathclaw_N.png` (~50 MB, sprajty używają już arkuszy z `"Arkusze"`) – widać je
  w „Największe pliki”; usunąć czy nie – decyzja Mańka.
  **Rozstrzygnięte 2026-12-14:** postać gracza z FT `.spr` przez „Dołącz” (domyślnie), opcja PNG: `Program.cs`
  `PostacPlik` – rozszerzenie wybiera format (`.spr` → `SprajtFT.cs`, `.json` → arkusze PNG, `Animacja.cs`), ścieżka
  od „/” = w plikach FT, inna = w projekcie (`zasoby/characters/leathermale.json` + PNG, start na PC 25 ms zamiast
  180 ms). Stare `bdc_4..6`, `deathclaw_N.png` usunięte (Kosz); zestaw `bdc` (14 MB, nieużywany) zostaje.
- 2026-12-14 (krok 3 **[x]**, Maniek przetestował na PC, `.nro` działa na konsoli): edytor map w panelach Studia PC. `gui/studio_map.cpp` dostał
  funkcje `map_pc_*` (opis w `studio_map.h`); stare Studio używa tych samych kawałków (panele „w ręce” i „zaznaczony”
  wydzielone do `hand_panel` / `sel_panel`, bez zmian w środku). **Scena** = płótno + paleta kafli, nad nią pasek
  kontekstowy: w ręce (Postaw, Prostokąt, Z±, Odłóż) / zaznaczony (Z±, Usuń, Edytuj skrypt → VS Code, Odznacz) /
  nic (wstawianie z palety) + Cofnij (n) / **Ponów (n)** / Zapisz scenę *; drugi rząd: Widok Sprajty/Pudła/Oba,
  Krok, Kolizja, Grawitacja, Przesuw swobodny, Przekrój, Niewidzialne, Chodzenie, status. Klawisze: strzałki = osie
  iso, PgUp/PgDn = wysokość, Delete, Enter = Postaw, R = prostokąt, F = pokaż zaznaczony, Esc, Ctrl+Z / Ctrl+Y
  (Ctrl+Shift+Z) / Ctrl+S. Prawy klik w scenie: Graj stąd, Start gracza tutaj, Ukryj / Usuń obiekt. **Hierarchia**:
  projekt → sceny (`mapy/<m>`; ▸ = otwarta, * = niezapisana, klik = otwórz) + „Obiekty: <scena>” (szukanie, „tylko
  nazwane / ze skryptem”, ● / ○ = ukryj w edytorze – nie zapisuje się, nadal blokuje; klik = zaznacz, dwuklik =
  pokaż; przewija się do obiektu zaznaczonego w scenie). **Inspektor**: obiekt (pozycja, pudło, skrypt, właściwości),
  kafel w ręce albo – bez zaznaczenia – scena (start gracza, + Nowa strefa, Zdarzenia i zmienne). **Cofnij/Ponów**:
  ruch, dodanie, usunięcie i (nowe) zmiana skryptu / właściwości obiektu; zmiany startu gracza i rozmiaru strefy
  jeszcze bez cofania. **Niezapisana scena** = okno „Zapisz / Odrzuć (Graj bez zapisu) / Anuluj” przed ▶ Graj, Graj
  stąd, zmianą sceny, Zamknij projekt i wyjściem (nic nie zapisuje się samo). **▶ Graj** = otwarta scena od jej startu,
  **Graj stąd** (przycisk, potem klik w podłogę; albo prawy klik) = gracz w tym miejscu; oba piszą `start.json` gry
  (+ `Skrypty.cs`, `uses.txt` jak stary Graj) tylko na czas gry – kopia w `start.json.graj.bak`, po Stop wraca
  (też przy następnym otwarciu projektu, gdyby Studio padło). Scena startowa projektu się nie zmienia. Stop przywraca
  scenę sam z siebie (gra jej nie rusza – edytor trzyma ją w pamięci). **Widok gry**: „Maksymalizuj” (gra na całe
  okno, pasek Stop/skala), „Dopasuj / 1:1” (1280×720 piksel w piksel, przewijane) – oba w `studio_pc.cfg`
  (`graj.maks`, `graj.skala`); **F11** = pełny ekran okna Studia. Przy otwarciu projektu otwiera się scena startowa.
  Sprawdzone zrzutami na kopii TestSkryptow (scratchpad): układ, zaznaczenie (`MS_STUDIO_MAP_SEL=1`), Graj stąd
  (`MS_STUDIO_PC_PLAY=tu:9,9,1` – start.json po wyjściu taki jak przed), Maksymalizuj + 1:1. 746 testów PC, stare
  `studio.exe` i `.nro` się budują. Nie zrobione: warstwy wysokości (krok 4), przeciąganie myszą obiektu po scenie.
- **Co da się wziąć ze starego Studia bez przepisywania** (przegląd z kroku 0):
  - `studio_game.cpp` (Gfx, pad/klawiatura, dźwięk) i `studio_gui.cpp` (Gui.* gier) – już używane przez studio_pc.
  - `studio_map.cpp`, `studio_iso.cpp`, `studio_assets.cpp`, `studio_anim.cpp`: każdy rysuje się „w bieżącym oknie
    ImGui” (`*_ui()` zwraca false = zamknięty), więc wejdzie do panelu (BeginChild) bez zmian w środku; do
    rozdzielenia na Hierarchię/Scenę/Inspektor trzeba będzie wyciągnąć z `studio_map.cpp` panel właściwości i listę
    obiektów (krok 3). `studio_assets.cpp` ma czytnik `.bos`/`.zip` i eksport PNG+JSON – baza dla Biblioteki (krok 1).
  - Edytor kodu (`TextEditor` + podpowiedzi `service.h`) siedzi w `studio.cpp` w przestrzeni anonimowej – do
    wyjęcia do osobnego pliku przy kroku 6. Pomoc (`studio_help.cpp`) i Asystent AI (`studio_ai.cpp`, `AiHost`)
    mają własne API – do podłączenia później.
  - `splitter.h` (przegroda pionowa) użyty; poziomą ma `studio_pc.cpp` (`splitter_h`).

---

## Decyzje Mańka (2026-12-14)

1. **Stare Studio hibernuje.** Kod zostaje w repo (`gui/studio*.cpp`, menu hosta `app/`), działa jak dziś, ale go
   nie rozwijamy. Z niego **bierzemy kawałki** do nowego (edytor map, edytor animacji, Zasoby, pudełka, edytor kodu).
2. **Nowe Studio tylko na PC** (mysz, klawiatura, kilka paneli naraz). Wcześniejsza zasada „najpierw edytor na
   konsoli” przestaje obowiązywać.
3. **Na konsoli tylko odtwarzacz gier:** lista gier na karcie → uruchom. Bez edytora.
4. **Studio eksportuje paczkę gry (.zip)** na konsolę.
5. **Biblioteka (Assets) jest tylko do odczytu.** Pracujemy na kopiach w projekcie („Dodaj do projektu”), żeby nie
   psuć oryginałów grafik.
6. **Obiekt = GameObject + komponenty;** stare mapy wczytują się jako obiekty z jednym komponentem.
7. Wszystkie propozycje 1–10 z rozmowy wchodzą do planu (niżej: „Wymagania”).
8. **Studio 3D eksportuje do BIBLIOTEKI, nie do konkretnego projektu ani folderu gry** (Maniek 2026-12-14).
   Wynik wypalania = nowy zasób w `Assets/` (podfolder wg typu i źródła, np. `Assets/Animacje/Kenney/space-kit/
   astronautA`), a do gry trafia dopiero przez „Dodaj do projektu”. Dziś (przed krokiem 1) Studio 3D ma pole
   „Projekt / Folder” – w kroku 1 zastępuje je wybór miejsca w Bibliotece. Ponowne wypalenie nadpisuje zasób
   w Bibliotece (to jego źródło), a kopie w projektach zostają nietknięte, dopóki ktoś nie wybierze „Przywróć
   z Biblioteki”. **Parametry świata iso (Kafel, Proporcja, Kąt, JednostkaZ, px/m) edytuje się w samym Studiu 3D**
   (pola w panelu „Profil stylu”, zapis w `studio3d/style/*.json` – już są), nie w Ustawieniach projektu
   (Maniek 2026-12-14). **Prace nad Studiem 3D zawieszone do czasu przebudowy Studia na wzór Unity**
   (wracają po kroku 1).
9. **Scena jest ogólna, jak w Unity** (Maniek 2026-12-14): pusty świat z GameObjectami; o tym, czym jest program,
   decydują skrypty i komponenty. W tym samym edytorze sceny powstaje gra iso, platformówka, roguelike, karcianka
   albo narzędzie (np. edytor dialogów z przyciskami i listami). Iso to nie założenie Studia, tylko jedno z ustawień
   widoku sceny (wymaganie 11). **Narzędzia** (edytor dialogów itp.) to zwykłe projekty: osobny program, który
   zapisuje pliki, a gra je wczytuje – nie uruchamiamy ich wewnątrz Studia (Maniek: wystarczy osobny program).

---

## Jak ma wyglądać praca (cel)

1. **Start Studia:** „Nowy projekt” / „Edytuj projekt” (lista projektów) / „Graj” (gotowa gra bez edytora).
2. **Główne okno = edytor sceny** (scena = mapa iso):
   - lewo: **Hierarchia** (drzewo obiektów sceny),
   - środek: **Scena** (widok iso, narzędzia),
   - prawo: **Inspektor** (zaznaczony obiekt i jego komponenty),
   - dół: **Zasoby** (zakładki „Zasoby projektu” i „Biblioteka”) + **Konsola** (log, błędy, wyjście gry),
   - góra: pasek narzędzi (kontekstowy) + **▶ Graj** / **Graj stąd** / **■ Stop**.
3. **Pusty GameObject** to podstawa; „Dodaj komponent”: Sprajt, Animacja, Pudełko, Skrypt, Dźwięk.
4. Kontekstowo: obiekt ze skryptem → „Edytuj skrypt” (edytor kodu, powrót do sceny); obiekt z animacją →
   „Animacje” (edytor animacji tego obiektu); „Nowy skrypt” tworzy plik z szablonem i od razu go otwiera.
5. Na koniec: „Eksportuj grę” → `.zip` → konsola → odtwarzacz.

---

## Wymagania (propozycje 1–10, przyjęte 2026-12-14)

1. **Dwie nazwy:** **Biblioteka** = wspólny folder Assets, tylko do odczytu; **Zasoby projektu** = kopie
   w projekcie, na nich pracujemy. „Dodaj do projektu” kopiuje zasób ze wszystkim, co do niego należy (PNG, `.json`,
   dźwięki); zasób pamięta pochodzenie (`Zrodlo`); „Przywróć z Biblioteki” zawsze z pytaniem (nadpisuje zmiany).
   Projekt = jeden folder z kompletem plików (gotowy do paczki na konsolę).
2. **Typy zasobów** rozpoznawane przy dodaniu, z ikoną i miniaturą: Obraz, Kafel, Sprajt animowany, Dźwięk, Skrypt,
   Scena, Prefab, Model 3D (tylko źródło dla Studia 3D). Typ decyduje, co robi przeciągnięcie na scenę (kafel →
   kafel, sprajt animowany → obiekt z animacją, dźwięk → komponent dźwięku zaznaczonego obiektu).
3. **Prefaby (szablony obiektów):** obiekt z komponentami zapisany jako zasób; stawiasz wiele razy; zmiana szablonu
   zmienia wszystkie; w obiekcie można nadpisać pojedyncze pola (pole nadpisane = wyróżnione w inspektorze).
4. **Inspektor czyta publiczne pola skryptu** (`public string cel; public float zasieg = 6;`) przez refleksję
   kompilatora i zapisuje wartości w scenie – zamiast ręcznych „właściwości”. Typy na start: liczby, tekst, bool,
   enum, odwołanie do obiektu sceny (lista nazw), zdarzenie/zmienna (lista z ustawień projektu).
5. **Ustawienia projektu** (jedno okno): scena startowa, świat iso gry (Kafel, Proporcja, Kąt, JednostkaZ – jak
   `IsoWorld`), zdarzenia i zmienne gry, **zmienne globalne** przeżywające zmianę sceny (gracz, ekwipunek).
   (Studio 3D ma własne pola świata iso – decyzja 8.)
6. **Precyzja układania** (z dokumentu Mańka `docs/hej musimy przemyslec na nowo edytor map…docx`): strzałki/D-pad
   po **osiach iso**, przyciąganie do siatki **dopasowanej do pudełka** wybranego kafla, **warstwy wysokości** (krok
   ustawiany, np. 10 jednostek) z ukrywaniem tego, co powyżej/poniżej, **pudełka nie mogą się przecinać**, rysowanie
   pudełka jak zaznaczanie jednostek w RTS (najpierw podstawa po siatce, potem wysokość), widok Sprajty / Pudła / Oba.
7. **Narzędzia kontekstowe:** pasek zmienia się z zaznaczeniem – nic → wstawianie (kafel/prefab z Zasobów);
   kafel → przesuń, obróć, powiel, usuń; obiekt ze skryptem → „Edytuj skrypt”; z animacją → „Animacje”.
8. **Graj / Graj stąd:** „Graj” od startu sceny, „Graj stąd” stawia gracza w miejscu kursora. Zmiany w czasie gry
   przepadają po Stop (scena bezpieczna, jak w Unity). Gra działa w oknie Studia, Konsola pokazuje log i błędy
   z linią (klik = skok do kodu).
9. **Cofnij / Ponów wspólne** dla sceny, hierarchii i inspektora (każda zmiana pozycji, pudełka, pola, komponentu).
10. **TestSkryptow = projekt wzorcowy:** każdy krok kończy się tym, że TestSkryptow działa w nowym Studiu
    (stare mapy wczytane bez strat); na końcu kroku 2 – także na konsoli z paczki.
11. **Scena ogólna, widok jako ustawienie** (decyzja 9). Każda scena ma **ustawienia widoku i siatki**: **Iso**
    (pudełka, sortowanie, warstwy wysokości – dzisiejsze mapy), **2D** (z boku albo z góry, siatka kafli, kamera),
    **Ekran** (piksele ekranu, kolejność rysowania z Hierarchii – menu, karty, okna narzędzi); lista otwarta, można
    zmienić w każdej chwili. To pomoc przy układaniu (narzędzia, siatka, podgląd), **nie typ projektu**.
    **Komponenty są wspólne i dają się mieszać** w jednej scenie: Sprajt, Animacja, Pudełko iso, Kolider 2D, Kafle
    (tilemapa), Tekst, Przycisk, Lista, Pole tekstowe, Dźwięk, Skrypt… (np. roguelike na siatce 2D z panelem
    ekwipunku z elementów UI). **Pozycja obiektu (Transform)** nie zakłada iso: x, y (z dla iso), obrót, skala;
    elementy UI mogą być przypięte do ekranu zamiast świata. Sceny są opcjonalne: projekt to zawsze `Program.cs`
    + pliki, ▶ Graj uruchamia `Program.cs` (program rysowany samym kodem też jest pełnoprawny).
    Projekty wzorcowe: TestSkryptow (iso) + platformówka/roguelike (krok 10) + edytor dialogów (krok 11).

**Potem (zapisane, nie teraz):** mapy proceduralne, superkafle z FreeFT (samo-dopasowanie sąsiednich kafli),
inspektor na żywo w czasie gry, wiele scen otwartych naraz, własne zdarzenia z kodu (częściowo już są: Zd./Zm.).

---

## Rozstrzygnięte w kroku 0 (Maniek 2026-12-14: wszystkie cztery wg rekomendacji)

- **T1 Technologia okna.** Rekomendacja: dalej **C++ + Dear ImGui + SDL2** (jak stare Studio): bierzemy gotowy kod
  edytorów, gra (VM MiniSharp) chodzi w tym samym procesie („Graj” w oknie), rysowanie sceny = to samo co w grze.
  Nasz ImGui to 1.91.9b **bez dokowania** – na start stały układ paneli z przeciąganymi przegrodami (bez nowej
  zależności); gałąź docking ImGui dopiero, gdy stały układ zacznie przeszkadzać. Studio 3D (przeglądarka) zostaje
  osobnym narzędziem, uruchamianym z menu Studia.
- **T2 Paczka na konsoli.** Rekomendacja: odtwarzacz **rozpakowuje** `.zip` do `sdmc:/minisharpnx/gry/<Nazwa>/` przy
  pierwszym uruchomieniu (gry dalej czytają zwykłe pliki; zapisy gry w osobnym folderze, nie w paczce). Odczyt
  wprost z zip (mamy czytnik ZIP od `.bos`) – później, jeśli rozpakowywanie będzie za wolne.
- **T3 Miejsce Biblioteki.** Rekomendacja: `<studio_home>/Assets/` z podfolderami `Grafika`, `Kafle`, `Animacje`,
  `Dzwieki`, `Modele`, `Prefaby`; źródła lokalne (FT) i CC0 (Kenney) w podfolderach z nazwą źródła; plik
  `Assets/zrodla.json` z licencją każdego źródła (FT – tylko lokalnie, nigdy do repo).
- **T4 Plik sceny.** Rekomendacja: `<projekt>/sceny/<nazwa>.json` (nowy format: obiekty, komponenty, hierarchia,
  `"Wersja"`), stare `mapy/<m>/mapa.json` + `iso.json` czytane i przy zapisie przenoszone (z kopią starego pliku).
  Dopisane po decyzji 9: plik ma `"Widok": {"Rodzaj": "Iso" | "2D" | "Ekran", siatka…}` – ustawienie widoku, nie
  typ sceny (stare mapy = Iso).

---

## Kroki (jeden na sesję)

Każdy krok: **Na start**, **Zakres**, **Test**, **Gotowe gdy**.

### 0. Szkielet nowego Studia [x]
- **Na start:** ten plik; `gui/studio.cpp` (pętla SDL/ImGui, Run, terminal), `Makefile` (cel `studio`),
  `tools/studio.ps1`; przegląd, co z `studio_map.cpp`, `studio_anim.cpp`, `studio_assets.cpp`, `studio_iso.cpp`
  da się wziąć bez ich przepisywania (lista w „Stan”).
- **Zakres:** decyzje T1–T4 z Mańkiem; nowy program `build/studio_pc.exe` (`gui/pc/…`, cel `make studio_pc`,
  `tools/studio_pc.ps1`); okno z układem paneli (Hierarchia / Scena / Inspektor / Zasoby+Konsola, przeciągane
  przegrody, układ zapamiętany); ekran startowy: Nowy projekt / Edytuj projekt / Graj (na razie Graj = uruchom
  `Program.cs` projektu jak stare Run).
- **Test:** TestSkryptow otwiera się z listy, „Graj” uruchamia grę w oknie.
- **Gotowe gdy:** Maniek uruchamia nowe Studio, widzi układ i odpala TestSkryptow; stare Studio dalej działa.

### 1. Biblioteka i Zasoby projektu [x]
- **Zakres:** folder Biblioteki (T3); przeglądarka z dwiema zakładkami, miniatury, typy (wymaganie 2), filtr i
  szukanie; „Dodaj do projektu” (kopiowanie z plikami towarzyszącymi, `Zrodlo`), „Przywróć z Biblioteki”;
  przeniesienie do Biblioteki tego, co dziś rozsiane: Kenney (link), eksporty FT (`FT/kafle`, critters, dźwięki),
  wyniki Studia 3D. **Studio 3D: „Wypal” zapisuje do Biblioteki** (`Assets/…`, wybór podfolderu zamiast pola
  „Projekt / Folder”; ustawienia modelu `<nazwa>.3d.json` obok zasobu w Bibliotece) – decyzja 8; PLAN-3D wraca po
  tym kroku.
- **Test:** astronauta (Studio 3D) i szpon FT dodane z Biblioteki do TestSkryptow; zmiana w kopii nie rusza
  oryginału (sprawdzić sumą pliku).

### 2. Paczka gry i odtwarzacz na konsoli [x] (2026-12-14, potwierdzone przez Mańka na Switchu)
- **Na start:** `app/menu.c`, `app/files.c` (menu hosta Switcha: lista programów i projektów), `tools/nx_ftp.sh`,
  czytnik ZIP (`gui/studio_assets.cpp` – `.bos`).
- **Zakres:** „Eksportuj grę” → `<Nazwa>.zip`: kod, skrypty, sceny, **tylko Zasoby projektu**, używane biblioteki
  `lib/<X>/`, `gra.json` (nazwa, wersja, scena startowa, data); sprawdzenie przed eksportem (brakujące pliki,
  błędy kompilacji). Konsola: odtwarzacz = menu hosta uproszczone do listy gier (rozpakowanie wg T2, „Graj”,
  „Usuń”). Wysłanie: FTP z Studia (przycisk) albo ręcznie na kartę.
- **Test:** TestSkryptow z paczki działa na Switchu (i w yuzu) tak samo jak na PC.
- **Gotowe gdy:** Maniek eksportuje, wgrywa, gra na konsoli bez kopiowania plików ręcznie po folderach.

### 3. Scena, Hierarchia (płaska), Inspektor, Graj / Graj stąd [x] (2026-12-14, przetestowane przez Mańka)
- **Na start:** `gui/studio_map.cpp` (rysowanie mapy, obiekty, panel właściwości, strefy, Graj),
  `sdk/examples/lib/IsoMapa/IsoMapa.cs`.
- **Zakres:** widok sceny z edytora map w środkowym panelu; Hierarchia = lista obiektów sceny (zaznaczanie,
  nazwy, ukrywanie); Inspektor = dzisiejszy panel właściwości (nazwa, opis, kursor, skrypt, pola); pasek narzędzi
  kontekstowy (wymaganie 7); Cofnij/Ponów (wymaganie 9); Graj i Graj stąd w oknie, Stop przywraca scenę (wymaganie 8).
  **Widok gry przy Graj** (Maniek 2026-12-14; gra zawsze liczy w 1280×720 jak Switch, Studio ją tylko skaluje):
  „Maksymalizuj” (zaznaczane, zapamiętane w `studio_pc.cfg`) – gra na całe okno Studia zamiast panelu Scena, Stop/Esc
  wraca do układu; **F11** – pełny ekran okna Studia; skala **„Dopasuj / 1:1”** – 1:1 = piksel w piksel 1280×720
  (jak na telewizorze ze Switchem; do oceny wielkości napisów i sprajtów, przewijanie gdy okno mniejsze).
- **Test:** mapa sala z TestSkryptow edytowana i grana w nowym Studiu; Graj stąd przy dźwigni; Graj z „Maksymalizuj” i w skali 1:1, F11.

### 4. Precyzja układania i Ustawienia projektu [ ]
- **Zakres:** wymaganie 6 (osie iso, przyciąganie do pudełka, warstwy wysokości, zakaz przecinania, rysowanie
  pudełka podstawa → wysokość, widok Sprajty/Pudła/Oba); okno Ustawień projektu (wymaganie 5, bez zmiennych
  globalnych – te w kroku 6).
  **Szablony projektu, część 1** (Maniek 2026-12-14): przy „Nowy projekt” wybór szablonu – to tylko ustawienia
  na start, nie typ projektu (decyzja 9), wszystko da się potem zmienić. Tu: **„Pusty”** (sam `Program.cs`, jak
  dziś) i **„Iso” – ustawienia**: widok sceny Iso, świat iso w Ustawieniach projektu (Kafel, Proporcja, Kąt,
  JednostkaZ – domyślnie jak FT albo z wybranego profilu stylu Studia 3D), `uses.txt` z `IsoMapa`, `Program.cs`
  uruchamiający scenę startową, pusta scena startowa. Szablon = folder `szablony/<nazwa>/` (pliki do skopiowania
  + `szablon.json` z opisem), żeby dało się dokładać nowe bez zmian w kodzie Studia.
  **Paleta kafli z Zasobów projektu, bez cichych powiązań** (Maniek 2026-12-14, po kroku 3): dziś paleta pod sceną
  to katalog FT (`FT/kafle`) spoza projektu, a przy zapisie sceny grafika użytych kafli sama wkleja się do arkusza
  sceny (`mapy/<m>/arkusz_N.png` + wpis w `iso.json`) – kafel nie pojawia się w Zasobach projektu jako osobny zasób.
  Zmiana: paleta pokazuje kafle z **Zasobów projektu**, obok kafle z **Biblioteki** (`Assets/Kafle/FT`…) oznaczone
  „nie w projekcie”; postawienie takiego kafla pyta „Dodaj do projektu?” (kopia jak „Dodaj do projektu” z kroku 1,
  z `Zrodlo` w `biblioteka.json`) i dopiero wtedy stawia. Stare sceny z `"Kafel"` z katalogu FT wczytują się dalej;
  Inspektor sceny pokazuje listę jej kafli: w projekcie / tylko w arkuszu sceny / BRAK, z „Dodaj do projektu”.
  **Rozstrzygnięte (Maniek 2026-12-15):** kafel w Zasobach projektu = **oryginalny plik `.til`** wyjęty z
  `tiles_0.bos` (PNG + `.json` jako opcja); **arkusz sceny zostaje (wariant A)** – Studio skleja `arkusz_N.png` przy
  zapisie z kafli w Zasobach projektu (wynik jak plik skompilowany, nie do ręcznej edycji; gra czyta mało plików);
  przepełnienie = kolejny `arkusz_N` (już działa). Kolejność w kroku: po kolei – najpierw układanie myszą.
  **Mysz (prototyp 15.12, `pc_mouse` w `gui/studio_map.cpp`):** kafel w ręce idzie za kursorem (z Grawitacją na
  wierzch tego, co pod kursorem = stos), klik = Postaw, przeciągnij = prostokąt, prawy klik / Esc = odłóż; bez kafla:
  klik = zaznacz, przeciągnij obiekt = przesuń po osiach iso z krokiem i kolizją (zaznaczony łapany pierwszy, nawet
  zasłonięty), Shift = wysokość, Ctrl = kopia; całe przeciągnięcie = jedno Cofnij; przeciągnięcie podłogi / prawy /
  środkowy = widok; Shift + kółko, PgUp/PgDn = wysokość; strzałki bez zmian. Rząd „Warstwa” (Wszystkie, −/N/+,
  niższe przyciemnione/schowane, wysokość warstwy, domyślnie 12). „Rysuj strefę”: podstawa przeciąganiem, wysokość
  myszą, klik = gotowe (pudło kolizji bez sprajtu dopiero z komponentem Pudełko w kroku 5).
- **Test:** Maniek układa fragment ściany i podłogi w sali bez przestawiania ręcznego; warstwa 2 ukryta przy
  edycji warstwy 1. Nowy projekt z szablonu „Iso” od razu otwiera pustą scenę Iso z właściwą siatką i ▶ Graj
  pokazuje ją w grze.

### 5. GameObject i komponenty [ ]
- **Zakres:** nowy plik sceny (T4) z obiektami i komponentami (Sprajt, Animacja, Pudełko, Skrypt, Dźwięk);
  wczytanie starych map (obiekt = jeden komponent), zapis z kopią starego pliku; IsoMapa w grze tworzy obiekty z
  komponentów (animacja: `AnimZasob`/`OdtwarzaczAnim`/`Stwor` przeniesione z TestSkryptow do biblioteki – dawny
  punkt 2c z PLAN-3D); „Dodaj komponent”, pusty GameObject; przeciąganie zasobu na scenę wg typu.
  Format i Transform od razu ogólne (wymaganie 11: `"Widok"`, x/y/z, obrót, skala, komponenty bez założenia iso), choć edytujemy na razie
  tylko sceny Iso.
  **Statyczny / Ruchomy** (Maniek 2026-12-15, jak „Static” w Unity): w Inspektorze obiektu przełącznik
  **Statyczny** (domyślnie **włączony**) – statyczny jest sortowany raz, ruchomy w każdej klatce. Dziś decyduje
  automat (`IsoMapa.Dodaj`: ze skryptem = ruchomy), co liczy co klatkę stojące Lampka/Alarm/Dźwignia, a obiekt bez
  skryptu ruszany z cudzego kodu źle się zasłania. Zapis przy obiekcie w scenie, gra czyta go przy `Swiat.Add`;
  postacie z kodu zostają ruchome. **Bez cichych błędów:** statyczny, który w grze się ruszy, gra sama przełącza na
  ruchomy i pisze w Konsoli „<nazwa> jest Statyczny, a się rusza – zaznacz Ruchomy w Inspektorze”.
  **Szablony projektu, część 2:** szablon „Iso” dostaje obiekty (GameObjecty w scenie startowej): podłoga,
  **Gracz** (sprajt/animacja + skrypt ruchu po osiach iso), **Kamera** śledząca gracza. Ten sam wybór szablonu przy
  „Nowa scena” (scena Iso / pusta). Następne szablony dochodzą razem ze swoimi krokami: „2D platformówka” /
  „roguelike” (krok 10), „Ekran / narzędzie” (krok 11).
- **Test:** astronauta i łazik postawione w edytorze (bez `Pokaz.cs`) stoją w grze z kierunkiem i animacją;
  stare obiekty sali działają jak przedtem. Nowy projekt z szablonu „Iso” → ▶ Graj: gracz chodzi po podłodze,
  kamera za nim, bez pisania kodu.

### 6. Skrypty z inspektora [ ]
- **Zakres:** „Nowy skrypt” (szablon klasy, od razu w edytorze kodu), „Edytuj skrypt”, powrót do sceny w tym samym
  miejscu; inspektor publicznych pól skryptu (wymaganie 4); błąd kompilacji w Konsoli z klikiem do linii; zmienne
  globalne gry między scenami (wymaganie 5).
- **Test:** nowy skrypt „Lampka2” z polem `public float okres = 1;` dodany do obiektu, wartość zmieniona w
  inspektorze działa w grze; zmienna globalna przeżywa przejście sala → piwnica.

### 7. Animacje obiektu [ ]
- **Na start:** `gui/studio_anim.cpp` (kroki, czasy, zdarzenia, dźwięki).
- **Zakres:** komponent Animacja (zasób, animacja startowa, kierunek), przycisk „Animacje” → edytor animacji tego
  zasobu (kopii w projekcie), powrót; podgląd animacji w scenie (odtwarzanie kroków w edytorze).
- **Test:** szpon w sali: zmiana zdarzenia „krok L” w edytorze animacji słychać w grze.

### 8. Prefaby [ ]
- **Zakres:** wymaganie 3 (zapis obiektu jako prefab, stawianie, zmiana szablonu zmienia wszystkie, nadpisane
  pola wyróżnione); prefab jako typ zasobu (`Assets/Prefaby`, `*.prefab.json`).
  **„Dodaj do projektu” z listą zależności** (Maniek 2026-12-14, zasada „bez cichych powiązań”): prefab ma wprost
  wypisane, z czego się składa (sprajt, dźwięki, skrypt, pudełko); przed kopiowaniem Studio pokazuje listę
  (✓ do dodania, „już jest w projekcie”, „nowy”, odznaczanie pojedynczych) i kopiuje dopiero po „Dodaj”.
  **To samo dla sprajtu:** zamiast dzisiejszego „sprajt sam, dźwięki osobno w inspektorze” (krok 1) – lista
  „sprajt + N dźwięków z animacji – dodać też dźwięki?”, żeby sprajt i prefab działały jednakowo.
- **Test:** drzwi FT (sprajt, pudełko, skrypt Drzwi, animacje, dźwięk) jako prefab postawiony 3 razy; zmiana
  dźwięku w prefabie zmienia wszystkie drzwi.

### 9. Hierarchia rodzic–dzieci, ściany i drzwi z kawałków [ ]
- **Zakres:** obiekty-dzieci (pozycja względem rodzica, przesuwanie całości); obiekt złożony z kilku pudełek
  (ściana z 5 kawałków jako jedna całość do zaznaczania – z dokumentu Mańka); Studio 3D eksportuje model pocięty
  na kawałki jako prefab z dziećmi (dawny punkt 2b z PLAN-3D: drzwi przepuszczają gracza, narożnik „L”).
- **Test:** drzwi `wall-door` ze station-kit: gracz przechodzi pod nadprożem i jest poprawnie zasłaniany.

### 10. Widok 2D i projekt wzorcowy: platformówka / roguelike [ ]
- **Zakres:** ustawienie widoku 2D (wymaganie 11): widok sceny bez iso, siatka kafli i malowanie kafli (komponent
  Kafle), komponent Kolider 2D (prostokąt), w bibliotece gry prosta fizyka platformówki (grawitacja, skok, stanie na
  kaflach) i ruch po siatce (roguelike), kamera śledząca; nowy projekt wzorcowy (np. `TestPlatformowka`, Kenney CC0).
- **Test:** w Studiu powstaje poziom z kafli, gracz biega i skacze po platformach, zbiera monetę (skrypt z
  inspektora); ten sam widok 2D z góry + ruch po siatce = szkic roguelika; działa na konsoli z paczki.

### 11. Widok Ekran i elementy UI: projekt wzorcowy edytor dialogów [ ]
- **Zakres:** ustawienie widoku Ekran (wymaganie 11): obiekty w pikselach ekranu, kolejność rysowania z Hierarchii,
  komponenty UI (Tekst, Przycisk, Lista, Pole tekstowe, Panel) z kliknięciem/przeciąganiem (mysz, dotyk, pad),
  przypinanie UI do ekranu także w scenach Iso/2D (panel ekwipunku); nowy projekt wzorcowy `EdytorDialogow` –
  osobny program zbudowany na scenie, zapisuje `dialogi/*.json`, które gra (TestSkryptow) wczytuje.
- **Test:** w EdytorDialogow Maniek układa rozmowę z wyborami i zapisuje; w TestSkryptow postać mówi tę rozmowę;
  przy okazji karcianka (talia, przeciąganie kart) jako drugi szybki test widoku Ekran.

---

### 12. Edytor sprajtów: cięcie atlasu PNG (jak Sprite Editor w Unity) [ ]
- **Kolejność do ustalenia** (Maniek 2026-12-14: dopisany na końcu; może wejść wcześniej, np. przed krokiem 7, bo
  animacje biorą klatki z pociętych arkuszy).
- **Zakres:** obraz PNG z Zasobów projektu (kopia, nie Biblioteka) → okno edytora: podgląd z siatką i powiększeniem,
  **cięcie na logiczne sprajty**: *Siatka* (rozmiar komórki albo liczba kolumn × wierszy, odstęp, margines),
  *Automatycznie* (wyspy nieprzezroczystych pikseli), *Ręcznie* (rysowanie / poprawianie prostokątów myszą);
  dla każdego kawałka **nazwa** i **punkt zaczepienia** (pivot: środek, dół-środek, własny – klik), zaznaczanie wielu
  naraz; import gotowych opisów atlasów (Kenney: XML `TextureAtlas`). Zapis w formacie neutralnym obok PNG:
  `<nazwa>.json` z `"Arkusze"` + `"Ramki"` (`X,Y,W,H,PX,PY` – to samo co dziś dają eksporty FT i Studio 3D) + nowe
  pole `"Nazwa"` ramki, żeby gra mogła brać kawałek po nazwie. Wynik = zasób typu Obraz (jeden kawałek) albo zestaw
  kawałków do kafli / animacji (z kawałków edytor animacji składa animację – krok 7).
- **Test:** arkusz Kenney (np. z `kenney_isometric-miniature-*`) pocięty siatką i automatycznie, pivot dół-środek,
  kawałek postawiony w scenie i narysowany w grze po nazwie.

## Notatka na start (dla nowej sesji)

**15.12 – krok 4 w toku:** mysz + warstwy + „Rysuj strefę” – Maniek przetestował („działa”), commit. Doszło przy
teście: prostokąt – róg klawiszem B/R pod kursorem albo kliknięciem po „Prostokąt od tu”; klik obiektu = paleta
otwiera jego kategorię i podświetla kafel, „Weź taki sam” (Q); Krok „Sprajt” z myszy = siatka najbliższego sąsiada
tego samego rozmiaru pudła (ściany 1×6 na X 47), krok stały do wpisania, „Przyciągaj” wł./wył.; Studio PC świadome
DPI (prawdziwe piksele), Plik → Skala interfejsu (Auto wg ekranu / 100–300%, `ui.skala`), start zmaksymalizowany
(`okno.maks`). Potem (po testach Mańka na scenie „blok”): Krok „Sprajt” z myszy = **magnes krawędzi** (krawędź do
krawędzi sąsiada do 3 jedn., Z co 1, magnes wysokości bez Grawitacji), „Przyciągaj” wł./wył., krok stały do wpisania;
Przekrój liczony od podłogi warstwy (nie od kafla w ręce – migało), wierzchy tylko do ¾ warstwy (nie na ściany), bez
automatycznej wieży po Postaw; wybrana warstwa = podłoże dla Grawitacji, wysokość warstwy domyślnie **13** (ściana 12
+ płyta 1); Hierarchia bez obiektów schowanych warstwą, przeszkoda ze schowanej warstwy podpisana; **+ Nowa scena**
(Hierarchia: `mapy/<n>`, `"Grunt": 0`, świat iso ze sceny startowej), siatka podłogi; **przeskok** zaznaczonego na
przeszkodę / w dół (z Grawitacją); **Wersja ◀ ▶** (`[` `]`: ta sama kategoria, pudło i strona); **Rysuj ścianę**
(linia wzdłuż X/Y, kawałki rodziny od najdłuższych, strona z kierunku, F = tył). Przełączniki: zielony = wł.
**15.12 (po południu), zrobione:** zaznaczanie wielu (`g_multi`: Shift+klik, Shift+ciągnij = ramka **na podłodze**
warstwy, Shift+Alt = ramka ekranowa, Alt+ciągnij = wysokość; przesuń / Usuń / Ctrl-kopia / Wersja / **Losuj wersje**
na całości, jedno Cofnij); Hierarchia jak lista plików (Shift = zakres, Ctrl = dodaj/odejmij); **tagi kafli**
(Podłoga / Ściana / Obiekt / Dach / Schody, domyślnie z kategorii FT, ręczne zmiany w `<projekt>/tagi.json`) i filtr
**Zaznaczaj** na pasku Warstwa; **grupy** (`"Grupa": "Ściana 1"` w obiekcie `mapa.json`, gra pomija): automatycznie z
Rysuj ścianę i prostokąta, Grupuj / Rozgrupuj, gałęzie w Hierarchii (klik = cała), dwuklik w scenie = cała grupa,
nazwa do zmiany w Inspektorze, kopia całej grupy = nowa grupa. Grupy bez zagnieżdżania („Rodzic” – może w kroku 9).
**Następne:** pomysł Mańka „**Wypełnij pudełko**” (pudełko narysowane w widoku Pudła → podłoga na dnie + ściany
wzdłuż krawędzi z wybranego zestawu, jedna grupa „Pokój N”; korzysta z tagów i logiki Rysuj ścianę), potem paleta
kafli z Zasobów projektu (`.til` z `tiles_0.bos`, arkusz sceny wariant A), na końcu Ustawienia projektu + szablony.
Zapytaj Mańka, co pierwsze. Test myszy bez klikania: skrypt `mysz.ps1` (SetCursorPos + mouse_event na oknie Studia,
log `przeciagnij ...` w `mapa_log.txt`).

Krok 3 [x] (14.12, Maniek przetestował; `.nro` z nim działa na konsoli). **Następny: krok 4** (precyzja układania,
warstwy wysokości, Ustawienia projektu, szablony „Pusty” / „Iso”, **paleta kafli z Zasobów projektu** zamiast
katalogu FT – po pytaniu Mańka „dodałem półkę, a w Zasobach projektu jej nie ma”). Kod kroku 3:
`map_pc_*` na końcu `gui/studio_map.cpp` (+ `studio_map.h`), w Studiu `play_scene` / `request` / `ask_ui` /
`game_view` w `gui/pc/studio_pc.cpp`. Zrzuty: `MS_STUDIO_PC_PLAY=1|tu:x,y,z`, `MS_STUDIO_MAP_SEL=1`. Gdy Studio
PC jest otwarte u Mańka, `build/studio_pc.exe` jest zablokowany – testowy build: `make studio_pc
STUDIO_PC=build/studio_pc_test.exe`. Krok 2 [x] – potwierdzony na konsoli (14.12). Na konsoli Maniek używa `/switch/MiniSharpNX_gracz.nro` (nowe `.nro`
wgrywaj pod tę nazwę; stare `/switch/MiniSharpNX.nro` zostaw – prosił, żeby go nie kasować). Czekają decyzje Mańka:
(1) TestSkryptow i `FT/` – dziś postać idzie przez „Dołącz” (`FT/sprajty/...`), drzwi i kroki dojdą po ▶ Graj, które
ich użyje; ewentualnie przenieść do Zasobów projektu; (2) stare `bdc_N.png` / `deathclaw_N.png` w `zasoby/critters`
(~50 MB w paczce). Zapisy gier: zdecydowane – `sdmc:/minisharpnx/zapisy/<Nazwa>/` (gdy gra zacznie zapisywać).
Pomysły Mańka na później: ekran ładowania (najpierw pomiar w logu), `.nro` przez kanał odtwarzacza, sterowanie z PC.
Uruchamianie: `tools\studio_pc.ps1`; odtwarzacz PC: `make player`, `build\player.exe [folder]` (słucha na
127.0.0.1:5100). Kod: Studio `gui/pc/studio_pc.cpp`, eksport `gui/pc/pc_export.cpp`, konsola zdalna
`gui/pc/pc_remote.cpp`, VS Code `gui/pc/pc_open.cpp`, paczka `gui/game_pack.cpp`, sieć `gui/player_net.cpp`, gra
`gui/game_run.cpp`, odtwarzacz `gui/player.cpp`, start na Switchu `platform/switch/main_switch.c`. Zrzuty bez klikania:
`MS_STUDIO_PC_PROJECT`, `MS_STUDIO_PC_PLAY`, `MS_STUDIO_PC_EXPORT=1|zip|ftp|test`, `MS_STUDIO_PC_EXPORT_AT`,
`MS_STUDIO_PC_DOLACZ`, `MS_STUDIO_PC_KONSOLA`, `MS_STUDIO_PC_FTP`, `MS_STUDIO_PC_TAB`, `MS_STUDIO_SHOT`,
`MS_STUDIO_PC_FRAMES`; odtwarzacz `MS_PLAYER_SHOT`, `MS_PLAYER_FRAMES`, `MS_PLAYER_BEZ_SIECI`, `gry/auto.txt`
(`<Nazwa> [klatek|graj]`). Make z PowerShella (w Git Bash nie widzi Windows i nie dołącza ws2_32). Testy na próbnych
projektach w scratchpadzie, nie na TestSkryptow. Gałąź `studio-pc`, commity lokalne, bez pusha. Niezacommitowane
zmiany Mańka w TestSkryptow i `edytor.Pomysly.md` – nie commitować bez pytania.
