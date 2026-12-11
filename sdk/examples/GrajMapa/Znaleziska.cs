// GrajMapa - plik z edytora map (nadpisywany przy "Graj", dopoki Program.cs ma swoja pierwsza linie)
// Szukanie wykrywaczem metalu: rzeczy zakopane w losowych miejscach mapy, do ktorych gracz moze dojsc. Im blizej
// cewki, tym szybsze i wyzsze pikanie; kopanie (Postac.Kop) wyciaga to, co jest pod cewka albo pod nogami.
using Iso;
using IsoMapa;
using System.IO;

class Znalezisko
{
    public int Odmiana;                 // ktora roslina w kapsule
    public int Rodzaj;                  // 0 kapsula z nasionami, 1 elektronika, 2 zlom
    public string Nazwa;
    public float X, Y, Z;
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
    const int Ile = 12;
    const float Zasieg = 45;            // od tylu pol wykrywacz cos slyszy
    const float Lopata = 5;             // z tylu pol da sie wykopac
    public static int[] Mam = new int[3];
    public static string[] Rodzaje = new string[] { "Nasiona", "Elektronika", "Zlom" };
    static string[][] nazwy = new string[][]
    {
        new string[] { "Kapsula z DNA marchewki!", "Kapsula z DNA ziemniaka!", "Kapsula z DNA kukurydzy!" },
        new string[] { "Stara plytka drukowana", "Radio tranzystorowe", "Sprawna lampa elektronowa" },
        new string[] { "Zardzewiala puszka", "Kapsel Nuka-Coli", "Luska po naboju", "Srebrna lyzka", "Niesmiertelnik zolnierza" }
    };
    static Mapa mapa;
    static List<Znalezisko> ukryte = new List<Znalezisko>();
    static float odPisku = 9;
    static float blisko = 999;          // odleglosc najblizszego znaleziska

