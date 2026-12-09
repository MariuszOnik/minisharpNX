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

    // .mis + tiles_0.bos -> <misja>/kafle_N.png, iso.json (katalog: prostokąt, kotwica i pudełko każdego kafla), mapa.json
    static void Importuj(string folder)
    {
        string mis = Znajdz(Misja + ".mis", Gra + "/campaigns/missions/core/" + Misja + ".mis");
        string bos = Znajdz("tiles_0.bos", Gra + "/tiles_0.bos");
        Console.WriteLine("misja: " + mis);
        var nazwy = new List<string>();
        var inst = new List<int>();
        FtCzytnik.Misja(mis, nazwy, inst);
        Console.WriteLine("rodzajow kafli: " + nazwy.Count + ", obiektow: " + inst.Count / 7);

        var bosy = new FtBos(bos);
        var kafle = new List<KafelFT>();
        var obrazki = new List<FtObrazek>();
        int brak = 0, zle = 0;
        for (int i = 0; i < nazwy.Count; i++)
        {
            var k = new KafelFT();
            k.Nazwa = nazwy[i];
            FtObrazek im = null;
            string plik = "tiles/" + nazwy[i] + ".til";
            if (!bosy.Ma(plik)) brak++;
            else
            {
                try { im = FtCzytnik.Kafel(bosy.Czytaj(plik), k); }
                catch (Exception e) { zle++; if (zle <= 5) Console.WriteLine(nazwy[i] + ": " + e.Message); }
            }
            if (im != null) { k.W = im.W; k.H = im.H; }
            kafle.Add(k);
            obrazki.Add(im);
        }
        bosy.Zamknij();
        Console.WriteLine("brak w archiwum: " + brak + ", nieczytelne: " + zle);

        // arkusze i katalog: sprajt = rodzaj kafla (Komorka = jego numer), pudełko FT (x, z, y) -> IsoWorld (SZ, SX, SY)
        int ile = FtArkusze.Ukladaj(kafle);
        Directory.CreateDirectory(folder);
        var meta = new IsoMeta();
        meta.Kafel = 6; meta.Proporcja = 0.5f; meta.Kat = 45; meta.JednostkaZ = 7;
        meta.Obrazy = new List<IsoObraz>();
        for (int a = 0; a < ile; a++)
        {
            var o = new IsoObraz();
            o.Plik = "kafle_" + a + ".png"; o.Skala = 1; o.Sprajty = new List<IsoSprajt>();
            Png.Save(folder + "/" + o.Plik, FtArkusze.Arkusz(a, kafle, obrazki), FtArkusze.Rozmiar, FtArkusze.Rozmiar);
            meta.Obrazy.Add(o);
            Console.WriteLine("arkusz " + o.Plik);
        }
        for (int i = 0; i < kafle.Count; i++)
        {
            KafelFT k = kafle[i];
            if (k.W == 0) continue;
            var s = new IsoSprajt();
            s.Komorka = i; s.Nazwa = k.Nazwa;
            s.KotwicaX = k.KotwicaX; s.KotwicaY = k.KotwicaY;
            s.SX = k.SZ; s.SY = k.SX; s.SZ = k.SY;
            s.PX = k.X; s.PY = k.Y; s.PW = k.W; s.PH = k.H;
            meta.Obrazy[k.Arkusz].Sprajty.Add(s);
        }
        File.WriteAllText(folder + "/iso.json", JsonSerializer.Serialize(meta));

        // mapa: kotwica kafla stoi w rogu pudełka, w IsoWorld (min0, min2, min1) z pliku
        var p = new MapaPlik();
        p.Katalog = "iso.json";
        p.Obiekty = new List<ObiektPlik>();
        for (int i = 0; i < inst.Count; i += 7)
        {
            KafelFT k = kafle[inst[i]];
            if (k.W == 0) continue;
            var o = new ObiektPlik();
            o.Obraz = "kafle_" + k.Arkusz + ".png"; o.Komorka = inst[i];
            o.X = inst[i + 1]; o.Y = inst[i + 3]; o.Z = inst[i + 2];
            p.Obiekty.Add(o);
        }
        var op = new JsonSerializerOptions();
        op.DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull;
        File.WriteAllText(folder + "/mapa.json", JsonSerializer.Serialize(p, op));
        Console.WriteLine("zapisano " + folder + "/mapa.json: " + p.Obiekty.Count + " obiektow");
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
        foreach (IsoObiekt o in mapa.Obiekty)
            if (o.Sprajt.Nazwa != null && o.Sprajt.Nazwa.Contains("Invisible Tile")) o.Widoczny = widac;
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
