// LINQ: przeciążenia z lambdą (Sum int/float), napisy, IComparable, grupy metod, ToDictionary, Repeat, Empty
using System;
using System.Linq;
using System.Collections.Generic;

class Wynik : IComparable<Wynik> {
    public int P; public Wynik(int p) { P = p; }
    public int CompareTo(Wynik o) => P.CompareTo(o.P);
    public override string ToString() => "W" + P;
}
class Program {
    static bool Parzysta(int x) => x % 2 == 0;
    static void Main() {
        var slowa = new List<string> { "gruszka", "ananas", "banan", "kiwi" };
        Console.WriteLine(slowa.Max() + " " + slowa.Min() + " " + slowa.OrderBy(s => s.Length).First() + " " + slowa.Sum(s => s.Length));
        Console.WriteLine(slowa.Sum(s => s.Length * 0.5f) + " " + slowa.Select(s => s.Length).Sum());
        Console.WriteLine(string.Join(" ", slowa.OrderBy(s => s)));
        var w = new List<Wynik> { new Wynik(3), new Wynik(9), new Wynik(1) };
        Console.WriteLine(w.Max() + " " + w.Min() + " " + string.Join(",", w.OrderByDescending(x => x)));
        Func<int, bool> f = Parzysta;
        Console.WriteLine(string.Join(",", Enumerable.Range(1, 10).Where(f)));
        Console.WriteLine(string.Join(",", Enumerable.Range(1, 10).Where(Parzysta).Select(x => x * x)));
        var d = slowa.ToDictionary(s => s[0]);
        Console.WriteLine(d['k'] + " " + d.Count);
        float[] fl = { 1.5f, 2.5f };
        Console.WriteLine(fl.Sum() + " " + fl.Average() + " " + fl.Max());
        Console.WriteLine(string.Join(",", Enumerable.Repeat("x", 3)) + " " + Enumerable.Empty<int>().Count());
        var pary = new[] { 1, 2, 3 }.Select(x => new Wynik(x * 2)).ToList();
        Console.WriteLine(pary.Count + " " + pary[2]);
        Console.WriteLine(slowa.Where(s => s.Contains("an")).Count() + " " + slowa.Any(s => s.StartsWith("k")));
        Console.WriteLine(string.Join("|", slowa.Select((s) => s.ToUpper()).Where(s => s.Length > 4).OrderBy(s => s.Length)));
        Console.WriteLine(slowa.ElementAt(2) + " " + slowa.Last(s => s.Length > 5) + " " + slowa.SkipWhile(s => s.Length > 5).First());
    }
}
