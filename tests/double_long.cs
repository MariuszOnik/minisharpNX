using System;
using System.Collections.Generic;
using System.Linq;

class Program
{
    static double Half(double x) => x / 2;
    static long Square(long x) => x * x;
    static string Kind(float x) => "float";
    static string Kind(double x) => "double";

    static void Main()
    {
        // double: 64 bits, printed like .NET (shortest text that reads back the same)
        double a = 0.1 + 0.2;
        Console.WriteLine(a);
        Console.WriteLine(1.0 / 3);
        Console.WriteLine(Math.PI);
        Console.WriteLine(Math.Sqrt(2));
        Console.WriteLine(1e15 + " " + 1e14 + " " + 0.0001 + " " + 0.00001 + " " + 123.5e20);
        Console.WriteLine(2.0 + " " + (-0.5) + " " + 1.5e-7);
        Console.WriteLine(double.MaxValue + " " + double.NaN + " " + (1 / 0.0) + " " + (-1 / 0.0));
        Console.WriteLine(Half(5) + " " + Half(0.5f));
        var v = 2.5;
        Console.WriteLine(Kind(v) + " " + Kind(2.5f) + " " + Kind(2.5));

        // float stays float; a double literal may still go into a float (MiniSharp)
        float f = 0.1f + 0.2f;
        float g = 0.5;
        float h = g * 0.5;
        Console.WriteLine(f + " " + g + " " + h);
        Console.WriteLine((float)Math.Sin(0) + " " + Mathf.Sin(0) + " " + (int)Math.Round(2.5) + " " + (int)Math.Round(3.5));
        double d = f;
        Console.WriteLine(d > 0.3 ? "wider" : "same");

        // long: 64-bit integers
        long big = 3000000000;
        long l = int.MaxValue;
        l++;
        Console.WriteLine(big + " " + l + " " + Square(100000) + " " + (big * 3));
        Console.WriteLine(long.MaxValue + " " + long.MinValue + " " + (long.MaxValue + 1));
        Console.WriteLine((1L << 40) + " " + (big >> 1) + " " + (big & 0xFF) + " " + (-big % 7) + " " + (big / -7));
        int back = (int)big;
        Console.WriteLine(back + " " + (int)(big / 1000) + " " + (long)2.9 + " " + (long)-2.9 + " " + (double)big);
        Console.WriteLine(long.Parse("-9000000000") + " " + double.Parse("2.25") + " " + Math.Abs(-5L) + " " + Math.Max(3L, 7));
        long parsed;
        Console.WriteLine(long.TryParse("12345678901", out parsed) + " " + parsed);
        double dp;
        Console.WriteLine(double.TryParse("x", out dp) + " " + dp);

        // in collections, generics, comparisons
        var ds = new List<double> { 2.5, 0.5, 1.25 };
        ds.Sort();
        Console.WriteLine(string.Join(", ", ds) + " sum " + ds.Sum() + " avg " + ds.Average());
        long[] ls = new long[3];
        ls[1] = 5000000000;
        Console.WriteLine(ls[0] + " " + ls[1] + " " + ls.Max());
        var dict = new Dictionary<long, string> { [10000000000] = "dziesięć miliardów" };
        Console.WriteLine(dict[10000000000]);
        Console.WriteLine(2.5.CompareTo(1.0) + " " + 5L.CompareTo(7L) + " " + (0.1 + 0.2 == 0.3) + " " + (3L == 3));
        double x = 7;
        x /= 2;
        x++;
        Console.WriteLine(x + " " + -x + " " + (x % 2));
        Console.WriteLine($"{1.0 / 8} {big}");
    }
}
