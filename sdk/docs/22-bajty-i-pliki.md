# Bajty i pliki

Każdy plik na karcie – obrazek, zapis gry, mapa poziomu – to po prostu ciąg **bajtów**. Bajt to mała liczba
od 0 do 255. W tym rozdziale nauczysz się trzymać bajty w programie, a potem czytać i zapisywać pliki.

## Typ byte

```cs
class Program
{
    static void Main()
    {
        byte zycie = 250;
        Console.WriteLine(zycie);

        int suma = zycie + 10;          // byte + liczba daje int
        Console.WriteLine(suma);

        zycie += 10;                    // a tu wynik musi zmieścić się w bajcie: 260 -> 4
        Console.WriteLine(zycie);

        byte maly = (byte)300;          // rzutowanie zostawia ostatnie 8 bitów
        Console.WriteLine(maly);
        Console.WriteLine(byte.MaxValue);
    }
}
```

```wynik
250
260
4
44
255
```

- `byte` mieści liczby od 0 do 255. Liczbę z tego zakresu możesz wpisać od razu: `byte b = 200;`.
- Rachunki na bajtach (`a + b`, `a * 2`) dają `int`, tak jak w C#. Żeby z powrotem zrobić bajt, napisz `(byte)`.
- `b += 10`, `b++` i `(byte)x` „zawijają się”: po 255 jest znowu 0 (zostaje reszta z dzielenia przez 256).
- `byte.Parse("42")` zamienia tekst na bajt; za duża liczba rzuca `OverflowException`.

## Tablica bajtów

`byte[]` to tablica bajtów. Zajmuje w pamięci tylko jeden bajt na element, więc może być duża – na cały plik.

```cs
class Program
{
    static int Suma(byte[] dane)
    {
        int s = 0;
        foreach (byte b in dane) s += b;
        return s;
    }

    static void Main()
    {
        byte[] naglowek = { 77, 83, 1, 0 };
        Console.WriteLine($"{(char)naglowek[0]}{(char)naglowek[1]} wersja {naglowek[2]}");

        byte[] bufor = new byte[1000];
        for (int i = 0; i < bufor.Length; i++) bufor[i] = (byte)i;
        Console.WriteLine(bufor[999]);
        Console.WriteLine(Suma(naglowek));
    }
}
```

```wynik
MS wersja 1
231
161
```

`(char)naglowek[0]` zamienia bajt 77 na literę `M` – tak zapisane są nazwy formatów na początku wielu plików.

## Zapis i odczyt całego pliku

Klasa `File` czyta i zapisuje plik za jednym razem. Nazwa pliku bez folderu oznacza plik obok programu (w projekcie:
w jego folderze); na Switchu to folder na karcie, `sdmc:/minisharpnx/...`.

```cs
using System.IO;

class Program
{
    static void Main()
    {
        File.WriteAllText("zapis.txt", "poziom 3\nzłoto 120\n");
        string[] linie = File.ReadAllLines("zapis.txt");
        Console.WriteLine(linie.Length + " linie, pierwsza: " + linie[0]);

        byte[] dane = { 7, 0, 255 };
        File.WriteAllBytes("dane.bin", dane);
        byte[] wczytane = File.ReadAllBytes("dane.bin");
        Console.WriteLine($"{wczytane.Length} bajty, ostatni {wczytane[2]}");

        Console.WriteLine(File.Exists("dane.bin"));
        File.Delete("dane.bin");
        File.Delete("zapis.txt");
        Console.WriteLine(File.Exists("dane.bin"));
    }
}
```

```wynik
2 linie, pierwsza: poziom 3
3 bajty, ostatni 255
True
False
```

- `File.ReadAllText` / `File.WriteAllText` – cały tekst; `File.AppendAllText` dopisuje na końcu.
- `File.ReadAllLines` / `File.WriteAllLines` – tablica linii (`string[]`).
- `File.ReadAllBytes` / `File.WriteAllBytes` – bajty (`byte[]`), np. obrazek albo plik z innej gry.
- `File.Exists`, `File.Delete`, `File.Copy(skąd, dokąd)` (z `true` na końcu nadpisuje), `File.Move`.

## Foldery i ścieżki

`Path` składa i rozbiera ścieżki – to tylko praca na tekście, niczego nie czyta z karty. `Directory` tworzy foldery
i wypisuje, co w nich jest.

```cs
using System.IO;

class Program
{
    static void Main()
    {
        string plik = Path.Combine("zapisy", "slot1", "gra.sav");
        Console.WriteLine(plik);
        Console.WriteLine(Path.GetFileName(plik));
        Console.WriteLine(Path.GetFileNameWithoutExtension(plik) + " | " + Path.GetExtension(plik));
        Console.WriteLine(Path.GetDirectoryName(plik));
        Console.WriteLine(Path.ChangeExtension(plik, ".bak"));

        Directory.CreateDirectory("zapisy/slot1");
        Directory.CreateDirectory("zapisy/slot2");
        File.WriteAllText(plik, "poziom 3");
        File.WriteAllText("zapisy/slot2/gra.sav", "poziom 7");
        foreach (string f in Directory.GetFiles("zapisy", "*.sav", SearchOption.AllDirectories))
            Console.WriteLine(f + ": " + File.ReadAllText(f));
        Console.WriteLine(Directory.GetDirectories("zapisy").Length + " foldery");
        Directory.Delete("zapisy", true);
    }
}
```

