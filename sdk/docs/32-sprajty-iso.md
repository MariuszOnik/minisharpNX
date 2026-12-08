# Sprajty izometryczne i ich pudełka

W rozdziale 30 świat składał się z kolorowych klocków. Z obrazkami jest jedna pułapka: **sortowanie widzi tylko
pudełka, nie obrazki**. Moduł `Iso` porównuje pudełka obiektów i z nich ustala, co narysować wcześniej. Jeśli obrazek
wystaje poza swoje pudełko, sortowanie nie wie o tej części. Wtedy kafelki migają, a auto raz jest na drodze, a raz pod nią.

Zasada jest jedna: **pudełko musi objąć cały obrazek**. Ten rozdział pokazuje, jak to ustawić narzędziem `IsoObrys`,
jak zapisać to w pliku `iso.json` i jak gra ma z tego korzystać.

## Rzut: jak świat zamienia się w ekran

`new IsoWorld(kafel, proporcja, kąt, jednostkaZ)` to nie kamera 3D, tylko przepis na przeliczenie punktu świata
na punkt ekranu (bez perspektywy, daleko jest tak samo duże jak blisko):

- `kąt` – obrót siatki podłogi; 45 daje symetryczny romb, inne wartości – romb przekrzywiony.
- `proporcja` – spłaszczenie podłogi w pionie; 0.5 to klasyczny rzut 2:1 (romb dwa razy szerszy niż wysoki).
- `kafel` – wielkość kafelka w pikselach (przy 45 stopniach to połowa szerokości rombu).
- `jednostkaZ` – ile pikseli w górę to jedna jednostka wysokości.

Te cztery liczby muszą pasować do tego, jak narysowano grafikę. Kafelki 132 px szerokie, w rzucie 2:1, z piętrem
wysokim na 36 px, to `new IsoWorld(66, 0.5f, 45, 36)`. Sprajty z plików `.spr` (zob. niżej) mają ten sam rzut,
tylko w mniejszej skali: `new IsoWorld(6, 0.5f, 45, 7)`. Grafikę w innym, przekrzywionym rzucie dopasowujesz w
`IsoObrys`: zmieniasz kąt i proporcję, aż niebieski romb położy się dokładnie na narysowanym kafelku.

## Kotwica i pudełko

Każdy sprajt ma w `iso.json` dwie rzeczy:

- **Kotwica** (`KotwicaX`, `KotwicaY`, w pikselach obrazka) – punkt obrazka, który stoi w miejscu obiektu, czyli
  w punkcie świata `(x, y, 0)`. Dla kafelka to zwykle bliższy (dolny) róg wierzchu, dla auta – jego środek.
- **Pudełko** (w kafelkach, liczone od tego punktu) – przesunięcie `DX`, `DY`, dół `Z` i rozmiary `SX`, `SY`, `SZ`.

Kilka typowych przypadków:

- **Gruba płyta kafelka** (chodnik z ziemią pod spodem): wierzch leży na wysokości 0, więc płyta idzie w dół –
  `Z` ujemne, np. `Z = -0.94`, `SZ = 0.94`. Płaskie pudełko (`SZ = 0`) to błąd, gdy obrazek ma grubość: dwa płaskie
  pudełka na tej samej wysokości nie mają między sobą żadnej kolejności i właśnie wtedy kafelki migają.
- **Kafelek z drzewem**: ta sama płyta, ale `SZ` większe o wysokość drzewa.
- **Budynek**: od dołu płyty do dachu.
- **Auto albo postać** (stoi na wierzchu kafelka, kotwica w środku): `Z = 0`, a pudełko wokół środka, np.
  `DX = DY = -0.25`, `SX = SY = 0.5`.

## Narzędzie IsoObrys

`IsoObrys` jest w przykładach. Wczytuje wszystkie obrazki `*.png` z folderu `obrazy` obok siebie (gdy go nie ma –
z przykładu `IsoMiastoGrafika`) i pokazuje każdy sprajt w powiększeniu z obrysem pudełka:

- żółte linie – pudełko, pomarańczowe przerywane – jego krawędzie z tyłu,
- niebieski romb – kafelek `(x, y)` na wysokości 0 (do ustawienia rzutu),
- czerwony krzyż – kotwica.

