# Rozdział 11. Ze Studia na konsolę

## Projekt w Studiu PC

Gra to zwykły projekt MiniSharpNX: folder `gry/KupcyMglawicy` z plikami `.cs`, `dane/` i `grafika/`.
W Studiu PC otwierasz go z listy projektów, a przycisk **▶ Graj** uruchamia `Program.cs` w panelu Scena.
Na PC mysz zastępuje dotyk, a strzałki – krzyżak.

| Plik | Rola |
|---|---|
| `Program.cs` | mistrz gry: stany, panel, okna, menu (rozdz. 6, 8) |
| `Zasady.cs` | zasady (rozdz. 5) |
| `Model.cs` | stan partii |
| `Dane.cs` | definicje wczytywane z `dane/*.json` (rozdz. 4) |
| `SI.cs` | gracze komputerowi (rozdz. 9) |
| `Plansza.cs` | rysowanie planszy izometrycznej (rozdz. 7) |
| `Ui.cs` | przyciski, fokus, tekst (rozdz. 8) |
| `Obrazy.cs` | wczytywanie grafik z planem B (rozdz. 10) |
| `Podrecznik.cs` + `dane/podrecznik.json` | instrukcja w grze (rozdz. 8) |
| `Zapis.cs` | zapis i wczytanie partii (ten rozdział) |
| `Symulacja.cs` | setki partii SI bez ekranu, statystyki (rozdz. 14) |

## Ograniczenia konsoli, o których myślimy od początku

- **Ekran 1280×720.** Cały układ (plansza 880 px + panel 400 px) jest pod ten rozmiar.
- **Pad jako podstawa.** Każdą rzecz da się zrobić krzyżakiem i A; B zamyka nakładki. Dotyk i mysz
  to dodatek, a nie odwrotnie.
- **Pamięć i czas ładowania.** Grafiki są przygotowane w rozmiarze rysowania. Cały folder `grafika/`
  waży kilka MB, a gra startuje w mniej niż sekundę.
- **Czytelność z kanapy.** Pierwsza wersja gry miała napisy 13–16 px. Na monitorze wyglądały dobrze,
  na ekranie Switcha były ledwo widoczne – to była pierwsza uwaga po teście na konsoli. Dlatego wszystkie
  rozmiary tekstu siedzą teraz w jednym miejscu, w klasie `R` (`Ui.cs`):

  ```csharp
  static class R
  {
      public const float Maly = 17, Tekst = 20, Przycisk = 20, Duzy = 24, Tytul = 32;
  }
  ```

  Nic w grze nie jest mniejsze niż `R.Maly`. Rozmiary nie są stałymi (`const`), tylko polami: gracz
  wybiera w menu „Litery: mniejsze / normalne / większe” (`R.Ustaw(poziom)` zmienia wszystkie o 2 px na
  poziom), a wybór zapisuje się w `.zapisy/ustawienia.txt`. Celowo są tylko trzy poziomy, a nie suwak:
  układ ekranu (wysokość wierszy panelu, szerokość kart) jest sprawdzony dla tych trzech rozmiarów. Większe litery wymusiły zmiany w układzie: podręcznik
  zajmuje cały ekran i sam dobiera czcionkę (od 24 px w dół), napis na przycisku zmniejsza się tylko
  wtedy, gdy się nie mieści, a dziennik zawija wpisy w wąskiej kolumnie w rogu. Wniosek na przyszłość:
  **testuj na docelowym ekranie jak najwcześniej** i nie wpisuj liczb rozmiarów w stu miejscach kodu.

## Zapis gry i wyjście

Na konsoli nikt nie gra partii od początku do końca na jedno posiedzenie. Przycisk **+** otwiera menu
gry: *Wróć do gry*, *Zapisz grę*, *Podręcznik*, *Zapisz i wyjdź do menu*, *Wyjdź do menu bez zapisu*.
Menu główne ma *Kontynuuj zapisaną grę* i *Wyjdź z gry* (`App.Quit()`).

Zapis (`Zapis.cs`) to osobne klasy z samymi prostymi polami, a nie zrzut obiektów gry. Powód: `Gracz.Gdzie`
wskazuje na obiekt `Uklad`, a kontrakt – na kartę z talii. Serializator JSON zrobiłby z nich kopie i po
wczytaniu gracz stałby w „innym” Zenicie niż ten na planszy. Dlatego zapisujemy **identyfikatory**:
układ jako `"zenit"`, kartę jako jej numer w talii. Wczytanie to: `Gra.Nowa(...)` (świat z danych, jak
w nowej partii), a potem nadpisanie zmiennych pól wartościami z pliku.

Zapisujemy tylko w spokojnych chwilach – na początku tury człowieka albo w czasie handlu. Nie w trakcie lotu
ani gdy na ekranie jest okno z kośćmi: wtedy musielibyśmy zapisać też animację i kolejkę okien.

Plik leży w `.zapisy/zapis.json` w folderze gry (eksport ze Studia pomija foldery z kropką). Uwaga: nowa
wersja gry wgrana na konsolę zastępuje cały folder gry razem z zapisem. Docelowo silnik dostanie osobny
folder na zapisy – zmienia się wtedy jedna linijka, `Zapis.Folder()`.

## Testy bez klikania

Dwa pliki-przełączniki w folderze gry (nie trafiają do paczki, jeśli je usuniesz przed eksportem):

- `demo.txt` – samograj czterech SI z dziennikiem na konsoli (rozdz. 9). Z wiersza poleceń:
  `build\minisharp.exe gry\KupcyMglawicy --frames 20000`.
- `test_start.txt` z jednym słowem: `plansza`, `handel`, `gielda`, `stocznia`, `kosci`, `podrecznik` – gra startuje
  od razu w tym miejscu. Tak powstały zrzuty ekranu w tej książce (odtwarzacz PC:
  `MS_PLAYER_SHOT=plik.png MS_PLAYER_FRAMES=200 build\player.exe`).

## Eksport na Switcha

W Studiu PC: **Eksportuj grę** → okno sprawdza kompilację i pliki → **Wyślij na konsolę** (FTP).
Na Switchu odtwarzacz MiniSharpNX pokazuje grę na liście; A = graj, + i − razem = stop.

Przed eksportem upewnij się, że w folderze gry nie ma `demo.txt` ani `test_start.txt` – inaczej na
konsoli od razu wystartuje samograj.

## Spróbuj sam

Zagraj jedną partię na PC i jedną na konsoli. Zapisz trzy rzeczy, które na konsoli są niewygodne,
a na PC tego nie zauważyłeś. (Prawie zawsze: za mały tekst, za długa droga fokusem, za szybkie
animacje SI.)
