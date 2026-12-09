// Mapa z Fallout Tactics: import misji (.mis) z kaflami (.til z tiles_0.bos) i przeglądarka.
// Czytnik formatu jest w czytnik/FtMapa.cs (dołączony przez uses.txt).
//
// Pliki gry nie są częścią przykładu. Skopiuj obok Program.cs misję, np. mission01.mis (z gry:
// core/campaigns/missions/core/) i archiwum kafli core/tiles_0.bos; na PC program weźmie je też wprost z gry.
// Pierwsze uruchomienie zamienia misję na folder <misja>/: arkusze kafli kafle_N.png i mapa.json (to trwa);
// następne tylko wczytują gotowe. Żeby zaimportować od nowa, usuń <misja>/mapa.json.
//
// Przeglądarka: przeciągnij palcem (albo gałka / krzyżak), zoom suwakiem albo L / R; z prawej pasek z liczbami.
using Iso;
using System.IO;

class Program
{
    static string Misja = "mission01";
    static string Gra = "C:/Program Files (x86)/Steam/steamapps/common/Fallout Tactics/core";

    static IsoWorld swiat = new IsoWorld(6, 0.5f, 45, 7);
    static MapaFT mapa;
    static int[] arkusze;
    static int widoczne;
    static bool pudelka = false;
    static bool niewidzialne = false;   // "Invisible Tile": blokady z edytora FT, w grze ich nie widać (różowe)
    static float zoom = 1;
    static float poprzX, poprzY;
    static bool ciagne;
    static string blad = "";

    static void Main()
    {
        string folder = Misja;
        string json = folder + "/mapa.json";
        if (!File.Exists(json)) Importuj(folder, json);
        Wczytaj(json, folder);
    }

    // .mis + tiles_0.bos -> <misja>/kafle_N.png i mapa.json
    static void Importuj(string folder, string json)
    {
        string mis = Znajdz(Misja + ".mis", Gra + "/campaigns/missions/core/" + Misja + ".mis");
        string bos = Znajdz("tiles_0.bos", Gra + "/tiles_0.bos");
        Console.WriteLine("misja: " + mis);
        var nazwy = new List<string>();
        var inst = new List<int>();
        FtCzytnik.Misja(mis, nazwy, inst);
        Console.WriteLine("rodzajow kafli: " + nazwy.Count + ", obiektow: " + inst.Count / 7);

        var bosy = new FtBos(bos);
        Console.WriteLine("plikow w " + Path.GetFileName(bos) + ": " + bosy.Ile);
        var m = new MapaFT();
        m.Misja = Misja;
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
            m.Kafle.Add(k);
            obrazki.Add(im);
            if (i % 200 == 0) Console.WriteLine("kafle: " + i + " / " + nazwy.Count);
        }
        bosy.Zamknij();
        Console.WriteLine("brak w archiwum: " + brak + ", nieczytelne: " + zle);

        int ile = FtArkusze.Ukladaj(m.Kafle);
        Directory.CreateDirectory(folder);
        for (int a = 0; a < ile; a++)
        {
            string png = "kafle_" + a + ".png";
            Png.Save(folder + "/" + png, FtArkusze.Arkusz(a, m.Kafle, obrazki), FtArkusze.Rozmiar, FtArkusze.Rozmiar);
            m.Arkusze.Add(png);
            Console.WriteLine("arkusz " + png);
        }

