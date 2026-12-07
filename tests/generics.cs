// Własne klasy generyczne: Stos<T>, Para<K, V>, struktura generyczna, dziedziczenie, default(T), pola statyczne
using System;
using System.Collections.Generic;

class Stos<T> {
    T[] items = new T[2];
    int count;
    public static int Utworzone;

    public Stos() { Utworzone++; }

    public int Count => count;

    public void Push(T x) {
        if (count == items.Length) {
            T[] wieksza = new T[items.Length * 2];
            for (int i = 0; i < count; i++) wieksza[i] = items[i];
            items = wieksza;
        }
        items[count++] = x;
    }

    public T Pop() {
        if (count == 0) throw new InvalidOperationException("Stos jest pusty");
        T x = items[--count];
        items[count] = default(T);
        return x;
    }

    public T Peek() => count > 0 ? items[count - 1] : default;

    public Stos<T> Kopia() {
        Stos<T> s = new Stos<T>();
        for (int i = 0; i < count; i++) s.Push(items[i]);
        return s;
    }
}

class Para<K, V> {
    public K Klucz { get; set; }
    public V Wartosc { get; set; }
    public Para(K k, V v) { Klucz = k; Wartosc = v; }
    public override string ToString() => "(" + Klucz + ", " + Wartosc + ")";
}

struct Pudelko<T> {
    public T Wartosc;
    public bool Pelne;
    public Pudelko(T w) { Wartosc = w; Pelne = true; }
}

class Wezel<T> {
    public T Wartosc;
    public Wezel<T> Nastepny;
    public Wezel(T w, Wezel<T> n) { Wartosc = w; Nastepny = n; }
}

class Lista<T> {
    Wezel<T> glowa;
    public void Dodaj(T x) { glowa = new Wezel<T>(x, glowa); }
    public List<T> DoListy() {
        List<T> wynik = new List<T>();
        for (Wezel<T> w = glowa; w != null; w = w.Nastepny) wynik.Insert(0, w.Wartosc);
        return wynik;
    }
}

class Zwierze { public string Imie; public Zwierze(string i) { Imie = i; } }

class StosInt : Stos<int> {
    public int Suma() {
        int s = 0;
        Stos<int> k = Kopia();
        while (k.Count > 0) s += k.Pop();
        return s;
    }
}

class Program {
    static void Main() {
        Stos<int> a = new Stos<int>();
        for (int i = 1; i <= 5; i++) a.Push(i * 10);
        Console.WriteLine(a.Count + " " + a.Peek());
        Console.WriteLine(a.Pop() + " " + a.Pop() + " " + a.Count);

        var s = new Stos<string>();
        s.Push("ala"); s.Push("ma"); s.Push("kota");
        Console.WriteLine(s.Pop() + s.Pop() + s.Pop());
        Console.WriteLine(s.Peek() == null);
        try { s.Pop(); } catch (InvalidOperationException e) { Console.WriteLine("blad: " + e.Message); }

        // osobne pola statyczne dla Stos<int> i Stos<string>
        Console.WriteLine(Stos<int>.Utworzone + " " + Stos<string>.Utworzone);

        var p = new Para<string, int>("wiek", 7);
        p.Wartosc++;
        Console.WriteLine(p);
        Para<int, List<string>> q = new Para<int, List<string>>(1, new List<string> { "x", "y" });
        Console.WriteLine(q.Klucz + " " + q.Wartosc.Count);

        Pudelko<float> b = new Pudelko<float>(2.5f);
        Pudelko<float> c = b;
        c.Wartosc = 1;
        Console.WriteLine(b.Wartosc + " " + c.Wartosc + " " + b.Pelne);
        Pudelko<Zwierze> pusty = default;
        Console.WriteLine(pusty.Pelne + " " + (pusty.Wartosc == null));

        var l = new Lista<Zwierze>();
        l.Dodaj(new Zwierze("Burek")); l.Dodaj(new Zwierze("Mruczek"));
        foreach (Zwierze z in l.DoListy()) Console.Write(z.Imie + " ");
        Console.WriteLine();

        Stos<Stos<int>> ss = new Stos<Stos<int>>();
        ss.Push(a); ss.Push(new Stos<int>());
        Console.WriteLine(ss.Count + " " + ss.Pop().Count + " " + ss.Peek().Count);

        StosInt si = new StosInt();
        si.Push(1); si.Push(2); si.Push(3);
        Console.WriteLine(si.Suma() + " " + si.Count);

        Console.WriteLine(default(int) + " " + default(bool) + " " + (default(string) == null));
        Stos<char>[] tab = new Stos<char>[2];
        Console.WriteLine(tab[0] == null);
    }
}
