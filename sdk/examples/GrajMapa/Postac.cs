// GrajMapa - plik z edytora map (nadpisywany przy "Graj", dopoki Program.cs ma swoja pierwsza linie)
// Postac z Fallout Tactics na mapie: animacje z pliku .spr (rozpakowywane dopiero, gdy potrzebne), chodzenie po drodze
// z Mapa.Droga, drabiny, 8 kierunkow. Rysuje sie w kolejnosci z obiektami mapy (pudelko a x a x wysokosc).
using Iso;
using IsoMapa;

// odcinek drogi: dokad, czy po drabinie, w ktora strone patrzy na drabinie
class Odcinek
{
    public Vector3 Cel;
    public bool Drabina, Stala;         // Stala: wysokosc z celu (przy drabinie), nie z podlogi
    public int Kierunek;
}

// Niewidzialna plaska podkladka pod tym, co wystaje poza pudelko postaci (wykrywacz metalu): dzieki niej podloga
// przed postacia rysuje sie wczesniej niz postac (silnik porownuje tylko pudelka, ktore nachodza na siebie na ekranie).
class Podkladka : IsoObiekt
{
    public override void Rysuj() { }
}

class Postac : IsoObiekt
{
    IsoObject podkladka;                // null = postac nie ma nic wystajacego
    public int Bok = 3;                 // pol na bok (FT: czlowiek 3)
    public float Chod = 10, Bieg = 25, Wspinanie = 6;   // pol na sekunde (chod i bieg jak we FreeFT)
    public bool Biegnie;
    OdtwarzaczFT odt;
    int kierunek;
    List<Odcinek> droga = new List<Odcinek>();
    float pudX, pudY;                   // na drabinie postac jest przy szczeblach, a pudelko pole przed nimi
    bool maCel;                         // nowy cel podany na drabinie: rusza po zejsciu z niej
    Vector3 nowyCel;

    bool kopie;                         // gra animacje "Kopie" (klekanie i kopanie), rusza sie = przerywa

    public bool Idzie => droga.Count > 0;
    public bool UmieKopac => odt.Sprajt.Spr.CollectionOf("Kopie") >= 0;

    // czy punkt ekranu jest na postaci
    public bool Pod(float ex, float ey)
    {
        IsoWorld w = Mapa.Swiat;
        Vector2 p = w.ToScreen(X + Bok / 2f, Y + Bok / 2f, Z);
        return Mathf.Abs(ex - p.x) < 14 * w.Zoom && ey < p.y + 4 * w.Zoom && ey > p.y - 66 * w.Zoom;
    }

    public void Kop()
    {
        if (kopie || !UmieKopac || (droga.Count > 0 && droga[0].Stala)) return;
        droga.Clear();
        kopie = true;
        odt.Graj("Kopie", true);
    }

    static string[] Znaleziska = new string[] { "Nic. Sam piach.", "Nic. Sam piach.", "Zardzewiala puszka", "Kapsel Nuka-Coli!",
        "Luska po naboju", "Niesmiertelnik zolnierza", "Srebrna lyzka", "Sprawny zegarek!", "Moneta sprzed wojny!" };

    void Wykopane()
    {
        kopie = false;
        Gra.Napisz(Znaleziska[Random.Range(0, Znaleziska.Length)], 4);
    }
    public Vector3 Miejsce => new Vector3(X, Y, Z);

    public static Postac Nowa(Mapa mapa, string plik, Vector3 p)
    {
        var o = new Postac();
        o.Mapa = mapa;
        o.Skrypt = "Postac";
        o.odt = new OdtwarzaczFT(SprajtFT.Wczytaj(plik));
        o.X = p.x; o.Y = p.y; o.Z = p.z;
        o.Cialo = mapa.Swiat.Add(0, 0, 0, o.Bok - 0.4f, o.Bok - 0.4f, o.odt.Sprajt.Spr.BoxY, true);
        o.Cialo.Tag = o;
        if (o.UmieKopac)
        {
            var pod = new Podkladka();
            pod.Mapa = mapa; pod.Widoczny = false;
            o.podkladka = mapa.Swiat.Add(0, 0, 0, 7, 7, 0.5f, true);
            o.podkladka.Tag = pod;
        }
        o.Przestaw();
        o.Graj("StandBreathe");
        return o;
    }

    // pudelko troche mniejsze i wyzej, zeby nie wchodzilo w schodki i sciany (sortowanie tego nie lubi)
    void Przestaw()
    {
        Cialo.MoveTo(X + 0.2f - pudX, Y + 0.2f - pudY, Z + 1.05f);
        if (podkladka == null) return;          // w strone, w ktora patrzy (tam siega wykrywacz)
        float a = kierunek * Mathf.PI / 4;
        podkladka.MoveTo(X + Bok / 2f - 3.5f + 3.5f * Mathf.Sin(a), Y + Bok / 2f - 3.5f + 3.5f * Mathf.Cos(a), Z + 0.05f);
    }

    public void Graj(string n) { odt.Graj(n); }
    public void Wczytaj(string n) { odt.Sprajt.Wez(n); }       // animacja od razu, zeby gra potem nie stawala

    // kierunek sprajta FT: 0 = +Y mapy (w lewo w gore ekranu), dalej co 45 stopni przez +X
    static int Strona(float dx, float dy)
    {
        int k = Mathf.RoundToInt(Mathf.Atan2(dx, dy) * Mathf.Rad2Deg / 45);
        return (k + 8) % 8;
    }

    public override void Rysuj()
    {
        if (!Widac) return;
        float m = (Bok - odt.Sprajt.Spr.BoxX) / 2f;     // wezsza postac (2 x 2) na srodku swojego pola
        odt.Rysuj(Mapa.Swiat, X + m, Y + m, Z, kierunek);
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
        if (droga.Count > 0) kopie = false;
        if (droga.Count == 0 && !kopie) Graj("StandBreathe");
        Przestaw();
        odt.Update(dt);
        if (kopie && odt.Koniec) Wykopane();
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
