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

## Ograniczenia konsoli, o których myślimy od początku

- **Ekran 1280×720.** Cały układ (plansza 880 px + panel 400 px) jest pod ten rozmiar.
- **Pad jako podstawa.** Każdą rzecz da się zrobić krzyżakiem i A; B zamyka nakładki. Dotyk i mysz
  to dodatek, a nie odwrotnie.
- **Pamięć i czas ładowania.** Grafiki są przygotowane w rozmiarze rysowania. Cały folder `grafika/`
  waży kilka MB, a gra startuje w mniej niż sekundę.
- **Czytelność z kanapy.** Najmniejszy tekst ma 12–13 px i jest tylko pomocniczy. Ważne liczby
  (ceny, kasa) mają co najmniej 15 px i kolor.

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
