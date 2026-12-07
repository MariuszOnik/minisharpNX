// IEnumerable<T>: rekurencja iteratorów, klasa generyczna, wyjątek z iteratora, kowariancja, struktury, domknięcia, GC
using System;
using System.Collections;
using System.Collections.Generic;

class Wezel {
    public int W; public Wezel L, P;
    public Wezel(int w, Wezel l = null, Wezel p = null) { W = w; L = l; P = p; }
    public IEnumerable<int> Inorder() {
        if (L != null) foreach (int x in L.Inorder()) yield return x;
        yield return W;
        if (P != null) foreach (int x in P.Inorder()) yield return x;
    }
}
class Zbior<T> : IEnumerable<T> {
    List<T> el = new List<T>();
    public void Dodaj(T x) { el.Add(x); }
    public IEnumerator<T> GetEnumerator() { for (int i = el.Count - 1; i >= 0; i--) yield return el[i]; }
    IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
}
class Zwierze { public string Imie; public Zwierze(string i) { Imie = i; } }
class Kot : Zwierze { public Kot(string i) : base(i) { } }
struct P2 { public int X; public P2(int x) { X = x; } }

class Program {
    static IEnumerable<int> Zly() { yield return 1; throw new InvalidOperationException("bum"); }
    static IEnumerable<P2> Punkty() { P2 p = new P2(1); yield return p; p.X = 5; yield return p; }
    static IEnumerable<Func<int>> Funkcje() { for (int i = 0; i < 3; i++) { int k = i; yield return () => k * 10; } }
    static IEnumerable<int> Duzo() { for (int i = 0; i < 200000; i++) yield return i; }
    static void Main() {
        var t = new Wezel(4, new Wezel(2, new Wezel(1), new Wezel(3)), new Wezel(6, null, new Wezel(7)));
        foreach (int x in t.Inorder()) Console.Write(x);
        Console.WriteLine();
        var z = new Zbior<string>(); z.Dodaj("a"); z.Dodaj("b"); z.Dodaj("c");
        foreach (string s in z) Console.Write(s);
        Console.WriteLine();
        try { foreach (int x in Zly()) Console.Write(x + " "); }
        catch (InvalidOperationException e) { Console.WriteLine("złapany: " + e.Message); }
        IEnumerable<Zwierze> zw = new List<Kot> { new Kot("Mruczek"), new Kot("Filemon") };
        foreach (Zwierze a in zw) Console.Write(a.Imie + " ");
        Console.WriteLine();
        List<P2> lp = new List<P2>();
        foreach (P2 p in Punkty()) lp.Add(p);
        Console.WriteLine(lp[0].X + " " + lp[1].X);
        foreach (var f in Funkcje()) Console.Write(f() + " ");
        Console.WriteLine();
        long2();
        int n = 0;
        foreach (int x in Duzo()) { if (x == 150000) break; n++; }
        Console.WriteLine(n);
        foreach (char ch in (IEnumerable<char>)"kot") Console.Write(ch + ".");
        Console.WriteLine();
    }
    static void long2() {
        string acc = "";
        foreach (int x in Duzo()) { if (x % 50000 == 0) acc += x + ";"; }
        Console.WriteLine(acc);
    }
}
