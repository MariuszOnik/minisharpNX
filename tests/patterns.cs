// Dopasowanie wzorców: case Typ x when, wzorce stałych, relacyjne (< >), and/or/not, właściwości { X: 0 }, var, _, wyrażenie switch
using System;
using System.Collections.Generic;

abstract class Ksztalt { }
class Kolo : Ksztalt { public float R; public Kolo(float r) { R = r; } }
class Prost : Ksztalt { public int W, H; public Prost(int w, int h) { W = w; H = h; } }
class Boss : Prost { public string Imie = "Boss"; public Boss() : base(9, 9) { } }
struct Pkt { public int X, Y; public Pkt(int x, int y) { X = x; Y = y; } }
enum Kier { Gora, Dol, Lewo, Prawo }

class Program {
    static string Opis(Ksztalt k) {
        switch (k) {
            case Kolo c when c.R > 10: return "duże koło";
            case Kolo c: return "koło " + c.R;
            case Boss b: return "boss " + b.Imie;
            case Prost { W: 0 } : return "płaski";
            case Prost p when p.W == p.H: return "kwadrat " + p.W;
            case Prost p: return "prostokąt " + p.W + "x" + p.H;
            case null: return "nic";
            default: return "?";
        }
    }
    static string Ocena(int pkt) => pkt switch {
        < 0 => throw new ArgumentException("ujemne"),
        0 => "zero",
        >= 1 and <= 50 => "słabo",
        > 50 and < 90 => "dobrze",
        90 or 100 => "super",
        _ => "inne"
    };
    static string Gdzie(Pkt p) => p switch {
        { X: 0, Y: 0 } => "środek",
        { X: 0 } => "oś Y",
        { Y: 0 } => "oś X",
        { X: > 0, Y: > 0 } => "I ćwiartka",
        _ => "gdzieś"
    };
    static int Ruch(Kier k) => k switch { Kier.Gora => -1, Kier.Dol => 1, _ => 0 };
    static void Main() {
        Ksztalt[] t = { new Kolo(20), new Kolo(2), new Boss(), new Prost(0, 5), new Prost(3, 3), new Prost(2, 7), null };
        foreach (var k in t) Console.WriteLine(Opis(k));
        foreach (int x in new[] { 0, 30, 70, 90, 95 }) Console.Write(Ocena(x) + ";");
        Console.WriteLine();
        try { Ocena(-5); } catch (ArgumentException e) { Console.WriteLine("wyjątek: " + e.Message); }
        Console.WriteLine(Gdzie(new Pkt(0, 0)) + " " + Gdzie(new Pkt(0, 4)) + " " + Gdzie(new Pkt(3, 0)) + " " + Gdzie(new Pkt(1, 1)) + " " + Gdzie(new Pkt(-1, 1)));
        Console.WriteLine(Ruch(Kier.Gora) + " " + Ruch(Kier.Dol) + " " + Ruch(Kier.Lewo));
        object2();
        int n = 7;
        if (n is > 5 and < 10) Console.WriteLine("między");
        if (n is not 3) Console.WriteLine("nie trzy");
        string s = null;
        if (s is null) Console.WriteLine("null");
        s = "kot";
        if (s is string tekst && tekst.Length == 3) Console.WriteLine("tekst " + tekst);
        if (s is { Length: 3 }) Console.WriteLine("długość 3");
        Ksztalt kk = new Boss();
        if (kk is Prost { W: 9 } pp) Console.WriteLine("prost " + pp.H);
        if (kk is not Kolo) Console.WriteLine("nie koło");
        var opis = kk switch { Kolo => "koło", Boss bb when bb.Imie == "Boss" => "BOSS", _ => "?" };
        Console.WriteLine(opis);
        char ch = 'x';
        Console.WriteLine(ch switch { >= 'a' and <= 'z' => "mała", >= 'A' and <= 'Z' => "duża", _ => "inny" });
        try { int z = 5; string r = z switch { 1 => "a", 2 => "b" }; } catch (InvalidOperationException e) { Console.WriteLine(e.Message); }
        switch ("ala") { case "ola": Console.WriteLine("ola"); break; case "ala": case "ela": Console.WriteLine("ala/ela"); break; }
        switch (3) { default: Console.WriteLine("def"); break; case 1: Console.WriteLine("1"); break; }
        switch (1) { default: Console.WriteLine("def"); break; case 1: Console.WriteLine("1"); break; }
        var l = new List<int> { 1, 2 };
        Console.WriteLine(l switch { { Count: 0 } => "pusta", { Count: var c } => "ma " + c });
    }
    static void object2() {
        Ksztalt k = new Kolo(1);
        string r = k is Kolo { R: 1 } ? "R=1" : "inne";
        Console.WriteLine(r);
    }
}
