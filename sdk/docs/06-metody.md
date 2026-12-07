# Metody

Gdy ten sam kawałek kodu jest potrzebny w kilku miejscach, nie kopiuj go. Nadaj mu nazwę i wołaj po nazwie. Taki
nazwany kawałek kodu to **metoda**. Znasz już jedną: `Main`, od której zaczyna się każdy program. W tym rozdziale
napiszesz własne. Poznasz parametry, `return`, metody o tej samej nazwie i metodę, która woła samą siebie.

## Pierwsza własna metoda

```cs
class Program
{
    static void Przywitaj()
    {
        Console.WriteLine("Witaj, wędrowcze!");
        Console.WriteLine("Rozgość się przy ognisku.");
    }

    static void Main()
    {
        Przywitaj();
        Console.WriteLine("...");
        Przywitaj();
    }
}
```

```wynik
Witaj, wędrowcze!
Rozgość się przy ognisku.
...
Witaj, wędrowcze!
Rozgość się przy ognisku.
```

Metodę piszemy w klasie, obok `Main`, a nie w środku `Main`. Kolejność nie ma znaczenia: `Przywitaj` mogłaby stać
pod `Main`. Rozbierzmy pierwszą linię:

- `static` – na razie piszemy go przed każdą metodą. Co znaczy, dowiesz się w rozdziale o klasach.
- `void` – metoda niczego nie oddaje (o oddawaniu wyniku za chwilę).
- `Przywitaj` – nazwa. Zwyczaj: zaczyna się wielką literą i mówi, co metoda robi.
- `()` – tu będą parametry. Ta metoda ich nie ma.

`Przywitaj();` w `Main` to **wywołanie**: program skacze do metody, wykonuje ją całą i wraca do następnej linii.

## Parametry – dane dla metody

Metoda może dostać wartości z zewnątrz. W nawiasie piszesz typ i nazwę każdego parametru, rozdzielone przecinkami.

```cs
class Program
{
    static void Pasek(string nazwa, int ile)
    {
        Console.Write(nazwa + ": ");
        for (int i = 0; i < ile; i++)
        {
            Console.Write("#");
        }
        Console.WriteLine(" " + ile);
    }

    static void Main()
    {
        Pasek("Życie", 8);
        Pasek("Mana", 3);
        int zloto = 5;
        Pasek("Złoto", zloto * 2);
    }
}
```

```wynik
Życie: ######## 8
Mana: ### 3
Złoto: ########## 10
```

Przy wywołaniu podajesz **argumenty** w tej samej kolejności i tych samych typach co parametry. Argumentem może być
liczba, zmienna albo całe wyrażenie (`zloto * 2`). Zostanie policzone, zanim metoda ruszy.

Wewnątrz metody parametr to zwykła zmienna. Gdy metoda zmieni swój parametr, wołający tego nie zobaczy, bo metoda
dostała **kopię** wartości:

```cs
class Program
{
    static void Ulecz(int hp)
    {
        hp += 50;
        Console.WriteLine("W metodzie: " + hp);
    }

    static void Main()
    {
        int hp = 10;
        Ulecz(hp);
        Console.WriteLine("W Main: " + hp);
    }
}
```

```wynik
W metodzie: 60
W Main: 10
```

To, że obie zmienne nazywają się `hp`, nic nie zmienia. To dwie różne zmienne. Żeby wynik wrócił do `Main`, metoda
musi go **oddać**.

## return – metoda oddaje wynik

Zamiast `void` piszesz typ wyniku, a w środku `return` z wartością:

```cs
class Program
{
    static int Ulecz(int hp, int ile)
    {
        int nowe = hp + ile;
        if (nowe > 100)
        {
            nowe = 100;
        }
        return nowe;
    }

    static void Main()
    {
        int hp = 70;
        hp = Ulecz(hp, 50);
        Console.WriteLine("Życie: " + hp);
        Console.WriteLine("Po drugiej miksturze: " + Ulecz(hp, 50));
    }
}
```

```wynik
Życie: 100
Po drugiej miksturze: 100
```

Wywołanie metody, która coś oddaje, jest **wartością**. Można je przypisać (`hp = Ulecz(...)`), dodać do napisu albo
podać jako argument innej metody.

`return` od razu kończy metodę. Kod pod nim już się nie wykona. Dzięki temu można wyjść wcześniej:

```cs
class Program
{
    static string Ocena(int punkty)
    {
        if (punkty >= 90) return "celująco";
        if (punkty >= 50) return "dobrze";
        return "spróbuj jeszcze raz";
    }

    static void Main()
    {
        Console.WriteLine(Ocena(95));
        Console.WriteLine(Ocena(60));
        Console.WriteLine(Ocena(10));
    }
}
```

