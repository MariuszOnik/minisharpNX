using System;
using System.Collections.Generic;

class Gracz
{
    public string Imie = "?";
    public int Zycie { get; set; } = 3;
    public float Predkosc;
    public List<string> Rzeczy = new List<string>();
    public override string ToString() => Imie + " " + Zycie + " " + Predkosc + " [" + string.Join(", ", Rzeczy) + "]";
}

struct Punkt
{
    public int X, Y;
    public Punkt(int x) { X = x; Y = 0; }
}

class Para<T>
{
    public T A, B;
}

class Program
{
    static int Suma(params int[] liczby)
    {
        int s = 0;
        foreach (int x in liczby) s += x;
        return s;
    }
    static string Wypisz(string sep, params string[] s) => string.Join(sep, s);
    static string Ktora(int a, int b) => "dwa inty";
    static string Ktora(params int[] a) => "params " + a.Length;

    static void Main()
    {
        var g = new Gracz { Imie = "Ala", Zycie = 5 };
        Console.WriteLine(g);
        var h = new Gracz() { Predkosc = 2.5f, Rzeczy = new List<string> { "miecz", "tarcza" } };
        Console.WriteLine(h);
        Console.WriteLine(new Gracz { });
        Punkt p = new Punkt(7) { Y = 9 };
        Console.WriteLine(p.X + "," + p.Y);
        var para = new Para<string> { A = "x", B = "y" };
        Console.WriteLine(para.A + para.B);
        var lista = new List<Gracz> { new Gracz { Imie = "Ola" }, new Gracz { Imie = "Ela", Zycie = 1 } };
        foreach (Gracz x in lista) Console.WriteLine(x.Imie + x.Zycie);

        Console.WriteLine(Suma() + " " + Suma(1) + " " + Suma(1, 2, 3) + " " + Suma(new int[] { 4, 5 }));
        Console.WriteLine(Wypisz("-", "a", "b", "c") + " " + Wypisz("+"));
        Console.WriteLine(Ktora(1, 2) + " / " + Ktora(1, 2, 3) + " / " + Ktora(1));

        Console.WriteLine(nameof(g) + " " + nameof(Gracz.Zycie) + " " + nameof(Main) + " " + nameof(Console));
    }
}
