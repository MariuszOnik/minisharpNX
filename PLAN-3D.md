# PLAN-3D: Studio sprajtów i animacji z modeli 3D

Źródło założeń: [docs/studio3d/ZALOZENIA.txt](docs/studio3d/ZALOZENIA.txt) (opis Mańka z 2026-12-14, kopia z
`minisharp2/Opis Edytora/plan.txt`). Ten plik zastępuje punkt 5 w [PLAN.md](PLAN.md) („Generator sprajtów z 3D”).

**Jak pracujemy:** jeden punkt = jedna sesja czatu. Na koniec punktu: test w grze iso (TestSkryptow), lokalny
commit (bez pusha, [[feedback-bez-pusha]]), uzupełniona sekcja „Stan” niżej i **notatka na start** następnego punktu.
Nowa sesja zaczyna od tego pliku: „Stan” → pierwszy punkt bez [x] → jego „Na start”.

---

## Stan (aktualizuj na końcu każdej sesji)

- **2026-12-14 (wieczór): PLAN-3D WSTRZYMANY** – Maniek: nowe Studio na PC wg [PLAN-STUDIO.md](PLAN-STUDIO.md)
  (gałąź `studio-pc`). PLAN-3D wraca po kroku 1 PLAN-STUDIO (Biblioteka); punkty 2c i 2b przeszły tam jako kroki
  5 i 9. Studio 3D działa dalej jako osobne narzędzie. **Decyzja Mańka: Studio 3D eksportuje do Biblioteki
  (`Assets/`), nie do projektu gry**; parametry świata iso edytowane w samym Studiu 3D (pola profilu stylu).
  **Prace nad Studiem 3D zawieszone do przebudowy Studia na wzór Unity** – PLAN-STUDIO.md, decyzja 8.

- 2026-12-14: punkt 0 zrobiony (audyt + ten plan).
- 2026-12-14: **decyzje Mańka:** D1 = Three.js + serwer Node; D2 = najpierw Kenney i standardowe formaty, Fallout
  potem; D3 = skala jak postacie FT (~40 px/m, dokładnie ustalić w punkcie 2); D4 = interfejs po polsku.
  Dodany punkt **3b – profil stylu** (spójność wszystkich sprajtów) – prośba Mańka.
- 2026-12-14: **punkt 1 zrobiony** (test Mańka w sali: łazik i astronauta obracają się, stoją na polach, skala
  1:1 pasuje do postaci FT). Litery Kenneya = kierunki **na ekranie** → nasze 0..7 = NW N NE E SE S SW W;
  same skosy (150 modeli space-kit) → też 8 kierunków, nieparzysty = ten sam prostokąt arkusza co poprzedni
  parzysty; punkt space-kit (512×512) = (256, 315) zmierzony na `terrain_NE.png`. **Decyzja Mańka: pudełko
  postaci z pozy stojącej** (nie maksimum z animacji). **Następny: punkt 2.**
- 2026-12-14: **punkt 2 – kod gotowy, czeka na test Mańka** (gra + Zasoby + edytor animacji). Studio 3D:
  `tools\studio3d.ps1` → http://127.0.0.1:8642/. **Prośba Mańka: nic na sztywno** – kamera i skala tylko z profilu
  stylu, który ma pola świata iso jak `IsoWorld`/`iso.json` (`Kafel`, `Proporcja`, `Kat`, `JednostkaZ`) +
  `PikseliNaMetr`; „Weź z mapy…” kopiuje je z `mapy/<m>/iso.json`. Wzory w `studio3d/www/iso.js`, test
  `node studio3d/test_rzut.mjs` (kamera three = `iso_to_screen` co do 1e-12 px, też dla innych ustawień).
  Ustalenia: komórka FT = 0,212 m, jednostka Z = 0,202 m (40 px/m) → człowiek 1,8 m = 9 jednostek Z, tyle samo co
  `Pudlo.Y` szpona FT (3×9×3). Kenney GLB patrzą na −Z → „Przód modelu” 180° (zapis w `<nazwa>.3d.json`), wtedy
  kierunki pokrywają się z ich renderami `Isometric/*_NW..W.png` (porównanie na dole strony). Kolory Kenney = sRGB,
  metallic 1 → materiał z profilu `"Material":"lambert"`, światło liczone na wartościach sRGB jak w M3D.
  Wypalone do gry (lokalnie, `zasoby/` ignorowane): `TestSkryptow/zasoby/3d/astronautA` (6×9×6), `rover` (4×5×4),
  w `skrypty/Pokaz.cs` na (16,12) i (16,6).

---

## Zasada kompatybilności ze studiem iso (nie łamać)

