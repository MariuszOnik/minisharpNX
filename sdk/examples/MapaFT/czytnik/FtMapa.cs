// Czytnik map Fallout Tactics. Format według FreeFT (github.com/nadult/FreeFT): src/game/tile_map_legacy.cpp
// (misja .mis), src/game/tile.cpp (kafel .til), src/gfx/packed_texture.cpp (obrazek <zar>).
//
// Misja .mis: "<world>\0", 11 bajtów nagłówka, potem reszta spakowana zlibem. W środku "<mapManager>\0": nazwy
// rodzajów kafli ("tiles/.../X.til"), ich pudełka, a potem regiony z instancjami po 56 bajtów (numer rodzaju i
// pudełko min/max w jednostkach świata FT). Kafle .til leżą w archiwum tiles_0.bos (zwykły ZIP).
// Kafel .til: "<tile>", pudełko, przesunięcie obrazka, "<tiledata>", obrazki <zar> (pierwszy = kafel, reszta = animacja).
//
// Rzut FT: ekran = (6 (x - z), 3 (x + z) - 7 y), y w górę; w MiniSharpie to new IsoWorld(6, 0.5f, 45, 7).
// Pudełko instancji (min0, min1, min2)..(max0, max1, max2) z pliku to w IsoWorld róg (min0, min2, min1) i rozmiar
// (max0 - min0, max2 - min2, max1 - min1).
using System.IO;
using System.IO.Compression;
using System.Text;

// jeden rodzaj kafla: gdzie leży w arkuszu, kotwica (punkt obrazka w rogu pudełka) i pudełko w jednostkach FT
class KafelFT
{
    public string Nazwa;
    public int Arkusz, X, Y, W, H;
    public int KotwicaX, KotwicaY;
    public int SX, SY, SZ;
    public string Powierzchnia;           // null = nieznana
}

class FtObrazek
{
    public int W, H, OffX, OffY;
    public int KotwicaX, KotwicaY;
    public int Arkusz, X, Y;              // miejsce w arkuszu (katalog kafli)
    public byte[] Rgba;
}

// archiwum .bos = ZIP: spis plików z końca archiwum, każdy plik czytany osobno (deflate)
class FtBos
{
    FileStream plik;
    BinaryReader r;
    Dictionary<string, int> naglowki = new Dictionary<string, int>();   // nazwa małymi literami -> pozycja wpisu w spisie
    Dictionary<string, string> pisownia = new Dictionary<string, string>();   // nazwa małymi literami -> jak w archiwum

    public int Ile => naglowki.Count;

    public FtBos(string sciezka)
    {
        plik = File.OpenRead(sciezka);
        r = new BinaryReader(plik);
        // koniec spisu: podpis 0x06054b50 w ostatnich bajtach archiwum
        int dl = (int)plik.Length;
        int ogon = Math.Min(dl, 65536 + 22);
        plik.Position = dl - ogon;
        byte[] b = r.ReadBytes(ogon);
        int e = -1;
        for (int i = b.Length - 22; i >= 0 && e < 0; i--)
            if (b[i] == 0x50 && b[i + 1] == 0x4b && b[i + 2] == 5 && b[i + 3] == 6) e = i;
        if (e < 0) throw new InvalidDataException("not a ZIP archive: " + sciezka);
        int wpisy = b[e + 10] | (b[e + 11] << 8);
        int spis = b[e + 16] | (b[e + 17] << 8) | (b[e + 18] << 16) | (b[e + 19] << 24);
        plik.Position = spis;
        for (int i = 0; i < wpisy; i++)
        {
            int at = (int)plik.Position;
            if (r.ReadInt32() != 0x02014b50) throw new InvalidDataException("bad ZIP entry " + i);
            plik.Position = at + 28;
            int n = r.ReadUInt16(), extra = r.ReadUInt16(), kom = r.ReadUInt16();
            plik.Position = at + 46;
            string oryg = Encoding.ASCII.GetString(r.ReadBytes(n)).Replace("\\", "/");
            string nazwa = oryg.ToLower();
            naglowki[nazwa] = at;
            pisownia[nazwa] = oryg;
            plik.Position = at + 46 + n + extra + kom;
        }
    }

