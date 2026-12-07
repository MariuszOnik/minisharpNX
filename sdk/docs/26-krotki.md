# Krotki: kilka wartości naraz

Czasem metoda ma oddać więcej niż jedną wartość: najmniejszą i największą liczbę, imię i wiek, pozycję `x` i `y`.
Można do tego napisać klasę albo strukturę, ale na szybko wystarczy **krotka**: kilka wartości w nawiasach,
`(1, "jeden")`. Krotka to wartość jak liczba: przypisanie robi kopię.

## Pierwsza krotka

```cs
class Program
{
    static void Main()
    {
        var para = (7, "siedem");
        Console.WriteLine(para.Item1);
        Console.WriteLine(para.Item2);
        Console.WriteLine(para);
    }
}
```

```wynik
7
siedem
(7, siedem)
```

Elementy nazywają się `Item1`, `Item2` i tak dalej. Typ tej krotki to `(int, string)`. Krotka może mieć od dwóch do
siedmiu elementów.

## Nazwane elementy

`Item1` niewiele mówi. Elementom można nadać nazwy w typie albo w samej krotce:

```cs
class Program
{
    static void Main()
    {
        (int x, int y) punkt = (3, 4);
        Console.WriteLine(punkt.x * punkt.x + punkt.y * punkt.y);

        var okno = (szer: 640, wys: 480);
        Console.WriteLine($"{okno.szer} na {okno.wys}");

        punkt.x = 10;
        Console.WriteLine(punkt);
    }
}
```

```wynik
25
640 na 480
(10, 4)
```

Nazwy są tylko dla Ciebie: `punkt.x` to dalej `punkt.Item1`, a dwie krotki o tych samych typach elementów można
przypisywać jedna do drugiej, nawet gdy ich elementy nazywają się inaczej.

## Metoda, która oddaje dwie wartości

```cs
class Program
{
    static (int min, int max) Zakres(int[] liczby)
    {
        int min = liczby[0], max = liczby[0];
        foreach (int n in liczby)
        {
            if (n < min) min = n;
            if (n > max) max = n;
        }
        return (min, max);
    }

    static void Main()
    {
        var z = Zakres(new int[] { 4, -2, 9, 0 });
        Console.WriteLine($"od {z.min} do {z.max}");
    }
}
```

```wynik
od -2 do 9
```

## Rozkładanie krotki na zmienne

Krotkę można od razu rozłożyć na osobne zmienne. `var (a, b) = ...` tworzy nowe zmienne, `(a, b) = ...` wpisuje do
tych, które już są. Dzięki temu zamiana dwóch zmiennych miejscami to jedna linia:

```cs
class Program
{
    static (string, int) Gracz() => ("Ala", 120);

    static void Main()
    {
        var (imie, punkty) = Gracz();
        Console.WriteLine(imie + " ma " + punkty + " punktów");

        int a = 1, b = 2;
        (a, b) = (b, a);
        Console.WriteLine(a + " " + b);

        (_, int tylkoPunkty) = Gracz();
        Console.WriteLine(tylkoPunkty);
    }
}
```

```wynik
Ala ma 120 punktów
2 1
120
```

Podkreślenie `_` znaczy „tego elementu nie chcę”.

## Krotki w listach i w foreach

```cs
using System.Collections.Generic;

class Program
{
    static void Main()
    {
        var wyniki = new List<(string imie, int punkty)>();
        wyniki.Add(("Ola", 30));
        wyniki.Add(("Kuba", 45));

        foreach (var (imie, punkty) in wyniki)
            Console.WriteLine(imie + ": " + punkty);

        Console.WriteLine(wyniki[1].imie);
        Console.WriteLine(("Ola", 30) == wyniki[0]);
    }
}
```

```wynik
Ola: 30
Kuba: 45
Kuba
True
```

`==` porównuje krotki element po elemencie.

> **Dla zaawansowanych:** krotka w `var t = (a, b);` dostaje nazwy elementów od zmiennych (`t.a`, `t.b`), jak w C#.
> Krotka może być kluczem w `Dictionary`, elementem tablicy (`new (int, int)[10]`) i wynikiem lambdy
> (`Select(x => (x, x * x))`); `Equals` i `GetHashCode` porównują element po elemencie. Nie ma jeszcze wzorców
> krotek w `switch` (`(1, 2) => ...`) i metod `Deconstruct` we własnych klasach.
