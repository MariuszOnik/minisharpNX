# Klasy generyczne: Stos<T>

`List<int>` i `List<string>` to ta sama klasa `List`, tylko z innym typem w nawiasach ostrych. Takie klasy
nazywamy **generycznymi**. Możesz pisać własne: raz piszesz klasę z literą `T` zamiast typu, a potem używasz jej
z dowolnym typem.

## Pierwsza klasa generyczna

```cs
class Pudelko<T>
{
    T zawartosc;

    public void Wloz(T rzecz) { zawartosc = rzecz; }
    public T Wyjmij() { return zawartosc; }
}

class Program
{
    static void Main()
    {
        Pudelko<int> liczby = new Pudelko<int>();
        liczby.Wloz(42);
        Console.WriteLine(liczby.Wyjmij() + 1);

        Pudelko<string> napisy = new Pudelko<string>();
        napisy.Wloz("kot");
        Console.WriteLine(napisy.Wyjmij().ToUpper());
    }
}
```

```wynik
43
KOT
```

- `class Pudelko<T>`: `T` to **parametr typu**, czyli miejsce na typ, który wybierze ten, kto użyje klasy.
- W `Pudelko<int>` każde `T` znaczy `int`, a w `Pudelko<string>` znaczy `string`.
- Kompilator pilnuje typów: do `Pudelko<int>` nie włożysz napisu, a `Wyjmij()` od razu zwraca `int`.

## Stos

Stos to kolekcja, w której ostatni włożony element wychodzi pierwszy, jak talerze w stosie. Oto stos dla
dowolnego typu:

```cs
class Stos<T>
{
    List<T> elementy = new List<T>();

    public int Count => elementy.Count;

    public void Push(T x) { elementy.Add(x); }

    public T Pop()
    {
        if (elementy.Count == 0) throw new InvalidOperationException("stos jest pusty");
        T x = elementy[elementy.Count - 1];
        elementy.RemoveAt(elementy.Count - 1);
        return x;
    }

    public T Peek() => elementy.Count > 0 ? elementy[elementy.Count - 1] : default;
}

class Program
{
    static void Main()
    {
        var ruchy = new Stos<string>();
        ruchy.Push("w lewo");
        ruchy.Push("skok");
        ruchy.Push("w prawo");
        Console.WriteLine("cofam: " + ruchy.Pop());
        Console.WriteLine("teraz na górze: " + ruchy.Peek());
        Console.WriteLine("zostało: " + ruchy.Count);
    }
}
```

```wynik
cofam: w prawo
teraz na górze: skok
zostało: 2
```

- `default` to wartość domyślna typu: `0` dla `int`, `false` dla `bool`, `null` dla klas i napisów.
  Gdy typ nie wynika z miejsca, napisz go: `default(T)`.

## Kilka parametrów typu

Klasa może mieć więcej parametrów, np. para dwóch wartości różnych typów:

```cs
class Para<A, B>
{
    public A Pierwszy;
    public B Drugi;
    public Para(A a, B b) { Pierwszy = a; Drugi = b; }
    public Para<B, A> Zamien() => new Para<B, A>(Drugi, Pierwszy);
    public override string ToString() => "(" + Pierwszy + ", " + Drugi + ")";
}

class Program
{
    static void Main()
    {
        var wynik = new Para<string, int>("Ala", 120);
        Console.WriteLine(wynik);
        Console.WriteLine(wynik.Zamien());
    }
}
```

```wynik
(Ala, 120)
(120, Ala)
```

## Dziedziczenie i interfejsy

Klasa może dziedziczyć z klasy generycznej z konkretnym typem (`class Wyniki : Stos<int>`) albo dalej z `T`.
Interfejsy też mogą być generyczne:

