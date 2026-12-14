# Rozdział 15. SI, która myśli dalej, i prompty do grafik

Ostatni rozdział ma dwie części. Pierwsza: jak budować przeciwnika komputerowego, gdy zasady robią się
bogatsze. Druga: jak pisać prompty dla generatora grafik, żeby z kilkunastu obrazków wyszła jedna,
spójna gra.

## Cztery poziomy SI

Przeciwnika w grze planszowej buduje się warstwami. Każdy następny poziom jest mocniejszy, ale i droższy:
w kodzie, w czasie liczenia albo w trudności znajdowania błędów.

| Poziom | Jak myśli | U nas |
|---|---|---|
| 1. Reguły | „jeśli masz Pył, leć do Rubieży” | – |
| 2. Ocena zachłanna | liczy wartość każdego ruchu na jedną turę i bierze najlepszy | `SI.Dokad`, `SI.Handluj` |
| 3. Ocena z prognozą | do oceny ruchu dolicza przewidywaną przyszłość | `SI.OplacaSie` (fabryki) |
| 4. Przeszukiwanie | sprawdza w pamięci, co się stanie po ruchu | Monte Carlo (szkic niżej) |

Zasady pisania SI na każdym poziomie są te same:

- **Uczciwość.** SI wywołuje te same `MozeX` / `X` co gracz i widzi to samo, co widać na ekranie.
  Nie zagląda do talii Wieści ani do wyników przyszłych rzutów.
- **Charakter to wagi.** Ten sam kod z innymi mnożnikami daje ryzykanta i ostrożną. Nie pisz osobnej SI
  dla każdego przeciwnika.
- **Trochę przypadku.** `Random.Range(0, 6)` w ocenie lotu sprawia, że SI nie jest przewidywalna,
  a przy remisie nie wybiera zawsze pierwszego układu z listy.
- **SI opowiada, co robi.** Każda tura SI zostawia wpis w dzienniku („sprzedaje 7 Chipy, stawia
  fabrykę”). Dla gracza to informacja, dla ciebie – najtańsze narzędzie do szukania błędów.

## Kiedy ocena zachłanna przestaje wystarczać

SI z rozdziału 9 ocenia **jedną turę**. Przy handlu to wystarcza: kupujesz tu, sprzedajesz tam, zysk widać
od razu. Fabryka jest inna – w turze budowy to tylko strata 130 kr. Zysk przychodzi za kilka cykli.
Zachłanna SI nigdy by jej nie zbudowała.

Mamy dwa wyjścia:

1. **Prognoza napisana ręcznie** (poziom 3): sami mówimy SI, ile fabryka da do końca gry. Tak działa
   `OplacaSie`. Jest szybka i łatwo ją zrozumieć, ale **ty** musisz wiedzieć, jak liczyć wartość, i nie
   pomylić się (pamiętasz zgadnięte 0,6, które w praktyce wynosi ok. 0,35?).
2. **Przeszukiwanie** (poziom 4): SI sama sprawdza, co się stanie. Nie musisz znać wzoru – wystarczą
   zasady gry, które już masz.

## Monte Carlo: zagraj w myślach sto razy

Pomysł jest prosty: żeby ocenić decyzję, **dograj partię do końca wiele razy** i policz średni wynik.

```
dla każdej możliwej decyzji (buduj fabrykę / nie buduj):
    powtórz 30 razy:
        wczytaj aktualny stan gry
        wykonaj decyzję
        dograj partię do końca (wszyscy grają zwykłą SI z poziomu 2)
        zapamiętaj mój majątek
    ocena decyzji = średni majątek
wybierz decyzję z najlepszą oceną
```

Na rzutach kośćmi i kartach Wieści każda dogrywka wychodzi inna – dlatego powtarzamy. Średnia z 30
dogrywek mówi, ile decyzja jest warta **przy tych zasadach**, łącznie z tym, o czym sam byś nie pomyślał.

Potrzebne są dwie rzeczy i obie już mamy:

- **dograj do końca** – to `Symulacja.Partia()`, tylko zaczynająca od bieżącego stanu,
- **wczytaj aktualny stan** – to `Zapis.Zapisz` i `Zapis.Wczytaj` z rozdziału 11.

Szkic (do napisania w ćwiczeniu – w grze go nie ma):

```csharp
static float Ocena(Gracz ja, bool buduj)
{
    Zapis.Zapisz("Handel", 0, 4);                 // migawka stanu (w pliku - prosto, choć wolniej)
    int nr = Gra.Gracze.IndexOf(ja);
    float suma = 0;
    for (int i = 0; i < 30; i++)
    {
        Zapis.Wczytaj();
        Gracz g = Gra.Gracze[nr];
        if (buduj) Gra.Zbuduj(g);
        Symulacja.DograjDoKonca();                // reszta tury, kolejne cykle - zwykła SI
        suma += Gra.Majatek(g);
    }
    Zapis.Wczytaj();                              // wracamy do prawdziwej gry
    return suma / 30;
}
```

Koszt: partia trwa ok. 7 ms, więc 2 decyzje × 30 dogrywek to ok. 0,4 sekundy. Dla jednej ważnej decyzji
na turę (budować?) to akceptowalne. Dla każdego zakupu każdej sztuki towaru – już nie. Dlatego w
prawdziwych grach łączy się poziomy: tanie decyzje rozstrzyga ocena zachłanna, drogie i rzadkie –
przeszukiwanie.

Pułapki, o których trzeba pamiętać:

