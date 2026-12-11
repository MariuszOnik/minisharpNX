// GrajMapa - plik z edytora map (nadpisywany przy "Graj"; usun te linie, zeby zmieniac go po swojemu)
// Mapa z edytora w grze: start.json (pisze go edytor) mowi, ktora mapa i gdzie zaczyna gracz. Stop = powrot do edytora.
// Stukniecie = idz tam, dwa szybkie = biegnij. Palcem / galka / krzyzakiem przesuwasz widok, Y = widok na gracza,
// L / R = zoom. Obiekt ze skryptem: stukniecie = podejdz i uzyj, A = uzyj najblizszego.
using Iso;
using IsoMapa;
using System.IO;
using System.Text.Json;

class Start
{
    public string Mapa { get; set; }
    public float X { get; set; }
    public float Y { get; set; }
    public float Z { get; set; }
    public float Zoom { get; set; }
    public bool Gracz { get; set; }         // true: X, Y, Z to znacznik startu z edytora, false: srodek widoku
}

class Program
{
    static string PostacPlik = "/sprajty/characters/leathermale.spr";
    const string Poszukiwacz = "/sprajty/characters/poszukiwacz.spr";   // z wykrywaczem metalu, gdy jest w FT
    static Mapa mapa;
    static Postac gracz;
    static bool sledz = true;
    static string info = "";
    static float infoCzas;
    static bool dotyka, ciagne;                 // palec na ekranie; przesuwa widok
    static float startX, startY, poprzX, poprzY;
    static float odStukniecia = 9;
    static IsoObiekt doUzycia;                  // gracz idzie do tego obiektu
    static Vector3 cel;
    static float celCzas;

    static void Main()
    {
        Start s = JsonSerializer.Deserialize<Start>(File.ReadAllText("start.json"));
        int t0 = Time.Millis();
        Gra.WBazie = s.Mapa.Contains("FT/baza/");   // "Graj" na samej mapie bazy
        mapa = Mapa.Wczytaj(s.Mapa, Baza.SkryptPustkowia);
        Gra.Mapa = mapa;
        foreach (IsoObiekt o in mapa.Obiekty)      // blokady z edytora ("Invisible Tile") w grze nie widac
            if (o.Sprajt.Nazwa != null && o.Sprajt.Nazwa.Contains("Invisible Tile"))
            {
                o.Widoczny = false;
                if (o.Skrypt != null) continue;    // strefa: niewidzialny kafel ze skryptem (PoWejsciu)
                mapa.Swiat.Remove(o.Cialo);        // i nie laczy ze soba dachow sasiednich domow
            }
        if (s.Gracz && !Gra.WBazie && File.Exists(SprajtFT.FolderFT() + Poszukiwacz)) Baza.Wkop(mapa, s.X, s.Y, s.Z);
        mapa.WczytajObrazy();                      // od razu wszystkie, zeby gra nie stawala w trakcie
        mapa.Swiat.Sort(0, 0, 1, 1);               // kolejnosc rysowania kafli tez liczy sie raz, teraz
        int t1 = Time.Millis();
        mapa.Chodzenie(3);
        Console.WriteLine("mapa " + (t1 - t0) + " ms, chodzenie " + (Time.Millis() - t1) + " ms");
        IsoWorld w = mapa.Swiat;
        if (s.Zoom > 0) w.Zoom = s.Zoom;
        Vector2 p = w.ToScreen(s.X, s.Y, s.Z);
        w.CameraX += Gfx.Width() / 2 - p.x;
        w.CameraY += Gfx.Height() / 2 - p.y;
        Gracz(s);
    }

