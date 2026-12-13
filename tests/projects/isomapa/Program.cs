// IsoMapa bez ekranu: mapa zbudowana w kodzie, zapis, wczytanie ze skryptami, Start / Update, OnTouch, SetSprite, Usun, Events
using IsoMapa;
using System.IO;

class Licznik : MapObject
{
    public int Ile;
    public override void Start() { Console.WriteLine("start " + Prop("nazwa")); }
    public override void Update() { Ile++; MoveBy(0.5f, 0, 0); }
    public override void OnTouch() { SetSprite(8); }
}

class Program
{
    static MapObject Nowy(string n) { return n == "Licznik" ? new Licznik() : null; }

    static void Main()
    {
        Mapa m = Mapa.Nowa("iso.json");
        for (int x = 0; x < 3; x++) m.Dodaj("miasto.png", 5, x, 0, 0);
        MapObject l = m.Dodaj("miasto.png", 7, 1, 1, 0, "Licznik");
        l.Props["nazwa"] = "pierwszy";
        m.Dodaj("miasto.png", 4, 2, 2, 0, "Nieznany");
        m.Zapisz("test_mapa.json");
        Console.WriteLine(File.ReadAllText("test_mapa.json"));

        Mapa w = Mapa.Wczytaj("test_mapa.json", Nowy);
        File.Delete("test_mapa.json");
        Console.WriteLine("obiektow: " + w.Obiekty.Count);
        Licznik k = (Licznik)w.Obiekty[3];
        w.Update(); w.Update();
        Console.WriteLine("update: " + k.Ile + ", x = " + k.X + ", cialo x = " + k.Cialo.X);
        k.Touch();
        Console.WriteLine("sprajt: " + k.Sprajt.Komorka + ", pudelko z: " + k.Cialo.SizeZ);
        Console.WriteLine("nieznany skrypt: " + w.Obiekty[4].Skrypt + " " + (w.Obiekty[4] is Licznik));
        Vector3 p = w.Pole(w.Swiat.CameraX, w.Swiat.CameraY);
        Console.WriteLine("pole pod kamera: " + p.x + ", " + p.y);
        w.Usun(w.Obiekty[0]);
        Console.WriteLine("po usunieciu: " + w.Obiekty.Count + ", w swiecie: " + w.Swiat.Count);

        // zdarzenia: On / Emit / Off, dane, sluchacz obiektu znika z obiektem, ostrzezenia
        Events.Warn = t => Console.WriteLine("ostrzezenie: " + t);
        int ile = 0;
        int a = Events.On("alarm", d => { ile++; Console.WriteLine("alarm: " + d); });
        k.On("alarm", d => Console.WriteLine("licznik slyszy alarm"));
        Console.WriteLine("slucha: " + Events.Count("alarm") + ", uslyszalo: " + Events.Emit("alarm", "pozar"));
        Events.Off(a);
        w.Usun(k);
        Console.WriteLine("po Off i Usun slucha: " + Events.Count("alarm") + ", ile: " + ile);
        Events.Emit("alram");
        Events.Emit("alram");                       // ostrzezenie tylko raz
        Events.Emit(Ev.Use, null);                  // zdarzenie silnika bez sluchaczy: cisza
        Events.On(Ev.Touch, d => Console.WriteLine("dotkniety: " + ((MapObject)d).Skrypt));
        Events.On(Ev.Touch, d => { throw new Exception("blad w sluchaczu"); });
        Events.On(Ev.Touch, d => Console.WriteLine("trzeci sluchacz tez slyszy"));
        w.Obiekty[2].Touch();                       // obiekt z nieznanym skryptem (zwykly MapObject)
    }
}
