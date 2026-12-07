# object i Equals: wartość dowolnego typu

W C# każdy typ pochodzi od `object`: liczba, napis, lista i każda Twoja klasa. Zmienna typu `object` może więc
trzymać cokolwiek. Przydaje się, gdy w jednym miejscu mają się znaleźć różne rzeczy, a dopiero później sprawdzasz,
czym są.

## Zmienna typu object

```cs
class Program
{
    static void Main()
    {
        object rzecz = 42;
        Console.WriteLine(rzecz);
        rzecz = "tekst";
        Console.WriteLine(rzecz);

        object[] rozne = { 7, "siedem", 7.5, true };
        foreach (object r in rozne)
            Console.WriteLine(r);
    }
}
```

```wynik
42
tekst
7
siedem
7.5
True
```

`Console.WriteLine` wypisuje to, co jest w środku – dla obiektu Twojej klasy woła jego `ToString()`.

## Co jest w środku? is, as i rzutowanie

Z `object` nie da się od razu liczyć ani wołać metod napisu: najpierw trzeba sprawdzić, co tam jest. Najwygodniej
wzorcem `is` (zob. rozdział 25) – sprawdza typ i od razu daje zmienną:

```cs
class Program
{
    static string Opisz(object o)
    {
        if (o is int n) return "liczba " + (n * 2) + " po podwojeniu";
        if (o is string s) return "napis z " + s.Length + " literami";
        return "coś innego";
    }

    static void Main()
    {
        Console.WriteLine(Opisz(21));
        Console.WriteLine(Opisz("kot"));
        Console.WriteLine(Opisz(1.5));

        object x = "pies";
        string imie = (string)x;
        Console.WriteLine(imie.ToUpper());
        Console.WriteLine(x as string);
        Console.WriteLine((x as Program) == null);
    }
}
```

```wynik
liczba 42 po podwojeniu
napis z 3 literami
coś innego
PIES
pies
True
```

- `(string)x` – rzutowanie: gdy w środku nie ma napisu, program rzuca `InvalidCastException`.
- `x as string` – napis albo `null`, bez wyjątku (tylko dla typów, które mogą być `null`).
- `switch` też działa: `case int n:`, `case string s:`, `case null:`.

Liczba wyjęta z `object` musi mieć dokładnie ten typ, który do niego włożono: `(double)o`, gdy w `o` jest `int`, to
`InvalidCastException`, tak jak w C#.

## Equals: kiedy dwa obiekty są „takie same”

`==` na obiektach klasy pyta, czy to **ten sam** obiekt. Dwa różne obiekty z tymi samymi polami nie są tym samym.
Gdy chcesz porównywać po zawartości, napisz w klasie `Equals` – i od razu `GetHashCode`, żeby obiekt mógł być
kluczem w `Dictionary`:

```cs
using System.Collections.Generic;

class Punkt
{
    public int X, Y;
    public Punkt(int x, int y) { X = x; Y = y; }

    public override bool Equals(object obj)
    {
        return obj is Punkt p && p.X == X && p.Y == Y;
    }

    public override int GetHashCode() { return X * 31 + Y; }
}

class Program
{
    static void Main()
    {
        var a = new Punkt(1, 2);
        var b = new Punkt(1, 2);
        Console.WriteLine(a == b);
        Console.WriteLine(a.Equals(b));

        var odwiedzone = new List<Punkt> { new Punkt(5, 5), new Punkt(1, 2) };
        Console.WriteLine(odwiedzone.Contains(b));

        var nazwy = new Dictionary<Punkt, string>();
        nazwy[new Punkt(0, 0)] = "start";
        Console.WriteLine(nazwy[new Punkt(0, 0)]);
    }
}
```

```wynik
False
True
True
start
```

`List.Contains`, `IndexOf`, `Remove` i klucze `Dictionary` korzystają z Twojego `Equals` i `GetHashCode`.
Dwa obiekty równe według `Equals` muszą mieć ten sam `GetHashCode` (odwrotnie nie trzeba).

Bez własnego `Equals` klasa porównuje się jak `==` (ten sam obiekt?), a struktura – pole po polu.

> **Dla zaawansowanych:** jest też `object.Equals(a, b)` (działa także z `null`) i `object.ReferenceEquals(a, b)`
> (zawsze „ten sam obiekt?”, nawet gdy klasa ma własne `==`). W nadpisanym `Equals` można zawołać `base.Equals(obj)`.
> Enum włożony do `object` pamięta swój typ, więc `ToString()` daje nazwę (`Zielony`, nie `1`). Nie ma `GetType()` –
> typ sprawdza się wzorcem. `byte`, `short` i `int` w `object` są nierozróżnialne (`o is int` jest prawdą dla
> włożonego `byte`). `==` na dwóch `object` z liczbami daje tu zawsze `false`; w C# też prawie zawsze (każde
> włożenie liczby to nowy obiekt), wyjątek to `object b = a; a == b`. Liczby w `object` porównuj przez `Equals`.
