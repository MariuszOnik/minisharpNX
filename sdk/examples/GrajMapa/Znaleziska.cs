// GrajMapa - plik z edytora map (nadpisywany przy "Graj", dopoki Program.cs ma swoja pierwsza linie)
// Szukanie wykrywaczem metalu jak na plazy: wykrywacz milczy, az cewka (zamiatajaca w rytm krokow) przejdzie nad
// metalem - wtedy buczy. Ton i numer ID mowia, co to za metal (zelazo nisko, kapsula wysoko), plytko = glosniej.
// Cennych rzeczy jest malo, smieci duzo; kopanie (Postac.Kop) wyciaga to, co jest pod cewka albo pod nogami.
using Iso;
using IsoMapa;
using System.IO;

class Znalezisko
{
    public int Odmiana;                 // ktora roslina w kapsule
    public int Rodzaj;                  // 0 kapsula z nasionami, 1 elektronika, 2 zlom
    public string Nazwa;
    public float X, Y, Z;
    public float Glebokosc;             // 0 tuz pod ziemia, 1 gleboko
    public int Id;                      // numer metalu na wyswietlaczu (jak w prawdziwych wykrywaczach)
    public float Ton;                   // Hz
}

// slad po kopaniu: dziura z walem wykopanej ziemi
class Dolek : IsoObiekt
{
    void Elipsa(float x, float y, float rx, float ry, int kolor)
    {
        IsoWorld w = Mapa.Swiat;
        Vector2 p = w.ToScreen(X, Y, Z);
        float s = w.Zoom;
        int n = (int)ry;
        for (int i = -n; i <= n; i++)
        {
            float r = rx * Mathf.Sqrt(1 - i * i / ((ry + 0.5f) * (ry + 0.5f)));
            Gfx.Rect(p.x + (x - r) * s, p.y + (y + i) * s, 2 * r * s, s + 0.5f, kolor);
        }
    }

    public override void Rysuj()
    {
        Elipsa(0, 1, 15, 7, Gfx.Rgb(74, 56, 38));               // cien walu
        Elipsa(0, 0, 14, 6, Gfx.Rgb(134, 106, 76));             // wal
        Elipsa(9, -4, 8, 5, Gfx.Rgb(104, 80, 55));              // kopczyk z tylu
        Elipsa(8, -6, 6, 3, Gfx.Rgb(150, 120, 88));
        Elipsa(-1, 0, 10, 4, Gfx.Rgb(70, 50, 33));              // sciana dziury
        Elipsa(-1, 1, 9, 3, Gfx.Rgb(22, 15, 10));               // dno
    }
}

static class Znaleziska
{
    const int Cenne = 12, Smieci = 40;
    const float Lopata = 4;             // z tylu pol od cewki albo od stop da sie wykopac
    public static int[] Mam = new int[3];
    public static string[] Rodzaje = new string[] { "Nasiona", "Elektronika", "Zlom" };
    static string[][] nazwy = new string[][]
    {
        new string[] { "Kapsula z DNA marchewki!", "Kapsula z DNA ziemniaka!", "Kapsula z DNA kukurydzy!" },
        new string[] { "Stara plytka drukowana", "Radio tranzystorowe", "Sprawna lampa elektronowa", "Srebrna lyzka", "Niesmiertelnik zolnierza" },
        new string[] { "Zardzewialy gwozdz", "Kapsel Nuka-Coli", "Zgnieciona puszka", "Luska po naboju", "Kawalek drutu kolczastego", "Sruba", "Zawias od drzwi" }
    };
    static int[] idOd = new int[] { 62, 38, 4 }, idDo = new int[] { 80, 56, 26 };   // kapsula / elektronika / zelazo
    static float[] tony = new float[] { 900, 520, 190 };
    static Mapa mapa;
    static List<Znalezisko> ukryte = new List<Znalezisko>();
    static float odPisku = 9, sila, odSygnalu = 99;
    static int ostatnieId;
    static Znalezisko nad;

    public static int Zostalo { get { int n = 0; foreach (Znalezisko z in ukryte) if (z.Rodzaj < 2) n++; return n; } }

