# Edytor na konsoli

Ten rozdział opisuje samą aplikację na 3DS: jak pisać, uruchamiać i ustawiać edytor pod siebie.

## Studio na Switchu – ekran

- U góry jedna linia: **Menu**, **▶ Run** (w trakcie: **Stop**), **Cofnij**, **Klaw.** (klawiatura ekranowa),
  **Konsola**, a obok nazwa pliku (`*` = niezapisany) i miejsce kursora `linia:kolumna`. Kropka przy „Konsola”
  znaczy, że program coś wypisał, a konsola jest schowana.
- Reszta ekranu to kod i klawiatura. Po **Run** konsola zajmuje miejsce klawiatury; **Klaw.** albo pisanie padem
  przywraca klawiaturę.
- **Menu** zakrywa cały ekran: zakładka **Czynności** (Zapisz, Ponów, zaznaczanie, Kopiuj/Wytnij/Wklej, Pomoc,
  Asystent AI, A−/A+, Przyciski pada…) i zakładka **Pliki** (otwarcie pliku wraca do kodu). **← Wróć** zamyka.
- Górny, zielony rząd klawiatury jest taki sam na każdej warstwie: `( ) { } [ ] ; = " < > +`. Cyfry są w drugim
  rzędzie warstwy liter i warstwy `#+=`.
- Podpowiedzi: po kropce od razu (`Console.` → `WriteLine`…), a przy zwykłym słowie od drugiej litery
  (`Con` → `Console`). Przy metodzie lista pokazuje `()` (wywołujesz ją z nawiasami), a po prawej typ: przy
  właściwości to jej typ (`BackgroundColor   ConsoleColor` – ustawiasz ją przez `=`), przy metodzie – co zwraca. Wybór: dotyk, krzyżak góra/dół; wstawienie: **A** (Enter) albo klawisz **tab**; krzyżak
  w lewo/prawo zamyka listę.

## Menu i lista plików

- Menu to kafelki na dolnym ekranie: **Programs**, **Run main.cs**, **Terminal**, **Help**, **Tests**, **Quit**.
  Dotknij kafelka albo wybierz go krzyżakiem i naciśnij **A**. Skróty: **B** programy, **Y** terminal, **R** ten Help,
  **X** testy, **START** wyjście. Górny ekran mówi, co robi wybrany kafelek, a na dole pokazuje wynik ostatniej akcji
  (np. błąd programu).
- Pod kafelkami są **ostatnie pliki** otwierane w edytorze (Recent) – dotknięcie od razu otwiera plik.
- Każdy program startuje od zera: dostaje nową maszynę wirtualną, a po wyjściu jego pamięć i obrazki są zwalniane.
  Wynik i zajętość pamięci trafiają do dziennika `logs/<program>_<data-godzina>.txt`.
- Na liście: **A** albo dwa dotknięcia otwierają, **X** nowy plik, **Y** nowy projekt, **SELECT** dwa razy albo przycisk
  „Delete” usuwa (folder projektu tylko pusty).
- Projekt to folder: wszystkie jego pliki `.cs` kompilują się razem i otwierają się w edytorze jako **karty**.

## Przyciski w edytorze

- **Krzyżak** – kursor; **L + krzyżak** – początek i koniec linii, strona w górę i w dół.
- **B** – kasuje znak; **Y** – cofnij; **R** – wstaw pierwszą podpowiedź.
- **A** – uruchom (najpierw zapisuje wszystkie zmienione karty); **SELECT** – zapisz; **START** – wyjdź.
- **X** – tryb zaznaczania: krzyżak zaznacza, a przyciski u góry to Copy, Cut, Paste, All, Done.
- **L + X** / **L + Y** – następna / poprzednia karta projektu.
- **L + A** / **L + B** – większy / mniejszy kod.

Przyciski na dolnym ekranie: Save, Run, Undo, Redo, Help, a obok podpowiedzi małe **A-**, **A+** (wielkość kodu)
i **Col** (kolejny schemat kolorów).

## Wielkość kodu

