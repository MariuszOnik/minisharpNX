// GrajMapa - plik z edytora map (nadpisywany przy "Graj", dopoki Program.cs ma swoja pierwsza linie)
// Postac z Fallout Tactics na mapie: animacje z pliku .spr (rozpakowywane dopiero, gdy potrzebne), chodzenie po drodze
// z Mapa.Droga, drabiny, 8 kierunkow. Rysuje sie w kolejnosci z obiektami mapy (pudelko a x a x wysokosc).
using Iso;
using IsoMapa;

// jedna rozpakowana animacja: obrazek z klatkami i kroki (klatki + zdarzenia)
class PostacAnim
{
    public FtAnimation Anim;
    public FtCollection Kol;
    public int Obrazek, Kolumny;
}

// odcinek drogi: dokad, czy po drabinie, w ktora strone patrzy na drabinie
class Odcinek
{
    public Vector3 Cel;
    public bool Drabina, Stala;         // Stala: wysokosc z celu (przy drabinie), nie z podlogi
    public int Kierunek;
}

class Postac : IsoObiekt
{
    public int Bok = 3;                 // pol na bok (FT: czlowiek 3)
    public float Chod = 10, Bieg = 25, Wspinanie = 6;   // pol na sekunde (chod i bieg jak we FreeFT)
    public float KlatekNaSekunde = 15;  // tempo animacji FT
    public bool Biegnie;
    public string Blad = "";
    FtSprite spr;
    Dictionary<string, PostacAnim> animy = new Dictionary<string, PostacAnim>();
    PostacAnim anim;
    string nazwa = "";
    int krok, klatka, kierunek;
    float czas;
    List<Odcinek> droga = new List<Odcinek>();
    float pudX, pudY;                   // na drabinie postac jest przy szczeblach, a pudelko pole przed nimi
    bool maCel;                         // nowy cel podany na drabinie: rusza po zejsciu z niej
    Vector3 nowyCel;

    public bool Idzie => droga.Count > 0;
    public Vector3 Miejsce => new Vector3(X, Y, Z);

    public static Postac Nowa(Mapa mapa, string plik, Vector3 p)
    {
        var o = new Postac();
        o.Mapa = mapa;
        o.Skrypt = "Postac";
        o.spr = FtSprite.Open(plik);
        o.X = p.x; o.Y = p.y; o.Z = p.z;
        o.Cialo = mapa.Swiat.Add(0, 0, 0, o.Bok - 0.4f, o.Bok - 0.4f, o.spr.BoxY, true);
        o.Cialo.Tag = o;
        o.Przestaw();
        o.Graj("StandBreathe");
        return o;
    }

    // pudelko troche mniejsze i wyzej, zeby nie wchodzilo w schodki i sciany (sortowanie tego nie lubi)
    void Przestaw() { Cialo.MoveTo(X + 0.2f - pudX, Y + 0.2f - pudY, Z + 1.05f); }

    // ---------- animacje ----------
    public void Graj(string n)
    {
        if (n == nazwa) return;
        PostacAnim a = Wez(n);
        if (a == null) return;
        nazwa = n; anim = a;
        krok = -1; czas = 0;
        Nastepny();
    }

    public PostacAnim Wez(string n)
    {
        PostacAnim a;
        if (animy.TryGetValue(n, out a)) return a;
        a = null;
        int nr = -1;
        for (int i = 0; i < spr.Anims.Count; i++) if (spr.AnimNames[i].ToLower() == n.ToLower()) nr = i;
        if (nr >= 0)
        {
            int t0 = Time.Millis();
            a = new PostacAnim();
            a.Anim = spr.Anims[nr];
            int c = spr.AnimCollections[nr];
            a.Kol = spr.Decode(c);
            int w, h;
            byte[] px = a.Kol.Sheet(4096, out w, out h);
            a.Obrazek = Gfx.MakeImage(px, w, h);
            a.Kolumny = Math.Max(1, w / a.Kol.CellW);
            spr.Forget(c);              // obrazek juz jest, rozpakowane klatki niepotrzebne
            Console.WriteLine("animacja " + n + ": " + (Time.Millis() - t0) + " ms");
        }
        else Console.WriteLine("nie ma animacji " + n);
        animy[n] = a;
        return a;
    }

    void Nastepny()
    {
        var kroki = anim.Anim.Steps;
        for (int straz = 0; straz < kroki.Count + 2; straz++)
        {
            krok++;
            if (krok >= kroki.Count) krok = 0;
            FtFrame f = kroki[krok];
            if (!f.IsEvent) { klatka = Math.Min(f.Id, anim.Kol.Frames - 1); return; }
            if (f.Id == FtFrame.EvRepeat) krok = -1;
            else if (f.Id == FtFrame.EvJump) krok = f.P0 - 1;
        }
    }

    // kierunek sprajta FT: 0 = +Y mapy (w lewo w gore ekranu), dalej co 45 stopni przez +X
    static int Strona(float dx, float dy)
    {
        int k = Mathf.RoundToInt(Mathf.Atan2(dx, dy) * Mathf.Rad2Deg / 45);
        return (k + 8) % 8;
    }

