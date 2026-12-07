// object: boxing (enum keeps its name), unboxing casts, 'as', patterns and switch on object, Equals / GetHashCode
// overrides used by List and Dictionary
using System;
using System.Collections.Generic;

enum Kolor { Czerwony, Zielony }

struct Pkt { public int X, Y; public Pkt(int x, int y) { X = x; Y = y; } }

class Punkt {
    public int X, Y;
    public Punkt(int x, int y) { X = x; Y = y; }
    public override bool Equals(object obj) => obj is Punkt p && p.X == X && p.Y == Y;
    public override int GetHashCode() => X * 31 + Y;
    public override string ToString() => $"({X}, {Y})";
}

class Zwykla { }

class P {
    static string Opisz(object o) {
        switch (o) {
            case null: return "null";
            case int n when n > 100: return "duzy int " + n;
            case int n: return "int " + n;
            case string s: return "string o dlugosci " + s.Length;
            case Kolor k: return "kolor " + k;
            case Pkt p: return "Pkt " + p.X + "," + p.Y;
            case Punkt q: return "Punkt " + q;
            default: return "cos innego: " + o;
        }
    }

    static void Main() {
        object o = 5;
        Console.WriteLine(o);
        o = "abc";
        Console.WriteLine(o);
        if (o is string s) Console.WriteLine(s.Length);

        object[] rzeczy = { 1, 250, "tekst", Kolor.Zielony, new Pkt(1, 2), new Punkt(3, 4), 2.5, 'x', true, null };
        foreach (object r in rzeczy) Console.WriteLine(Opisz(r));

        object k = Kolor.Zielony;
        Console.WriteLine(k.ToString() + " " + (Kolor)k + " " + (int)(Kolor)k);
        Console.WriteLine(k is int);
        int i = (int)rzeczy[0];
        Console.WriteLine(i + 1);
        string t = (string)rzeczy[2];
        Console.WriteLine(t.ToUpper());
        Console.WriteLine(rzeczy[2] as string);
        Console.WriteLine((rzeczy[0] as string) == null);

        var a = new Punkt(1, 2); var b = new Punkt(1, 2);
        Console.WriteLine(a.Equals(b) + " " + (a == b) + " " + object.ReferenceEquals(a, b) + " " + Equals(a, b));
        var lista = new List<Punkt> { new Punkt(5, 5), new Punkt(1, 2) };
        Console.WriteLine(lista.Contains(b) + " " + lista.IndexOf(b) + " " + lista.Remove(new Punkt(5, 5)) + " " + lista.Count);
        var slow = new Dictionary<Punkt, string>();
        slow[new Punkt(7, 8)] = "siedem";
        Console.WriteLine(slow[new Punkt(7, 8)] + " " + slow.ContainsKey(new Punkt(7, 8)));

        var z1 = new Zwykla(); var z2 = new Zwykla();
        Console.WriteLine(z1.Equals(z2) + " " + z1.Equals(z1));
        Console.WriteLine(new Pkt(1, 2).Equals(new Pkt(1, 2)));

        object x = 1, y = 1;
        Console.WriteLine(x.Equals(y) + " " + (x == y) + " " + x.Equals(1L));
        Console.WriteLine(5.GetHashCode() + " " + a.GetHashCode());

        try { object q = "zz"; int bad = (int)q; Console.WriteLine(bad); }
        catch (InvalidCastException) { Console.WriteLine("InvalidCastException"); }

        var lo = new List<object> { 1, "dwa", 3.0 };
        Console.WriteLine(lo.Count + " " + lo[1] + " " + lo.Contains("dwa") + " " + lo.Contains(3));
    }
}