```wynik
celująco
dobrze
spróbuj jeszcze raz
```

Metoda z typem wyniku musi oddać wartość na każdej drodze. Bez ostatniego `return` przy małej liczbie punktów nie
byłoby czego oddać, więc kompilator od razu zgłosi błąd:

```text
compile error: line 3: not every path of 'Ocena' returns a value; add 'return' at its end
```

Kompilator sprawdza wszystkie drogi: `if` bez `else` może zostać pominięty, pętla `while (warunek)` może się nie
wykonać ani razu, a `switch` bez `default` może nie trafić w żaden `case`. Za to po `while (true)` bez `break` nie
trzeba dopisywać `return`, bo z takiej pętli wychodzi się tylko przez `return`. W metodzie `void` można napisać samo
`return;`, żeby wyjść wcześniej.

## Krótka metoda ze strzałką

Gdy cała metoda to jedno wyrażenie, można pominąć klamry i `return` i napisać `=>`:

```cs
class Program
{
    static int Kwadrat(int x) => x * x;
    static bool Parzysta(int x) => x % 2 == 0;

    static void Main()
    {
        Console.WriteLine(Kwadrat(7));
        Console.WriteLine(Parzysta(7));
    }
}
```

```wynik
49
False
```

`static int Kwadrat(int x) => x * x;` znaczy dokładnie to samo co `static int Kwadrat(int x) { return x * x; }`.

## Ta sama nazwa, różne parametry

Kilka metod może mieć tę samą nazwę, jeśli różnią się parametrami (liczbą albo typami). Kompilator wybiera tę, która
pasuje do argumentów. To się nazywa **przeciążanie**.

```cs
class Program
{
    static int Wieksza(int a, int b) => a > b ? a : b;
    static int Wieksza(int a, int b, int c) => Wieksza(Wieksza(a, b), c);
    static float Wieksza(float a, float b) => a > b ? a : b;

    static void Main()
    {
        Console.WriteLine(Wieksza(3, 8));
        Console.WriteLine(Wieksza(3, 8, 5));
        Console.WriteLine(Wieksza(2.5f, 1.5f));
    }
}
```

```wynik
8
8
2.5
```

Znasz to już z `Console.WriteLine`. Przyjmuje napis, liczbę albo nic, bo ma kilka wersji.

## Parametr z wartością domyślną

Parametr może mieć **wartość domyślną**: `int ile = 1`. Przy wywołaniu można go wtedy pominąć, a metoda dostanie tę
wartość. Parametry z wartością domyślną piszemy na końcu listy.

```cs
class Program
{
    static void Ulecz(string kto, int ile = 10)
    {
        Console.WriteLine(kto + " +" + ile + " HP");
    }

    static void Main()
    {
        Ulecz("Ola");
        Ulecz("Ola", 25);
    }
}
```

```wynik
Ola +10 HP
Ola +25 HP
```

Wartość domyślna musi być stałą: liczbą, znakiem, napisem, `true` / `false`, `null`, stałą `const` albo wartością
enuma (`Kolor k = Kolor.Zielony`). Działa też w konstruktorach. Gdy pasują dwie wersje przeciążonej metody, wygrywa
ta, w której nic nie trzeba uzupełniać.

## params – dowolna liczba argumentów

```cs
class Program
{
    static int Suma(params int[] liczby)
    {
        int s = 0;
        foreach (int x in liczby) s += x;
        return s;
    }

    static void Main()
    {
        Console.WriteLine(Suma(1, 2, 3));
        Console.WriteLine(Suma(5));
        Console.WriteLine(Suma());
        Console.WriteLine(nameof(Suma));
    }
}
```

```wynik
6
5
0
Suma
```

Parametr `params` musi być tablicą i stać na końcu. Wołający podaje po prostu kolejne wartości (albo nic), a metoda
dostaje je jako tablicę. Można też podać gotową tablicę: `Suma(new int[] { 1, 2 })`.
`nameof(x)` to nazwa zmiennej, pola albo metody jako tekst – przydaje się w komunikatach o błędach.

## Metoda woła samą siebie

Metoda może wywołać samą siebie. Taka metoda jest **rekurencyjna**. Musi mieć warunek, przy którym przestaje
się wołać, inaczej wołałaby się bez końca.

