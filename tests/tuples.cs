using System;
using System.Collections.Generic;
using System.Linq;

enum Kolor { Czerwony, Zielony }

class Wrog
{
    public string Imie;
    public Wrog(string imie) { Imie = imie; }
    public override string ToString() => "Wrog " + Imie;
}

class Gra
{
    static (int, int) pozycja;
    (string Nazwa, int Punkty) rekord = ("nikt", 0);

    static (int min, int max) MinMax(int[] t)
    {
        int a = t[0], b = t[0];
        foreach (int x in t) { if (x < a) a = x; if (x > b) b = x; }
        return (a, b);
    }

    static (string, int) Para(string s) => (s, s.Length);

    static void Main()
    {
        // literał i ItemN
        var t = (1, "jeden");
        Console.WriteLine(t.Item1 + " " + t.Item2);
        Console.WriteLine(t);

        // typ z nazwami
        (int x, int y) p = (3, 4);
        Console.WriteLine(p.x * p.x + p.y * p.y);
        Console.WriteLine(p.Item1 + p.Item2);

        // nazwy w literale i nazwy wywnioskowane
        var q = (szer: 10, wys: 20);
        Console.WriteLine(q.szer * q.wys);
        int a = 5; string b = "pięć";
        var w = (a, b);
        Console.WriteLine(w.a + " " + w.b);

        // metoda zwracająca krotkę
        var mm = MinMax(new[] { 4, -2, 9, 0 });
        Console.WriteLine($"min {mm.min}, max {mm.max}");
        Console.WriteLine(Para("abc"));

        // rozkładanie
        var (lo, hi) = MinMax(new[] { 7, 3, 5 });
        Console.WriteLine(lo + ".." + hi);
        (string s, int n) = Para("krotka");
        Console.WriteLine(s + " " + n);
        int i = 1, j = 2;
        (i, j) = (j, i);
        Console.WriteLine(i + " " + j);
        (_, int tylko) = (99, 100);
        Console.WriteLine(tylko);

        // kopia, nie referencja
        var k1 = (1, 2);
        var k2 = k1;
        k2.Item1 = 50;
        Console.WriteLine(k1 + " " + k2);

        // porównania
        Console.WriteLine((1, "a") == (1, "a"));
        Console.WriteLine((1, 2) != (1, 3));
        Console.WriteLine(p == (3, 4));

        // konwersja elementów
        (long, double) dl = (1, 2);
        Console.WriteLine(dl.Item1 + dl.Item2);

        // pola statyczne i instancji, wartości domyślne
        Console.WriteLine(pozycja);
        pozycja = (7, 8);
        pozycja.Item2++;
        Console.WriteLine(pozycja);
        Gra g = new Gra();
        Console.WriteLine(g.rekord.Nazwa + " " + g.rekord.Punkty);
        (int, string) pusta = default;
        Console.WriteLine(pusta);

        // enumy, obiekty, zagnieżdżone krotki, float
        var z = (Kolor.Zielony, new Wrog("Ork"), (1.5f, true));
        Console.WriteLine(z);
        Console.WriteLine(z.Item3.Item1 * 2);

        // listy, tablice, LINQ
        var lista = new List<(string imie, int wiek)>();
        lista.Add(("Ala", 30));
        lista.Add(("Olek", 7));
        foreach (var o in lista) Console.WriteLine(o.imie + " ma " + o.wiek);
        var tab = new (int, int)[2];
        tab[1] = (5, 6);
        Console.WriteLine(tab[0] + " " + tab[1]);
        var kwadraty = new[] { 1, 2, 3 }.Select(x => (x, x * x)).ToList();
        Console.WriteLine(string.Join(" ", kwadraty));
        foreach (var (liczba, kw) in kwadraty) Console.Write(liczba + "^2=" + kw + " ");
        Console.WriteLine();
        foreach ((string imie, int wiek) in lista) Console.Write(imie + ":" + wiek + " ");
        Console.WriteLine();
        var slownik = new Dictionary<string, (int, int)>();
        slownik["a"] = (1, 2);
        Console.WriteLine(slownik["a"].Item2);
        Console.WriteLine(lista.OrderBy(o => o.wiek).First().imie);
    }
}
