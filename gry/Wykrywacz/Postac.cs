// Wykrywacz (projekt gry): kod gry; edytor map go nie nadpisuje. Sciezki wzgledne = od folderu projektu.
// Postac z Fallout Tactics na mapie: animacje z pliku .spr (rozpakowywane dopiero, gdy potrzebne), chodzenie po drodze
// z Mapa.Droga, drabiny, 8 kierunkow. Rysuje sie w kolejnosci z obiektami mapy (pudelko a x a x wysokosc).
using Iso;
using IsoMapa;
using M3D;
using System.IO;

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

    // ---------- model 3D (smoke test): te same ruchy co w .spr, rysowane co klatke w dowolnym kacie ----------
    Model3D m3;
    public bool Tryb3D;                 // false = sprajt FT
    byte[] px3;
    int obraz3 = -1, klip3 = -1, w3, h3;
    float klatka3, kat3, tempo3 = 15;
    bool raz3, koniec3;
    string nazwa3 = "", stan3 = "";

    public bool Ma3D => m3 != null;
    public void Wczytaj3D(string plik)
    {
        m3 = new Model3D(File.ReadAllBytes(plik));
        Tryb3D = true;
        kat3 = kierunek * 45;
        Graj3D("StandBreathe", false);
    }

    void Graj3D(string n, bool raz)
    {
        if (m3 == null || n == nazwa3) return;
        string k = n == "StandWalk" || n == "StandRun" ? "szuka" : n == "Kopie" ? "kopie" : "stoi";
        nazwa3 = n; klip3 = m3.Clip(k); klatka3 = 0; raz3 = raz; koniec3 = false;
        tempo3 = n == "StandRun" ? 26 : 15;
    }

    void Update3D(float dt)
    {
        if (m3 == null) return;
        int n = m3.Frames(klip3);
        klatka3 += dt * tempo3;
        if (raz3 && klatka3 >= n - 1) { klatka3 = n - 1; koniec3 = true; }
        float d = kierunek * 45 - kat3;               // plynny obrot w strone, w ktora idzie
        while (d > 180) d -= 360;
        while (d < -180) d += 360;
        kat3 += Mathf.Clamp(d, -540 * dt, 540 * dt);
    }

    void Rysuj3D()
    {
        IsoWorld w = Mapa.Swiat;
        float s = 40;                           // rozmiar sprajta FT; na ekranie powiekszony jak reszta mapy
        int nw = (int)(3.6f * s), nh = (int)(2.9f * s);
        if (nw != w3 || nh != h3 || px3 == null) { w3 = nw; h3 = nh; px3 = new byte[w3 * h3 * 4]; }
        float ax = w3 / 2f, ay = h3 * 0.74f;
        // nowy obrazek tylko po zmianie (pol klatki animacji, kat, zoom): rysowanie kosztuje kilka ms
        string stan = klip3 + " " + (int)(klatka3 * 2) + " " + (int)kat3;
        if (stan != stan3 || obraz3 <= 0)
        {
            stan3 = stan;
            m3.Render(px3, w3, h3, ax, ay, klip3, klatka3, kat3, s);
            if (obraz3 > 0) Gfx.FreeImage(obraz3);
            obraz3 = Gfx.MakeImage(px3, w3, h3);
        }
        Vector2 p = w.ToScreen(X + Bok / 2f, Y + Bok / 2f, Z);
        Gfx.ImagePart(obraz3, 0, 0, w3, h3, p.x - ax * w.Zoom, p.y - ay * w.Zoom, w.Zoom);
    }

    public bool Idzie => droga.Count > 0;
    public bool UmieKopac => odt.Sprajt.Spr.CollectionOf("Kopie") >= 0;

    public void Kop()
    {
        if (kopie || !UmieKopac || (droga.Count > 0 && droga[0].Stala)) return;
        droga.Clear();
        kopie = true;
        czasKopania = 0;
        odt.Graj("Kopie", true);
        Graj3D("Kopie", true);
    }

    public bool Kopie => kopie;

    // zamach wykrywacza jak w animacji "szuka" (64 klatki po 15 na sekunde, jeden zamach w lewo i w prawo):
    // obrot w miejscu o 45 stopni: +1 w lewo, -1 w prawo (kierunki FT ida zgodnie z zegarem: 0 = +Y, 2 = +X)
    public void Obroc(int strona)
    {
        if (kopie || droga.Count > 0) return;
        kierunek = (kierunek - strona + 8) % 8;
    }

    // celowanie cewka: staje tak, zeby cewka (bez zamachu) wypadla w punkcie (x, y), i patrzy w jego strone
    int patrzNaKoncu = -1;
    public bool CelujCewka(float x, float y, float z, bool bieg)
    {
        float sx = X + Bok / 2f, sy = Y + Bok / 2f;
        int k = Mathf.Abs(x - sx) + Mathf.Abs(y - sy) < 0.5f ? kierunek : Strona(x - sx, y - sy);
        float a = k * Mathf.PI / 4;
        var cel = new Vector3(x - DoCewki * Mathf.Sin(a) - Bok / 2f, y - DoCewki * Mathf.Cos(a) - Bok / 2f, z);
        if (Mathf.Abs(cel.x - X) + Mathf.Abs(cel.y - Y) < 0.3f) { Stoj(); kierunek = k; return true; }   // juz stoi dobrze
        if (!Idz(cel, bieg)) return false;
        patrzNaKoncu = k;
        return true;
    }

    // stopnie od kierunku marszu, dodatnie = w lewo
    float czasChodu;
    float przeszedl, bylX, bylY, bylZ, czasKopania;    // dzwieki krokow i lopaty
    // (sprajt ma z niej 24 klatki, wiec tam zamach jest szybszy)
    // w grze zamach obejmuje 360 / 8 = 45 stopni: wachlarze z 8 kierunkow skladaja sie w pelne kolo
    public const float PolZamachu = 22.5f, DoCewki = 5.7f;
    public float Zamach => !kopie ? PolZamachu * Mathf.Sin(2 * Mathf.PI * czasChodu * 15 / (Tryb3D && m3 != null ? 64 : 24)) : 0;

    // gdzie na ziemi jest cewka wykrywacza: reka z prawej (0,21 m), wysiegnik 0,98 m, 1 pole = 0,2121 m
    public Vector3 Cewka => CewkaPrzy(Zamach);
    public Vector3 CewkaPrzy(float zamach)
    {
        float t = zamach * Mathf.PI / 180;
        return PrzedPostacia(DoCewki * Mathf.Sin(t), DoCewki * Mathf.Cos(t));
    }
    // srodek zamachu: srodek postaci
    public Vector3 Reka => PrzedPostacia(0, 0);
    // punkt na ziemi: tyle pol w lewo i do przodu od srodka postaci
    public Vector3 PrzedPostacia(float lewo, float przod)
    {
        float a = (Tryb3D && m3 != null ? kat3 : kierunek * 45) * Mathf.PI / 180;
        return new Vector3(X + Bok / 2f + przod * Mathf.Sin(a) - lewo * Mathf.Cos(a), Y + Bok / 2f + przod * Mathf.Cos(a) + lewo * Mathf.Sin(a), Z);
    }
    public Vector3 Miejsce => new Vector3(X, Y, Z);

    public static Postac Nowa(Mapa mapa, string plik, Vector3 p)
    {
        var o = new Postac();
        o.Mapa = mapa;
        o.Skrypt = "Postac";
        o.odt = new OdtwarzaczFT(SprajtFT.Wczytaj(plik));
        o.X = p.x; o.Y = p.y; o.Z = p.z;
        o.Wstaw();
        o.Graj("StandBreathe");
        return o;
    }

    void Wstaw()
    {
        Cialo = Mapa.Swiat.Add(0, 0, 0, Bok - 0.4f, Bok - 0.4f, odt.Sprajt.Spr.BoxY, true);
        Cialo.Tag = this;
        if (UmieKopac)
        {
            var pod = new Podkladka();
            pod.Mapa = Mapa; pod.Widoczny = false;
            podkladka = Mapa.Swiat.Add(0, 0, 0, 7, 7, 0.5f, true);
            podkladka.Tag = pod;
        }
        Przestaw();
    }

    // na inna mape (baza i pustkowie)
    public void Przenies(Mapa m, Vector3 p)
    {
        Mapa.Swiat.Remove(Cialo);
        if (podkladka != null) Mapa.Swiat.Remove(podkladka);
        droga.Clear();
        kopie = false; maCel = false;
        pudX = 0; pudY = 0;
        Mapa = m;
        X = p.x; Y = p.y; Z = p.z;
        Wstaw();
        Graj("StandBreathe");
    }

    // pudelko troche mniejsze i wyzej, zeby nie wchodzilo w schodki i sciany (sortowanie tego nie lubi)
    void Przestaw()
    {
        Cialo.MoveTo(X + 0.2f - pudX, Y + 0.2f - pudY, Z + 1.05f);
        if (podkladka == null) return;          // w strone, w ktora patrzy (tam siega wykrywacz)
        float a = kierunek * Mathf.PI / 4;
        podkladka.MoveTo(X + Bok / 2f - 3.5f + 3.5f * Mathf.Sin(a), Y + Bok / 2f - 3.5f + 3.5f * Mathf.Cos(a), Z + 0.05f);
    }

    public void Graj(string n) { if (n != odt.Nazwa) czasChodu = 0; odt.Graj(n); Graj3D(n, false); }
    public void Wczytaj(string n) { odt.Sprajt.Wez(n); }       // animacja od razu, zeby gra potem nie stawala

    // kierunek sprajta FT: 0 = +Y mapy (w lewo w gore ekranu), dalej co 45 stopni przez +X
    static int Strona(float dx, float dy)
    {
        int k = Mathf.RoundToInt(Mathf.Atan2(dx, dy) * Mathf.Rad2Deg / 45);
        return (k + 8) % 8;
    }

    // patrzy w gore ekranu (kierunki 0, 1, 2): wykrywacz jest za postacia
    public bool PatrzyWGore => !(Tryb3D && m3 != null) && kierunek <= 2;

    public override void Rysuj()
    {
        if (!Widac) return;
        if (Tryb3D && m3 != null) { Rysuj3D(); return; }
        if (PatrzyWGore) Znaleziska.Wachlarz(this);    // wachlarz za plecami: najpierw on, postac na nim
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
        patrzNaKoncu = -1;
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
        if (droga.Count == 0 && patrzNaKoncu >= 0) { kierunek = patrzNaKoncu; patrzNaKoncu = -1; }
        if (droga.Count == 0 && !kopie) Graj("StandBreathe");
        Przestaw();
        odt.Update(dt);
        if (Idzie)
        {
            czasChodu += dt * (Biegnie ? 26f / 15 : 1);
            // kroki co kawalek drogi: chod co 5 pol (ok. 1 m), bieg co 6, drabina co 2 szczeble
            bool drab = droga[0].Drabina;
            przeszedl += Mathf.Abs(X - bylX) + Mathf.Abs(Y - bylY) + Mathf.Abs(Z - bylZ);
            if (przeszedl >= (drab ? 2 : Biegnie ? 6 : 5))
            {
                przeszedl = 0;
                Dzwiek.Graj(drab ? "standnormalleathladder" : Gra.WBazie ? "standnormalleathmetal" : "standnormalleathgravel", 0.45f);
            }
        }
        else if (!kopie) czasChodu += dt;      // na postoju cewka dalej zamiata lewo-prawo (pasek w wachlarzu jezdzi)
        bylX = X; bylY = Y; bylZ = Z;
        if (kopie)                              // lopata wchodzi w ziemie w 3. klatce kazdego z 3 sztychow (po 14 klatek, 15 na s)
        {
            float przed = czasKopania;
            czasKopania += dt;
            for (int i = 0; i < 3; i++)
            {
                float t = (14 * i + 2.8f) / 15;
                if (przed < t && czasKopania >= t) Dzwiek.Graj("lopata", 0.8f);
            }
        }
        Update3D(dt);
        if (kopie && (Tryb3D && m3 != null ? koniec3 : odt.Koniec)) { kopie = false; Znaleziska.Wykop(this); }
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