1. **Kontrakt = format neutralny** (PLAN.md, punkt 2): `<nazwa>.json` + arkusze PNG;
   `{"Zrodlo","Arkusze","Ramki":[{"A","X","Y","W","H","PX","PY"}],"Pudlo":{"X","Y","Z"},"Animacje":[{"Nazwa",
   "Kierunki","Ramek","Pierwsza","Petla","Skok","Kroki":[{"Klatka","Czas","Zdarzenia":[...]}]}]}`;
   ramka (k, d) = `Ramki[Pierwsza + d*Ramek + k]`. Generator 3D pisze **dokładnie to**; nowe dane tylko jako
   **nowe, opcjonalne pola** (stare czytniki je pomijają). Dochodzi pole `"Wersja": 1` (brak = 0 = dzisiejszy).
2. Kierunki i punkt jak dziś: kierunek 0 = postać idzie w lewo w górę ekranu, co 45° (jak FT i `.spr`);
   PX/PY = rzut środka podstawy na ziemi. Kamera = kamera FT (równoległa, 30° w dół, osie mapy pod 45°) – ta sama co
   w module M3D. Skala do ustalenia w punkcie 2 (D3), wzorzec: postać FT 128×128, stopy w (64, 90), 1 px ≈ 1/40 m.
   **Sprawdzone w punkcie 2:** gra (`OdtwarzaczAnim.Rysuj`, kafle `KotwicaX/Y`) kładzie PX/PY w `ToScreen(X, Y, Z)`
   = **przedni dolny róg pudełka** (min X, min Y), nie w środku podstawy. Studio 3D stawia model środkiem podstawy na
   środku pudełka i zapisuje PX/PY = rzut tego rogu, żeby obraz i pudełko w grze się pokrywały.
   `"Pudlo"` jak w FT: X = szerokość (oś X mapy), **Y = wysokość**, Z = głębokość (oś Y mapy) – tak czyta `Stwor`.
3. Wynik 3D przechodzi przez to, co już jest: **Zasoby** (podgląd, Paleta 256, eksport do projektu) → **edytor
   animacji** (zdarzenia, dźwięki, kroki) → **gra** (`AnimZasob`, `OdtwarzaczAnim`, `Stwor`). Zdarzeń nie dublujemy
   w narzędziu 3D – zostają w edytorze animacji; ponowne wypalenie **nie kasuje** zdarzeń (scalanie po nazwie animacji
   i czasie kroku).
4. Każda nowa opcja ma test w grze iso (decyzja Mańka 2026-12-14). Testy na Kenney CC0; Fallout tylko lokalnie –
   pliki gier i wyniki z nich **nie trafiają do repo** (.gitignore), a każdy zasób niesie pole pochodzenia i licencji.
5. Na PC projektujemy, na konsoli gramy: narzędzie 3D jest tylko na PC; wynik (PNG+JSON) działa na konsoli.

---

## Audyt (punkt 0) – co już mamy

**Fakty (sprawdzone w kodzie 2026-12-14):**

