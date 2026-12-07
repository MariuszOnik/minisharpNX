using System;
using System.Collections.Generic;

class Plansza
{
    int[,] pola;
    public int W, H;
    public Plansza(int w, int h) { W = w; H = h; pola = new int[w, h]; }
    public int this[int x, int y]
    {
        get { return x < 0 || y < 0 || x >= W || y >= H ? -1 : pola[x, y]; }
        set { pola[x, y] = value; }
    }
}

class Slownik
{
    Dictionary<string, int> d = new Dictionary<string, int>();
    public int this[string k]
    {
        get => d.ContainsKey(k) ? d[k] : 0;
        set => d[k] = value;
    }
    public int Count => d.Count;
}

struct Wektor
{
    public float X, Y;
    public Wektor(float x, float y) { X = x; Y = y; }
    public float this[int i] => i == 0 ? X : Y;
}

interface IKolekcja
{
    string this[int i] { get; }
}

class Lista : IKolekcja
{
    List<string> s = new List<string> { "a", "b", "c" };
    public virtual string this[int i] { get { return s[i]; } }
}

class Wielkie : Lista
{
    public override string this[int i] { get { return base[i].ToUpper(); } }
}

class Program
{
    static void Main()
    {
        var p = new Plansza(3, 2);
        p[1, 1] = 7;
        p[2, 0] = p[1, 1] + 1;
        Console.WriteLine(p[1, 1] + " " + p[2, 0] + " " + p[5, 5]);

        var s = new Slownik();
        s["ala"] = 3;
        s["ala"] += 2;
        s["ola"]++;
        Console.WriteLine(s["ala"] + " " + s["ola"] + " " + s["nikt"] + " " + s.Count);

        var w = new Wektor(1.5f, 2.5f);
        Console.WriteLine(w[0] + w[1]);

        IKolekcja k = new Wielkie();
        Console.WriteLine(k[0] + new Lista()[1] + k[2]);
    }
}