```cs
interface IKontener<T>
{
    void Dodaj(T x);
    int Ile { get; }
}

class Worek<T> : IKontener<T>
{
    List<T> rzeczy = new List<T>();
    public void Dodaj(T x) { rzeczy.Add(x); }
    public int Ile => rzeczy.Count;
}

class Program
{
    static void Wypelnij(IKontener<int> k)
    {
        for (int i = 0; i < 3; i++) k.Dodaj(i);
    }

    static void Main()
    {
        Worek<int> w = new Worek<int>();
        Wypelnij(w);
        Console.WriteLine(w.Ile);
    }
}
```

```wynik
3
```

## Pola statyczne

Każdy typ w nawiasach daje osobną klasę, więc `Licznik<int>` i `Licznik<string>` mają **osobne** pola statyczne:

```cs
class Licznik<T>
{
    public static int Ile;
}

class Program
{
    static void Main()
    {
        Licznik<int>.Ile += 2;
        Licznik<string>.Ile += 5;
        Console.WriteLine(Licznik<int>.Ile + " " + Licznik<string>.Ile);
    }
}
```

```wynik
2 5
```

## Metody generyczne

Parametr typu może mieć też sama metoda. Piszesz go w nawiasach ostrych po nazwie metody:

```cs
class Narzedzia
{
    public static void Zamien<T>(ref T a, ref T b)
    {
        T pom = a;
        a = b;
        b = pom;
    }

    public static List<T> Powtorz<T>(T rzecz, int ile)
    {
        List<T> wynik = new List<T>();
        for (int i = 0; i < ile; i++) wynik.Add(rzecz);
        return wynik;
    }
}

class Program
{
    static void Main()
    {
        int a = 1, b = 2;
        Narzedzia.Zamien(ref a, ref b);
        Console.WriteLine(a + " " + b);

        string x = "lewo", y = "prawo";
        Narzedzia.Zamien<string>(ref x, ref y);
        Console.WriteLine(x + " " + y);

        Console.WriteLine(string.Join(" ", Narzedzia.Powtorz("hop", 3)));
    }
}
```

```wynik
2 1
prawo lewo
hop hop hop
```

- `Zamien(ref a, ref b)`: kompilator sam **zgaduje** `T` z argumentów (tu `int`), więc nie trzeba go pisać.
- `Zamien<string>(...)`: typ można też podać wprost. Trzeba to zrobić, gdy nie da się go zgadnąć, np. w metodzie
  bez parametrów: `Nowy<int>()`.
- Jeśli argumenty mają różne typy, `T` jest tym, do którego da się zamienić pozostałe: w `Max(3, 2.5f)` to `float`.

Z lambdą kompilator zgaduje też typ wyniku. W `Przerob` typ `W` bierze się z tego, co zwraca lambda:

```cs
class Program
{
    static List<W> Przerob<T, W>(List<T> lista, Func<T, W> zmiana)
    {
        List<W> wynik = new List<W>();
        foreach (T x in lista) wynik.Add(zmiana(x));
        return wynik;
    }

    static void Main()
    {
        List<int> liczby = new List<int> { 1, 2, 3 };
        List<string> napisy = Przerob(liczby, n => "#" + n);
        List<float> polowy = Przerob(liczby, n => n / 2f);
        Console.WriteLine(string.Join(", ", napisy) + " | " + string.Join(", ", polowy));
    }
}
```

```wynik
#1, #2, #3 | 0.5, 1, 1.5
```

## Ograniczenia: where

Czasem metoda generyczna potrzebuje czegoś od `T`, np. żeby dało się porównać dwie wartości. Mówi o tym
`where` po nawiasach z parametrami:

