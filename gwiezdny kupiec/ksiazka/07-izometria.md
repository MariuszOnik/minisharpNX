# Rozdział 7. Plansza w rzucie izometrycznym

Prawdziwa plansza leży na stole i patrzymy na nią z ukosa. Rzut izometryczny daje to samo wrażenie:
siatka obrócona o 45° i spłaszczona o połowę.

![Plansza](obrazy/plansza.jpg)

## Jedna para wzorów

Każdy układ ma w danych pozycję na **siatce** (`Gx`, `Gy` od 0 do 10). Na ekran zamieniamy ją tak:

```csharp
public const float KafelW = 152, KafelH = 76;    // romb jednego pola: 2:1
public static float EkranX(float gx, float gy) { return SrodekX + (gx - gy) * KafelW / 2; }
public static float EkranY(float gx, float gy) { return SrodekY + (gx + gy - 10) * KafelH / 2; }
```

- Krok w prawo po siatce (`gx + 1`) to pół kafla w prawo i pół w dół ekranu.
- Krok w dół po siatce (`gy + 1`) to pół kafla w **lewo** i pół w dół.
- `-10` w `EkranY` centruje pole (5, 5) w `SrodekY`.

To wszystko. Cała „izometria” planszy to te dwie linijki. Pozycje w `swiat.json` mogą być ułamkami
(`"Gx": 5.5`): sześć planet wokół Zenitu tworzy na ekranie sześciokąt, a na siatce leżą „pomiędzy” polami.

## Romb pola

Pole układu to romb o środku w (x, y):

```csharp
Gfx.Quad(x, y - h, x + w, y, x, y + h, x - w, y, kolor);   // góra, prawo, dół, lewo
```

Półprzezroczysty romb w kolorze układu + obrys = podstawka planety. Planeta (obrazek) wisi 46 px nad
podstawką i lekko się buja (`Mathf.Sin(Time.Millis() / 700.0f + u.Indeks)` – każdy układ w innej fazie,
żeby nie bujały się jak jeden).

## Kolejność rysowania

W rzucie izometrycznym to, co jest **niżej na ekranie**, jest **bliżej** gracza i musi być narysowane
**później**. Rysujemy więc warstwami:

1. tło (mgławica),
2. siatka „stołu”,
3. szlaki,
4. pola i planety,
5. statki – posortowane po `y`,
6. dziennik, panel, przyciski, nakładki, okna.

Sortowanie statków to jedna linia:

```csharp
kolej.Sort((a, b) => (int)(PozY(a) - PozY(b)));
```

## Szlaki, które płyną

Szlak to przerywana linia z kreskami przesuwającymi się w czasie – od razu widać, że to „droga”:

```csharp
float krok = 18, przes = (Time.Millis() / 60) % krok;
for (float d = przes; d < dl; d += krok) { ... Gfx.Line(...) ... }
```

Kolor mówi o ryzyku (niebieski / pomarańczowy / czerwony), a na środku szlaku stoi żeton „!” albo „!!”.
To jest **informacja na planszy**, a nie w tabelce: gracz widzi ryzyko, zanim kliknie.

## Statek, który patrzy, dokąd leci

Statki to izometryczne rendery z darmowej paczki Kenney (4 kierunki: NE, SE, SW, NW). Kierunek wybieramy
z wektora lotu na ekranie:

```csharp
public static string Kierunek(float dx, float dy)
{
    if (dx >= 0) return dy < 0 ? "NE" : "SE";
    return dy < 0 ? "NW" : "SW";
}
```

## Spróbuj sam

1. Zmień `KafelH` na 60 (bardziej płasko) albo 100 (bardziej z góry). Co się dzieje z czytelnością?
2. Dodaj „kurz gwiezdny”: 30 punktów (`Gfx.Pixel`) dryfujących powoli po siatce. Losuj ich pozycje
   w **siatce** (`gx`, `gy`), a nie na ekranie – wtedy dryfują „po stole”.