```wynik
zapisy/slot1/gra.sav
gra.sav
gra | .sav
zapisy/slot1
zapisy/slot1/gra.bak
zapisy/slot1/gra.sav: poziom 3
zapisy/slot2/gra.sav: poziom 7
2 foldery
```

- `Path.Combine(a, b, ...)` – łączy części znakiem `/`; część zaczynająca się od `/` (albo `sdmc:/`) zaczyna od nowa.
  `Path.Join` tylko skleja.
- `Path.GetFileName`, `GetFileNameWithoutExtension`, `GetExtension` (z kropką, `".sav"`), `GetDirectoryName`,
  `ChangeExtension`, `HasExtension`, `IsPathRooted`. Czytają oba ukośniki (`/` i `\`), piszą `/`
  (`Path.DirectorySeparatorChar` to `'/'`, jak na Switchu i w Linuksie; C# na Windows pisze `\`).
- `Directory.GetFiles(folder)` / `GetDirectories(folder)` – tablica ścieżek (`"zapisy/slot1"`), posortowana po nazwie.
  Drugi argument to wzór: `*` = dowolne znaki, `?` = jeden znak (`"*.png"`, `"poziom?.txt"`); wielkość liter bez
  znaczenia. `SearchOption.AllDirectories` szuka też w podfolderach. `EnumerateFiles` / `EnumerateDirectories` – to samo.
- `Directory.Exists`, `Directory.CreateDirectory("zapisy/slot1")` (tworzy też brakujące foldery po drodze),
  `Directory.Delete(folder)` (tylko pusty) albo `Directory.Delete(folder, true)` (z całą zawartością – ostrożnie!),
  `Directory.Move`.

## Gdy pliku nie ma

Plik może zniknąć albo mieć inną nazwę. Wtedy `File.Read...` rzuca wyjątek, który łatwo złapać (zob. rozdział 21):

```cs
using System.IO;

class Program
{
    static void Main()
    {
        int rekord = 0;
        try
        {
            rekord = int.Parse(File.ReadAllText("rekord.txt"));
        }
        catch (FileNotFoundException)
        {
            Console.WriteLine("brak rekordu, zaczynamy od zera");
        }
        Console.WriteLine("rekord: " + rekord);
    }
}
```

```wynik
brak rekordu, zaczynamy od zera
rekord: 0
```

- `FileNotFoundException` – nie ma takiego pliku,
- `DirectoryNotFoundException` – nie ma folderu z jego ścieżki,
- `IOException` – oba powyższe i inne kłopoty z plikiem (np. pełna karta).

## Strumienie: czytanie po kawałku

Plik z innej gry (np. sprajty, mapa) ma zwykle **nagłówek** – kilka liczb na początku – a dalej dane. Zamiast liczyć
bajty w tablicy, lepiej czytać go **strumieniem**: `BinaryReader` sam pamięta, gdzie skończył, i składa bajty w liczby
(jak w C#: najpierw młodszy bajt, *little-endian*). `BinaryWriter` robi to samo przy zapisie.

```cs
using System.IO;

class Program
{
    static void Main()
    {
        using (var w = new BinaryWriter(File.Create("mapa.bin")))
        {
            w.Write(3);           // int: 4 bajty
            w.Write((short)-2);   // short: 2 bajty
            w.Write(1.5f);        // float: 4 bajty
            w.Write((byte)200);   // byte: 1 bajt
        }

        using (var r = new BinaryReader(File.OpenRead("mapa.bin")))
        {
            Console.WriteLine("długość: " + r.BaseStream.Length);
            int poziom = r.ReadInt32();
            short dx = r.ReadInt16();
            float skala = r.ReadSingle();
            byte kolor = r.ReadByte();
            Console.WriteLine($"{poziom} {dx} {skala} {kolor}");
            try
            {
                r.ReadInt32();
            }
            catch (EndOfStreamException)
            {
                Console.WriteLine("koniec pliku");
            }
        }
        File.Delete("mapa.bin");
    }
}
```

```wynik
długość: 11
3 -2 1.5 200
koniec pliku
```

- `File.OpenRead`, `File.Create`, `new FileStream(nazwa, FileMode.Open)` – plik jako strumień; `MemoryStream` – strumień
  w pamięci (`new MemoryStream(bajty)` czyta tablicę, `ToArray()` zwraca to, co zapisano).
- Strumień ma `Position` (gdzie jesteśmy), `Length`, `Seek(przesunięcie, SeekOrigin.Begin)` – skok, np. do klatki,
  której adres był w nagłówku.
- `BinaryReader`: `ReadByte ReadBytes(n) ReadInt16 ReadUInt16 ReadInt32 ReadSingle ReadBoolean`; za końcem pliku
  `EndOfStreamException`.
- Tekst po linii: `StreamReader` (`ReadLine()` daje `null` na końcu) i `StreamWriter` (`WriteLine`).

## using – zamknij plik, gdy skończysz

Otwarty plik trzeba zamknąć (`Dispose()`), inaczej zapis może nie trafić na kartę. Instrukcja `using` robi to sama –
także gdy w środku padnie wyjątek albo `return`. Działa z każdą klasą, która implementuje `IDisposable`:

```cs
class Zasob : IDisposable
{
    public void Dispose() { Console.WriteLine("zwolniony"); }
}

class Program
{
    static void Main()
    {
        using (var z = new Zasob())
        {
            Console.WriteLine("pracuję");
        }
        using var drugi = new Zasob();      // zwolniony na końcu metody
        Console.WriteLine("koniec Main");
    }
}
```

```wynik
pracuję
zwolniony
koniec Main
zwolniony
```

## Spakowane dane: GZipStream i ZLibStream

Wiele formatów trzyma dane spakowane (jak w pliku `.zip`). Strumień pakujący owija inny strumień: przy
`CompressionMode.Decompress` czytasz z niego dane już rozpakowane, a przy `CompressionMode.Compress` to, co zapiszesz,
zostanie spakowane przy zamknięciu (`using`).

```cs
using System.IO;
using System.IO.Compression;
using System.Text;

class Program
{
    static void Main()
    {
        string tekst = "";
        for (int i = 0; i < 100; i++) tekst += "Ala ma kota. ";
        byte[] dane = Encoding.UTF8.GetBytes(tekst);

        var pamiec = new MemoryStream();
        using (var gz = new GZipStream(pamiec, CompressionMode.Compress, true))
            gz.Write(dane, 0, dane.Length);
        byte[] spakowane = pamiec.ToArray();
        Console.WriteLine($"{dane.Length} bajtów, spakowane mniejsze: {spakowane.Length < 100}");

        using (var gz = new GZipStream(new MemoryStream(spakowane), CompressionMode.Decompress))
        using (var r = new StreamReader(gz))
        {
            string z = r.ReadToEnd();
            Console.WriteLine(z == tekst);
        }
    }
}
```

```wynik
1300 bajtów, spakowane mniejsze: True
True
```

- Trzy odmiany tego samego pakowania (deflate), różnią się nagłówkiem: `GZipStream` (pliki `.gz`, zaczynają się
  bajtami `1F 8B`), `ZLibStream` (bajty `78 9C`, `78 DA`, `78 01` – tak pakuje np. Fallout Tactics sprajty) i
  `DeflateStream` (same dane, bez nagłówka).
- Trzeci argument `true` (`leaveOpen`) zostawia owinięty strumień otwarty – bez niego zamknięcie `GZipStream`
  zamyka też `MemoryStream`/plik.
- Zamiast trybu można podać poziom: `CompressionLevel.Optimal`, `Fastest`, `SmallestSize`, `NoCompression`.
- Strumień pakujący nie ma `Length`, `Position` ani `Seek` (`NotSupportedException`). Zepsute dane dają
  `InvalidDataException`.
- `BinaryReader` działa na nim jak na każdym strumieniu: `new BinaryReader(new ZLibStream(plik, CompressionMode.Decompress))`.

## Zapis obrazka: Png.Save

Obrazek to tablica bajtów: każdy piksel to 4 bajty – czerwony, zielony, niebieski i **alfa** (0 = przezroczysty,
255 = pełny), wiersz po wierszu od góry. `Png.Save` zapisuje ją jako plik PNG, który otworzysz na komputerze;
przezroczystość zostaje (w JPG i BMP by jej nie było).

```cs
using System.IO;

class Program
{
    static void Main()
    {
        int w = 64, h = 32;
        byte[] piksele = new byte[w * h * 4];
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                int i = (y * w + x) * 4;
                piksele[i] = (byte)(x * 4);          // czerwony rośnie w prawo
                piksele[i + 1] = (byte)(y * 8);      // zielony rośnie w dół
                piksele[i + 2] = 200;                // niebieski
                piksele[i + 3] = (byte)(x < 32 ? 255 : 128);   // prawa połowa półprzezroczysta
            }
        Png.Save("gradient.png", piksele, w, h);
        Console.WriteLine("zapisano: " + File.Exists("gradient.png"));
    }
}
```

```wynik
zapisano: True
```

- `Png.Encode(piksele, w, h)` daje bajty pliku PNG bez zapisu – np. do `MemoryStream` albo własnego archiwum.
- Tablica musi mieć dokładnie `w * h * 4` bajtów, inaczej `ArgumentException`.
- Pełny przykład: projekt `SprajtyFT` w przykładach SDK czyta sprajty z gry Fallout Tactics (`ZLibStream`,
  `BinaryReader`, palety) i zapisuje każdą animację jako PNG.