    public override void Rysuj()
    {
        if (!Widoczny || anim == null) return;
        FtCollection k = anim.Kol;
        int d = kierunek % k.Dirs;
        int i = d * k.Frames + klatka, r = klatka * k.Dirs + d;
        // kotwica klatki to najblizszy rog pudelka (X, Y, Z) - w pliku FT: przesuniecie bez odjetego pudelka
        float kx = spr.OffsetX + 6 * (spr.BoxX - spr.BoxZ) - k.RectL[r] - k.MinX;
        float ky = spr.OffsetY + 3 * (spr.BoxX + spr.BoxZ) - k.RectT[r] - k.MinY;
        IsoWorld w = Mapa.Swiat;
        float s = w.Zoom;
        float m = (Bok - spr.BoxX) / 2f;        // wezsza postac (2 x 2) na srodku swojego pola
        Vector2 p = w.ToScreen(X + m, Y + m, Z);
        Gfx.ImagePart(anim.Obrazek, i % anim.Kolumny * k.CellW, i / anim.Kolumny * k.CellH, k.CellW, k.CellH,
                      p.x - kx * s, p.y - ky * s, s);
    }

    // ---------- chodzenie ----------
    // idzie do celu; false = nie dojdzie (zostaje tam, gdzie jest)
    public bool Idz(Vector3 cel, bool bieg)
    {
        if (droga.Count > 0 && droga[0].Stala)      // na drabinie: najpierw z niej zejdzie
        {
            nowyCel = cel; maCel = true; Biegnie = bieg;
            return true;
        }
        List<Vector3> p = Mapa.Droga(Miejsce, cel);
        if (p.Count == 0) return false;
        Biegnie = bieg;
        droga.Clear();
        for (int i = 1; i < p.Count; i++)
        {
            Vector3 a = p[i - 1], b = p[i];
            float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
            bool drab = Mathf.Abs(dz) >= 3 && Mathf.Min(Mathf.Abs(dx), Mathf.Abs(dy)) < 0.01f &&
                        Mathf.Max(Mathf.Abs(dx), Mathf.Abs(dy)) <= Mathf.Abs(dz) + 0.01f;
            if (!drab) { Dodaj(b, false, false, 0); continue; }
            // koncowki drabiny: srodek jej szerokosci, pole przed nia i pole za nia
            bool wGore = dz > 0;
            Vector3 dol = wGore ? a : b, gora = wGore ? b : a;
            float ux = Mathf.Abs(dx) > Mathf.Abs(dy) ? Mathf.Sign(gora.x - dol.x) : 0;
            float uy = ux == 0 ? Mathf.Sign(gora.y - dol.y) : 0;
            float px = ux == 0 ? dol.x - Bok / 2f : dol.x + 1 + ux - Bok;     // przodem do drabiny, tuz przed nia
            float py = uy == 0 ? dol.y - Bok / 2f : dol.y + 1 + uy - Bok;
            int str = Strona(ux, uy);
            if (wGore)
            {
                if (droga.Count > 0) droga.RemoveAt(droga.Count - 1);
                Dodaj(new Vector3(px, py, dol.z), false, false, 0);
                Dodaj(new Vector3(px, py, gora.z), true, true, str);
                Dodaj(b, false, true, 0);
            }
            else
            {
                Dodaj(new Vector3(px, py, gora.z), false, true, 0);
                Dodaj(new Vector3(px, py, dol.z), true, true, str);
            }
        }
        return true;
    }

    void Dodaj(Vector3 cel, bool drabina, bool stala, int kier)
    {
        var o = new Odcinek();
        o.Cel = cel; o.Drabina = drabina; o.Stala = stala; o.Kierunek = kier;
        droga.Add(o);
    }

    public override void Update()
    {
        float dt = Time.Delta();
        if (maCel && (droga.Count == 0 || !droga[0].Stala)) { maCel = false; Idz(nowyCel, Biegnie); }
        float zostalo = dt;
        for (int straz = 0; straz < 8 && zostalo > 0 && droga.Count > 0; straz++) zostalo = Krok(droga[0], zostalo);
        if (droga.Count == 0) Graj("StandBreathe");
        Przestaw();
        czas += dt;
        while (czas >= 1 / KlatekNaSekunde) { czas -= 1 / KlatekNaSekunde; Nastepny(); }
    }

    // ruch do konca odcinka; zwraca czas, ktory zostal po dojsciu
    float Krok(Odcinek o, float dt)
    {
        if (o.Drabina)
        {
            kierunek = o.Kierunek;
            pudX = Mathf.Sin(kierunek * Mathf.PI / 4); pudY = Mathf.Cos(kierunek * Mathf.PI / 4);
            Graj(o.Cel.z > Z ? "StandClimbup" : "StandClimbdown");
            float ile = Mathf.Abs(o.Cel.z - Z), t = ile / Wspinanie;
            if (t <= dt) { Z = o.Cel.z; droga.RemoveAt(0); return dt - t; }
            Z = Mathf.MoveTowards(Z, o.Cel.z, Wspinanie * dt);
            return 0;
        }
        pudX = 0; pudY = 0;
        float dx = o.Cel.x - X, dy = o.Cel.y - Y;
        float d = Mathf.Sqrt(dx * dx + dy * dy);
        float v = Biegnie && !o.Stala ? Bieg : Chod;
        if (d > 0.05f) kierunek = Strona(dx, dy);
        if (d <= v * dt)
        {
            X = o.Cel.x; Y = o.Cel.y; Z = o.Cel.z;
            droga.RemoveAt(0);
            return dt - d / v;
        }
        Graj(v == Bieg ? "StandRun" : "StandWalk");
        X += dx / d * v * dt; Y += dy / d * v * dt;
        float h = o.Stala ? o.Cel.z : Mapa.Swiat.NaviHeight(Miejsce);
        Z = Mathf.MoveTowards(Z, h, v * dt);            // plynnie po schodkach
        return 0;
    }
}
