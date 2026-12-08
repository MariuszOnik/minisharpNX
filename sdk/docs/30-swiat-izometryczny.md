# Świat izometryczny

Gra izometryczna pokazuje świat z ukosa: kafelki podłogi są rombami, a budynki i postacie stoją na nich jak klocki.
Najtrudniejsze jest to, **co narysować najpierw**: postać za budynkiem ma się schować, przed budynkiem – zasłonić go.
Robi to za Ciebie moduł `Iso`. Włączasz go zdaniem `using Iso;`.

## Pierwszy świat

```text
using Iso;

class Program
{
    static IsoWorld swiat = new IsoWorld();
    static IsoObject ludzik;

    static void Main()
    {
        swiat.CameraX = Gfx.Width() / 2;
        swiat.CameraY = Gfx.Height() / 2;
        for (int x = 0; x < 8; x++)
            for (int y = 0; y < 8; y++)
                swiat.Add(x, y, 0, 1, 1, 0, false, 0x3F8A46);     // kafelek trawy: wysokość 0
        swiat.Add(3, 3, 0, 2, 1, 2, false, 0xC0583A);             // dom 2 x 1, wysoki na 2
        ludzik = swiat.Add(1, 1, 0, 0.5f, 0.5f, 1, true, 0xFFE040);   // true = będzie się ruszał
    }

    static void Update()
    {
        if (Input.Held(Btn.Right)) ludzik.MoveBy(0.05f, 0, 0);
        if (Input.Held(Btn.Up)) ludzik.MoveBy(0, 0.05f, 0);
    }

    static void Draw()
    {
        Gfx.Clear(Color.Black);
        swiat.DrawAll();          // posortuj i narysuj klocki, od najdalszego
    }
}
```

`Add(x, y, z, szerX, szerY, wysokość, ruchomy, kolor)` stawia klocek: `x`, `y` to miejsce na podłodze w kafelkach,
`z` – wysokość nad podłogą. Zwraca `IsoObject`, który potem przesuwasz: `MoveTo(x, y, z)` albo `MoveBy(dx, dy, dz)`.
Obiekty, które się ruszają, dodaj z `true` – nieruchome są sortowane raz, więc świat z tysiącem kafelków dalej działa płynnie.

## Rysowanie po swojemu

`DrawAll()` rysuje kolorowe klocki. Gdy chcesz obrazków, weź posortowaną listę i rysuj sam:

```text
foreach (IsoObject o in swiat.Sort())       // od najdalszego do najbliższego
{
    Vector2 p = swiat.ToScreen(o.X, o.Y, o.Z);  // gdzie ten punkt jest na ekranie
    Gfx.Image(obrazek, p.x - 16, p.y - 32);
}
```

`o.Tag` to Twoje pole na cokolwiek (np. obrazek albo obiekt postaci), `o.Color` – kolor klocka.

Kafelki z gotowych paczek (np. darmowe Kenney: kafelek 132 × 66 px na wierzchu) pasują do świata
`new IsoWorld(66, 0.5f, 45, wysokośćPiętra)`: wtedy jeden kafelek świata to dokładnie jeden obrazek. Bliższy
(dolny) róg kafelka `x, y` to `swiat.ToScreen(x, y, 0)` – od niego liczysz, gdzie położyć obrazek, a przy
`swiat.Zoom` mnożysz przesunięcia przez zoom i podajesz go jako skalę (`Gfx.ImagePart(..., x, y, swiat.Zoom)`).
Wiele obrazków w jednym pliku (arkusz) i budynki składane z pięter pokazuje przykład `IsoMiastoGrafika`.
Jak dopasować pudełka do obrazków (żeby nic nie migało) i zapisać je w pliku `iso.json` – zob. rozdział 32.

## Kamera i dotyk

- `swiat.CameraX`, `swiat.CameraY` – gdzie na ekranie jest punkt (0, 0, 0) świata; zmieniaj je, żeby kamera szła za graczem.
- `swiat.Zoom` – powiększenie (1 = normalnie).
- `swiat.FromScreen(x, y)` – punkt podłogi pod miejscem ekranu, np. pod palcem: `Mathf.Floor` z `x` i `y` daje kafelek.
- `new IsoWorld(32, 0.5f, 45, 32)` – wielkość kafelka, spłaszczenie (0.5 = klasyczne 2:1), kąt i wysokość jednego
  piętra w pikselach. `new IsoWorld()` to właśnie te wartości.

Klocki nie mogą na siebie nachodzić: dwa obiekty w tym samym miejscu nie wiedzą, który jest z przodu. Pełny przykład
z miastem i chodzącymi ludźmi: `IsoMiasto` w przykładach (kolorowe klocki), to samo z obrazkami i jeżdżącymi autami:
`IsoMiastoGrafika`.

> **Dla zaawansowanych:** `swiat.Sort()` sortuje tylko to, co widać na ekranie, a `swiat.Pairs` mówi, ile par
> obiektów porównano w ostatnim sortowaniu – dobry licznik, gdy gra zwalnia. Sortowanie to algorytm z Isometric 2.5D
> Toolset (Matvey Cherevko, licencja MIT).
