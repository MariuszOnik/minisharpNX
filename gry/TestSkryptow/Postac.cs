// TestSkryptow (projekt gry): postac gracza, odchudzona kopia z Wykrywacza (bez wykrywacza, kopania i 3D).
// Postac na mapie: animacje z zasobu (.json + arkusze PNG, Animacja.cs) albo prosto z pliku FT .spr (SprajtFT.cs) -
// wybor rozszerzeniem pliku (Program.PostacPlik). Chodzenie po drodze z Map.Droga, drabiny, 8 kierunkow.
// Rysuje sie w kolejnosci z obiektami mapy (pudelko a x a x wysokosc).
using Iso;
using IsoMapa;
using System.IO;

// odcinek drogi: dokad, czy po drabinie, w ktora strone patrzy na drabinie
class Odcinek
{
    public Vector3 Cel;
    public bool Drabina, Stala;         // Stala: wysokosc z celu (przy drabinie), nie z podlogi
    public int Kierunek;
}

class Postac : MapObject
{
    public int Bok = 3;                 // pol na bok (FT: czlowiek 3)
    public float Chod = 10, Bieg = 25, Wspinanie = 6;   // pol na sekunde (chod i bieg jak we FreeFT)
    public bool Biegnie;
    OdtwarzaczFT odtFT;                 // postac z pliku .spr
    OdtwarzaczAnim odtA;                // postac z zasobu .json (arkusze PNG)
    int bx = 3, by = 9;                 // pudelko z pliku: szerokosc i wysokosc
    int kierunek;
    List<Odcinek> droga = new List<Odcinek>();
    float pudX, pudY;                   // na drabinie postac jest przy szczeblach, a pudelko pole przed nimi
    bool maCel;                         // nowy cel podany na drabinie: rusza po zejsciu z niej
    Vector3 nowyCel;
    float przeszedl, bylX, bylY, bylZ;  // dzwieki krokow

    public bool Idzie => droga.Count > 0;
    public Vector3 Miejsce => new Vector3(X, Y, Z);

    // plik: "zasoby/.../x.json" (zasob PNG) albo "zasoby/.../x.spr" (plik FT)
    public static Postac Nowa(Mapa mapa, string plik, Vector3 p)
    {
        var o = new Postac();
        o.Map = mapa;
        o.Script = "Postac";
        if (plik.EndsWith(".spr"))
        {
            o.odtFT = new OdtwarzaczFT(SprajtFT.Wczytaj(plik));
            o.bx = o.odtFT.Sprajt.Spr.BoxX; o.by = o.odtFT.Sprajt.Spr.BoxY;
        }
        else
        {
            AnimZasob z = AnimZasob.Wczytaj(plik.Substring(0, plik.Length - 5));
            if (z == null) throw new Exception("nie ma " + plik);
            o.odtA = new OdtwarzaczAnim(z);
            if (z.Plik.Pudlo != null) { o.bx = z.Plik.Pudlo.X; o.by = z.Plik.Pudlo.Y; }
        }
        o.X = p.x; o.Y = p.y; o.Z = p.z;
        o.Wstaw();
        o.Graj("StandBreathe");
        return o;
    }

    void Wstaw()
    {
        Body = Map.Swiat.Add(0, 0, 0, Bok - 0.4f, Bok - 0.4f, by, true);
        Body.Tag = this;
        Przestaw();
    }

    // na inna mape
    public void Przenies(Mapa m, Vector3 p)
    {
        Map.Swiat.Remove(Body);
        droga.Clear();
        maCel = false;
        pudX = 0; pudY = 0;
        Map = m;
        X = p.x; Y = p.y; Z = p.z;
        Wstaw();
        Graj("StandBreathe");
    }

    // pudelko troche mniejsze i wyzej, zeby nie wchodzilo w schodki i sciany (sortowanie tego nie lubi)
    void Przestaw() { Body.MoveTo(X + 0.2f - pudX, Y + 0.2f - pudY, Z + 1.05f); }

    public void Graj(string n) { if (odtFT != null) odtFT.Graj(n); else odtA.Graj(n); }
    // animacja od razu, zeby gra potem nie stawala
    public void Wczytaj(string n) { if (odtFT != null) odtFT.Sprajt.Wez(n); else odtA.Zasob.Przygotuj(n); }

    // kierunek sprajta FT: 0 = +Y mapy (w lewo w gore ekranu), dalej co 45 stopni przez +X
    static int Strona(float dx, float dy)
    {
        int k = Mathf.RoundToInt(Mathf.Atan2(dx, dy) * Mathf.Rad2Deg / 45);
        return (k + 8) % 8;
    }

    public override void Draw()
    {
        if (!IsShown) return;
        float m = (Bok - bx) / 2f;                      // wezsza postac (2 x 2) na srodku swojego pola
        if (odtFT != null) odtFT.Rysuj(Map.Swiat, X + m, Y + m, Z, kierunek);
        else odtA.Rysuj(Map.Swiat, X + m, Y + m, Z, kierunek);
    }

    // odwraca sie w strone punktu mapy
    public void PatrzNa(float x, float y) { kierunek = Strona(x - X - Bok / 2f, y - Y - Bok / 2f); }

    // ---------- chodzenie ----------
    public void Stoj() { if (droga.Count == 0 || !droga[0].Stala) droga.Clear(); }

    // idzie do celu; false = nie dojdzie (zostaje tam, gdzie jest)
    public bool Idz(Vector3 cel, bool bieg)
    {
        if (droga.Count > 0 && droga[0].Stala)      // na drabinie: najpierw z niej zejdzie
        {
            nowyCel = cel; maCel = true; Biegnie = bieg;
            return true;
        }
        List<Vector3> p = Map.Droga(Miejsce, cel);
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
        if (odtFT != null) odtFT.Update(dt); else odtA.Update(dt);
        if (Idzie)
        {
            // kroki co kawalek drogi: chod co 5 pol (ok. 1 m), bieg co 6, drabina co 2 szczeble
            bool drab = droga[0].Drabina;
            przeszedl += Mathf.Abs(X - bylX) + Mathf.Abs(Y - bylY) + Mathf.Abs(Z - bylZ);
            if (przeszedl >= (drab ? 2 : Biegnie ? 6 : 5))
            {
                przeszedl = 0;
                Sound.Play(drab ? "standnormalleathladder" : "standnormalleathmetal", 0.45f);
            }
        }
        bylX = X; bylY = Y; bylZ = Z;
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
        float h = o.Stala ? o.Cel.z : Map.Swiat.NaviHeight(Miejsce);
        Z = Mathf.MoveTowards(Z, h, v * dt);            // plynnie po schodkach
        return 0;
    }
}