Obrazek może być **pojedynczym sprajtem** albo **arkuszem** (wiele sprajtów w siatce). Pola „Komórka szer.” i
„Komórka wys.” ustawiają siatkę; gdy są równe wielkości obrazka, to jeden sprajt. Nowy sprajt dostaje dane poprzedniego,
więc w arkuszu z podobnymi kafelkami ustawiasz pierwszy, a resztę tylko poprawiasz (albo kopiujesz: B kopiuj, Y wklej,
ZR + Y wkleja do końca rzędu). Przycisk A pokazuje podgląd: ten sam sprajt na 3 × 3 kafelkach, od najdalszego.
X zapisuje plik `iso.json` w folderze z obrazkami.

To samo da się zrobić palcem albo myszą w edytorze: **Menu → Sprajty iso**. Folder wybierasz z listy (foldery z
obrazkami obok programów), obrazek z listy po lewej, komórkę z miniatur (zielona kropka = ma już dane). Na obrysie
przeciągasz uchwyty: kotwicę, rozmiar w x, w y, górę i dół pudełka; puste miejsce przesuwa widok, kółko myszy
powiększa. Każda liczba ma pole z przeciąganiem, przyciski − / + i „123” do wpisania z klawiatury. „Zapisz” zapisuje
`iso.json` (przy zamknięciu ekranu dzieje się to samo, gdy coś zmieniono). `IsoObrys` zostaje jako przykład programu.

## Plik iso.json

Jeden plik opisuje rzut i wszystkie sprajty folderu (skrócony):

```text
{
  "Kafel": 66, "Proporcja": 0.5, "Kat": 45, "JednostkaZ": 36,
  "Obrazy": [
    { "Plik": "miasto.png", "KomorkaSzer": 132, "KomorkaWys": 128,
      "Sprajty": [
        { "Komorka": 0, "KotwicaX": 66, "KotwicaY": 94, "DX": 0, "DY": 0, "Z": -0.94, "SX": 1, "SY": 1, "SZ": 0.94 },
        { "Komorka": 42, "KotwicaX": 66, "KotwicaY": 61, "DX": -0.25, "DY": -0.25, "Z": 0, "SX": 0.5, "SY": 0.5, "SZ": 0.5 }
      ] }
  ]
}
```

Komórki arkusza liczy się od lewej do prawej, rząd po rzędzie, od zera. Gotowy plik dla grafiki miasta leży w
przykładzie `IsoMiastoGrafika`.

## Użycie w grze

Do gry kopiujesz trzy małe klasy (te same co w `IsoObrys`) i czytasz plik przez `JsonSerializer` (rozdział 29).
Obiekt stawiasz z pudełkiem ze sprajta, a obrazek rysujesz tak, żeby kotwica trafiła w punkt obiektu:

```cs
using Iso;

class IsoSprajt
{
    public int Komorka { get; set; }
    public float KotwicaX { get; set; }
    public float KotwicaY { get; set; }
    public float DX { get; set; }
    public float DY { get; set; }
    public float Z { get; set; }
    public float SX { get; set; }
    public float SY { get; set; }
    public float SZ { get; set; }
}

class IsoObraz
{
    public string Plik { get; set; }
    public int KomorkaSzer { get; set; }
    public int KomorkaWys { get; set; }
    public List<IsoSprajt> Sprajty { get; set; }
}

class IsoMeta
{
    public float Kafel { get; set; }
    public float Proporcja { get; set; }
    public float Kat { get; set; }
    public float JednostkaZ { get; set; }
    public List<IsoObraz> Obrazy { get; set; }
}

class Program
{
    static void Main()
    {
        // tak wyglada (krotki) iso.json; w grze: File.ReadAllText("iso.json")
        string json = "{ \"Kafel\": 66, \"Proporcja\": 0.5, \"Kat\": 45, \"JednostkaZ\": 36, \"Obrazy\": [ " +
            "{ \"Plik\": \"miasto.png\", \"KomorkaSzer\": 132, \"KomorkaWys\": 128, \"Sprajty\": [ " +
            "{ \"Komorka\": 42, \"KotwicaX\": 66, \"KotwicaY\": 61, \"DX\": -0.25, \"DY\": -0.25, \"Z\": 0, " +
            "\"SX\": 0.5, \"SY\": 0.5, \"SZ\": 0.5 } ] } ] }";
        IsoMeta m = JsonSerializer.Deserialize<IsoMeta>(json);
        IsoWorld swiat = new IsoWorld(m.Kafel, m.Proporcja, m.Kat, m.JednostkaZ);
        IsoSprajt auto = m.Obrazy[0].Sprajty[0];

        float x = 3.5f, y = 2.5f;                       // gdzie stoi auto (jego punkt kotwicy)
        IsoObject o = swiat.Add(x + auto.DX, y + auto.DY, auto.Z, auto.SX, auto.SY, auto.SZ, true);
        Console.WriteLine("pudelko: od (" + o.X + ", " + o.Y + ", " + o.Z + "), rozmiar " + o.SizeX + " x " + o.SizeY + " x " + o.SizeZ);

        Vector2 p = swiat.ToScreen(x, y, 0);            // punkt kotwicy na ekranie
        Console.WriteLine("lewy gorny rog obrazka: " + Mathf.Round(p.x - auto.KotwicaX) + ", " + Mathf.Round(p.y - auto.KotwicaY));
    }
}
```

