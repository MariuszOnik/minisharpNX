// object: params object[], null and unboxing, Equals / GetHashCode overrides in a struct key, a base class, one that
// throws (inside List.Contains), base.Equals, ReferenceEquals, Object (using System), switch expression on object
using System;
using System.Collections.Generic;
using System.Linq;

struct Klucz {
    public int A; public string B;
    public Klucz(int a, string b) { A = a; B = b; }
    public override bool Equals(object obj) { if (!(obj is Klucz k)) return false; return k.A == A && k.B == B; }
    public override int GetHashCode() => A;
}

class Baza { public int Id; public override bool Equals(object o) => o is Baza b && b.Id == Id; public override int GetHashCode() => Id; }
class Pochodna : Baza { }
class Zly { public override bool Equals(object o) { throw new InvalidOperationException("nie porownuj mnie"); } public override int GetHashCode() => 1; }
class Ref { public override bool Equals(object o) => base.Equals(o); public override int GetHashCode() => base.GetHashCode(); }

class P {
    static object pole;
    static int Suma(params object[] xs) { int s = 0; foreach (var x in xs) if (x is int n) s += n; return s; }

    static void Main() {
        Console.WriteLine(pole == null);
        Console.WriteLine(Suma(1, "a", 2, 3.5, 4));
        object o = 3.5;
        Console.WriteLine($"[{o}] " + string.Format("{0}|{1}", o, "x"));
        Console.WriteLine(o is object);
        Console.WriteLine(o is not null);
        object n = null;
        Console.WriteLine(n is object);
        try { n.ToString(); } catch (NullReferenceException) { Console.WriteLine("NRE ToString"); }
        try { int z = (int)n; Console.WriteLine(z); } catch (NullReferenceException) { Console.WriteLine("NRE unbox"); }

        var d = new Dictionary<Klucz, int>();
        d[new Klucz(1, "a")] = 10;
        d[new Klucz(1, "a")] += 5;
        Console.WriteLine(d.Count + " " + d[new Klucz(1, "a")]);

        var b1 = new Pochodna { Id = 7 }; Baza b2 = new Baza { Id = 7 };
        Console.WriteLine(b1.Equals(b2) + " " + object.Equals(b1, b2) + " " + Equals(null, null) + " " + Equals(b1, null));

        var lz = new List<Zly> { new Zly() };
        try { Console.WriteLine(lz.Contains(new Zly())); } catch (InvalidOperationException e) { Console.WriteLine("wyjatek: " + e.Message); }

        var r1 = new Ref(); var r2 = new Ref();
        Console.WriteLine(r1.Equals(r2) + " " + r1.Equals(r1) + " " + (r1.GetHashCode() == r1.GetHashCode()));

        object s1 = "abc";
        Console.WriteLine(s1 == (object)"abc");
        Object duze = 42;
        Console.WriteLine(duze);
        Console.WriteLine(ReferenceEquals(s1, s1) + " " + ReferenceEquals(1, 1));
        Console.WriteLine(s1.GetHashCode() == "abc".GetHashCode());

        object kk = new Klucz(2, "b");
        Klucz k2 = (Klucz)kk;
        k2.A = 99;
        Console.WriteLine(((Klucz)kk).A + " " + k2.A);
        Console.WriteLine(o as string ?? "nie string");
        object[] tab = new object[2];
        Console.WriteLine(tab[0] == null);
        string w = o switch { int => "int", double x when x > 3 => "duzy double", _ => "inne" };
        Console.WriteLine(w);

        var bazy = new List<Baza> { new Baza { Id = 1 }, new Baza { Id = 2 }, new Baza { Id = 1 } };
        Console.WriteLine(bazy.Where(q => q.Id > 0).Contains(new Baza { Id = 2 }) + " " + bazy.Distinct().Count());
    }
}