| Co | Gdzie | Stan |
|---|---|---|
| Archiwa FT `.bos` (= ZIP) | `gui/studio_assets.cpp` | odczyt |
| Obrazek FT `<zar>` (paleta własna / z `.spr`) | `gui/ft_formats.cpp`, `SprajtyVoxele/ftspr.py` | odczyt |
| Sprajt FT `.spr` (animacje, kolekcje, warstwy, zlib, zdarzenia) | `gui/ft_formats.cpp`; zapis: `SprajtyVoxele/zapisz_spr.py` | odczyt C++/Py, **zapis Py** (sprawdzony w grze MiniSharpNX, nie w samym FT) |
| Kafel FT `.til`, misja `.mis` | `sdk/examples/MapaFT/czytnik/FtMapa.cs` (wg FreeFT) | odczyt |
| Grupy kafli | `tools/ft_grupy.py` (FreeFT `tile_group.xml`) | konwersja |
| NIF 20.2.0.7 (FO3/NV): siatki spoczynkowe, UV, tekstury, kości | `SprajtyVoxele/fallout3/nif.py` (83 linie) | częściowy odczyt, bez animacji KF, bez kolizji |
| BSA v104 (FO3/NV) | `SprajtyVoxele/fallout3/bsa.py` | odczyt + wypakowanie |
| Postać FO3 → Blender → FBX do Mixamo | `fallout3/postac_f3.py`, `do_mixamo.py` | działa (handlarz) |
| Retarget Mixamo „Without Skin” (kierunek kości + skręt) | `SprajtyVoxele/handlarz2.py` `sample()`, `VoxelAI/postac/wyposazenie.py` `retarget()` | działa w Blenderze; kopiowanie obrotów 1:1 **nie działa** (ręce się krzyżują) |
| Render 8 kierunków kamerą FT | `SprajtyVoxele/render_sprajty.py` (Blender) | działa |
| Model 3D ze szkieletem w grze, render CPU | `modules/m3d/m3d.c`, `.m3d` z `eksport_3d.py` | działa (PC, ~1,8 ms/kl.) |
| Arkusze + format neutralny, Paleta 256 | `SheetPacker` w `gui/studio_assets.cpp` | działa |
| Edytor animacji (kroki, czasy, zdarzenia, dźwięki) | `gui/studio_anim.cpp` | działa na PC |
| Zestawy Kenney 4 kier. (`_N/E/S/W`) i Human 8 kier. | `gui/studio_assets.cpp` (`SetInfo`) | działa; 8 kierunków `_N.._NW` **jeszcze nie** |
| Modele Kenney | `Keny grafiki/` (space-kit: OBJ/FBX/GLB; station-kit, modular: GLB) | bez szkieletów i animacji |
| Narzędzia na PC | Node 26, Python 3.12, Blender 5.3 | zainstalowane |
| Pliki Van Buren (lokalne) | `D:\Programowanie\vanburen` (`Van Buren F3 Pliki`, `van buren demo`, tech demo, dźwięki) | 4,1 GB, nieprzejrzane |
| **Opisy formatów z GitHuba** (pobrane 2026-12-14) | `D:\Programowanie\vanburen\opisy_formatow\` | do punktu 10 |

Pobrane repozytoria (płytkie klony, tylko do czytania, niczego z nich nie uruchamiamy):
`vanburen/` – OpenJE/patterns (wzorce ImHex, ZIP bez gita: w Windows `con.pat` → `con_.pat`), OpenJE/openvb,
bsimser/Van-Buren-Explorer; `fallout3_nv/` – TES5Edit/fopdoc, niftools/nifxml, niftools/nifskope, ousnius/nifly,
BadDogSkyrim/PyNifly (1,1 GB), BadDogSkyrim/BethesdaLibrary; `archiwa_bsa/` – BSA-Browser, Rust-BSA-BA2-Handler,
bsasharp; `tactics/` – APAmk2/FORT.
Pierwszy rzut oka (bez czytania kodu): **FORT ma dla Tactics tylko `FTTil` i `FTZar`** (reszta to Fallout 1/2: FRM,
MSK, MAP, Proto, RIX) – `.spr` i `.bos` mamy już lepiej obsłużone u siebie. Wzorce Van Buren obejmują m.in. `b3d`,
`gr2`, `crt`, `itm`, `wea`, `arm`, `map`, `rle` oraz porcje `je/chunk/*` – co z tego jest pełne, ustali punkt 10.

**Ocena rendererów (rekomendacja, do zatwierdzenia – D1):**

| | Three.js (przeglądarka, WebGL) | Blender w tle (Python) | M3D (nasz C, CPU) |
|---|---|---|---|
| Importy FBX/GLB/OBJ/DAE/STL/PLY | gotowe loadery | gotowe | trzeba pisać każdy |
| Retarget | `SkeletonUtils.retargetClip` + nasza warstwa korekt | nasz `retarget()` już działa | brak |
| Interaktywny edytor (gizmo, sockety, timeline 3D) | łatwo (TransformControls, HTML) | UI Blendera – nie nasze studio | trzeba pisać w ImGui |
| Powtarzalność renderu | ta sama maszyna/przeglądarka: tak; między kartami: **hipoteza – piksele mogą się różnić** | tak (Workbench) | tak (bit w bit) |
| Konsola | nie | nie | tak |

**Rekomendacja:** nowe narzędzie `studio3d/` = **Three.js** w przeglądarce + mały serwer Node (czyta/pisze pliki
w `build/studio_home`, bez innych zależności niż `three`). SDL/ImGui-studio zostaje (Zasoby, edytor animacji, mapy,
gra) i dostaje tylko przycisk „Otwórz w Studio 3D”. Blender zostaje jako **konwerter w tle** tam, gdzie three.js
nie umie (np. NIF → GLB przez nasz `nif.py`, ewentualnie sprawdzanie wyników). M3D zostaje do 3D w samej grze.
SkeletonUtils jest punktem startu retargetu, ale metodę bierzemy z `handlarz2.py` (kierunek kości), bo ta już
sprawdzona – to ma być nasza „warstwa korekcyjna”.

---

## Decyzje dla Mańka (przed punktem 2) – ROZSTRZYGNIĘTE 2026-12-14 (patrz „Stan”)

- **D1** Renderer: Three.js + serwer Node (rekomendacja) / Blender w tle / rozbudowa M3D w ImGui.
- **D2** Kolejność: najpierw standardowe formaty i Kenney (punkty 1–8), Fallout po nich (rekomendacja – założenia
  mówią, że standardowe formaty mają działać bez plików gier) / najpierw NIF (jak „Moja rekomendacja” w założeniach).
- **D3** Skala: piksele na metr jak postacie FT (ok. 40 px/m) / inna. Ustalimy na obrazku w punkcie 2.
- **D4** Język interfejsu Studia 3D: polski jak reszta studia (rekomendacja).

---

## Punkty (jeden na sesję)

Każdy punkt: **Na start** (co przeczytać), **Zakres**, **Test w grze**, **Gotowe gdy**.

### 0. Audyt i plan [x] (2026-12-14)
Ten plik + kopia założeń.

### 1. Szybka wygrana: gotowe rendery Kenney w 8 kierunkach [x] (2026-12-14)
- **Na start:** `gui/studio_assets.cpp` → `SetInfo` (detekcja zestawów K_SET); `Keny grafiki/kenney_space-kit/Isometric/`
  (`<nazwa>_N/NE/E/SE/S/SW/W/NW.png`, 153 modele).
- **Zakres:** detekcja 8 kierunków obok 4; kolejność kierunków przeliczona na naszą (0 = lewo-góra); punkt wspólny.
- **Test w grze:** obiekt z space-kit (np. łazik) w TestSkryptow obraca się co 1 s przez 8 kierunków.
- **Gotowe gdy:** zestaw 8-kierunkowy w Zasobach → eksport → gra, zrzut + ocena Mańka.

### 2. Szkielet Studia 3D: GLB → 8 kierunków → format neutralny [ ]
- **Na start:** D1–D4 rozstrzygnięte; ten plik, „Zasada kompatybilności”; `modules/m3d/m3d.c` (kamera FT – wzorzec).
- **Zakres:** `studio3d/` (serwer Node `serwer.mjs`: lista plików, odczyt, zapis tylko w `studio_home`; strona z
  importmap, `three` w `studio3d/node_modules`, .gitignore). Wczytaj `.glb` z Kenney, kamera ortograficzna FT, obrót
  myszą, światło neutralne, „Wypal 8 kierunków” → arkusz PNG + `<nazwa>.json` (format neutralny + `"Wersja":1`,
  `"Zrodlo"`, `"Licencja"`). `"Pudlo"` liczone z wymiarów modelu. Kamera, światło i skala od początku czytane z pliku profilu stylu
  `studio3d/style/ft.json` (na razie tylko te pola; resztę dokłada punkt 3b). Skrypt `tools/studio3d.ps1` (start serwera + przeglądarka).
- **Pudełko (prośba Mańka 2026-12-14):** w Studiu 3D `"Pudlo"` z prostopadłościanu modelu (`Box3` w metrach →
  komórki mapy przez skalę z profilu), zaokrąglone w górę do komórki, rysowane jako druciak **tą samą kamerą FT** na
  podglądzie i na wypalonych klatkach (widać dopasowanie przed eksportem); ręczna poprawka −/+ X/Y/Z albo gizmo, zapis
  w profilu modelu; przy postaciach **poza stojąca** (decyzja Mańka 2026-12-14), nie maksimum ze wszystkich animacji.
  Dzisiejsze narzędzie pudełek w Studiu (Zasoby) zostaje dla źródeł bez 3D (FT `.spr`, PNG Kenney).
- **Porównanie:** ten sam model przez M3D i przez Three.js – sylwetki mają się pokrywać (kierunek obrotu, skala).
- **Test w grze:** model z space-kit stoi na mapie TestSkryptow z poprawnym pudełkiem (zasłanianie z postacią).
- **Gotowe gdy:** zasób z Studia 3D otwiera się w Zasobach i w edytorze animacji bez zmian w C++.

### 2c. Zasoby animowane w edytorze map [ ] (prośba Mańka 2026-12-14; robić przed 2b)
Problem: zasoby z formatu neutralnego (`zasoby/3d/*.json`, `zasoby/critters/*.json`) stawia dziś tylko skrypt
(`skrypty/Pokaz.cs` → `Stwor.Nowy`), więc edytor map ich nie pokazuje – Maniek nie widział astronauty ani łazika
przy teście punktu 2 (zrzut: edytor map, piwnica, „nie mamy podglądu postaci”).
- **Na start:** `gui/studio_map.cpp` (paleta kategorii, obiekty mapy, zapis `mapa.json`, strefy `"Pudlo"`),
  `sdk/examples/lib/IsoMapa/IsoMapa.cs` (wczytanie obiektów: `PunktPlik`, `DodajStrefe`), `gry/TestSkryptow/Animacja.cs`
  (`AnimZasob`, `OdtwarzaczAnim`, `Stwor`), format neutralny w `gui/studio_assets.cpp` (komentarz przy `export_dir`).
- **Zakres:** w palecie edytora map kategoria **„Zasoby”** = pliki `.json` formatu neutralnego z `zasoby/` projektu
  (miniatura = pierwsza klatka kierunku 0). Postawienie na mapie: rysunek tej klatki w punkcie PX/PY + druciak
  `"Pudlo"` (X, Y = wysokość, Z = głębokość jak w FT), zmiana kierunku (0..N−1) i animacji startowej (lista z
  `"Animacje"`), podgląd ruchu w edytorze (odtwarzanie kroków z `Czas`). Zapis w `mapa.json` jako nowy, opcjonalny
  rodzaj obiektu, np. `{"Zasob":"zasoby/3d/astronautA","X","Y","Z","Kierunek":0,"Anim":"Obiekt","Skrypt":""}`
  (stare mapy i stare czytniki bez zmian). Gra: IsoMapa przy wczytaniu mapy tworzy z tego obiekt z animacją
  (przenieść `AnimZasob`/`OdtwarzaczAnim`/`Stwor` z TestSkryptow do biblioteki IsoMapa, żeby każda gra je miała),
  skrypt obiektu jak dziś (`Skrypt` → `Skrypty.Utworz`), żeby np. `Pokaz` mógł nim obracać.
- **Test w grze:** astronauta i łazik z `zasoby/3d` postawione w edytorze na mapie sala (bez `Pokaz.cs`), „Graj” →
  stoją tam, z tym kierunkiem i animacją; szpon z `zasoby/critters/deathclaw` chodzi (animacja startowa StandWalk).
- **Gotowe gdy:** to, co widać w edytorze map, jest tym, co widać w grze (pozycja, kierunek, pudełko, animacja);
  `Pokaz.cs` można uprościć do samego obracania obiektów znalezionych po nazwie.

### 2b. Kawałki: ściany, drzwi, narożniki → kafle mapy [ ] (prośba Mańka 2026-12-14)
Problem: jedno pudełko = jeden prostopadłościan do zasłaniania i chodzenia; futryna drzwi nie przepuści gracza,
narożnik „L” źle zasłania (zrzuty Mańka: station-kit `wall-door-wide-banner`, `wall-corner`).
- **Na start:** `gui/studio_iso.cpp` (struktura `Spr`: `Komorka`, kotwica, `DX`/`DY`/`Z`, `SX`/`SY`/`SZ`),
  `mapy/sala/iso.json` („Grzadka” = kilka sprajtów jednego obiektu), `sdk/examples/lib/IsoMapa/IsoMapa.cs`
  (jak mapa wczytuje sprajty z przesunięciem), Studio 3D `www/studio3d.js` (`rogPudla`, `kamera`).
- **Zakres:** w Studiu 3D lista pudełek modelu zamiast jednego: „dziel wzdłuż siatki” (podstawa cięta na komórki
  N×M), ręczne dodaj/usuń/przesuń/−+ (X, Y, Z i wysokość podstawy `Z` – nadproże wisi nad głową). Każdy kawałek
  renderowany tą samą kamerą z **płaszczyznami cięcia** three (`clippingPlanes` = ściany jego pudełka), punkt =
  róg jego pudełka → kawałki składają się na mapie co do piksela. Wyjście: **format kafli mapy** (`iso.json`:
  arkusz + `Sprajty` z `KotwicaX/Y`, `DX`, `DY`, `Z`, `SX`, `SY`, `SZ`, wspólna `Nazwa`), nie `Stwor` – ściany
  i drzwi to statyczne obiekty mapy. Kierunki: dla ścian zwykle 2 lub 4 (obrót o 90°), nie 8.
  Ustalić z Mańkiem: dopisywać do `iso.json` istniejącej mapy czy osobny plik zestawu kafli.
- **Test w grze:** drzwi `wall-door` na mapie sali – gracz przechodzi pod nadprożem i jest przez nie poprawnie
  zasłaniany; narożnik `wall-corner` zasłania z obu stron.
- **Gotowe gdy:** kawałki otwierają się w edytorze pudełek (Studio → iso) i w edytorze map bez zmian w C++.

### 3. Kamera, światło, kadr [ ]
- **Zakres:** presety kamery (FT, izometria 2:1, taktyczny, własne), dowolna liczba kierunków (4/8/16/N), wspólny
  kadr i anchor dla wszystkich kierunków; światło kierunkowe + hemisphere, presety (neutralny, dzienny, nocny,
  wnętrze, ciemny), cień pod modelem jako osobna warstwa (jak warstwa 0 w `.spr`); rozmiar kadru (32…256 i dowolny),
  padding, autokadrowanie, supersampling + sposób zmniejszania. Profil renderu zapisywany w pliku (powtarzalność).
- **Test w grze:** ten sam obiekt w dwóch presetach światła (dzień/noc) jako dwa zasoby na mapie.

### 3b. Profil stylu – spójność wszystkich sprajtów [ ] (prośba Mańka 2026-12-14)
Cel: modele z różnych źródeł (Kenney, Mixamo, Fallout 3, Van Buren) mają wyglądać jak z **jednej gry**, a każdy nowy
zasób – jak poprzednie. Dziś każdy model ma swoje materiały, tekstury i jasność, więc bez tego sprajty się „gryzą”.
- **Profil stylu = plik** (`studio3d/style/<nazwa>.json`, np. `ft.json`), wybierany per projekt gry; zawiera
  wszystko, co wpływa na wygląd: kamerę, światło, skalę (px/m), rozmiar kadru i anchor, oraz poniższe. Każdy
  wypalony zasób zapisuje w JSON nazwę i wersję profilu (`"Styl":{"Nazwa","Wersja"}`), żeby dało się go odtworzyć.
  **Zmiana profilu = „Wypal wszystko ponownie”** dla zasobów projektu (punkt 5: ze scalaniem zdarzeń).
- **Ujednolicenie materiałów:** wspólny model cieniowania niezależny od źródła (np. lambert/toon z N stopniami
  jasności – rampa), mnożniki jasności/nasycenia/kontrastu, korekta koloru (tint, gradacja jak LUT), wyłączenie
  połysku i PBR-owych odbić, wspólna siła AO. Per model tylko poprawka (np. „ten model +10% jasności”), zapisana w
  `model.json`, nie w profilu.
- **Rodzaje materiałów (pytanie Mańka 2026-12-14):** w profilu stylu lista presetów, w modelu tylko przypisanie
  „materiał → preset” (tak jak dziś tekstury w `<nazwa>.3d.json`): **matowy** (Lambert), **metal** (mocny
  odblask słońca + odbicie otoczenia z mapy środowiska, ciemniejsza baza; w małej skali najlepiej odblask
  „schodkowy”, 2–3 progi), **połysk/plastik** (słabszy odblask w kolorze światła), **szkło/woda** (półprzezroczysty
  → alfa w PNG, odblask, lekkie zabarwienie), **świecący** (emisja, bez cienia: lampki, ekrany). Preset w profilu =
  spójny wygląd metalu we wszystkich modelach. Uwaga: odblask zależy od kierunku kamery, więc przy obrocie
  modelu „błysk” przesuwa się między klatkami – to dobrze (żywy metal), ale trzeba to ocenić w grze.
  Zaczątek już jest: tekstura per materiał (2026-12-14, `stal.png` z Fluxa).
- **Pixel art:** downsampling (najbliższy / średnia / „majority” bez rozmytych krawędzi), alfa twarda (próg) lub
  miękka, wyostrzenie, **kontur** (grubość 0/1 px, kolor: czarny / ciemniejszy od piksela), opcjonalny dithering.
- **Paleta wspólna:** brak / wspólna paleta projektu (np. paleta FT z `.spr` albo 256 kolorów policzone ze wszystkich
  zasobów) – kwantyzacja do niej przy wypalaniu (dzisiejsza „Paleta 256” liczy paletę osobno dla każdego zasobu, więc
  spójności nie daje). Dla profilu FT paleta jest obowiązkowa (punkt 12).
- **Cień:** jeden kształt i kolor dla wszystkich (rzut na ziemię / elipsa / brak), półprzezroczysty jak w FT.
- **Narzędzia kontroli:** „Tablica porównawcza” – nowy zasób obok wybranych istniejących (też obok sprajta FT, np.
  `leathermale`) w tej samej skali, na kaflu mapy; histogram jasności/nasycenia z ostrzeżeniem, gdy zasób odstaje
  od reszty projektu.
- **Test w grze:** trzy modele z różnych paczek (space-kit, station-kit, ludzik Mixamo) wypalone jednym profilem stoją
  obok siebie na mapie TestSkryptow; Maniek ocenia, czy wyglądają jak z jednej gry. Potem to samo z profilem FT obok
  prawdziwych sprajtów FT.
- **Gotowe gdy:** profil da się wybrać, zmienić i wszystko przepalić jednym przyciskiem; wynik powtarzalny.

### 4. Importy standardowe + raport importu [ ]
- **Zakres:** GLB/glTF, OBJ+MTL, FBX, DAE (loadery three), potem STL, PLY. Opcje: skala, osie, optymalizacja.
  **Raport importu** (okno + plik): co wczytano (siatki, materiały, tekstury, kości, klipy), czego brak (tekstury
  nieznalezione), co utracone. Wspólna reprezentacja = scena three + `model.json` (źródło, opcje importu, licencja).
- **Test w grze:** ten sam model space-kit z OBJ, FBX i GLB → trzy zasoby wyglądają tak samo w grze.

### 5. Animacja i wypalanie [ ]
- **Zakres:** klipy z GLB/FBX, wybór klipów, FPS (6, 8, 10, 12, 15, 24, 30), pętla, przycinanie; wypalenie
  N kierunków × klatki do formatu neutralnego (`Animacje`, `Kroki` z czasem 1000/FPS); **scalanie ze zdarzeniami**
  dodanymi wcześniej w edytorze animacji. Animacja proceduralna astronauty Kenney (osobne węzły kończyn – wahadło
  wokół stawów) jako pierwszy ruch bez szkieletu. Pasek postępu, przerwanie.
- **Test w grze:** astronauta chodzi w TestSkryptow zamiast ludzika Kenney; „krok L/P” z edytora animacji przetrwa
  ponowne wypalenie.

### 6. Mixamo i retargeting [ ]
- **Na start:** `SprajtyVoxele/NOTATKA.md`, `handlarz2.py` `sample()` (metoda kierunku kości), docs SkeletonUtils
  (`minisharp2/Opis Edytora/`). Pamiętać: „Without Skin” ma inną pozę spoczynkową ramion (~32°).
- **Zakres:** import FBX Mixamo, **Skeleton Inspector** (drzewo kości, osie, poza spoczynkowa), automatyczne
  mapowanie nazw (`mixamorig:*`, Bip01, inne) + ręczne poprawki, T-pose/A-pose, skala, root motion (w miejscu /
  z ruchem), **profil retargetu** zapisywany do pliku; podgląd źródło obok celu; miara błędu (np. odległość dłoni
  i stóp – jak 54 cm vs 1,5 cm przy handlarzu).
- **Test w grze:** chód Mixamo na postaci (z handlarza albo darmowej postaci Mixamo/Kenney) chodzi w TestSkryptow.

### 7. Edytor animacji 3D – poprawki ruchu [ ]
- **Zakres:** timeline 3D (graj/pauza, prędkość, przycinanie, FPS, pętla), korekta root motion, porównanie źródła
  z celem, zapis klipu. Potem: foot IK i mniej ślizgania stóp, korekta dłoni, łączenie góra/dół ciała.
  (Zdarzenia dalej w edytorze animacji C++.)
- **Test w grze:** chód bez ślizgania stóp po podłodze mapy (porównanie przed/po).

### 8. Składanie postaci: sockety, biblioteka, warianty [ ]
- **Zakres:** Asset Browser z kategoriami (Heads, Bodies, Hair, Helmets, Armor, Clothing, Weapons, Melee, Backpacks,
  Accessories, Tools, Misc) i miniaturami; sockety (kość + przesunięcie/obrót/skala, gizmo), ręczne przypisanie
  socketu; preset postaci = plik konfiguracji (bez kopiowania geometrii); warianty; **Weapon Preview** (broń przez
  całą animację). Potem **Modular Character Workshop**: wypalenie wszystkich wariantów naraz.
- **Test w grze:** ta sama postać z dwoma narzędziami (dwa zasoby z jednego presetu) na mapie.

### 9. Metadane gry, wersja schematu [ ]
- **Zakres:** schemat `"Wersja"` + opis w `docs/studio3d/FORMAT.md`; nowe opcjonalne pola: `Kolizja`, `Interakcja`,
  `Zaznaczenie`, `Footprint`, `Warstwy`, `Sockety` (pozycje dłoni na klatkach), `Pochodzenie`/`Licencja`.
  Wygląd oddzielnie od zachowania; zdarzenia tylko deklaratywne. `"Pudlo"` zostaje (gra go używa).
- **Test w grze:** gra używa `Zaznaczenie` do kursora i `Kolizja` do chodzenia (IsoMapa), stare zasoby działają.

### 10. Badanie formatów Fallout → FORMAT_RESEARCH.md + COMPATIBILITY_MATRIX.md [ ]
- **Na start:** lista źródeł w `docs/studio3d/ZALOZENIA.txt` („Research Task”), nasze `nif.py`, `bsa.py`, `ft_formats.cpp`.
- **Zakres:** raport (wersje, struktury, biblioteki, ograniczenia, linki do plików parserów), fakty oddzielone od
  hipotez; FO3/NV (NIF, KF, DDS, BSA, EGM/EGT), FT (sprawdzić, co FORT naprawdę obsługuje, w tym zapis `.spr`/`<zar>`),
  Van Buren (OpenJE: co rozpoznane, co nie). Bez kodu, sam dokument. (Można zrobić wcześniej, jeśli D2 = NIF najpierw.)

### 11. Import Fallout 3 / New Vegas [ ]
- **Zakres:** `nif.py` + `bsa.py` → GLB (siatki, UV, materiały, tekstury DDS → PNG, szkielet, wagi) z raportem
  strat; potem KF. Biblioteka „Fallout Assets” w Asset Browserze (pliki tylko lokalnie). Porównanie z NifSkope/Blenderem.
- **Test w grze:** hełm FO3 na postaci z punktu 8, wypalony do gry (lokalnie, nie do repo).

### 12. Profil eksportu Fallout Tactics [ ]
- **Zakres:** profile eksportu (Generic Iso = format neutralny, Fallout Tactics, Custom); adapter FT: format
  neutralny → `.spr` (uogólnienie `zapisz_spr.py`: paleta, kolekcje, warstwa cienia, zdarzenia, pudełko i przesunięcie).
- **Test:** `.spr` w naszej grze **i** w samym Fallout Tactics (Maniek sprawdza w grze; instrukcja instalacji moda).

### 13. Van Buren (eksperymentalnie) [ ]
- Importer wg OpenJE tylko dla formatów rozpoznanych w punkcie 10; reszta jasno oznaczona jako nieobsługiwana.

---

## Notatka na start następnej sesji (2c → 2b → 3)

Najpierw zapytaj Mańka o wynik testu punktu 2 (lista „Do sprawdzenia” niżej); poprawki przed punktem 3.
**Kolejność od 2026-12-14: najpierw punkt 2c (zasoby animowane w edytorze map), potem 2b (kawałki: ściany,
drzwi, narożniki), potem 3.** Test punktu 2 w grze: Run/F5 (start.json = sala) albo edytor map → lista „sala” → Graj;
obiekty z `Pokaz.cs` widać dopiero w grze, nie w edytorze (to właśnie naprawia 2c).
Studio 3D po sesji 2026-12-14 ma też: podgląd na całe okno (prawy przycisk/Shift = przesuń, Dopasuj, zoom < 1),
rodzaje materiałów matowy/metal (metal stylizowany: Phong + odbicie kostki niebo/horyzont/ziemia), w profilu
`"Kolor"` (Nasycenie, Jasnosc, Kontrast – te same wzory co filtry CSS, podgląd = wypalenie), przyciski „Domyślne”.
Maniek 2026-12-14: „wystarczą te opcje co są” (materiały) – nie rozbudowywać metalu bez jego prośby.
Dodatkowo z tej sesji: tekstury materiałów w Studiu 3D (`"Materialy"` w `<nazwa>.3d.json`, UV z rzutu z trzech
stron, pliki w `build/studio_home/Tekstury/`). Lokalne AI: ComfyUI `D:\AI\ComfyUI_windows_portable` (Flux schnell
GGUF Q5, SDXL + ControlNet union promax + IPAdapter, Hunyuan3D v2, LoRA VoxelXL; RTX 3050 6 GB) – start:
`python_embeded\python.exe -s ComfyUI\main.py --windows-standalone-build --listen 127.0.0.1 --port 8188`;
skrypt próby tekstury (Flux → bez szwów) był tylko w scratchpadzie – przenieść do `tools/`, jeśli wrócimy do tekstur.
Maniek: na modelach Kenney tekstura w tej skali daje głównie zmianę koloru → ważniejsze są rodzaje materiałów
(punkt 3b, „Rodzaje materiałów”).
Studio 3D: `studio3d/serwer.mjs` (API: `/api/lista`, `/pliki/…`, `/api/zapisz` – nie do `Kenney/`, `FT/`;
`/api/style`, `/api/styl`, `/api/log` = dziennik strony w konsoli serwera), strona `studio3d/index.html` +
`www/studio3d.js` + `www/iso.js`. Test bez klikania: `…/?model=<ścieżka w studio_home>&wypal=1` w Chrome
`--headless=new --use-angle=swiftshader --screenshot` (Edge nie ma). Punkt 3 dokłada do profilu: presety kamery,
dowolne N kierunków (dziś pole `"Kierunki"` w profilu, przyciski już z niego), cień, kadr, supersampling.
Dziś: render 1:1 bez wygładzania (twarde krawędzie), klatka przycięta do sylwetki, arkusz w rzędach ≤ 2048.
Pudełko auto ma podstawę kwadratową z pełnego obrysu (szersze niż FT, które liczy samo miejsce na stopy) – może
Maniek będzie chciał inną regułę.

Do sprawdzenia przez Mańka (punkt 2): (1) `tools\studio3d.ps1`, wybór modelu, obrót myszą, pudełko −/+;
(2) gra TestSkryptow: `zasoby/3d/astronautA` i `rover` na (16,12)/(16,6) obracają się co 1 s obok wersji z PNG,
stoją w swoich pudełkach, zasłaniają się z postacią; (3) Studio → Zasoby → `zasoby/3d/astronautA.json` i edytor
animacji otwierają plik bez błędu.

## Notatka na start punktu 2 (archiwum)

Przeczytaj „Stan” i „Zasada kompatybilności” wyżej, potem punkt 2 (w tym akapit „Pudełko”). Studia 3D jeszcze
**nie ma** – punkt 2 je zakłada (`studio3d/`, Three.js + `serwer.mjs`, `tools/studio3d.ps1`). Maniek pytał, czy
w nim dobierze skalę, podgląd animacji i liczbę kierunków: skala – punkt 2 (profil `studio3d/style/ft.json`),
liczba kierunków i kadr – punkt 3, podgląd i wypalanie animacji – punkt 5; powiedz mu, co z tego już działa.
Wzorce z punktu 1: kolejność kierunków NW N NE E SE S SW W = 0..7 (kierunek 0 = lewo-góra ekranu = +Y mapy),
punkt w środku pola (space-kit: `set_point` w `gui/studio_assets.cpp`); wypalone kierunki mają leżeć jak w
`zasoby/Isometric/astronautA` (porównaj z tym samym modelem z `.glb` space-kit). Test w grze: `skrypty/Pokaz.cs`
(skrypt całej gry, stawia obiekty na mapie startowej – do testu `start.json` → `mapy/sala/mapa.json`, X 21 Y 13 Z 1).