```cs
class Program
{
    static int Silnia(int n)
    {
        if (n <= 1) return 1;          // tu rekurencja się kończy
        return n * Silnia(n - 1);
    }

    static void Odliczaj(int n)
    {
        if (n == 0)
        {
            Console.WriteLine("Start!");
            return;
        }
        Console.Write(n + " ");
        Odliczaj(n - 1);
    }

    static void Main()
    {
        Console.WriteLine("5! = " + Silnia(5));
        Odliczaj(3);
    }
}
```

```wynik
5! = 120
3 2 1 Start!
```

`Silnia(5)` to `5 * Silnia(4)`, czyli `5 * 4 * Silnia(3)` i tak dalej aż do `Silnia(1)`, która oddaje 1 bez
dalszego wołania. To samo da się zrobić pętlą (zob. rozdział 5). Rekurencja przydaje się przy danych, które
rozgałęziają się jak drzewo, na przykład przy przeszukiwaniu labiryntu.

## Zmienne metody są tylko jej

Zmienna utworzona w metodzie (także parametr) istnieje tylko podczas jednego wywołania tej metody. Inne metody jej nie
widzą, a przy następnym wywołaniu zaczyna od nowa. Dlatego dwie metody mogą mieć zmienne o tej samej nazwie i nie
przeszkadzają sobie. Żeby kilka metod dzieliło jedną wartość, potrzebne jest pole klasy. Pola poznasz w rozdziale
o klasach.

## ref i out – metoda zmienia zmienną wołającego

Zwykły parametr to kopia: gdy metoda go zmieni, zmienna wołającego zostaje taka sama. Jeśli metoda ma zmienić samą
zmienną, parametr i argument oznacza się słowem **`ref`**. Słowo **`out`** działa podobnie, ale służy do oddawania
wyników: metoda musi przypisać mu wartość na każdej drodze, zanim się skończy. Dzięki `out` metoda może oddać kilka
wyników naraz.

```cs
class Program
{
    static void Zamien(ref int a, ref int b)
    {
        int t = a;
        a = b;
        b = t;
    }

    static void Dziel(int a, int b, out int wynik, out int reszta)
    {
        wynik = a / b;
        reszta = a % b;
    }

    static void Main()
    {
        int x = 1, y = 2;
        Zamien(ref x, ref y);
        Console.WriteLine(x + " " + y);

        Dziel(17, 5, out int w, out int r);
        Console.WriteLine(w + " reszty " + r);

        if (int.TryParse("42", out int liczba)) Console.WriteLine(liczba + 1);
    }
}
```

```wynik
2 1
3 reszty 2
43
```

`out int w` tworzy nową zmienną w miejscu wywołania (można też `out var w` albo `out w` dla istniejącej zmiennej).
`int.TryParse` i `float.TryParse` nie zatrzymują programu przy złym tekście jak `int.Parse`, tylko oddają `false`
i 0.

## Dobre metody

- Jedna metoda, jedno zadanie. Nazwa mówi, co robi: `Ulecz`, `Ocena`, `RysujMape`.
- Jeśli ten sam kod pojawia się drugi raz, to dobry kandydat na metodę.
- Długi `Main` podziel na kilka metod o czytelnych nazwach. Wtedy `Main` czyta się jak spis treści.

> **Dla zaawansowanych:** w MiniSharpie przez `ref` i `out` można na razie przekazać tylko zmienną lokalną albo
> parametr, a nie pole, element tablicy czy właściwość. Tak jak w C#, parametru `ref`/`out` nie można użyć w lambdzie,
> a metody z takim parametrem nie da się przypisać do delegata. Kompilator nie sprawdza jeszcze, czy metoda
> nie czyta parametru `out`, zanim go przypisze (dostanie wtedy to, co było w zmiennej wołającego; w C# to błąd).
> Tablice i obiekty są przekazywane **przez referencję**: metoda dostaje kopię adresu, nie kopię danych,
> więc gdy zmieni element tablicy, wołający tę zmianę zobaczy nawet bez `ref`:

```cs
class Program
{
    static void Podwoj(int[] t)
    {
        for (int i = 0; i < t.Length; i++) t[i] *= 2;
    }

    static void Main()
    {
        int[] hp = { 10, 25, 40 };
        Podwoj(hp);
        Console.WriteLine(hp[0] + " " + hp[1] + " " + hp[2]);
    }
}
```

```wynik
20 50 80
```

> `int[] hp = { 10, 25, 40 };` to skrót od `new int[] { 10, 25, 40 }`. Działa tylko w deklaracji zmiennej, pola
> albo właściwości z podanym typem tablicy; przy `var` i w zwykłym wyrażeniu (np. argument `Podwoj({ 1, 2 })`)
> trzeba napisać pełne `new int[] { 1, 2 }`, tak jak w C#.
