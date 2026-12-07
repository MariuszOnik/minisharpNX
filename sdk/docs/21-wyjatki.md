# Wyjątki: try, catch, finally, throw

Czasem coś idzie nie tak w trakcie działania programu: gracz wpisze „abc” zamiast liczby, indeks wyjdzie poza
tablicę, ktoś podzieli przez zero. Do tej pory program wtedy się zatrzymywał z komunikatem błędu. **Wyjątki**
pozwalają taki błąd złapać i obsłużyć: pokazać komunikat, użyć wartości domyślnej, spróbować jeszcze raz.

## Pierwszy try i catch

```cs
class Program
{
    static void Main()
    {
        string[] wpisy = { "12", "abc", "7" };
        foreach (string w in wpisy)
        {
            try
            {
                int liczba = int.Parse(w);
                Console.WriteLine($"{w} -> {liczba * 2}");
            }
            catch (FormatException)
            {
                Console.WriteLine($"{w} to nie liczba");
            }
        }
        Console.WriteLine("koniec");
    }
}
```

```wynik
12 -> 24
abc to nie liczba
7 -> 14
koniec
```

- Kod, który może się nie udać, wkładasz w blok `try { ... }`.
- Gdy w nim coś „rzuci wyjątek”, reszta bloku `try` jest pomijana, a program skacze do pasującego `catch`.
- `catch (FormatException)` łapie tylko ten rodzaj błędu: `int.Parse` rzuca go, gdy tekst nie jest liczbą.
- Po `catch` program idzie dalej, jakby nic się nie stało.

## Co mówi wyjątek

Wyjątek to obiekt. Gdy po typie dopiszesz nazwę zmiennej, dostaniesz go do ręki; `e.Message` to opis błędu:

```cs
class Program
{
    static void Main()
    {
        int[] punkty = new int[3];
        try
        {
            punkty[5] = 100;
        }
        catch (IndexOutOfRangeException e)
        {
            Console.WriteLine("Błąd: " + e.Message);
        }

        int zero = 0;
        try
        {
            Console.WriteLine(10 / zero);
        }
        catch (Exception e)
        {
            Console.WriteLine(e);
        }
    }
}
```

```wynik
Błąd: index 5 is outside the array (length 3)
DivideByZeroException: division by zero
```

`catch (Exception e)` łapie **każdy** wyjątek, bo wszystkie dziedziczą po klasie `Exception`. Wypisany wyjątek
pokazuje swój rodzaj i opis. Najczęstsze rodzaje:

- `NullReferenceException` – użycie czegoś, co jest `null` (np. `napis.Length`, gdy `napis` to `null`),
- `IndexOutOfRangeException` – indeks poza tablicą,
- `ArgumentOutOfRangeException` – indeks poza listą, zły argument (`Substring`, `RemoveAt`),
- `DivideByZeroException` – dzielenie liczby całkowitej przez zero,
- `FormatException` – `int.Parse` / `float.Parse` z tekstem, który nie jest liczbą,
- `KeyNotFoundException` – brak klucza w słowniku (`d["x"]`),
- `InvalidCastException` – zła zamiana typu (`(Pies)zwierze`, gdy to kot),
- `InvalidOperationException` – np. zmiana listy w środku jej własnego `foreach`.

Kilka `catch` po kolei sprawdza się od góry; wybrany jest pierwszy pasujący. Dlatego ogólny `catch (Exception e)`
stawiaj na końcu (kompilator i tak nie pozwoli postawić go przed bardziej szczegółowym).

## Własne wyjątki i throw

Sam też możesz rzucić wyjątek słowem `throw`. Najlepiej zrobić własną klasę, która dziedziczy po `Exception`:

```cs
class BrakManyException : Exception
{
    public int brakuje;
    public BrakManyException(int ile) : base("za mało many") { brakuje = ile; }
}

class Mag
{
    public int mana = 10;

    public void Czaruj(int koszt)
    {
        if (koszt > mana) throw new BrakManyException(koszt - mana);
        mana -= koszt;
        Console.WriteLine($"Czar! Zostało {mana} many");
    }
}

class Program
{
    static void Main()
    {
        Mag mag = new Mag();
        try
        {
            mag.Czaruj(4);
            mag.Czaruj(4);
            mag.Czaruj(4);
            Console.WriteLine("tego nie zobaczysz");
        }
        catch (BrakManyException e)
        {
            Console.WriteLine($"{e.Message}: brakuje {e.brakuje}");
        }
    }
}
```

```wynik
Czar! Zostało 6 many
Czar! Zostało 2 many
za mało many: brakuje 2
```

Wyjątek „wylatuje” z metody `Czaruj` i z każdej metody, która ją wołała, aż trafi na pasujący `catch`. Jeśli
nikt go nie złapie, program kończy się błędem z nazwą wyjątku i numerem linii, w której padło `throw`.

Gotowe wyjątki też możesz rzucać sam, np. `throw new ArgumentException("zły kierunek");` albo
`throw new NotImplementedException();` w metodzie, której jeszcze nie napisałeś.

## finally: zawsze na koniec

Blok `finally` wykona się **zawsze**: gdy `try` skończy się normalnie, gdy poleci wyjątek, a nawet gdy w środku
jest `return` albo `break`. To miejsce na sprzątanie: zamknięcie pliku, przywrócenie koloru konsoli.

```cs
class Program
{
    static int Podziel(int a, int b)
    {
        try
        {
            return a / b;
        }
        finally
        {
            Console.WriteLine($"liczyłem {a} / {b}");
        }
    }

    static void Main()
    {
        Console.WriteLine(Podziel(10, 2));
        try
        {
            Console.WriteLine(Podziel(1, 0));
        }
        catch (DivideByZeroException)
        {
            Console.WriteLine("przez zero się nie da");
        }
    }
}
```

```wynik
liczyłem 10 / 2
5
liczyłem 1 / 0
przez zero się nie da
```

## Przekazanie dalej i warunek when

- Samo `throw;` w `catch` rzuca złapany wyjątek dalej, np. gdy chcesz tylko zapisać, że coś się stało.
- `catch (BrakManyException e) when (e.brakuje < 3)` łapie wyjątek tylko wtedy, gdy warunek jest prawdziwy.
- `throw` może też stać w miejscu wartości: `imie ?? throw new ArgumentNullException("imie")`,
  `x > 0 ? x : throw new ArgumentOutOfRangeException("x")` albo `=> throw new NotImplementedException();`.

> **Dla zaawansowanych:** wyjątki działają też przez lambdy (`list.Sort`, `ForEach`), `ToString()` i korutyny.
> Wewnątrz `try`, `catch` i `finally` nie można na razie użyć `yield`. Błędy, których nie da się naprawić
> w programie (brak pamięci, zbyt głęboka rekurencja, przycisk Stop), nie są wyjątkami i zawsze kończą program.
> Brakuje jeszcze `e.StackTrace`.