    // gracz w miejscu do stania najblizej srodka widoku
    static void Gracz(Start s)
    {
        if (File.Exists(SprajtFT.FolderFT() + Poszukiwacz)) PostacPlik = Poszukiwacz;
        string plik = SprajtFT.FolderFT() + PostacPlik;
        if (!File.Exists(plik)) { Napisz("Nie ma postaci " + PostacPlik + " - tylko podglad mapy", 10); return; }
        Vector3 m = new Vector3(0, 0, 0);
        bool jest = false;
        if (s.Gracz && mapa.Swiat.NaviRegion(new Vector3(s.X, s.Y, s.Z)) >= 0) { m = new Vector3(s.X, s.Y, s.Z); jest = true; }
        for (int r = 0; r <= Gfx.Width() && !jest; r += 20)         // coraz szersze kola wokol srodka
            for (int k = 0; k < 16 && !jest; k++)
            {
                float a = k * Mathf.PI / 8;
                jest = mapa.MiejscePod(Gfx.Width() / 2 + r * Mathf.Cos(a), Gfx.Height() / 2 + r * Mathf.Sin(a), out m);
            }
        if (!jest) { Napisz("Tu nie ma gdzie stanac - przesun widok w edytorze nad podloge", 10); return; }
        int t = Time.Millis();
        try { gracz = Postac.Nowa(mapa, plik, m); }
        catch (Exception e) { Napisz("Postac: " + e.Message, 10); return; }
        Gra.Gracz = gracz;
        string m3d = SprajtFT.FolderFT() + "/modele/poszukiwacz.m3d";
        // postac 3D (modul M3D, smoke test 2026-12-11) na razie wylaczona: true = wczytaj, B przelacza 3D / sprajt
        bool z3D = false;
        if (z3D && gracz.UmieKopac && File.Exists(m3d)) gracz.Wczytaj3D(m3d);
        gracz.Wczytaj("StandWalk");                 // od razu, zeby gra nie stawala przy pierwszym uzyciu
        gracz.Wczytaj("StandRun");
        if (gracz.UmieKopac) Baza.Wczytaj();
        if (gracz.UmieKopac && !Gra.WBazie) { gracz.Wczytaj("Kopie"); Znaleziska.Ukryj(mapa, gracz); Gra.Napisz("Chodz i sluchaj: buczy, gdy cewka jest nad metalem (nisko = zelazo, wysoko = cos cennego). X (S) = kop, ZL / ZR (1 / 2) = obrot", 8); }
        bool drabiny = false;
        foreach (IsoObiekt o in mapa.Obiekty) if (o.Sprajt.Nazwa != null && o.Sprajt.Nazwa.Contains("Ladder")) drabiny = true;
        if (drabiny) { gracz.Wczytaj("StandClimbup"); gracz.Wczytaj("StandClimbdown"); }
        Console.WriteLine("postac " + (Time.Millis() - t) + " ms, miejsce " + m.x + " " + m.y + " " + m.z);
    }

    static void Napisz(string t, float ile) { info = t; infoCzas = ile; Console.WriteLine(t); }

    // stukniecie: najwyzsze miejsce pod palcem, do ktorego gracz dojdzie (dach nad glowa odpada, podloga pod nim nie)
    static void Stukniecie(float ex, float ey)
    {
        bool bieg = odStukniecia < 0.4f;
        odStukniecia = 0;
        IsoObiekt ob = mapa.Pod(ex, ey, true);
        if (ob != null) ob.Dotkniety();
        if (gracz == null) return;
        sledz = true;
        doUzycia = null;
        if (ob != null) { Podejdz(ob, bieg); return; }
        IsoWorld w = mapa.Swiat;
        float b = gracz.Bok / 2f;
        Vector2 o0 = w.ToScreen(0, 0, 0), o1 = w.ToScreen(b, b, 0);
        ex -= o1.x - o0.x; ey -= o1.y - o0.y;   // palec wskazuje srodek postaci, droga liczy jej rog
        int obszar = w.NaviRegion(gracz.Miejsce);
        // najpierw dokladnie pod palcem, potem troche obok (przy scianie postac sie nie miesci)
        for (int r = 0; r <= 4; r += 2)
            for (int k = 0; k < (r == 0 ? 1 : 8); k++)
            {
                float a = k * Mathf.PI / 4, x = ex + r * 6 * w.Zoom * Mathf.Cos(a), y = ey + r * 3 * w.Zoom * Mathf.Sin(a);
                Vector3 p;
                if (!mapa.MiejscePod(x, y, out p)) continue;
                for (float z = Mathf.Min(p.z, Mathf.Floor(mapa.DachOd - 1)); z >= p.z - 60; z -= 1)
                {
                    Vector3 q = w.FromScreen(x, y, z);
                    if (w.NaviRegion(q) != obszar || Mathf.Abs(w.NaviHeight(q) - z) > 0.5f) continue;
                    if (!gracz.Idz(q, bieg)) continue;
                    cel = q; celCzas = 1;
                    return;
                }
            }
        Napisz("Tam nie dojde", 1.5f);
    }

