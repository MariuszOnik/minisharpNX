// LINQ: Where, Select, OrderBy, First, Any, All, Count, Sum, Min, Max, Average, Distinct, Skip, Take, Aggregate...; metody rozszerzające; new[] { }
using System;
using System.Linq;
using System.Collections.Generic;

class Gracz { public string Imie; public int Punkty; public Gracz(string i, int p) { Imie = i; Punkty = p; } }

static class Rozszerzenia {
    public static int Kwadrat(this int x) => x * x;
    public static string Krzycz(this string s) => s.ToUpper() + "!";
}

class Program {
    static void Main() {
        List<int> l = new List<int> { 5, 3, 8, 1, 9, 2 };
        Console.WriteLine(string.Join(",", l.Where(x => x > 3)));
        Console.WriteLine(string.Join(",", l.Select(x => x * 10).ToList()));
        Console.WriteLine(string.Join(",", l.OrderBy(x => x)) + " | " + string.Join(",", l.OrderByDescending(x => x)));
        Console.WriteLine(l.First() + " " + l.First(x => x > 6) + " " + l.FirstOrDefault(x => x > 100) + " " + l.Last());
        Console.WriteLine(l.Any() + " " + l.Any(x => x > 8) + " " + l.All(x => x > 0) + " " + l.Count() + " " + l.Count(x => x % 2 == 0));
        Console.WriteLine(l.Sum() + " " + l.Min() + " " + l.Max() + " " + l.Average());
        int[] t = { 4, 4, 2, 7 };
        Console.WriteLine(t.Sum() + " " + t.Distinct().Count() + " " + string.Join(",", t.Reverse()) + " " + t.Contains(7));
        int[] t2 = t.Where(x => x != 4).ToArray();
        Console.WriteLine(t2.Length + " " + t2[1]);
        var gracze = new List<Gracz> { new Gracz("Ala", 30), new Gracz("Ola", 50), new Gracz("Ela", 10) };
        Console.WriteLine(string.Join(", ", gracze.OrderBy(g => g.Punkty).Select(g => g.Imie)));
        Console.WriteLine(string.Join(", ", gracze.OrderBy(g => g.Imie).Select(g => g.Imie + ":" + g.Punkty)));
        Console.WriteLine(gracze.Sum(g => g.Punkty) + " " + gracze.Max(g => g.Punkty) + " " + gracze.MaxBy(g => g.Punkty).Imie + " " + gracze.Average(g => g.Punkty));
        Console.WriteLine(string.Join(" ", Enumerable.Range(1, 5).Select(x => x.Kwadrat())));
        Console.WriteLine("kot".Krzycz() + " " + 7.Kwadrat() + " " + "abracadabra".Count(c => c == 'a'));
        Console.WriteLine(string.Join(",", Enumerable.Range(1, 100).Where(x => x % 7 == 0).Skip(2).Take(3)));
        Console.WriteLine(l.Aggregate((a, b) => a * b) + " " + l.Aggregate("", (s, x) => s + x));
        Console.WriteLine(string.Join(",", new[] { "ala", "ma", "kota" }.SelectMany(s => s.ToCharArray2()).Distinct()));
        try { new List<int>().First(); } catch (InvalidOperationException e) { Console.WriteLine(e.Message); }
        var q = l.Where(x => x > 4);
        l.Add(100);
        Console.WriteLine(q.Count());
    }
}
static class Pom { public static IEnumerable<char> ToCharArray2(this string s) { foreach (char c in s) yield return c; } }
