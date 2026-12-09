// IsoMapa bez ekranu: mapa zbudowana w kodzie, zapis, wczytanie ze skryptami, Start / Update, Dotkniety, ZmienSprajt, Usun
using IsoMapa;
using System.IO;

class Licznik : IsoObiekt
{
    public int Ile;
    public override void Start() { Console.WriteLine("start " + Wlasciwosc("nazwa")); }
    public override void Update() { Ile++; PrzesunO(0.5f, 0, 0); }
    public override void Dotkniety() { ZmienSprajt(8); }
}

class Program
{
    static IsoObiekt Nowy(string n) { return n == "Licznik" ? new Licznik() : null; }

    static void Main()
    {
        Mapa m = Mapa.Nowa("iso.json");
        for (int x = 0; x < 3; x++) m.Dodaj("miasto.png", 5, x, 0, 0);
        IsoObiekt l = m.Dodaj("miasto.png", 7, 1, 1, 0, "Licznik");
        l.Wlasciwosci["nazwa"] = "pierwszy";
        m.Dodaj("miasto.png", 4, 2, 2, 0, "Nieznany");
        m.Zapisz("test_mapa.json");
        Console.WriteLine(File.ReadAllText("test_mapa.json"));

        Mapa w = Mapa.Wczytaj("test_mapa.json", Nowy);
        File.Delete("test_mapa.json");
        Console.WriteLine("obiektow: " + w.Obiekty.Count);
        Licznik k = (Licznik)w.Obiekty[3];
        w.Update(); w.Update();
        Console.WriteLine("update: " + k.Ile + ", x = " + k.X + ", cialo x = " + k.Cialo.X);
        k.Dotkniety();
        Console.WriteLine("sprajt: " + k.Sprajt.Komorka + ", pudelko z: " + k.Cialo.SizeZ);
        Console.WriteLine("nieznany skrypt: " + w.Obiekty[4].Skrypt + " " + (w.Obiekty[4] is Licznik));
        Vector3 p = w.Pole(w.Swiat.CameraX, w.Swiat.CameraY);
        Console.WriteLine("pole pod kamera: " + p.x + ", " + p.y);
        w.Usun(w.Obiekty[0]);
        Console.WriteLine("po usunieciu: " + w.Obiekty.Count + ", w swiecie: " + w.Swiat.Count);
    }
}