    // idzie do obiektu ze skryptem, a na miejscu go uzywa (PoUzyciu)
    static void Podejdz(IsoObiekt o, bool bieg)
    {
        IsoWorld w = mapa.Swiat;
        IsoObject c = o.Cialo;
        int b = gracz.Bok, obszar = w.NaviRegion(gracz.Miejsce);
        doUzycia = o;
        if (mapa.Odleglosc(gracz.Miejsce, b, o) <= 2.5f) { gracz.Stoj(); return; }
        // miejsca dookola obiektu, od najblizszego
        var m = new List<Vector3>();
        for (float x = c.X - b - 1; x <= c.X + c.SizeX + 1; x += 1)
            for (float y = c.Y - b - 1; y <= c.Y + c.SizeY + 1; y += 1)
                if (x <= c.X - b || x >= c.X + c.SizeX || y <= c.Y - b || y >= c.Y + c.SizeY) m.Add(new Vector3(x, y, c.Z));
        float gx = gracz.X, gy = gracz.Y;
        m.Sort((p, q) => ((p.x - gx) * (p.x - gx) + (p.y - gy) * (p.y - gy)).CompareTo((q.x - gx) * (q.x - gx) + (q.y - gy) * (q.y - gy)));
        for (int dz = c.SizeZ <= 1 ? -1 : 0; dz <= 8; dz += dz < 0 ? 1 : 2)  // plaski (wlaz): stoi sie nad nim; inaczej podloga na wysokosci obiektu albo nizej (dzwignia na scianie)
            foreach (Vector3 p in m)
            {
                Vector3 q = new Vector3(p.x, p.y, p.z - dz);
                if (w.NaviRegion(q) != obszar) continue;
                List<Vector3> d = mapa.Droga(gracz.Miejsce, q);
                if (d.Count == 0 || mapa.Odleglosc(d[d.Count - 1], b, o) > 2.5f) continue;
                if (gracz.Idz(q, bieg)) { cel = d[d.Count - 1]; celCzas = 1; return; }
            }
        doUzycia = null;
        Gra.Napisz("Nie dojde tam", 1.5f);
    }

    static void Uzyj(IsoObiekt o)
    {
        doUzycia = null;
        gracz.PatrzNa(o.Cialo.X + o.Cialo.SizeX / 2, o.Cialo.Y + o.Cialo.SizeY / 2);
        o.PoUzyciu();
    }

    static void Dotyk()
    {
        IsoWorld w = mapa.Swiat;
        odStukniecia += Time.Delta();
        if (Input.Touching())
        {
            float x = Input.TouchX(), y = Input.TouchY();
            if (!dotyka) { dotyka = true; ciagne = false; startX = x; startY = y; poprzX = x; poprzY = y; }
            if (!ciagne && Mathf.Abs(x - startX) + Mathf.Abs(y - startY) > 20) { ciagne = true; sledz = false; }
            if (ciagne) { w.CameraX += x - poprzX; w.CameraY += y - poprzY; }
            poprzX = x; poprzY = y;
        }
        else
        {
            if (dotyka && !ciagne) Stukniecie(startX, startY);
            dotyka = false;
        }
    }

    // wlaz i drabina: pustkowie <-> baza, gracz wraca tam, skad przyszedl
    static Mapa inna;
    static Vector3 inneMiejsce;
    static void Przejdz()
    {
        Vector3 skad = gracz.Miejsce, dokad = inna != null ? inneMiejsce : Baza.Wejscie();
        Mapa nowa = inna ?? Baza.Mapa;
        float zoom = mapa.Swiat.Zoom;
        inna = mapa; inneMiejsce = skad;
        mapa = nowa; Gra.Mapa = nowa;
        Gra.WBazie = nowa == Baza.Mapa;
        gracz.Przenies(nowa, dokad);
        IsoWorld w = mapa.Swiat;
        w.Zoom = zoom;
        Vector2 p = w.ToScreen(gracz.X + gracz.Bok / 2f, gracz.Y + gracz.Bok / 2f, gracz.Z + 4);
        w.CameraX += Gfx.Width() / 2 - p.x;
        w.CameraY += Gfx.Height() / 2 - p.y;
        sledz = true; doUzycia = null; celCzas = 0; odStukniecia = 9;
        Gra.Napisz(Gra.WBazie ? "Baza. Stuknij grzadke, zeby sadzic i zbierac" : "Pustkowie", 3);
        Baza.Zapisz();
    }

