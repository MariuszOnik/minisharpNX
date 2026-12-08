// Named arguments: f(dy: 1, dx: 2), mixed with positional ones, defaults, overloads, constructors, out and params.
class Punkt
{
    public int X, Y;
    public string Nazwa;
    public Punkt(int x = 0, int y = 0, string nazwa = "P") { X = x; Y = y; Nazwa = nazwa; }
    public override string ToString() => Nazwa + "(" + X + ", " + Y + ")";
}

class Baza
{
    protected string opis;
    public Baza(string opis, int poziom = 1) { this.opis = opis + "/" + poziom; }
}
class Pochodna : Baza
{
    public Pochodna() : base(poziom: 7, opis: "boss") { }
    public string Opis => opis;
}

static class Ext
{
    public static string Powtorz(this string s, int razy = 2, string sep = "") => string.Join(sep, Enumerable.Repeat(s, razy));
}

class Program
{
    static int licznik = 0;
    static int Nastepny(string kto) { licznik++; Console.Write(kto + licznik + " "); return licznik; }

    static string Ruch(int dx, int dy) => "dx=" + dx + " dy=" + dy;
    static string Okno(string tytul, int szer = 640, int wys = 480, bool pelny = false) => tytul + " " + szer + "x" + wys + (pelny ? " pelny" : "");
    static string Opis(int a) => "int " + a;
    static string Opis(string a) => "string " + a;
    static string Opis(int a, int b = 5) => "int,int " + a + " " + b;
    static bool Dziel(int a, int b, out int wynik) { wynik = b == 0 ? 0 : a / b; return b != 0; }
    static int Suma(string etykieta, params int[] liczby) { int s = 0; foreach (int x in liczby) s += x; Console.Write(etykieta + ":"); return s; }
    void Metoda(int a, string b) { Console.WriteLine("instancja " + a + " " + b); }

    static void Main()
    {
        Console.WriteLine(Ruch(dy: 1, dx: 2));
        Console.WriteLine(Ruch(3, dy: 4));
        Console.WriteLine(Ruch(dx: 5, 6));
        Console.WriteLine(Okno("Gra", wys: 720));
        Console.WriteLine(Okno(pelny: true, tytul: "Menu"));
        Console.WriteLine(Okno("X", 800, pelny: true, wys: 600));
        Console.WriteLine(new Punkt(y: 3));
        Console.WriteLine(new Punkt(nazwa: "Q", x: 9));
        Console.WriteLine(new Pochodna().Opis);
        Console.WriteLine(Opis(a: 1) + " | " + Opis(a: "x") + " | " + Opis(b: 2, a: 1));
        if (Dziel(b: 4, a: 17, wynik: out int w)) Console.WriteLine("17/4 = " + w);
        Console.WriteLine(Suma(etykieta: "s", liczby: new[] { 1, 2, 3 }));
        Console.WriteLine("ab".Powtorz(sep: "-", razy: 3) + " " + "x".Powtorz(sep: "+"));
        new Program().Metoda(b: "B", a: 1);
        // arguments are evaluated in the order they are written, not in the order of the parameters
        Console.WriteLine(Ruch(dy: Nastepny("y"), dx: Nastepny("x")));
        var p = new Punkt(nazwa: "N" + Nastepny("n"), x: Nastepny("x"));
        Console.WriteLine(p);
    }
}
