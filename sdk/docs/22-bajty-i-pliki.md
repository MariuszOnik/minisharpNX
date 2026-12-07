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
- `File.Exists`, `File.Delete`; foldery: `Directory.Exists`, `Directory.CreateDirectory("zapisy/slot1")`,
  `Directory.Delete` (tylko pusty folder).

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