        // obiekty: rodzaj i róg pudełka w IsoWorld (min0, min2, min1); pudełko jest w rodzaju (SX, SY, SZ z .til)
        for (int i = 0; i < inst.Count; i += 7)
        {
            KafelFT k = m.Kafle[inst[i]];
            if (k.W == 0) continue;
            m.Obiekty.Add(inst[i]); m.Obiekty.Add(inst[i + 1]); m.Obiekty.Add(inst[i + 3]); m.Obiekty.Add(inst[i + 2]);
        }
        var op = new JsonSerializerOptions();
        op.IncludeFields = true;
        File.WriteAllText(json, JsonSerializer.Serialize(m, op));
        Console.WriteLine("zapisano " + json + ": " + m.Obiekty.Count / 4 + " obiektow");
    }

    static string Znajdz(string obok, string wGrze)
    {
        if (File.Exists(obok)) return obok;
        if (File.Exists(wGrze)) return wGrze;
        throw new FileNotFoundException("nie ma " + obok + " (skopiuj go z gry obok Program.cs)");
    }

    static void Wczytaj(string json, string folder)
    {
        var op = new JsonSerializerOptions();
        op.IncludeFields = true;
        mapa = JsonSerializer.Deserialize<MapaFT>(File.ReadAllText(json), op);
        arkusze = new int[mapa.Arkusze.Count];
        for (int a = 0; a < arkusze.Length; a++) arkusze[a] = Gfx.LoadImage(folder + "/" + mapa.Arkusze[a]);
        swiat.Setup(mapa.Kafel, mapa.Proporcja, mapa.Kat, mapa.JednostkaZ);
        float sx = 0, sy = 0;
        int n = mapa.Obiekty.Count / 4;
        for (int i = 0; i < mapa.Obiekty.Count; i += 4)
        {
            KafelFT k = mapa.Kafle[mapa.Obiekty[i]];
            IsoObject o = swiat.Add(mapa.Obiekty[i + 1], mapa.Obiekty[i + 2], mapa.Obiekty[i + 3], k.SZ, k.SX, k.SY);
            o.Tag = k;
            sx += mapa.Obiekty[i + 1]; sy += mapa.Obiekty[i + 2];
        }
        // kamera na środek mapy
        if (n > 0)
        {
            Vector2 p = swiat.ToScreen(sx / n, sy / n, 0);
            swiat.CameraX = Gfx.Width() / 2 - (p.x - swiat.CameraX);
            swiat.CameraY = Gfx.Height() / 2 - (p.y - swiat.CameraY);
        }
        Console.WriteLine("mapa: " + n + " obiektow, " + mapa.Kafle.Count + " rodzajow, " + arkusze.Length + " arkuszy");
    }

    static void Update()
    {
        // przeciąganie palcem / myszą (dotyk zaczęty na pasku Gui nie przesuwa mapy)
        if (Input.Touching() && !Gui.ZajmujeDotyk())
        {
            float x = Input.TouchX(), y = Input.TouchY();
            if (ciagne) { swiat.CameraX += x - poprzX; swiat.CameraY += y - poprzY; }
            poprzX = x; poprzY = y; ciagne = true;
        }
        else ciagne = false;
        float v = 12;
        swiat.CameraX -= Input.StickX() * v;
        swiat.CameraY -= Input.StickY() * v;
        if (Input.Held(Btn.Right)) swiat.CameraX -= v;
        if (Input.Held(Btn.Left)) swiat.CameraX += v;
        if (Input.Held(Btn.Down)) swiat.CameraY -= v;
        if (Input.Held(Btn.Up)) swiat.CameraY += v;
        if (Input.Pressed(Btn.L)) UstawZoom(zoom / 1.25f);
        if (Input.Pressed(Btn.R)) UstawZoom(zoom * 1.25f);
    }

    // zoom wokół środka ekranu
    static void UstawZoom(float z)
    {
        z = Mathf.Clamp(z, 0.1f, 4);
        float cx = Gfx.Width() / 2, cy = Gfx.Height() / 2;
        swiat.CameraX = cx + (swiat.CameraX - cx) * z / zoom;
        swiat.CameraY = cy + (swiat.CameraY - cy) * z / zoom;
        zoom = z;
        swiat.Zoom = z;
    }

    static void Draw()
    {
        Gfx.Clear(Color.Black);
        if (mapa == null) return;
        // margines: wysokie ściany wystają ponad swoje pudełka
        float m = 300 * zoom;
        List<IsoObject> lista = swiat.Sort(-m, -m, Gfx.Width() + 2 * m, Gfx.Height() + 2 * m);
        widoczne = lista.Count;
        foreach (IsoObject o in lista)
        {
            KafelFT k = (KafelFT)o.Tag;
            if (!niewidzialne && k.Nazwa.Contains("Invisible Tile")) continue;
            if (pudelka) { swiat.Draw(o); continue; }
            Vector2 p = swiat.ToScreen(o.X, o.Y, o.Z);
            Gfx.ImagePart(arkusze[k.Arkusz], k.X, k.Y, k.W, k.H, p.x - k.KotwicaX * zoom, p.y - k.KotwicaY * zoom, zoom);
        }
    }

    static void OnGui()
    {
        if (Gui.Pasek("Mapa", 260))
        {
            Gui.Napis(Misja);
            Gui.Linia();
            if (mapa != null)
            {
                Gui.Napis("obiektów: " + mapa.Obiekty.Count / 4);
                Gui.Napis("rodzajów: " + mapa.Kafle.Count);
                Gui.Napis("widać: " + widoczne);
                Gui.Napis("par: " + swiat.Pairs);
            }
            float z = Gui.Suwak("Zoom", zoom, 0.1f, 4);
            if (z != zoom) UstawZoom(z);
            pudelka = Gui.Zaznacz("Pudełka", pudelka);
            niewidzialne = Gui.Zaznacz("Niewidzialne", niewidzialne);
            Gui.Koniec();
        }
    }
}
