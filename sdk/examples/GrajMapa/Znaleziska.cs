// GrajMapa - plik z edytora map (nadpisywany przy "Graj", dopoki Program.cs ma swoja pierwsza linie)
// Szukanie wykrywaczem metalu jak na plazy: wykrywacz milczy, az cewka (zamiatajaca w rytm krokow) przejdzie nad
// metalem - wtedy buczy. Ton i numer ID mowia, co to za metal (zelazo nisko, kapsula wysoko). Gdzie dokladnie lezy,
// trzeba wysluchac: nad sama rzecza piszczy najglosniej, na brzegu cicho i z przerwami (przejdz na krzyz).
// Kopanie (Postac.Kop) wyciaga tylko to, co jest tuz pod cewka. Wykrywacz zjada baterie, laduje ja panel w bazie.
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
    // dolek lopaty: tyle pol od srodka cewki (ok. 0,4 m; gleboko lezace trzeba trafic dokladniej)
    static float Lopata(Znalezisko z) { return 1.6f - 0.5f * z.Glebokosc; }
    public const float Wskazywanie = 3;  // tryb piksela: tak daleko od cewki mozna wskazac miejsce
    public static bool MaPunkt;         // Wykop kopie w punkcie wskazanym w trybie piksela
    public static Vector3 Punkt;

    // co lezy w tym miejscu (w zasiegu lopaty); null = nic
    public static Znalezisko Tu(Vector3 p)
    {
        Znalezisko z = null;
        float d = 99;
        foreach (Znalezisko q in ukryte)
        {
            if (Mathf.Abs(p.z - q.Z) > 1) continue;
            float e = Odl(p.x, p.y, q.X, q.Y);
            if (e < Lopata(q) && e < d) { d = e; z = q; }
        }
        return z;
    }

    // tryb piksela, pudlo: nie kopie, tylko sprawdzenie zjada troche baterii
    public static void Pudlo()
    {
        Bateria = Mathf.Max(0, Bateria - 0.01f);
        Audio.Tone(150, 0.1f, 0.4f);
        Gra.Napisz("Nic tu nie ma", 1.5f);
    }
    // bateria wykrywacza (0..1): zamiatanie zjada ja w ok. 4 minuty chodzenia, panel sloneczny w bazie laduje w 40 s
    public static float Bateria = 1;
    const float Zuzycie = 1f / 240, Ladowanie = 1f / 40;
    static bool slaba;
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
    static Znalezisko nad, slychac;     // slychac: ostatni metal, wykrywacz piszczy jeszcze chwile po zejsciu z niego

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
        Audio.Tone(660, 0.12f, 0.8f);           // jedno "bip" na start: slychac glosnik
        Console.WriteLine("ukryte: " + Zostalo + " cennych, " + (ukryte.Count - Zostalo) + " smieci");
        foreach (Znalezisko z in ukryte) if (z.Rodzaj < 2) Console.WriteLine("  " + Rodzaje[z.Rodzaj] + " " + z.X + " " + z.Y + " " + z.Z);
    }

    static float Odl(float ax, float ay, float bx, float by) { return Mathf.Sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

    // co jest pod cewka: najmocniejszy sygnal (plytko ok. 0,7 m od cewki, gleboko lezace slychac tylko tuz nad nimi)
    static Znalezisko Pod(Vector3 c, out float s)
    {
        Znalezisko n = null;
        s = 0;
        foreach (Znalezisko z in ukryte)
        {
            if (Mathf.Abs(c.z - z.Z) > 1) continue;
            float r = 3.4f - 1.2f * z.Glebokosc, d = Odl(c.x, c.y, z.X, z.Y);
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
        if (g.Idzie && Bateria > 0)
        {
            Bateria = Mathf.Max(0, Bateria - Zuzycie * dt);
            if (Bateria < 0.2f && !slaba) { slaba = true; Gra.Napisz("Bateria slabnie", 2.5f); }
            if (Bateria <= 0) { Gra.Napisz("Bateria pusta. Wroc do bazy - panel sloneczny ja naladuje", 5); Baza.Zapisz(); }
        }
        if (Bateria <= 0) { nad = null; sila = 0; return; }
        float s;
        nad = Pod(g.Cewka, out s);
        sila = s;
        if (nad != null) { ostatnieId = nad.Id; odSygnalu = 0; slychac = nad; }
        if (slychac == null || odSygnalu > 0.2f) return;    // przez cewke przeleci szybko: pisk trwa jeszcze chwile
        if (odPisku < 0.06f) return;            // buczenie: krotkie tony jeden za drugim, poki cewka jest nad metalem
        odPisku = 0;
        if (nad == null || (sila < 0.35f && Random.Range(0, 100) < 45)) return;   // na brzegu: slabo i z przerwami
        // nad srodkiem glosno i odrobine wyzej, na brzegu cicho
        Audio.Tone(nad.Ton * (0.94f + 0.12f * sila), 0.07f, 0.2f + 1.4f * sila);
    }

    // koniec kopania: dolek pod cewka (bez zamachu); wyciaga to, co w nim lezy
    public static void Wykop(Postac g)
    {
        Vector3 c = MaPunkt ? Punkt : g.CewkaPrzy(0);
        MaPunkt = false;
        Znalezisko z = Tu(new Vector3(c.x, c.y, g.Z));
        if (z == null) { Gra.Napisz("Nic. Sam piach.", 2.5f); return; }
        Slad(c.x, c.y, g.Z);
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

    // pasek baterii: 10 kresek
    public static void RysujBaterie(float x0, float y0)
    {
        int k = Bateria > 0.5f ? Color.Green : Bateria > 0.2f ? Color.Yellow : Color.Red;
        Gfx.Text(x0, y0 + 4, "Bateria", Color.White, 20);
        for (int i = 0; i < 10; i++) Gfx.Rect(x0 + 80 + i * 15, y0, 11, 28, Bateria * 10 > i + 0.01f ? k : Gfx.Rgb(50, 50, 50));
    }

    // laduje sie z panelu slonecznego w bazie
    public static void Laduj(float dt)
    {
        if (Bateria >= 1) return;
        Bateria = Mathf.Min(1, Bateria + Ladowanie * dt);
        if (Bateria > 0.2f) slaba = false;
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
                Gfx.Alpha(tu ? 0.42f : 0.24f);          // tylko zasieg: gdzie piszczy, trzeba wysluchac
                Wycinek(w, h, g.CewkaPrzy(t), g.CewkaPrzy(t + krok), Bateria <= 0 ? Gfx.Rgb(120, 120, 120) : tu ? Gfx.Rgb(200, 255, 170) : Gfx.Rgb(90, 230, 90));
            }
            Gfx.Alpha(1);
        }
        float x0 = 16, y0 = 88;
        Gfx.Alpha(0.6f);
        Gfx.Rect(x0 - 6, y0 - 34, 250, 74, Color.Black);
        Gfx.Alpha(1);
        bool swiezy = odSygnalu < 2;
        Gfx.Text(x0, y0 - 30, "Wykrywacz   ID " + (swiezy ? "" + ostatnieId : "--"), swiezy ? Color.Yellow : Color.White, 22);
        RysujBaterie(x0, y0);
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