```cs
class Wynik : IComparable<Wynik>
{
    public string Gracz; public int Punkty;
    public Wynik(string g, int p) { Gracz = g; Punkty = p; }
    public int CompareTo(Wynik inny) => Punkty.CompareTo(inny.Punkty);
    public override string ToString() => Gracz + " " + Punkty;
}

class Program
{
    static T Max<T>(T a, T b) where T : IComparable<T> => a.CompareTo(b) > 0 ? a : b;

    static T Nowy<T>() where T : new() => new T();

    static void Main()
    {
        Console.WriteLine(Max(3, 7) + " " + Max("ala", "ola"));
        Console.WriteLine(Max(new Wynik("Ala", 10), new Wynik("Ola", 30)));
        Console.WriteLine(Nowy<int>() + " " + Nowy<List<string>>().Count);
    }
}
```

```wynik
7 ola
Ola 30
0 0
```

- `a.CompareTo(b)` daje liczbę ujemną, gdy `a` jest mniejsze, 0, gdy równe, i dodatnią, gdy większe. Mają je `int`,
  `float`, `char`, `string` i `bool`; własna klasa dostaje je przez `IComparable<T>`.
- Możliwe ograniczenia: `class` (typ referencyjny: klasa, `string`, tablica), `struct` (typ wartościowy: liczba,
  `bool`, `char`, enum, struktura), `new()` (da się zrobić `new T()`), klasa bazowa (`where T : Zwierze`),
  interfejs (`where T : IComparable<T>`) albo inny parametr typu (`where T : U`). Kilka piszesz po przecinku,
  `class`/`struct` na początku, `new()` na końcu.
- Gdy typ nie spełnia ograniczenia, kompilator mówi to od razu: `Max(new Kot(), new Kot())` bez `IComparable<Kot>`
  w klasie `Kot` to błąd.

## IEnumerable<T> i yield return

`IEnumerable<T>` to „coś, po czym można przejść `foreach`”: lista, tablica, napis albo **iterator** – metoda, która
oddaje kolejne elementy przez `yield return`. Metoda przyjmująca `IEnumerable<int>` działa z każdym z nich:

```cs
class Program
{
    static IEnumerable<int> Parzyste(int ile)
    {
        for (int i = 0; i < ile; i++) yield return i * 2;
    }

    static int Suma(IEnumerable<int> liczby)
    {
        int s = 0;
        foreach (int x in liczby) s += x;
        return s;
    }

    static void Main()
    {
        foreach (int x in Parzyste(4)) Console.Write(x + " ");
        Console.WriteLine();
        Console.WriteLine(Suma(Parzyste(4)) + " " + Suma(new List<int> { 1, 2 }) + " " + Suma(new int[] { 10, 20 }));
    }
}
```

```wynik
0 2 4 6 
12 3 30
```

- Iterator jest **leniwy**: kod metody biegnie dopiero wtedy, gdy `foreach` prosi o następny element, i tylko tyle,
  ile trzeba (`while (true) yield return i++;` jest w porządku, jeśli pętla w końcu robi `break`).
- Każdy `foreach` zaczyna iterator od początku. `yield break;` kończy go wcześniej.
- Własna kolekcja: klasa `: IEnumerable<T>` z metodą `public IEnumerator<T> GetEnumerator()` (w niej `yield return`).
  Wtedy działa na niej `foreach` i można ją podać tam, gdzie trzeba `IEnumerable<T>`.
- Ręcznie: `var e = lista.GetEnumerator(); while (e.MoveNext()) Console.Write(e.Current);`.

> **Dla zaawansowanych:** kompilator tworzy osobną klasę dla każdego zestawu typów (`Stos<int>`, `Stos<string>`) i sprawdza
> jej kod z tymi typami. Dlatego błąd w klasie generycznej pokaże się dopiero wtedy, gdy jej użyjesz. Tak samo
> z metodami: `Max<int>` i `Max<string>` to dwie osobne metody, a błąd pokazuje, w której był (`(in 'Max<int>')`).
> Na razie metoda generyczna nie może być `virtual`, `abstract` ani stać w interfejsie, a klasa generyczna z `T`
> metody (`Stos<T>` w `Zrob<T>()`) działa tylko wtedy, gdy program używa jej z tym typem także gdzie indziej.
