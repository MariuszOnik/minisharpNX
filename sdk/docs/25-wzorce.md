# Wzorce i wyrażenie switch

**Wzorzec** opisuje, jak ma wyglądać wartość: „to jest `Kolo`”, „liczba od 1 do 50”, „punkt z `X` równym 0”.
Wzorców używasz po `is`, w `case` i w wyrażeniu `switch`.

## Typ z nazwą: case Kolo k

```cs
abstract class Ksztalt { }
class Kolo : Ksztalt { public float R; public Kolo(float r) { R = r; } }
class Prost : Ksztalt { public int W, H; public Prost(int w, int h) { W = w; H = h; } }

class Program
{
    static string Opis(Ksztalt k)
    {
        switch (k)
        {
            case Kolo c when c.R > 10: return "duże koło";
            case Kolo c: return "koło o promieniu " + c.R;
            case Prost p when p.W == p.H: return "kwadrat " + p.W;
            case Prost p: return "prostokąt " + p.W + "x" + p.H;
            case null: return "nic";
            default: return "coś innego";
        }
    }

    static void Main()
    {
        Console.WriteLine(Opis(new Kolo(20)));
        Console.WriteLine(Opis(new Kolo(2)));
        Console.WriteLine(Opis(new Prost(3, 3)));
        Console.WriteLine(Opis(new Prost(2, 7)));
        Console.WriteLine(Opis(null));
    }
}
```

```wynik
duże koło
koło o promieniu 2
kwadrat 3
prostokąt 2x7
nic
```

- `case Kolo c:` – pasuje, gdy `k` jest kołem; wtedy `c` to ten sam obiekt, już jako `Kolo` (widać jego `R`).
- `when` dokłada warunek. Sekcje są sprawdzane po kolei, `default` – na końcu, gdy nic nie pasowało.
- To samo działa w `if`: `if (k is Kolo c && c.R > 1) ...`.

## Wyrażenie switch

Gdy każdy przypadek daje jakąś wartość, krócej jest napisać **wyrażenie** `switch`:

```cs
class Program
{
    static string Ocena(int punkty) => punkty switch
    {
        0 => "zero",
        >= 1 and <= 50 => "słabo",
        > 50 and < 90 => "dobrze",
        90 or 100 => "super",
        _ => "inne"
    };

    static void Main()
    {
        foreach (int p in new[] { 0, 30, 70, 100, 95 })
            Console.WriteLine(p + ": " + Ocena(p));
    }
}
```

```wynik
0: zero
30: słabo
70: dobrze
100: super
95: inne
```

- Po lewej stronie `=>` jest wzorzec, po prawej wartość. Pierwszy pasujący wygrywa.
- `_` pasuje do wszystkiego (jak `default`). Gdy nic nie pasuje, leci `InvalidOperationException`.
- `< 5`, `>= 10` – **wzorce relacyjne** (liczby, znaki, enumy); `and`, `or`, `not` łączą wzorce.
- Ramię może rzucić wyjątek: `< 0 => throw new ArgumentException("ujemne")`.

## Wzorce właściwości

W klamrach sprawdzasz pola i właściwości obiektu (albo struktury), każde swoim wzorcem:

```cs
struct Punkt { public int X, Y; public Punkt(int x, int y) { X = x; Y = y; } }

class Program
{
    static string Gdzie(Punkt p) => p switch
    {
        { X: 0, Y: 0 } => "środek",
        { X: 0 } => "na osi Y",
        { Y: 0 } => "na osi X",
        { X: > 0, Y: > 0 } => "prawa górna ćwiartka",
        _ => "gdzieś indziej"
    };

    static void Main()
    {
        Console.WriteLine(Gdzie(new Punkt(0, 0)));
        Console.WriteLine(Gdzie(new Punkt(0, 4)));
        Console.WriteLine(Gdzie(new Punkt(2, 3)));
        string s = "kot";
        if (s is { Length: 3 }) Console.WriteLine("trzy litery");
    }
}
```

```wynik
środek
na osi Y
prawa górna ćwiartka
trzy litery
```

> **Dla zaawansowanych:** są też `var x` (zawsze pasuje i zapamiętuje wartość), `x is not null`, typ z wzorcem
> właściwości (`Prost { W: 0 } p`) i zagnieżdżanie (`{ Poz: { X: 0 } }`). Nie ma jeszcze wzorców krotek
> (`(1, 2) => ...`) ani list (`[1, .., 3]`). Kompilator nie sprawdza, czy `switch` obejmuje wszystkie przypadki.