    public static int Zostalo => ukryte.Count;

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
        // najpierw daleko od siebie; na malej mapie coraz blizej
        for (float odstep = 30; odstep >= 5 && ukryte.Count < Ile; odstep -= 5)
            for (int proba = 0; proba < 200 && ukryte.Count < Ile; proba++)
            {
                IsoObject c = m.Obiekty[Random.Range(0, m.Obiekty.Count)].Cialo;
                var p = new Vector3(c.X, c.Y, c.Z + c.SizeZ);
                if (w.NaviRegion(p) != obszar || Mathf.Abs(w.NaviHeight(p) - p.z) > 0.5f) continue;
                float x = p.x + gracz.Bok / 2f, y = p.y + gracz.Bok / 2f;
                bool wolne = Odl(gracz.X, gracz.Y, x, y) > 12;
                foreach (Znalezisko z in ukryte) if (Odl(z.X, z.Y, x, y) < odstep) wolne = false;
                if (!wolne) continue;
                var n = new Znalezisko();
                n.Rodzaj = ukryte.Count % 3;
                n.Odmiana = n.Rodzaj == 0 ? ukryte.Count / 3 % 3 : Random.Range(0, nazwy[n.Rodzaj].Length);
                n.Nazwa = nazwy[n.Rodzaj][n.Odmiana];
                n.X = x; n.Y = y; n.Z = p.z;
                ukryte.Add(n);
            }
        Console.WriteLine("ukryte znaleziska: " + ukryte.Count);
        foreach (Znalezisko z in ukryte) Console.WriteLine("  " + Rodzaje[z.Rodzaj] + " " + z.X + " " + z.Y + " " + z.Z);
    }

    static float Odl(float ax, float ay, float bx, float by) { return Mathf.Sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

    // najblizsze znalezisko: liczy sie cewka albo stopy gracza, co blizej; inne pietro = daleko
    static Znalezisko Najblizsze(Postac g, out float odl)
    {
        Vector3 c = g.Cewka;
        float sx = g.X + g.Bok / 2f, sy = g.Y + g.Bok / 2f;
        Znalezisko n = null;
        odl = 999;
        foreach (Znalezisko z in ukryte)
        {
            float d = Mathf.Min(Odl(c.x, c.y, z.X, z.Y), Odl(sx, sy, z.X, z.Y)) + 3 * Mathf.Abs(g.Z - z.Z);
            if (d < odl) { odl = d; n = z; }
        }
        return n;
    }

    // 0 = cisza, 1 = tuz pod cewka
    static float Sygnal => Mathf.Clamp(1 - (blisko - 2) / (Zasieg - 2), 0, 1);

    public static void Update(Postac g)
    {
        odPisku += Time.Delta();
        float d;
        Najblizsze(g, out d);
        blisko = d;
        float s = Sygnal;
        if (s <= 0 || g.Kopie) return;
        float co = Mathf.Lerp(1.3f, 0.12f, s);
        if (odPisku < co) return;
        odPisku = 0;
        Audio.Tone(Mathf.Lerp(420, 1300, s), 0.05f, 0.25f);
    }

    // koniec kopania
    public static void Wykop(Postac g)
    {
        float d;
        Znalezisko z = Najblizsze(g, out d);
        Vector3 c = g.Cewka;
        bool jest = z != null && d <= Lopata;
        if (jest) Slad(z.X, z.Y, g.Z); else Slad(c.x, c.y, g.Z);
        if (!jest) { Gra.Napisz("Nic. Sam piach.", 2.5f); return; }
        ukryte.Remove(z);
        Mam[z.Rodzaj]++;
        if (z.Rodzaj == 0) Baza.Nasiona[z.Odmiana]++;
        Baza.Zapisz();
        Audio.Tone(660, 0.12f, 0.3f);
        Gra.Napisz(ukryte.Count > 0 ? z.Nazwa : z.Nazwa + "   To juz wszystko na tej mapie!", 4);
    }

    static void Slad(float x, float y, float z)
    {
        var o = new Dolek();
        o.Mapa = mapa;
        o.X = x; o.Y = y; o.Z = z;
        o.Cialo = mapa.Swiat.Add(x - 1, y - 1, z + 0.01f, 2, 2, 0.03f, true);
        o.Cialo.Tag = o;
    }

    // blysk cewki, sila sygnalu i to, co gracz juz ma
    public static void Rysuj(Postac g)
    {
        float s = Sygnal;
        if (odPisku < 0.1f && s > 0 && !g.Kopie)
        {
            Vector3 c = g.Cewka;
            Vector2 p = mapa.Swiat.ToScreen(c.x, c.y, c.z);
            Gfx.Alpha(0.5f);
            Gfx.Circle(p.x, p.y, 5 * mapa.Swiat.Zoom, Gfx.Lerp(Color.Yellow, Color.Red, s));
            Gfx.Alpha(1);
        }
        float x0 = 16, y0 = 88;
        Gfx.Alpha(0.6f);
        Gfx.Rect(x0 - 6, y0 - 34, 250, 74, Color.Black);
        Gfx.Alpha(1);
        Gfx.Text(x0, y0 - 30, "Wykrywacz", Color.White, 22);
        for (int i = 0; i < 12; i++)
        {
            bool pali = s * 12 > i;
            int k = i < 6 ? Color.Green : i < 10 ? Color.Yellow : Color.Red;
            Gfx.Rect(x0 + i * 20, y0, 16, 30, pali ? k : Gfx.Rgb(50, 50, 50));
        }
        string t = "";
        for (int i = 0; i < 3; i++) t += Rodzaje[i] + ": " + Mam[i] + "   ";
        t += "Zostalo: " + ukryte.Count;
        float tw = Gfx.TextWidth(t, 24);
        Gfx.Alpha(0.6f);
        Gfx.Rect(8, 8, tw + 20, 38, Color.Black);
        Gfx.Alpha(1);
        Gfx.Text(18, 13, t, Color.White, 24);
    }
}