    // nazwa pliku tak, jak jest zapisana w archiwum (wielkość liter), z nazwy małymi literami
    public string Pisownia(string nazwa) => pisownia[nazwa];

    public bool Ma(string nazwa) => naglowki.ContainsKey(nazwa.Replace("\\", "/").ToLower());

    public byte[] Czytaj(string nazwa)
    {
        int at = naglowki[nazwa.Replace("\\", "/").ToLower()];
        plik.Position = at + 10;
        int metoda = r.ReadUInt16();
        plik.Position = at + 20;
        int spak = r.ReadInt32(), cale = r.ReadInt32();
        plik.Position = at + 42;
        int lokalny = r.ReadInt32();
        plik.Position = lokalny + 26;
        int n = r.ReadUInt16(), extra = r.ReadUInt16();
        plik.Position = lokalny + 30 + n + extra;
        byte[] dane = r.ReadBytes(spak);
        if (metoda == 0) return dane;
        if (metoda != 8) throw new InvalidDataException(nazwa + ": ZIP method " + metoda);
        var wynik = new MemoryStream();
        using (var z = new DeflateStream(new MemoryStream(dane), CompressionMode.Decompress))
            z.CopyTo(wynik);
        byte[] w = wynik.ToArray();
        if (w.Length != cale) throw new InvalidDataException(nazwa + ": unpacked " + w.Length + " bytes, expected " + cale);
        return w;
    }

    // nazwy plików w archiwum (małe litery, "/") kończące się na koncowka, np. ".mis", po kolei
    public List<string> Pliki(string koncowka)
    {
        var l = new List<string>();
        foreach (string n in naglowki.Keys) if (n.EndsWith(koncowka)) l.Add(n);
        l.Sort();
        return l;
    }

    public void Zamknij() { plik.Close(); }
}

static class FtCzytnik
{
    // misja: nazwy rodzajów (bez "tiles/" i ".til"), pudełka rodzajów i instancje (rodzaj, min0..2, max0..2)
    public static void Misja(string sciezka, List<string> nazwy, List<int> instancje)
    {
        MisjaZBajtow(File.ReadAllBytes(sciezka), sciezka, nazwy, instancje);
    }

    // to samo z bajtów pliku (np. misja wyjęta z archiwum .bos); sciezka tylko do komunikatów
    public static void MisjaZBajtow(byte[] plik, string sciezka, List<string> nazwy, List<int> instancje)
    {
        if (Encoding.ASCII.GetString(plik, 0, 7) != "<world>") throw new InvalidDataException(sciezka + ": not a mission (.mis)");
        var wynik = new MemoryStream();
        byte[] spak = new byte[plik.Length - 19];               // po 19 bajtach nagłówka: zlib
        Array.Copy(plik, 19, spak, 0, spak.Length);
        using (var z = new ZLibStream(new MemoryStream(spak), CompressionMode.Decompress))
            z.CopyTo(wynik);
        byte[] b = wynik.ToArray();
        int mm = Szukaj(b, "<mapManager>");
        if (mm < 0) throw new InvalidDataException(sciezka + ": no <mapManager>");
        var r = new BinaryReader(new MemoryStream(b));
        r.BaseStream.Position = mm + 13 + 2 + 49 + 12;
        int rodzaje = r.ReadInt32() - 1;
        r.ReadInt32();
        for (int i = 0; i < rodzaje; i++)
        {
            string n = Encoding.ASCII.GetString(r.ReadBytes(r.ReadInt32()));
            if (n.StartsWith("tiles/")) n = n.Substring(6);
            if (n.EndsWith(".til")) n = n.Substring(0, n.Length - 4);
            nazwy.Add(n);
        }
        r.BaseStream.Position += rodzaje * (10 + 3 + 20) + 28;     // pudełka rodzajów (są też w .til) i 28 bajtów
        int regiony = r.ReadInt32();
        for (int g = 0; g < regiony; g++)
        {
            r.BaseStream.Position += 11;                           // "<region>\0" "8\0"
            int ile = r.ReadInt32();
            for (int i = 0; i < ile; i++)
            {
                int rodzaj = r.ReadInt16() - 1;
                r.ReadInt16();
                int a0 = r.ReadInt32(), a1 = r.ReadInt32(), a2 = r.ReadInt32();
                int b0 = r.ReadInt32(), b1 = r.ReadInt32(), b2 = r.ReadInt32();
                r.BaseStream.Position += 28;
                if (rodzaj < 0 || rodzaj >= rodzaje) continue;
                instancje.Add(rodzaj); instancje.Add(a0); instancje.Add(a1); instancje.Add(a2);
                instancje.Add(b0); instancje.Add(b1); instancje.Add(b2);
            }
        }
    }

