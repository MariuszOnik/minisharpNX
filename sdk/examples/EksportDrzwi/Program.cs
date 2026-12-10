// Drzwi Fallout Tactics jako kategoria "Drzwi" w palecie edytora map – narzędzie na PC (albo konsolę).
// Czyta FT/sprajty/doors/**.spr (z EksportFT) i zapisuje FT/kafle/Drzwi/ (kafle_0.png + iso.json): każde drzwi
// zamknięte, we wszystkich kierunkach. Dopisuje kategorię do FT/kafle/kategorie.json (stary plik: kategorie.json.bak).
// Nazwa kafla "Drzwi/<plik .spr>_Object_<kierunek>": edytor daje mu skrypt Drzwi, a gra szuka po niej sprajta.
// Uruchomienie na PC: skopiuj ten folder obok folderu FT i uruchom w Studio.
using IsoMapa;
using System.IO;

class Program
{
    static void Main()
    {
        string ft = null;
        foreach (string g in new string[] { "FT", "../FT", "sdmc:/minisharpnx/FT" }) if (ft == null && Directory.Exists(g + "/sprajty/doors")) ft = g;
        if (ft == null) { Console.WriteLine("nie ma FT/sprajty/doors"); return; }
        const int W = 1024;
        var obrazki = new List<byte[]>();
        var sprajty = new List<IsoSprajt>();
        string[] pliki = Directory.GetFiles(ft + "/sprajty/doors", "*.spr", SearchOption.AllDirectories);
        foreach (string f in pliki)
        {
            try { Dodaj(f, obrazki, sprajty); }
            catch (Exception e) { Console.WriteLine(f + ": " + e.Message); }
        }
        // półki od góry, w kolejności
        int x = 0, y = 0, polka = 0;
        foreach (IsoSprajt s in sprajty)
        {
            if (x + s.PW + 1 > W) { x = 0; y += polka; polka = 0; }
            s.PX = x; s.PY = y;
            x += s.PW + 1;
            polka = Math.Max(polka, s.PH + 1);
        }
        int wys = y + polka;
        byte[] px = new byte[W * wys * 4];
        for (int i = 0; i < sprajty.Count; i++)
        {
            IsoSprajt s = sprajty[i];
            for (int r = 0; r < s.PH; r++) Array.Copy(obrazki[i], r * s.PW * 4, px, ((s.PY + r) * W + s.PX) * 4, s.PW * 4);
        }
        Directory.CreateDirectory(ft + "/kafle/Drzwi");
        Png.Save(ft + "/kafle/Drzwi/kafle_0.png", px, W, wys);
        var meta = new IsoMeta();
        meta.Kafel = 6; meta.Proporcja = 0.5f; meta.Kat = 45; meta.JednostkaZ = 7;
        var o = new IsoObraz();
        o.Plik = "kafle_0.png"; o.Skala = 1; o.Sprajty = sprajty;
        meta.Obrazy = new List<IsoObraz>();
        meta.Obrazy.Add(o);
        var op = new JsonSerializerOptions();
        op.DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull;
        File.WriteAllText(ft + "/kafle/Drzwi/iso.json", JsonSerializer.Serialize(meta, op));
        // spis kategorii
        string kat = File.ReadAllText(ft + "/kafle/kategorie.json");
        if (!kat.Contains("\"Nazwa\":\"Drzwi\""))
        {
            File.WriteAllText(ft + "/kafle/kategorie.json.bak", kat);
            string wpis = "{\"Nazwa\":\"Drzwi\",\"Kafli\":" + sprajty.Count + ",\"Klatek\":" + sprajty.Count + ",\"Arkuszy\":1}";
            File.WriteAllText(ft + "/kafle/kategorie.json", "[" + wpis + "," + kat.Trim().Substring(1));
        }
        Console.WriteLine("KONIEC: " + sprajty.Count + " kafli drzwi, arkusz " + W + " x " + wys);
    }

    static void Dodaj(string plik, List<byte[]> obrazki, List<IsoSprajt> sprajty)
    {
        FtSprite spr = FtSprite.Open(plik);
        int a = -1, otw = -1;
        for (int i = 0; i < spr.Anims.Count; i++)
        {
            if (spr.AnimNames[i].ToLower() == "closed") a = i;
            if (spr.AnimNames[i].ToLower() == "openingin") otw = i;
        }
        if (a < 0 || otw < 0) { Console.WriteLine(plik + ": bez Closed / OpeningIn, pomijam"); return; }
        FtCollection k = spr.Decode(spr.AnimCollections[a]);
        int klatka = 0;
        foreach (FtFrame f in spr.Anims[a].Steps) if (!f.IsEvent) { klatka = f.Id; break; }
        int w, h;
        byte[] ark = k.Sheet(0, out w, out h);      // kolumna = klatka, wiersz = kierunek
        for (int d = 0; d < k.Dirs; d++)
        {
            int cx = klatka * k.CellW, cy = d * k.CellH;
            int x0 = k.CellW, y0 = k.CellH, x1 = -1, y1 = -1;       // przycięcie do tego, co widać
            for (int yy = 0; yy < k.CellH; yy++)
                for (int xx = 0; xx < k.CellW; xx++)
                    if (ark[((cy + yy) * w + cx + xx) * 4 + 3] != 0)
                    {
                        if (xx < x0) x0 = xx;
                        if (xx > x1) x1 = xx;
                        if (yy < y0) y0 = yy;
                        if (yy > y1) y1 = yy;
                    }
            if (x1 < 0) continue;
            int pw = x1 - x0 + 1, ph = y1 - y0 + 1;
            byte[] im = new byte[pw * ph * 4];
            for (int r = 0; r < ph; r++) Array.Copy(ark, ((cy + y0 + r) * w + cx + x0) * 4, im, r * pw * 4, pw * 4);
            var s = new IsoSprajt();
            s.Komorka = sprajty.Count;
            s.Nazwa = "Drzwi/" + Path.GetFileNameWithoutExtension(plik).Replace("_", " ") + "_Object_" + d;
            s.PW = pw; s.PH = ph;
            // kotwica = najbliższy róg pudełka (jak u kafli); co drugi z 4 kierunków drzwi stoją w poprzek
            bool wPoprzek = k.Dirs == 4 && d % 2 == 1;
            s.SX = wPoprzek ? spr.BoxX : spr.BoxZ; s.SY = wPoprzek ? spr.BoxZ : spr.BoxX; s.SZ = spr.BoxY;
            int n = klatka * k.Dirs + d;
            s.KotwicaX = spr.OffsetX + 6 * (spr.BoxX - spr.BoxZ) - k.RectL[n] - k.MinX - x0;
            s.KotwicaY = spr.OffsetY + 3 * (spr.BoxX + spr.BoxZ) - k.RectT[n] - k.MinY - y0;
            if (wPoprzek) s.KotwicaX += 6 * (spr.BoxZ - spr.BoxX);
            obrazki.Add(im);
            sprajty.Add(s);
        }
    }
}
