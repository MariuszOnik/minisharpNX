// Import misji Fallout Tactics do formatu IsoMapa: folder z arkuszami kafli kafle_N.png, katalogiem iso.json
// (prostokąt, kotwica i pudełko każdego rodzaju kafla) i mapa.json (instancje). Używa go przeglądarka MapaFT
// (jedna misja) i EksportFT (wszystkie misje gry naraz).
using IsoMapa;
using System.IO;

static class FtImport
{
    public static bool Gadaj = true;      // false = bez wypisywania szczegółów (eksport wielu misji)

    // mis = bajty pliku .mis, kafle = otwarte tiles_0.bos; zwraca liczbę obiektów zapisanych w mapa.json
    public static int Mapa(byte[] mis, string nazwa, FtBos kafleBos, string folder)
    {
        var nazwy = new List<string>();
        var inst = new List<int>();
        FtCzytnik.MisjaZBajtow(mis, nazwa, nazwy, inst);
        Pisz("rodzajow kafli: " + nazwy.Count + ", obiektow: " + inst.Count / 7);

        var kafle = new List<KafelFT>();
        var obrazki = new List<FtObrazek>();
        int brak = 0, zle = 0;
        for (int i = 0; i < nazwy.Count; i++)
        {
            var k = new KafelFT();
            k.Nazwa = nazwy[i];
            FtObrazek im = null;
            string plik = "tiles/" + nazwy[i] + ".til";
            if (!kafleBos.Ma(plik)) brak++;
            else
            {
                try { im = FtCzytnik.Kafel(kafleBos.Czytaj(plik), k); }
                catch (Exception e) { zle++; if (zle <= 5) Pisz(nazwy[i] + ": " + e.Message); }
            }
            if (im != null) { k.W = im.W; k.H = im.H; }
            kafle.Add(k);
            obrazki.Add(im);
        }
        Pisz("brak w archiwum: " + brak + ", nieczytelne: " + zle);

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
            Pisz("arkusz " + o.Plik);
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
        Pisz("zapisano " + folder + "/mapa.json: " + p.Obiekty.Count + " obiektow");
        return p.Obiekty.Count;
    }

    static void Pisz(string s) { if (Gadaj) Console.WriteLine(s); }
}