    // kafel .til: pierwszy obrazek i jego przesunięcie; pudełko i przesunięcie kafla do k
    public static FtObrazek Kafel(byte[] dane, KafelFT k)
    {
        List<FtObrazek> l = Klatki(dane, k, 1);
        return l.Count == 0 ? null : l[0];
    }

    public static string[] Powierzchnie = { "stone", "gravel", "metal", "wood", "water", "snow" };

    // kafel .til: do ile pierwszych obrazków (klatka 0 = kafel, dalsze = animacja), każdy z własną kotwicą
    // (KotwicaX/Y = posX/Y - przesunięcie klatki); pudełko, kotwica klatki 0 i powierzchnia do k
    public static List<FtObrazek> Klatki(byte[] dane, KafelFT k, int ile)
    {
        var r = new BinaryReader(new MemoryStream(dane));
        Oczekuj(r, "<tile>\0");
        int typ = r.ReadInt16();
        if (typ == 0x3031) r.ReadByte();
        k.SZ = r.ReadByte(); k.SY = r.ReadByte(); k.SX = r.ReadByte();
        int posX = r.ReadInt32(), posY = r.ReadInt32();
        r.ReadInt32(); r.ReadInt32();                       // szerokość, wysokość
        r.ReadByte();                                       // rodzaj
        int mat = r.ReadByte();                             // materiał = powierzchnia (FreeFT SurfaceId)
        r.ReadByte();                                       // flagi
        k.Powierzchnia = mat < Powierzchnie.Length ? Powierzchnie[mat] : null;
        r.ReadBytes(typ == '9' ? 0 : typ == '7' ? 2 : typ == '6' ? 3 : 1);
        Oczekuj(r, "<tiledata>\0" + "1");
        r.ReadByte();
        int jest = r.ReadInt32();
        var l = new List<FtObrazek>();
        for (int n = 0; n < jest && n < ile; n++)
        {
            FtObrazek im = Zar(r);
            im.OffX = r.ReadInt32(); im.OffY = r.ReadInt32();
            // FreeFT: obrazek w ekran(róg pudełka) + Off - (posX, posY) + ekran(SX, 0, SZ); w IsoWorld róg pudełka to
            // daleki róg FT, więc kotwica (punkt obrazka w tym rogu) = (posX, posY) - Off
            im.KotwicaX = posX - im.OffX;
            im.KotwicaY = posY - im.OffY;
            l.Add(im);
        }
        if (l.Count > 0) { k.KotwicaX = l[0].KotwicaX; k.KotwicaY = l[0].KotwicaY; }
        return l;
    }