    public static void Ukryj(Mapa m, Postac gracz)
    {
        mapa = m;
        ukryte.Clear();
        IsoWorld w = m.Swiat;
        int obszar = w.NaviRegion(gracz.Miejsce);
        // co gre inne miejsca: numer gry z pliku (zegar konsoli liczy od startu, wiec losowalby to samo)
        int gra = 0;
        if (File.Exists("gra.txt")) int.TryParse(File.ReadAllText("gra.txt"), out gra);
        File.WriteAllText("gra.txt", "" + (gra + 1));
        Random.Seed((gra + 1) * 1103515245);
        int nasion = 0;
        // cenne najpierw daleko od siebie (na malej mapie coraz blizej), potem smieci gesto wszedzie
        for (int etap = 0; etap < 2; etap++)
        {
            int ile = etap == 0 ? Cenne : Cenne + Smieci;
            for (float odstep = etap == 0 ? 30 : 8; odstep >= 3 && ukryte.Count < ile; odstep -= 3)
                for (int proba = 0; proba < 300 && ukryte.Count < ile; proba++)
                {
                    IsoObject c = m.Obiekty[Random.Range(0, m.Obiekty.Count)].Cialo;
                    var p = new Vector3(c.X + Random.Range(0, 6), c.Y + Random.Range(0, 6), c.Z + c.SizeZ);
                    if (w.NaviRegion(p) != obszar || Mathf.Abs(w.NaviHeight(p) - p.z) > 0.5f) continue;
                    float x = p.x + gracz.Bok / 2f, y = p.y + gracz.Bok / 2f;
                    bool wolne = Odl(gracz.X, gracz.Y, x, y) > 10;
                    foreach (Znalezisko z in ukryte) if (Odl(z.X, z.Y, x, y) < (etap == 0 || z.Rodzaj < 2 ? odstep : 3)) wolne = false;
                    if (!wolne) continue;
                    var n = new Znalezisko();
                    n.Rodzaj = etap == 0 ? ukryte.Count % 2 : 2;
                    n.Odmiana = n.Rodzaj == 0 ? nasion++ % 3 : Random.Range(0, nazwy[n.Rodzaj].Length);
                    n.Nazwa = nazwy[n.Rodzaj][n.Odmiana];
                    n.X = x; n.Y = y; n.Z = p.z;
                    n.Glebokosc = Random.Range(0, 100) / 100f;
                    n.Id = Random.Range(idOd[n.Rodzaj], idDo[n.Rodzaj] + 1);
                    n.Ton = tony[n.Rodzaj] * (0.92f + Random.Range(0, 16) / 100f);
                    ukryte.Add(n);
                }
        }
        Console.WriteLine("ukryte: " + Zostalo + " cennych, " + (ukryte.Count - Zostalo) + " smieci");
        foreach (Znalezisko z in ukryte) if (z.Rodzaj < 2) Console.WriteLine("  " + Rodzaje[z.Rodzaj] + " " + z.X + " " + z.Y + " " + z.Z);
    }

