// Klasy generyczne: interfejs generyczny, where, przestrzeń nazw, lambdy w klasie generycznej
using System;
using System.Collections.Generic;
using Kolekcje;

namespace Kolekcje {
    interface IKontener<T> {
        void Dodaj(T x);
        int Ile { get; }
    }

    class Worek<T> : IKontener<T> where T : class {
        List<T> rzeczy = new List<T>();
        public void Dodaj(T x) { rzeczy.Add(x); }
        public int Ile => rzeczy.Count;
        public List<T> Gdzie(Func<T, bool> warunek) {
            List<T> wynik = new List<T>();
            rzeczy.ForEach(x => { if (warunek(x)) wynik.Add(x); });
            return wynik;
        }
    }
}

class Para<A, B> where A : notnull {
    public A Pierwszy; public B Drugi;
    public static Para<A, B> Utworz(A a, B b) {
        Para<A, B> p = new Para<A, B>();
        p.Pierwszy = a; p.Drugi = b;
        return p;
    }
    public Para<B, A> Zamien() => Para<B, A>.Utworz(Drugi, Pierwszy);
}

class Licznik<T> where T : notnull {
    public static int Ile;
    public static void Dodaj() { Ile++; }
}

class Program {
    static int Policz(IKontener<string> k) => k.Ile;

    static void Main() {
        Worek<string> w = new Worek<string>();
        w.Dodaj("jablko"); w.Dodaj("gruszka"); w.Dodaj("arbuz");
        Console.WriteLine(Policz(w));
        foreach (string s in w.Gdzie(x => x.Length > 5)) Console.Write(s + " ");
        Console.WriteLine();

        var p = Para<int, string>.Utworz(5, "piec");
        Para<string, int> z = p.Zamien();
        Console.WriteLine(z.Pierwszy + " " + z.Drugi);

        Licznik<int>.Dodaj(); Licznik<int>.Dodaj(); Licznik<bool>.Dodaj();
        Console.WriteLine(Licznik<int>.Ile + " " + Licznik<bool>.Ile + " " + Licznik<string>.Ile);

        Kolekcje.Worek<int[]> tablice = new Kolekcje.Worek<int[]>();
        tablice.Dodaj(new int[] { 1, 2 });
        Console.WriteLine(tablice.Ile);
    }
}
