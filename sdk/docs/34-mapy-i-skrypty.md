# Mapy z pliku i skrypty obiektów (IsoMapa)

Biblioteka `IsoMapa` wczytuje gotową mapę izometryczną z pliku i rysuje ją w dobrej kolejności. Obiekty na mapie mogą
mieć **skrypt**, czyli własną klasę z zachowaniem: drzwi otwierają się po stuknięciu, auto jeździ, lampa miga.
Włączasz ją zdaniem `using IsoMapa;`. Leży w folderze `lib/IsoMapa` obok Twoich projektów (Studio wgrywa ją samo).

## Dwa pliki

- `iso.json` – **katalog sprajtów**: obrazki, kotwice i pudełka (rozdział 32, ekran Sprajty iso).
- `mapa.json` – **mapa**: który sprajt stoi gdzie i jaki ma skrypt.

```text
{ "Katalog": "iso.json",
  "Obiekty": [
    { "Obraz": "miasto.png", "Komorka": 5, "X": 0, "Y": 0, "Z": 0 },
    { "Obraz": "miasto.png", "Komorka": 7, "X": 1, "Y": 1, "Z": 0, "Skrypt": "Dom",
      "Wlasciwosci": { "nazwa": "Ratusz" } } ] }
```

`X, Y, Z` to punkt, w którym stoi kotwica sprajta (dla kafelka podłogi – jego róg). `Wlasciwosci` to Twoje teksty
dla skryptu, np. dokąd prowadzą drzwi.

## Gra z mapą

```text
using IsoMapa;

class Program
{
    static Mapa mapa;
    static void Main()   { mapa = Mapa.Wczytaj("mapa.json", Skrypty.Nowy); }
    static void Update() { mapa.Update(); }
    static void Draw()   { Gfx.Clear(Color.Black); mapa.Rysuj(); }
}
```

`mapa.Update()` woła skrypty, a stuknięcie w obiekt ze skryptem (nie w okno `Gui`) woła jego `Dotkniety()`.
Kamerę i zoom masz w `mapa.Swiat` (to zwykły `IsoWorld` z rozdziału 30): `mapa.Swiat.CameraX`,
`mapa.Zoom(z, x, y)` przybliża wokół punktu ekranu.

## Skrypt

Skrypt to klasa pochodna `IsoObiekt`. Nadpisujesz tylko to, czego potrzebujesz:

```text
class Dom : IsoObiekt
{
    public override void Start() { }                    // raz, przed pierwszym Update
    public override void Update() { }                   // 60 razy na sekundę
    public override void Dotkniety() { ZmienSprajt(Sprajt.Komorka + 1); }
}
```

W skrypcie masz: `X, Y, Z`, `Przesun(x, y, z)`, `PrzesunO(dx, dy, dz)`, `ZmienSprajt(komorka)` (inny sprajt z tego
samego obrazka, pudełko idzie za nim), `Wlasciwosc("klucz", "domyślnie")`, `Widoczny`, `Mapa` (cała mapa).

Mapa zna skrypty tylko po nazwie, więc gra daje jej funkcję, która z nazwy robi obiekt – zwykły `switch`:

```text
class Skrypty
{
    public static IsoObiekt Nowy(string nazwa)
    {
        switch (nazwa)
        {
            case "Dom": return new Dom();
            default: return null;           // nieznana nazwa: zwykły obiekt bez zachowania
        }
    }
}
```

## Budowanie i zapis mapy w kodzie

```text
Mapa m = Mapa.Nowa("iso.json");
m.Dodaj("miasto.png", 5, 0, 0, 0);                  // obraz, komórka, x, y, z
IsoObiekt d = m.Dodaj("miasto.png", 7, 1, 1, 0, "Dom");
d.Wlasciwosci["nazwa"] = "Ratusz";
m.Zapisz("mapa.json");
```

`m.Usun(obiekt)` zdejmuje obiekt z mapy, `m.Pole(x, y)` daje pole siatki pod punktem ekranu (do wstawiania z
przyciąganiem), `m.Pod(x, y)` – obiekt, którego obrazek jest pod tym punktem.

## Przykłady

- `MiastoSkrypty` – dzielnica z domami (stuknięcie zmienia wygląd) i jeżdżącymi autami; pierwsze uruchomienie
  buduje mapę w kodzie i zapisuje `mapa.json`.
- `MapaFT` – import mapy z Fallout Tactics (17 tysięcy kafli) do `iso.json` i `mapa.json`.