    static float Odl(float ax, float ay, float bx, float by) { return Mathf.Sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

    // co jest pod cewka: najmocniejszy sygnal (cewka ok. 0,25 m, gleboko lezace slychac tylko tuz nad nimi)
    static Znalezisko Pod(Vector3 c, out float s)
    {
        Znalezisko n = null;
        s = 0;
        foreach (Znalezisko z in ukryte)
        {
            if (Mathf.Abs(c.z - z.Z) > 1) continue;
            float r = 2.6f - 1.4f * z.Glebokosc, d = Odl(c.x, c.y, z.X, z.Y);
            if (d >= r) continue;
            float t = (1 - d / r) * (1 - 0.6f * z.Glebokosc);
            if (t > s) { s = t; n = z; }
        }
        return n;
    }

    public static void Update(Postac g)
    {
        float dt = Time.Delta();
        odPisku += dt; odSygnalu += dt;
        if (g.Kopie) { nad = null; sila = 0; return; }
        float s;
        nad = Pod(g.Cewka, out s);
        sila = s;
        if (nad == null) return;
        ostatnieId = nad.Id; odSygnalu = 0;
        if (odPisku < 0.06f) return;            // buczenie: krotkie tony jeden za drugim, poki cewka jest nad metalem
        odPisku = 0;
        Audio.Tone(nad.Ton, 0.07f, 0.1f + 0.35f * sila);
    }

    // koniec kopania: najblizej cewki (bez zamachu) albo stop
    public static void Wykop(Postac g)
    {
        Vector3 c = g.CewkaPrzy(0);
        float sx = g.X + g.Bok / 2f, sy = g.Y + g.Bok / 2f, d = Lopata;
        Znalezisko z = null;
        foreach (Znalezisko q in ukryte)
        {
            if (Mathf.Abs(g.Z - q.Z) > 1) continue;
            float e = Mathf.Min(Odl(c.x, c.y, q.X, q.Y), Odl(sx, sy, q.X, q.Y));
            if (e < d) { d = e; z = q; }
        }
        if (z != null) Slad(z.X, z.Y, g.Z); else Slad(c.x, c.y, g.Z);
        if (z == null) { Gra.Napisz("Nic. Sam piach.", 2.5f); return; }
        ukryte.Remove(z);
        Mam[z.Rodzaj]++;
        if (z.Rodzaj == 0) Baza.Nasiona[z.Odmiana]++;
        Baza.Zapisz();
        Audio.Tone(z.Rodzaj < 2 ? 660 : 220, 0.12f, 0.3f);
        string t = z.Rodzaj < 2 ? z.Nazwa : "Smiec: " + z.Nazwa;
        Gra.Napisz(z.Rodzaj < 2 && Zostalo == 0 ? t + "   To juz wszystko cenne na tej mapie!" : t, 4);
    }

    // kawalek wachlarza miedzy dwoma polozeniami cewki: pas o szerokosci cewki (ok. 2 pola w przod i w tyl od niej)
    static void Wycinek(IsoWorld w, Vector3 h, Vector3 a, Vector3 b, int kolor)
    {
        Vector2 p1 = Na(w, h, a, 1.35f), p2 = Na(w, h, b, 1.35f), p3 = Na(w, h, b, 0.65f), p4 = Na(w, h, a, 0.65f);
        Gfx.Quad(p1.x, p1.y, p2.x, p2.y, p3.x, p3.y, p4.x, p4.y, kolor);
    }
    static Vector2 Na(IsoWorld w, Vector3 h, Vector3 c, float k)
    {
        return w.ToScreen(h.x + (c.x - h.x) * k, h.y + (c.y - h.y) * k, c.z);
    }

    static void Slad(float x, float y, float z)
    {
        var o = new Dolek();
        o.Mapa = mapa;
        o.X = x; o.Y = y; o.Z = z;
        o.Cialo = mapa.Swiat.Add(x - 1, y - 1, z + 0.01f, 2, 2, 0.03f, true);
        o.Cialo.Tag = o;
    }

    // blysk cewki, wyswietlacz wykrywacza (ID i sila sygnalu) i to, co gracz juz ma
    public static void Rysuj(Postac g)
    {
        IsoWorld w = mapa.Swiat;
        float zm = w.Zoom;
        if (!g.Kopie)                                       // wachlarz jak pole widzenia w Commandos: zasieg zamachu
        {
            Vector3 h = g.Reka;
            float teraz = g.Zamach;
            float a = Postac.PolZamachu, krok = a / 5;
            for (float t = -a; t < a - 0.01f; t += krok)
            {
                bool tu = teraz >= t && teraz < t + krok;
                Gfx.Alpha(tu ? (nad != null ? 0.6f : 0.42f) : 0.24f);
                Wycinek(w, h, g.CewkaPrzy(t), g.CewkaPrzy(t + krok), tu && nad != null ? Gfx.Lerp(Color.Yellow, Color.Red, sila) : tu ? Gfx.Rgb(200, 255, 170) : Gfx.Rgb(90, 230, 90));
            }
            Gfx.Alpha(1);
        }
        float x0 = 16, y0 = 88;
        Gfx.Alpha(0.6f);
        Gfx.Rect(x0 - 6, y0 - 34, 250, 74, Color.Black);
        Gfx.Alpha(1);
        bool swiezy = odSygnalu < 2;
        Gfx.Text(x0, y0 - 30, "Wykrywacz   ID " + (swiezy ? "" + ostatnieId : "--"), swiezy ? Color.Yellow : Color.White, 22);
        for (int i = 0; i < 12; i++)
        {
            bool pali = sila * 12 > i;
            int k = i < 6 ? Color.Green : i < 10 ? Color.Yellow : Color.Red;
            Gfx.Rect(x0 + i * 20, y0, 16, 30, pali ? k : Gfx.Rgb(50, 50, 50));
        }
        string t = "";
        for (int i = 0; i < 3; i++) t += Rodzaje[i] + ": " + Mam[i] + "   ";
        t += "Cennych zostalo: " + Zostalo;
        float tw = Gfx.TextWidth(t, 24);
        Gfx.Alpha(0.6f);
        Gfx.Rect(8, 8, tw + 20, 38, Color.Black);
        Gfx.Alpha(1);
        Gfx.Text(18, 13, t, Color.White, 24);
    }
}
