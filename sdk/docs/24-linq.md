# LINQ: Where, Select, OrderBy

LINQ to zestaw metod, które pracują na **każdej** kolekcji: liście, tablicy, napisie i iteratorze (zob. rozdział 23,
`IEnumerable<T>`). Zamiast pisać pętlę, mówisz, co chcesz dostać:

```cs
using System.Linq;

class Program
{
    static void Main()
    {
        List<int> liczby = new List<int> { 5, 3, 8, 1, 9, 2 };

        List<int> duze = liczby.Where(x => x > 4).ToList();
        Console.WriteLine(string.Join(", ", duze));

        Console.WriteLine(string.Join(", ", liczby.OrderBy(x => x)));
        Console.WriteLine(string.Join(", ", liczby.Select(x => x * 10)));
        Console.WriteLine(liczby.Sum() + " " + liczby.Max() + " " + liczby.Count(x => x % 2 == 0));
    }
}
```

```wynik
5, 8, 9
1, 2, 3, 5, 8, 9
50, 30, 80, 10, 90, 20
28 9 2
```

- `Where(x => warunek)` – tylko te elementy, dla których warunek jest prawdą.
- `Select(x => nowa wartość)` – każdy element zamieniony na coś innego.
- `OrderBy(x => klucz)` / `OrderByDescending` – posortowane rosnąco / malejąco według klucza.
- `ToList()` / `ToArray()` – wynik jako nowa lista / tablica.

## Na obiektach

Najwięcej daje LINQ na listach obiektów: klucz sortowania, warunek i wynik to dowolne pole.

```cs
using System.Linq;

class Gracz
{
    public string Imie; public int Punkty;
    public Gracz(string i, int p) { Imie = i; Punkty = p; }
}

class Program
{
    static void Main()
    {
        var gracze = new List<Gracz> { new Gracz("Ala", 30), new Gracz("Ola", 50), new Gracz("Ela", 10) };

        foreach (Gracz g in gracze.OrderByDescending(g => g.Punkty))
            Console.WriteLine(g.Imie + " " + g.Punkty);

        Console.WriteLine("Razem: " + gracze.Sum(g => g.Punkty));
        Console.WriteLine("Najlepszy: " + gracze.MaxBy(g => g.Punkty).Imie);
        Console.WriteLine("Ktoś ponad 40? " + gracze.Any(g => g.Punkty > 40));
        Gracz brak = gracze.FirstOrDefault(g => g.Punkty > 100);
        Console.WriteLine(brak == null ? "nikt ponad 100" : brak.Imie);
    }
}
```

```wynik
Ola 50
Ala 30
Ela 10
Razem: 90
Najlepszy: Ola
Ktoś ponad 40? True
nikt ponad 100
```

## Lista metod

- Wybór: `Where`, `Select`, `SelectMany`, `Take(n)`, `Skip(n)`, `TakeWhile`, `SkipWhile`, `Distinct`, `Reverse`,
  `Concat`, `Append`, `Prepend`, `OrderBy`, `OrderByDescending`.
- Jeden element: `First`, `FirstOrDefault`, `Last`, `LastOrDefault`, `Single`, `ElementAt(i)` (z warunkiem albo bez).
  `First` bez pasującego elementu rzuca `InvalidOperationException`; `FirstOrDefault` daje wtedy `default` (0, `null`).
- Pytania i liczenie: `Any`, `All`, `Contains`, `Count`, `Sum`, `Min`, `Max`, `Average`, `MinBy`, `MaxBy`, `Aggregate`.
- Tworzenie: `Enumerable.Range(od, ile)`, `Enumerable.Repeat(x, ile)`, `Enumerable.Empty<T>()`.
- Wynik: `ToList`, `ToArray`, `ToDictionary(x => klucz)`.

`Where`, `Select`, `OrderBy` i inne z pierwszej grupy są **leniwe**: nic nie liczą, dopóki `foreach` (albo `ToList`,
`Count`, `Sum`...) nie poprosi o elementy. Dlatego `Enumerable.Range(1, 1000000).Where(x => x % 7 == 0).Take(3)`
sprawdza tylko pierwsze 21 liczb.

## Własne metody rozszerzające

`liczby.Where(...)` to **metoda rozszerzająca**: zwykła metoda statyczna, której pierwszy parametr ma przed sobą `this`.
Taką metodę możesz napisać sam – w klasie `static`:

```cs
static class Rozszerzenia
{
    public static int Kwadrat(this int x) => x * x;
    public static string Krzycz(this string s) => s.ToUpper() + "!";
}

class Program
{
    static void Main()
    {
        Console.WriteLine(7.Kwadrat() + " " + "hej".Krzycz());
    }
}
```

```wynik
49 HEJ!
```

> **Dla zaawansowanych:** metoda, którą typ ma sam (np. `List.Reverse()` albo `List.Contains`), wygrywa
> z rozszerzeniem o tej samej nazwie – jak w C#. Na razie nie ma zapytań w stylu `from x in lista where ... select ...`,
> `GroupBy`, `Join` ani `ThenBy`. `Average` daje `float` (w C# `double`; zmieni się, gdy dojdzie prawdziwy `double`).
