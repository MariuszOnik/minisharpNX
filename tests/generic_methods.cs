// Metody generyczne: wnioskowanie typów z argumentów, jawne <T>, przeciążenia, rekurencja, lambdy, klasy generyczne
using System;
using System.Collections.Generic;

struct Punkt {
    public int X, Y;
    public Punkt(int x, int y) { X = x; Y = y; }
    public override string ToString() => "(" + X + ", " + Y + ")";
}

class Zwierze { public string Imie; public Zwierze(string i) { Imie = i; } }
class Kot : Zwierze { public Kot(string i) : base(i) { } }

class Stos<T> {
    List<T> el = new List<T>();
    public void Push(T x) { el.Add(x); }
    public int Count => el.Count;
    public T Szczyt() => el[el.Count - 1];
    // metoda generyczna w klasie generycznej: T klasy i U metody
    public List<U> Mapuj<U>(Func<T, U> f) {
        List<U> w = new List<U>();
        foreach (T x in el) w.Add(f(x));
        return w;
    }
}

class Narzedzia {
    public static T Pierwszy<T>(T[] t) => t[0];
    public static void Zamien<T>(ref T a, ref T b) { T x = a; a = b; b = x; }
    public static T Max<T>(T a, T b) where T : IComparable<T> => Wieksze(a, b) ? a : b;
    static bool Wieksze<T>(T a, T b) => a.ToString().Length >= b.ToString().Length;
    public static string Opis<T>(T x) => "T: " + x;
    public static string Opis(int x) => "int: " + x;           // nie-generyczna wygrywa przy równym dopasowaniu
    public static int Ile<T>(List<T> l) => l.Count;
    public static K Klucz<K, V>(Dictionary<K, V> d, V szukana) {
        foreach (var p in d) if (p.Value == szukana) return p.Key;
        return default(K);
    }
    public static List<T> Powtorz<T>(T x, int n = 3) {
        List<T> w = new List<T>();
        for (int i = 0; i < n; i++) w.Add(x);
        return w;
    }
    public static T Domyslna<T>() => default;
    public static int Glebokosc<T>(T x, int n) => n == 0 ? 0 : 1 + Glebokosc(x, n - 1);
    public static void Kazdy<T>(List<T> l, Action<T> a) { foreach (T x in l) a(x); }
    public static T Wybierz<T>(bool warunek, T a, T b) => warunek ? a : b;
    public static string Rodzaj<T>(T x) where T : Zwierze => x.Imie;
}

class Program {
    static T Licz<T>(T x) { licznik++; return x; }
    static int licznik;
    T2 Instancyjna<T2>(T2 x) { return x; }

    static void Main() {
        Console.WriteLine(Narzedzia.Pierwszy(new int[] { 7, 8 }));
        Console.WriteLine(Narzedzia.Pierwszy(new string[] { "ala", "ola" }));
        int a = 1, b = 2;
        Narzedzia.Zamien(ref a, ref b);
        Console.WriteLine(a + " " + b);
        string s1 = "x", s2 = "y";
        Narzedzia.Zamien<string>(ref s1, ref s2);
        Console.WriteLine(s1 + s2);
        Console.WriteLine(Narzedzia.Max(3, 25));
        Console.WriteLine(Narzedzia.Max("kot", "hipopotam"));
        Console.WriteLine(Narzedzia.Max(3, 2.5f));               // T = float (int przechodzi w float)
        Console.WriteLine(Narzedzia.Opis(5));
        Console.WriteLine(Narzedzia.Opis("a"));
        Console.WriteLine(Narzedzia.Opis<int>(5));
        Console.WriteLine(Narzedzia.Ile(new List<string> { "a", "b" }));
        var d = new Dictionary<string, int> { { "jeden", 1 }, { "dwa", 2 } };
        Console.WriteLine(Narzedzia.Klucz(d, 2));
        Console.WriteLine(Narzedzia.Powtorz('z').Count + " " + Narzedzia.Powtorz("q", 2)[1]);
        Console.WriteLine(Narzedzia.Domyslna<int>() + " " + (Narzedzia.Domyslna<string>() == null) + " " + Narzedzia.Domyslna<Punkt>());
        Console.WriteLine(Narzedzia.Glebokosc("x", 4));
        Narzedzia.Kazdy(new List<int> { 1, 2 }, x => Console.Write(x * 10 + " "));
        Console.WriteLine();
        Console.WriteLine(Narzedzia.Wybierz(false, new Punkt(1, 2), new Punkt(3, 4)));
        Zwierze z = Narzedzia.Wybierz<Zwierze>(true, new Kot("Mruczek"), new Zwierze("Burek"));
        Console.WriteLine(Narzedzia.Rodzaj(z) + " " + Narzedzia.Rodzaj(new Kot("Filemon")));
        Console.WriteLine(Licz(1) + Licz(2) + " " + Licz("a") + " " + licznik);
        Console.WriteLine(new Program().Instancyjna(4.5f));

        Stos<int> st = new Stos<int>();
        st.Push(3); st.Push(14);
        List<string> teksty = st.Mapuj(x => "#" + x);
        Console.WriteLine(string.Join(",", teksty));
        Console.WriteLine(string.Join(",", st.Mapuj<float>(x => x / 2f)));
    }
}