Kod może mieć od 9 do 24 pikseli (na początku 13). Większy łatwiej czytać, mniejszy mieści więcej linii. Edytor pamięta
wybór w pliku `editor.txt` w folderze `minisharp` na karcie.

## Własne kolory

Schematy kolorów leżą w folderze `minisharp/themes` na karcie: na początek `ciemny`, `jasny` i `fosfor`. **Col** przełącza
je po kolei. Własny schemat to zwykły plik tekstowy, np. `themes/moj.txt`:

```text
# Mój schemat – linie zaczynające się od # to komentarze
background  202030
text        E0E0E0
keyword     FF9040
type        40C0FF
string      A0E060
number      FFD060
comment     708090
```

Każda linia to nazwa i kolor w zapisie `RRGGBB` (jak w programach graficznych, może być z `#` na początku). Czego
w pliku nie ma, zostaje w kolorze domyślnym. Wszystkie nazwy: `background`, `text`, `keyword` (słowa jak `if`, `class`),
`type` (`int`, nazwy klas), `string` (napisy), `number`, `comment`, `linenumber`, `linenumberactive` (numer linii
z kursorem), `currentline` (tło tej linii), `selection`, `cursor`, `errorline` (linia z błędem), `titlebar`.

Plik możesz przygotować na komputerze albo telefonie i wgrać na kartę (np. przez FTP), a potem wybrać go przyciskiem
**Col**.

## Asystent AI

**Menu → Asystent AI** otwiera rozmowę z modelem OpenAI, który zna MiniSharp: dostaje ściągi z Pomocy i listę
wszystkich wbudowanych klas. Możesz zapytać o błąd, poprosić o wyjaśnienie albo o cały program.

- Plik nie jest wysyłany sam z siebie, więc możesz zwyczajnie pogadać. Zaznaczone „dołącz mój kod do tego pytania”
  wysyła otwarty plik raz, z tym jednym pytaniem (potem pole samo się odznacza).
- Pytanie piszesz klawiaturą ekranową Studio (przycisk **Klaw.**), tak jak kod; na PC – zwykłą klawiaturą.
- Kod w odpowiedzi można zaznaczyć, przeciągając po nim palcem albo myszą; **Kopiuj** bierze zaznaczony kawałek
  (bez zaznaczenia – cały kod).
- Kod z odpowiedzi Studio od razu kompiluje. Napis pod kodem mówi, czy się kompiluje; gdy nie, Studio samo prosi
  model o poprawkę (jeden raz).
- Przyciski pod kodem: **Wstaw w kursor**, **Zastąp plik** (Cofnij przywraca stary), **Kopiuj**, **Zapisz jako...**
  (nowy plik w folderze programów).
- **Napraw błąd** wysyła kod i koniec konsoli. Gdy program skończył się błędem, w górnej linii pojawia się też
  przycisk **AI: błąd**.
- **Obrazek** rysuje obrazek z opisu wpisanego w pole (np. „żółta gwiazdka, pixel art”): plik `obrazekN.png`
  1024 × 1024 z przezroczystym tłem trafia do folderu otwartego programu. W grze wczytujesz go przez `Gfx.LoadImage`,
  a rozmiar podają `Gfx.ImageWidth` i `Gfx.ImageHeight`; duży obrazek rysuj ze skalą, np. `Gfx.Image(obr, x, y, 0.05f)`.
- Lista u góry wybiera model: mini jest tani i szybki, nano najtańszy, 5.5 mądrzejszy i droższy. Licznik tokenów
  pokazuje, ile tekstu poszło w tej rozmowie (za to płaci się OpenAI; saldo konta widać tylko na stronie OpenAI).

Potrzebny jest własny klucz API z platform.openai.com: jedna linia w pliku `openai.key` (albo `openai.key.txt`) w
folderze programów, na konsoli `sdmc:/minisharpnx/openai.key` (najłatwiej wgrać przez FTP). Klucz jest jak hasło:
nie wklejaj go do programów ani nikomu nie wysyłaj. Konsola musi być połączona z internetem.
