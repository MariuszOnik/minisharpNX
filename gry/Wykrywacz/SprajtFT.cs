// Wykrywacz (projekt gry): kod gry; edytor map go nie nadpisuje. Sciezki wzgledne = od folderu projektu.
// Sprajt Fallout Tactics w grze: animacje z pliku .spr (rozpakowywane dopiero, gdy potrzebne) i ich odtwarzanie.
using Iso;
using System.IO;

// jedna rozpakowana animacja: obrazek z klatkami i kroki (klatki + zdarzenia)
class AnimFT
{
    public FtAnimation Anim;
    public FtCollection Kol;
    public int Obrazek, Kolumny;
}

// plik .spr: wspolny dla wszystkich, ktorzy go uzywaja (dziesiec takich samych drzwi = jeden plik)
class SprajtFT
{
    public FtSprite Spr;
    Dictionary<string, AnimFT> animy = new Dictionary<string, AnimFT>();
    static Dictionary<string, SprajtFT> pliki = new Dictionary<string, SprajtFT>();

    public static SprajtFT Wczytaj(string plik)
    {
        SprajtFT s;
        if (pliki.TryGetValue(plik, out s)) return s;
        s = new SprajtFT();
        s.Spr = FtSprite.Open(plik);
        pliki[plik] = s;
        return s;
    }

    // folder FT obok gry albo na karcie; null = nie ma
    public static string FolderFT()
    {
        foreach (string g in new string[] { "../FT", "sdmc:/minisharpnx/FT" }) if (Directory.Exists(g + "/sprajty")) return g;
        return null;
    }

    public AnimFT Wez(string n)
    {
        AnimFT a;
        if (animy.TryGetValue(n, out a)) return a;
        a = null;
        int nr = -1;
        for (int i = 0; i < Spr.Anims.Count; i++) if (Spr.AnimNames[i].ToLower() == n.ToLower()) nr = i;
        if (nr >= 0)
        {
            int t0 = Time.Millis();
            a = new AnimFT();
            a.Anim = Spr.Anims[nr];
            int c = Spr.AnimCollections[nr];
            a.Kol = Spr.Decode(c);
            int w, h;
            byte[] px = a.Kol.Sheet(4096, out w, out h);
            a.Obrazek = Gfx.MakeImage(px, w, h);
            a.Kolumny = Math.Max(1, w / a.Kol.CellW);
            Spr.Forget(c);              // obrazek juz jest, rozpakowane klatki niepotrzebne
            Console.WriteLine("animacja " + n + ": " + (Time.Millis() - t0) + " ms");
        }
        else Console.WriteLine("nie ma animacji " + n);
        animy[n] = a;
        return a;
    }
}

// odtwarzanie animacji jednego obiektu
class OdtwarzaczFT
{
    public SprajtFT Sprajt;
    public float KlatekNaSekunde = 15;  // tempo animacji FT
    public string Nazwa = "";
    public bool Koniec;                 // animacja jednorazowa doszla do ostatniej klatki
    AnimFT anim;
    bool raz;
    int krok, klatka;
    float czas;

    public OdtwarzaczFT(SprajtFT s) { Sprajt = s; }

    public bool Graj(string n, bool tylkoRaz = false)
    {
        if (n == Nazwa) return true;
        AnimFT a = Sprajt.Wez(n);
        if (a == null) return false;
        Nazwa = n; anim = a; raz = tylkoRaz; Koniec = false;
        krok = -1; czas = 0;
        Nastepny();
        return true;
    }

    void Nastepny()
    {
        var kroki = anim.Anim.Steps;
        for (int straz = 0; straz < kroki.Count + 2; straz++)
        {
            krok++;
            if (krok >= kroki.Count)
            {
                if (raz) { krok = kroki.Count - 1; Koniec = true; return; }
                krok = 0;
            }
            FtFrame f = kroki[krok];
            if (!f.IsEvent) { klatka = Math.Min(f.Id, anim.Kol.Frames - 1); return; }
            if (raz && (f.Id == FtFrame.EvRepeat || f.Id == FtFrame.EvJump)) { Koniec = true; return; }
            if (f.Id == FtFrame.EvRepeat) krok = -1;
            else if (f.Id == FtFrame.EvJump) krok = f.P0 - 1;
        }
    }

    public void Update(float dt)
    {
        if (anim == null || Koniec) return;
        czas += dt;
        while (czas >= 1 / KlatekNaSekunde && !Koniec) { czas -= 1 / KlatekNaSekunde; Nastepny(); }
    }

    // (x, y, z) = najblizszy rog pudelka sprajta; px = poprawka w bok (piksele FT)
    public void Rysuj(IsoWorld w, float x, float y, float z, int kierunek, float px = 0)
    {
        if (anim == null) return;
        FtCollection k = anim.Kol;
        FtSprite spr = Sprajt.Spr;
        int d = kierunek % k.Dirs;
        int i = d * k.Frames + klatka, r = klatka * k.Dirs + d;
        // w pliku FT kotwica to przesuniecie bez odjetego pudelka
        float kx = spr.OffsetX + 6 * (spr.BoxX - spr.BoxZ) - k.RectL[r] - k.MinX + px;
        float ky = spr.OffsetY + 3 * (spr.BoxX + spr.BoxZ) - k.RectT[r] - k.MinY;
        float s = w.Zoom;
        Vector2 p = w.ToScreen(x, y, z);
        Gfx.ImagePart(anim.Obrazek, i % anim.Kolumny * k.CellW, i / anim.Kolumny * k.CellH, k.CellW, k.CellH,
                      p.x - kx * s, p.y - ky * s, s);
    }
}