    static void Update()
    {
        if (Baza.Przejscie) { Baza.Przejscie = false; if (gracz != null && Baza.Mapa != null) Przejdz(); else Gra.Napisz("Pustkowie jest, gdy Graj zaczyna sie na nim"); }
        Baza.Update();
        IsoWorld w = mapa.Swiat;
        Dotyk();
        float v = 12, kx = Input.StickX() * v, ky = Input.StickY() * v;
        if (Input.Held(Btn.Right)) kx += v;
        if (Input.Held(Btn.Left)) kx -= v;
        if (Input.Held(Btn.Down)) ky += v;
        if (Input.Held(Btn.Up)) ky -= v;
        if (Mathf.Abs(kx) + Mathf.Abs(ky) > 0.5f) { sledz = false; w.CameraX -= kx; w.CameraY -= ky; }
        if (Input.Pressed(Btn.Y)) sledz = true;
        if (Input.Pressed(Btn.B) && gracz != null && gracz.Ma3D) { gracz.Tryb3D = !gracz.Tryb3D; Gra.Napisz(gracz.Tryb3D ? "Postac 3D" : "Sprajt FT", 1.5f); }
        if (Input.Pressed(Btn.L)) mapa.Zoom(Mathf.Clamp(w.Zoom / 1.25f, 0.1f, 6), Gfx.Width() / 2, Gfx.Height() / 2);
        if (Input.Pressed(Btn.R)) mapa.Zoom(Mathf.Clamp(w.Zoom * 1.25f, 0.1f, 6), Gfx.Width() / 2, Gfx.Height() / 2);
        if (celCzas > 0) celCzas -= Time.Delta();
        if (infoCzas > 0) infoCzas -= Time.Delta();
        if (Gra.TekstCzas > 0) Gra.TekstCzas -= Time.Delta();
        mapa.UpdateSkryptow();
        if (gracz == null) return;
        gracz.Update();
        if (gracz.UmieKopac && !Gra.WBazie) Znaleziska.Update(gracz);
        mapa.Zdarzenia(gracz.Miejsce, gracz.Bok);
        if (doUzycia != null && !gracz.Idzie)
        {
            if (mapa.Odleglosc(gracz.Miejsce, gracz.Bok, doUzycia) <= 2.6f) Uzyj(doUzycia);
            else doUzycia = null;
        }
        if (Input.Pressed(Btn.ZL)) gracz.Obroc(1);       // obrot w miejscu o 45 stopni (klawisze 1 / 2)
        if (Input.Pressed(Btn.ZR)) gracz.Obroc(-1);
        if (Input.Pressed(Btn.X)) { if (Gra.WBazie) Gra.Napisz("Tu podloga jest z metalu", 1.5f); else gracz.Kop(); }
        if (Input.Pressed(Btn.A) && !gracz.Idzie)
        {
            IsoObiekt n = mapa.NajblizszySkrypt(gracz.Miejsce, gracz.Bok, 4);
            if (n != null) Uzyj(n);
        }
        mapa.SchowajDach(gracz.Miejsce, gracz.Bok);
        if (sledz)                              // kamera plynnie za graczem
        {
            Vector2 p = w.ToScreen(gracz.X + gracz.Bok / 2f, gracz.Y + gracz.Bok / 2f, gracz.Z + 4);
            float t = Mathf.Min(1, Time.Delta() * 6);
            w.CameraX += (Gfx.Width() / 2 - p.x) * t;
            w.CameraY += (Gfx.Height() / 2 - p.y) * t;
        }
    }

    static void Draw()
    {
        Gfx.Clear(Color.Black);
        mapa.Rysuj();
        IsoWorld w = mapa.Swiat;
        if (celCzas > 0 && gracz != null)       // gdzie idzie: romb na podlodze
        {
            float b = gracz.Bok;
            Vector2 p0 = w.ToScreen(cel.x, cel.y, cel.z), p1 = w.ToScreen(cel.x + b, cel.y, cel.z);
            Vector2 p2 = w.ToScreen(cel.x + b, cel.y + b, cel.z), p3 = w.ToScreen(cel.x, cel.y + b, cel.z);
            Gfx.Line(p0.x, p0.y, p1.x, p1.y, Color.Yellow, 2);
            Gfx.Line(p1.x, p1.y, p2.x, p2.y, Color.Yellow, 2);
            Gfx.Line(p2.x, p2.y, p3.x, p3.y, Color.Yellow, 2);
            Gfx.Line(p3.x, p3.y, p0.x, p0.y, Color.Yellow, 2);
        }
        if (Gra.WBazie) Baza.Rysuj();
        else if (gracz != null && gracz.UmieKopac) Znaleziska.Rysuj(gracz);
        if (Gra.TekstCzas > 0)
        {
            float tw = Gfx.TextWidth(Gra.Tekst, 28), tx = (Gfx.Width() - tw) / 2, ty = Gfx.Height() - 70;
            Gfx.Alpha(0.7f);
            Gfx.Rect(tx - 16, ty - 8, tw + 32, 46, Color.Black);
            Gfx.Alpha(1);
            Gfx.Text(tx, ty, Gra.Tekst, Color.White, 28);
        }
        if (infoCzas > 0) Gfx.Text(12, 12, info, Color.Orange, 24);
    }
}
