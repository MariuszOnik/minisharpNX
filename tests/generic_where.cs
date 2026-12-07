// Ograniczenia typów generycznych: where T : class / struct / new() / IComparable<T> / klasa bazowa
using System;
using System.Collections.Generic;

class Zwierze {
    public string Imie = "?";
    public virtual string Glos() => "...";
}
class Kot : Zwierze {
    public Kot() { Imie = "Kot"; }
    public override string Glos() => "miau";
}

class Wynik : IComparable<Wynik> {
    public string Gracz; public int Punkty;
    public Wynik(string g, int p) { Gracz = g; Punkty = p; }
    public int CompareTo(Wynik inny) => Punkty.CompareTo(inny.Punkty);
    public override string ToString() => Gracz + ":" + Punkty;
}

struct Pkt { public int X; }

class Fabryka<T> where T : new() {
    public List<T> Zrob(int n) {
        List<T> w = new List<T>();
        for (int i = 0; i < n; i++) w.Add(new T());
        return w;
    }
}

class Schronisko<T> where T : Zwierze, new() {
    List<T> zw = new List<T>();
    public void Przyjmij() { zw.Add(new T()); }
    public string Chor() {
        string s = "";
        foreach (T z in zw) s += z.Imie + " mówi " + z.Glos() + "; ";
        return s;
    }
}

class Narz {
    public static T Max<T>(T a, T b) where T : IComparable<T> => a.CompareTo(b) > 0 ? a : b;
    public static T Najwiekszy<T>(List<T> l) where T : IComparable<T> {
        T m = l[0];
        foreach (T x in l) if (x.CompareTo(m) > 0) m = x;
        return m;
    }
    public static bool Rowne<T>(T a, T b) where T : IEquatable<T> => a.Equals(b);
    public static string Nazwa<T>(T x) where T : class => x == null ? "null" : x.ToString();
    public static T Zero<T>() where T : struct => new T();
    public static T Nowy<T>() where T : new() => new T();
    public static string Glos<T>(T z) where T : Zwierze => z.Glos();
    public static U Pierwszy<T, U>(List<T> l) where T : U where U : class => l[0];
}

class Program {
    static void Main() {
        Console.WriteLine(Narz.Max(3, 7) + " " + Narz.Max(2.5f, 1.5f) + " " + Narz.Max("ala", "ola") + " " + Narz.Max('a', 'z'));
        Console.WriteLine(Narz.Max(new Wynik("Ala", 10), new Wynik("Ola", 30)));
        Console.WriteLine(Narz.Najwiekszy(new List<Wynik> { new Wynik("A", 5), new Wynik("B", 9), new Wynik("C", 2) }));
        Console.WriteLine(Narz.Najwiekszy(new List<int> { 4, 11, 6 }));
        Console.WriteLine(Narz.Rowne(4, 4) + " " + Narz.Rowne("a", "b") + " " + Narz.Rowne(1.5f, 1.5f));
        Console.WriteLine(Narz.Nazwa("tekst") + " " + Narz.Nazwa(new Kot()) + " " + Narz.Nazwa<string>(null));
        Console.WriteLine(Narz.Zero<int>() + " " + Narz.Zero<float>() + " " + Narz.Zero<bool>() + " " + Narz.Zero<Pkt>().X);
        Console.WriteLine(Narz.Nowy<Kot>().Imie + " " + Narz.Nowy<int>() + " " + Narz.Nowy<Pkt>().X + " " + Narz.Nowy<List<int>>().Count + " " + Narz.Nowy<Dictionary<string, int>>().Count);
        Console.WriteLine(Narz.Glos(new Kot()) + " " + Narz.Glos(new Zwierze()));
        Zwierze pz = Narz.Pierwszy<Kot, Zwierze>(new List<Kot> { new Kot() });
        Console.WriteLine(pz.Imie);
        Console.WriteLine(new Fabryka<Kot>().Zrob(2).Count + " " + new Fabryka<int>().Zrob(3)[2] + " " + new Fabryka<Pkt>().Zrob(1)[0].X);
        Schronisko<Kot> s = new Schronisko<Kot>();
        s.Przyjmij(); s.Przyjmij();
        Console.WriteLine(s.Chor());
        Console.WriteLine(5.CompareTo(3) + " " + 3.CompareTo(5) + " " + 4.CompareTo(4) + " " + "b".CompareTo("a") + " " + string.Compare("a", "b"));
        Console.WriteLine(7.Equals(7) + " " + 'x'.Equals('y') + " " + "kot".Equals("kot") + " " + string.Equals(null, null) + " " + true.CompareTo(false));
        byte bt = 200;
        Console.WriteLine(bt.CompareTo(100) + " " + Narz.Max(bt, (byte)250));
    }
}
