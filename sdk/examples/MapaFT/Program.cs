// Mapa z Fallout Tactics: import misji (.mis) z kaflami (.til z tiles_0.bos) i przeglądarka.
// Czytnik formatu jest w czytnik/FtMapa.cs (dołączony przez uses.txt); mapę wczytuje i rysuje biblioteka IsoMapa.
//
// Pliki gry nie są częścią przykładu. Skopiuj obok Program.cs misję, np. mission01.mis (z gry:
// core/campaigns/missions/core/) i archiwum kafli core/tiles_0.bos; na PC program weźmie je też wprost z gry.
// Pierwsze uruchomienie zamienia misję na folder <misja>/: arkusze kafli kafle_N.png, katalog iso.json i mapa.json
// (to trwa); następne tylko wczytują gotowe. Żeby zaimportować od nowa, usuń <misja>/mapa.json.
//
// Przeglądarka: przeciągnij palcem (albo gałka / krzyżak), zoom suwakiem albo L / R; z prawej pasek z liczbami.
using IsoMapa;
using System.IO;

class Program
{
    static string Misja = "mission01";
    static string Gra = "C:/Program Files (x86)/Steam/steamapps/common/Fallout Tactics/core";

    static Mapa mapa;
    static bool pudelka = false;
    static bool niewidzialne = false;   // "Invisible Tile": blokady z edytora FT, w grze ich nie widać (różowe)
    static float poprzX, poprzY;
    static bool ciagne;

    static void Main()
    {
        string json = Misja + "/mapa.json";
        if (!File.Exists(json)) Importuj(Misja);
        mapa = Mapa.Wczytaj(json);
        Niewidzialne(false);
        Console.WriteLine("mapa: " + mapa.Obiekty.Count + " obiektow");
    }

    // .mis + tiles_0.bos -> <misja>/kafle_N.png, iso.json, mapa.json (kod importu: czytnik/FtImport.cs)
    static void Importuj(string folder)
    {
        string mis = Znajdz(Misja + ".mis", Gra + "/campaigns/missions/core/" + Misja + ".mis");
        string bos = Znajdz("tiles_0.bos", Gra + "/tiles_0.bos");
        Console.WriteLine("misja: " + mis);
        var kafle = new FtBos(bos);
        FtImport.Mapa(File.ReadAllBytes(mis), mis, kafle, folder);
        kafle.Zamknij();
    }

    static string Znajdz(string obok, string wGrze)
    {
        if (File.Exists(obok)) return obok;
        if (File.Exists(wGrze)) return wGrze;
        throw new FileNotFoundException("nie ma " + obok + " (skopiuj go z gry obok Program.cs)");
    }

    static void Niewidzialne(bool widac)
    {
        niewidzialne = widac;
        foreach (MapObject o in mapa.Obiekty)
            if (o.Sprite != null && o.Sprite.Nazwa != null && o.Sprite.Nazwa.Contains("Invisible Tile")) o.IsVisible = widac;
    }

    static void Update()
    {
        // przeciąganie palcem / myszą (dotyk zaczęty na pasku Gui nie przesuwa mapy)
        IsoWorld w = mapa.Swiat;
        if (Input.Touching() && !Gui.ZajmujeDotyk())
        {
            float x = Input.TouchX(), y = Input.TouchY();
            if (ciagne) { w.CameraX += x - poprzX; w.CameraY += y - poprzY; }
            poprzX = x; poprzY = y; ciagne = true;
        }
        else ciagne = false;
        float v = 12;
        w.CameraX -= Input.StickX() * v;
        w.CameraY -= Input.StickY() * v;
        if (Input.Held(Btn.Right)) w.CameraX -= v;
        if (Input.Held(Btn.Left)) w.CameraX += v;
        if (Input.Held(Btn.Down)) w.CameraY -= v;
        if (Input.Held(Btn.Up)) w.CameraY += v;
        if (Input.Pressed(Btn.L)) Zoom(w.Zoom / 1.25f);
        if (Input.Pressed(Btn.R)) Zoom(w.Zoom * 1.25f);
    }

    static void Zoom(float z) { mapa.Zoom(Mathf.Clamp(z, 0.1f, 4), Gfx.Width() / 2, Gfx.Height() / 2); }

    static void Draw()
    {
        Gfx.Clear(Color.Black);
        if (pudelka) mapa.Swiat.DrawAll();
        else mapa.Rysuj();
    }

    static void OnGui()
    {
        if (Gui.Pasek("Mapa", 260))
        {
            Gui.Napis(Misja);
            Gui.Linia();
            Gui.Napis("obiektów: " + mapa.Obiekty.Count);
            Gui.Napis("widać: " + mapa.Widoczne);
            Gui.Napis("par: " + mapa.Swiat.Pairs);
            float z = Gui.Suwak("Zoom", mapa.Swiat.Zoom, 0.1f, 4);
            if (z != mapa.Swiat.Zoom) Zoom(z);
            pudelka = Gui.Zaznacz("Pudełka", pudelka);
            bool n = Gui.Zaznacz("Niewidzialne", niewidzialne);
            if (n != niewidzialne) Niewidzialne(n);
            Gui.Koniec();
        }
    }
}
