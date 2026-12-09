# Okna i przyciski w programie (Gui)

Klasa `Gui` daje programowi własne okna: przyciski, suwaki, listy, pola tekstu i obrazki do stuknięcia.
Przydaje się do narzędzi (edytor mapy, malowanie) i do menu w grach. Okna leżą nad obrazem gry i są
od razu wygodne na małym ekranie: duże przyciski, przewijanie palcem, pasek z prawej i szuflada na dole.

## Gdzie to pisać: OnGui()

Wszystko z `Gui.*` wywołujesz w `static void OnGui()`. Studio woła ją **w każdej klatce**, zaraz po obrazie z `Draw()`.
Okno istnieje tylko w tej klatce, w której je opisałeś – dlatego opisujesz je co klatkę, a wartości trzymasz w
zwykłych zmiennych:

```cs
class Program
{
    static float skala = 1;
    static bool siatka = true;

    static void Draw()
    {
        Gfx.Clear(Color.DarkBlue);
        Gfx.Circle(640, 360, 50 * skala, Color.Yellow);
    }

    static void OnGui()
    {
        if (Gui.Okno("Ustawienia"))
        {
            if (Gui.Przycisk("Od nowa")) skala = 1;
            skala = Gui.Suwak("Skala", skala, 0.25f, 4);
            siatka = Gui.Zaznacz("Siatka", siatka);
            Gui.Koniec();
        }
    }
}
```

`Gui.Okno` daje `false`, gdy okno jest zwinięte – wtedy nie piszesz środka i **nie** wołasz `Gui.Koniec()`.
Wywołanie `Gui` w `Update()` albo `Draw()` kończy program czytelnym błędem.

## Okna

| Wywołanie | Co robi |
|---|---|
| `Gui.Okno("Nazwa")` | okno z tytułem, sam dobiera rozmiar, można je przesuwać |
| `Gui.Okno("Nazwa", x, y, szer, wys)` | okno w danym miejscu i rozmiarze (na start; potem użytkownik może je przesunąć) |
| `Gui.Pasek("Nazwa", szer)` | pasek przyklejony do prawej krawędzi, na całą wysokość |
| `Gui.Szuflada("Nazwa", wys)` | szuflada przy dolnej krawędzi (kończy się przed paskiem) |
| `Gui.Koniec()` | koniec okna |

Rozmiary i miejsca podajesz w pikselach gry (ekran 1280 × 720).

## Co może być w oknie

| Wywołanie | Wynik |
|---|---|
| `Gui.Napis("tekst")` | zwykły tekst (długi zawija się) |
| `Gui.Przycisk("Nazwa")`, `Gui.Przycisk("Nazwa", szer)` | `true` w klatce, w której go stuknięto |
| `Gui.Suwak("Nazwa", v, min, max)` | nowa wartość (`int` albo `float` – jak podane liczby) |
| `Gui.Zaznacz("Nazwa", b)` | nowa wartość `bool` (pole do zaznaczenia) |
| `Gui.Tekst("Nazwa", s)` | nowy tekst; na Switchu stuknięcie otwiera klawiaturę systemu |
| `Gui.Lista("Nazwa", nr, elementy)` | numer wybranego elementu tablicy `string[]` |
| `Gui.Obrazek(obrazek, rozmiar)` | obrazek z `Gfx.LoadImage` jako przycisk; `true` po stuknięciu |
| `Gui.Obok()` | następna rzecz w tym samym wierszu |
| `Gui.Linia()` | pozioma kreska |

Dwie rzeczy o tej samej nazwie w jednym oknie trzeba odróżnić końcówką `##`: `Gui.Przycisk("Usuń##1")` i
`Gui.Przycisk("Usuń##2")` wyglądają tak samo, ale są dwoma przyciskami.

## Dotyk: okno czy gra?

Stuknięcie, które zaczęło się na oknie `Gui`, nie trafia do gry: `Input.Touching()` i `Input.Touched()` go nie widzą.
Możesz to też sprawdzić sam – `Gui.ZajmujeDotyk()` (wolno wołać także w `Update()`) daje `true`, gdy palec jest na oknie.

## Przykład

Projekt `Okienka` (w przykładach) to małe malowanie: pasek z kolorem, pędzlem, siatką i tytułem, szuflada ze
stemplami, a stuknięcie w obraz maluje.

Bez ekranu (testy na PC, tekstowe menu Switcha) `Gui` nic nie robi: okna i przyciski dają `false`,
a suwaki, pola i listy oddają wartość, którą dostały.