    // obrazek <zar>: RLE, bajt polecenia = liczba pikseli << 2 | rodzaj (0 puste, 1 kolor, 2 kolor + alfa, 3 alfa)
    static FtObrazek Zar(BinaryReader r)
    {
        Oczekuj(r, "<zar>\0");
        r.ReadByte(); r.ReadByte();
        var im = new FtObrazek();
        im.W = r.ReadInt32();
        im.H = r.ReadInt32();
        bool wlasna = r.ReadByte() != 0;
        if (!wlasna) throw new InvalidDataException("<zar> without its own palette");
        byte[] pal = Paleta(r);
        int def = r.ReadInt32() & 255;
        byte[] px = new byte[im.W * im.H * 4];
        int at = 0, razem = im.W * im.H;
        while (at < razem)
        {
            int cmd = r.ReadByte();
            int n = cmd >> 2, rodzaj = cmd & 3;
            if (at + n > razem) throw new InvalidDataException("too many pixels in <zar>");
            if (rodzaj != 0)
                for (int i = 0; i < n; i++)
                {
                    int c = rodzaj == 3 ? def : r.ReadByte();
                    int a = rodzaj == 1 ? 255 : r.ReadByte();
                    int o = (at + i) * 4;
                    px[o] = pal[c * 3]; px[o + 1] = pal[c * 3 + 1]; px[o + 2] = pal[c * 3 + 2]; px[o + 3] = (byte)a;
                }
            at += n;
        }
        im.Rgba = px;
        return im;
    }

    static byte[] Paleta(BinaryReader r)
    {
        int n = r.ReadInt32();
        if (n < 0 || n > 256) throw new InvalidDataException("palette of " + n + " colors");
        byte[] pal = new byte[256 * 3];
        for (int i = 0; i < n; i++)
        {
            byte b = r.ReadByte(), g = r.ReadByte(), red = r.ReadByte();
            r.ReadByte();
            pal[i * 3] = red; pal[i * 3 + 1] = g; pal[i * 3 + 2] = b;
        }
        return pal;
    }

    static int Szukaj(byte[] b, string s)
    {
        byte[] w = Encoding.ASCII.GetBytes(s);
        for (int i = 0; i + w.Length <= b.Length; i++)
        {
            if (b[i] != w[0]) continue;
            int k = 1;
            while (k < w.Length && b[i + k] == w[k]) k++;
            if (k == w.Length) return i;
        }
        return -1;
    }

    static void Oczekuj(BinaryReader r, string sig)
    {
        int at = (int)r.BaseStream.Position;
        if (Encoding.ASCII.GetString(r.ReadBytes(sig.Length)) != sig)
            throw new InvalidDataException("expected " + sig.Replace("\0", "") + " at byte " + at);
    }
}

// kafle w arkuszach: półki od najwyższych, arkusz Rozmiar x Rozmiar, 1 piksel odstępu
static class FtArkusze
{
    public const int Rozmiar = 2048;

    public static int Ukladaj(List<KafelFT> kafle)
    {
        var kolej = new List<int>();
        for (int i = 0; i < kafle.Count; i++) if (kafle[i].W > 0) kolej.Add(i);
        kolej.Sort((a, b) => kafle[b].H != kafle[a].H ? kafle[b].H - kafle[a].H : a - b);
        int arkusz = 0, x = 0, y = 0, polka = 0;
        foreach (int i in kolej)
        {
            KafelFT k = kafle[i];
            if (k.W + 1 > Rozmiar || k.H + 1 > Rozmiar) throw new InvalidDataException(k.Nazwa + ": too big " + k.W + "x" + k.H);
            if (x + k.W + 1 > Rozmiar) { x = 0; y += polka; polka = 0; }
            if (y + k.H + 1 > Rozmiar) { arkusz++; x = 0; y = 0; polka = 0; }
            k.Arkusz = arkusz; k.X = x; k.Y = y;
            x += k.W + 1;
            if (k.H + 1 > polka) polka = k.H + 1;
        }
        return kolej.Count == 0 ? 0 : arkusz + 1;
    }

    public static byte[] Arkusz(int nr, List<KafelFT> kafle, List<FtObrazek> obrazki)
    {
        byte[] a = new byte[Rozmiar * Rozmiar * 4];
        for (int i = 0; i < kafle.Count; i++)
        {
            KafelFT k = kafle[i];
            FtObrazek im = obrazki[i];
            if (im == null || k.Arkusz != nr) continue;
            for (int y = 0; y < im.H; y++)
                Array.Copy(im.Rgba, y * im.W * 4, a, ((k.Y + y) * Rozmiar + k.X) * 4, im.W * 4);
        }
        return a;
    }
}
