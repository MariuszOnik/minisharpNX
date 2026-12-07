// IEnumerable<T> i IEnumerator<T>: iteratory z yield return (leniwe), własne kolekcje, foreach, MoveNext/Current
using System;
using System.Collections;
using System.Collections.Generic;

class Zakres : IEnumerable<int> {
    int od, ile;
    public Zakres(int o, int i) { od = o; ile = i; }
    public IEnumerator<int> GetEnumerator() { for (int i = 0; i < ile; i++) yield return od + i; }
    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
}

class Program {
    static IEnumerable<int> Kwadraty(int n) {
        for (int i = 1; i <= n; i++) yield return i * i;
    }
    static IEnumerable<string> Slowa() { yield return "ala"; yield return "ma"; yield break; }
    static IEnumerable<int> Naturalne() { int i = 0; while (true) yield return i++; }
    static int Suma(IEnumerable<int> s) { int w = 0; foreach (int x in s) w += x; return w; }
    static List<T> DoListy<T>(IEnumerable<T> s) { List<T> l = new List<T>(); foreach (T x in s) l.Add(x); return l; }
    static IEnumerable<T> Gdzie<T>(IEnumerable<T> s, Func<T, bool> f) { foreach (T x in s) if (f(x)) yield return x; }
    static IEnumerable<T> Wez<T>(IEnumerable<T> s, int n) {
        if (n <= 0) yield break;
        foreach (T x in s) { yield return x; if (--n == 0) yield break; }
    }
    static void Main() {
        foreach (int k in Kwadraty(4)) Console.Write(k + " ");
        Console.WriteLine();
        var kw = Kwadraty(3);
        Console.WriteLine(Suma(kw) + " " + Suma(kw));
        Console.WriteLine(Suma(new List<int> { 1, 2, 3 }) + " " + Suma(new int[] { 5, 5 }) + " " + Suma(new Zakres(10, 3)));
        Console.WriteLine(string.Join(",", DoListy(Slowa())) + " " + DoListy("żółw").Count);
        Console.WriteLine(string.Join(",", DoListy(Wez(Gdzie(Naturalne(), x => x % 3 == 0), 5))));
        foreach (var z in new Zakres(1, 3)) Console.Write(z);
        Console.WriteLine();
        IEnumerator<int> e = Kwadraty(2).GetEnumerator();
        while (e.MoveNext()) Console.Write(e.Current + ";");
        var le = new List<string> { "x", "y" }.GetEnumerator();
        while (le.MoveNext()) Console.Write(le.Current);
        Console.WriteLine();
        IEnumerable<string> o = null;
        IEnumerable<int> pusty = new List<int>();
        Console.WriteLine(Suma(pusty) + " " + (o == null));
    }
}