```wynik
pudelko: od (3.25, 2.25, 0), rozmiar 0.5 x 0.5 x 0.5
lewy gorny rog obrazka: 0, -259
```

W prawdziwej grze rysujesz w `Draw()` w kolejności z `swiat.Sort()`. Punkt obiektu to `o.X - DX`, `o.Y - DY`
(pudełko jest przesunięte o `DX`, `DY`), a przy `swiat.Zoom` kotwicę mnożysz przez zoom:

```text
Vector2 p = swiat.ToScreen(o.X - s.DX, o.Y - s.DY, 0);
int kol = Gfx.ImageWidth(arkusz) / obraz.KomorkaSzer;
Gfx.ImagePart(arkusz, (s.Komorka % kol) * obraz.KomorkaSzer, (s.Komorka / kol) * obraz.KomorkaWys,
              obraz.KomorkaSzer, obraz.KomorkaWys,
              p.x - s.KotwicaX * swiat.Zoom, p.y - s.KotwicaY * swiat.Zoom, swiat.Zoom);
```

## Sprajty z plików .spr

Format `.spr` (przykład `SprajtyFT`) ma pudełko zapisane w samym pliku: rozmiar obiektu i przesunięcie obrazka.
Nie trzeba go ustawiać ręcznie, tylko przeliczyć na nasze osie. `SprajtyFT` zamienia każdy plik `*.spr` ze swojego
folderu na obrazki PNG (arkusz: kolumna = klatka, wiersz = kierunek) i zapisuje jeden `iso.json` z pudełkami i
kotwicami z plików. Kotwica to przesunięcie z pliku minus róg prostokąta klatki, liczone względem komórki arkusza.
Folder z tymi obrazkami i `iso.json` otwórz w **Menu → Sprajty iso** (albo skopiuj do `obrazy` narzędzia `IsoObrys`),
żeby obejrzeć obrys albo go poprawić.

> **Dla zaawansowanych:** w `.spr` oś x świata idzie na ekranie w prawo w dół, oś z – w lewo w dół, a y w górę
> (6 px w bok, 3 px w dół i 7 px w górę na jednostkę). W `IsoWorld` x i y rosną „w głąb” ekranu, więc
> `x = -z`, `y = -x`, `z = y`. Dlatego pudełko z pliku leży od punktu obiektu w stronę ujemnych `DX`, `DY`.

## Zasady w skrócie

- Pudełko obejmuje cały obrazek – razem z grubością płyty, drzewem, dachem.
- Pudełka obiektów nie powinny w siebie wchodzić (dwa obiekty w tym samym miejscu nie wiedzą, który jest z przodu);
  stykać się mogą.
- To, co się rusza, dodajesz z `true`; stoi na wierzchu kafelka (`Z = 0`).
- Rzut (`Kafel`, `Proporcja`, `Kat`, `JednostkaZ`) jest jeden dla całego folderu grafik i ten sam w grze.