- **Migawka musi zawierać wszystko**, co wpływa na grę, łącznie z kolejnością talii. Inaczej dogrywki
  grają w inną grę niż prawdziwa.
- **Dogrywki nie mogą zmieniać prawdziwej gry.** Okna, dziennik, statystyki – po ocenie trzeba wczytać
  stan z powrotem.
- **SI w dogrywkach jest słabsza od prawdziwych graczy.** Ocena mówi „ile to warte, gdy wszyscy grają
  prosto”. Zwykle to wystarcza.

Pełna wersja tej techniki to **MCTS** (Monte Carlo Tree Search): zamiast dogrywać losowo, buduje drzewo
ruchów i częściej sprawdza te obiecujące. Tak grały pierwsze programy, które pokonały ludzi w Go.
Dla gry handlowej z kośćmi zwykłe Monte Carlo z tego szkicu jest dobrym początkiem.

## Prompty do grafik

Wszystkie obrazki gry (planety, karty, ikony towarów, okładka) wygenerował Flux schnell w ComfyUI
(rozdział 10). 22 prompty leżą w `gwiezdny kupiec/narzedzia/lista_grafik.json`. Każdy ma ten sam układ:

```
[jeden obiekt] + [jak wygląda] + [kadr] + [tło] + [styl wspólny dla zestawu]
```

Przykład – planeta Lodowiec:

```
a single frozen ice planet, white and pale cyan with deep blue cracks and glaciers,
centered, fully visible sphere, isolated on pure black background,
digital painting, board game art
```

Każda część ma swoje zadanie:

| Część | Po co |
|---|---|
| `a single frozen ice planet` | **jeden** obiekt; bez „single” model chętnie dorysuje księżyce i drugą planetę |
| `white and pale cyan with deep blue cracks` | **wygląd, nie nazwa** – słowo „Lodowiec” nic modelowi nie mówi |
| `centered, fully visible sphere` | kadr pod wycinanie: nic nie wychodzi poza obraz |
| `isolated on pure black background` | tło, które skrypt w Pythonie zamieni na przezroczystość |
| `digital painting, board game art` | **ten sam ogon** we wszystkich planetach = spójny styl |

Karta ma inny kadr, ale ten sam pomysł:

```
illustration for a board game card: sleek black pirate starfighters ambushing a cargo
spaceship, laser fire, space, dramatic, digital painting, no text
```

`no text` jest ważne: modele rysują napisy jako bełkot podobny do liter. Tekst na karcie rysuje gra
(`Gfx.Text`), więc da się go poprawić i przetłumaczyć.

Ikona towaru – inny styl, bo ikona ma być czytelna w rozmiarze 24 px:

```
game icon of a single chunk of raw metal ore, dark rock with shiny copper and iron veins,
centered, isolated on pure black background, stylized 3d render
```

### Zasady, które się sprawdziły

- **Pisz po angielsku.** Model uczył się na angielskich opisach obrazków.
- **Opisuj to, co widać**: kolory, materiały, światło. Nie „bogata planeta”, tylko „glowing golden city
  lights on the night side”.
- **Stały seed.** Każdy wpis w `lista_grafik.json` ma swój `seed`, więc ten sam prompt daje ten sam
  obraz. Gdy obraz jest zły, zmieniasz **jedno**: seed albo jedno słowo – i od razu widać, co pomogło.
- **Flux schnell nie używa negative promptu** (przy `cfg 1` model go ignoruje). Czego nie chcesz, tego
  po prostu nie opisuj, a kadr i tło ustaw w samym prompcie.
- **Rozmiar pod przeznaczenie**: planety i ikony 512×512, karty 768×512 (proporcje karty), okładka
  1344×768 (proporcje ekranu).
- **Myśl o obróbce już w prompcie.** Czarne tło świetnie się wycina – dopóki obiekt nie ma czarnych
  fragmentów. Iglica (ciemna metalowa planeta) i Zenit (pierścień) straciły kawałki przy wycinaniu
  i trzeba było poprawić maskę w skrypcie (rozdział 10). Przy ciemnym obiekcie lepiej poprosić o tło
  w kolorze, którego obiekt nie ma, np. `pure white background` albo `bright green background`.
- **Generuj partiami z pliku**, nie ręcznie w oknie. Skrypt `generuj_flux.py` czyta listę, pomija
  gotowe obrazy i dorabia brakujące – poprawiasz jeden prompt i generujesz tylko jeden obraz.

## Spróbuj sam

1. Napisz `Symulacja.DograjDoKonca()`: tak jak `Partia()`, ale zaczyna od bieżącego `Gra.Ktory` i
   `Gra.Cykl`, a nie od nowej partii. Potem dodaj szkic `Ocena` jako tryb `SI.TrybFabryk = 3`
   i porównaj go w symulacji z rachunkiem. (Uwaga: 1000 partii, w których każda decyzja o fabryce kosztuje
   60 dogrywek, potrwa kilka minut. Zacznij od 50 partii.)
2. Zrób **migawkę w pamięci** zamiast pliku: `Zapis` niech umie zwracać `ZapisGry` i wczytywać go bez
   `File`. Zmierz, o ile szybciej działa `Ocena`.
3. Wygeneruj grafikę fabryki (izometryczny budynek z kominem w stylu planszy) i podmień nią rysowany
   klocek w `Plansza.Fabryka`. Pamiętaj o planie B z rozdziału 10: bez pliku gra dalej rysuje klocek.
