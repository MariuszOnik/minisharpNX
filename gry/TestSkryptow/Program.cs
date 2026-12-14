// TestSkryptow (projekt gry): poligon API skryptow (zdarzenia, kursor, opisy...). Edytor map tego pliku nie nadpisuje.
// Mapa z edytora w grze: start.json (pisze go edytor) mowi, ktora mapa i gdzie zaczyna gracz. Stop = powrot do edytora.
// Stukniecie = idz tam, dwa szybkie = biegnij; stukniecie w obiekt ze skryptem = podejdz i uzyj, A = uzyj najblizszego.
// Kursor: mysz (PC) albo prawa galka (konsola); pod kursorem ikona i opis obiektu (Kursor.cs). X = dziennik zdarzen, B = styl kursora.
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
    // postac gracza - wybor rozszerzeniem: .spr = plik Fallout Tactics (rozpakowywany przy starcie, na konsoli ok. 1 s),
    // .json = zasob z arkuszami PNG (szybszy start). Sciezka od "/" = w plikach FT (SprajtFT.FolderFT; w paczce przez
    // "Dolacz"), inna = w projekcie.
    const string PostacPlik = "/sprajty/characters/leathermale.spr";
    // const string PostacPlik = "zasoby/characters/leathermale.json";
    static Mapa mapa;
    static Postac gracz;
    static bool sledz = true;
    static bool dotyka, ciagne;                 // palec na ekranie; przesuwa widok
    static float startX, startY, poprzX, poprzY;
    static float odStukniecia = 9;
    static MapObject doUzycia;                  // gracz idzie do tego obiektu
    static Vector3 cel;
    static float celCzas;
    static float kurX, kurY, kurCzas;           // kursor; kurCzas > 0: prowadzi go galka (albo bylo stukniecie)
    static bool kursor;                         // jest kursor (mysz nad gra albo galka)
    static bool pomoc = true;                   // sciagawka przyciskow (Start / Enter chowa)
    static bool dziennik = true;                // dziennik zdarzen (X / S)

    static void Main()
    {
        Start s = JsonSerializer.Deserialize<Start>(File.ReadAllText("start.json"));
        Events.Warn = t => Game.Warn(t);        // bledy zdarzen (literowka, wyjatek w sluchaczu) na czerwono
        Events.Log = Game.Zapisz;               // kazde zdarzenie w dzienniku na ekranie
        mapa = Wczytaj(s.Mapa);
        Game.Map = mapa;
        Gotowa(mapa);
        IsoWorld w = mapa.Swiat;
        if (s.Zoom > 0) w.Zoom = s.Zoom;
        Vector2 p = w.ToScreen(s.X, s.Y, s.Z);
        w.CameraX += Gfx.Width() / 2 - p.x;
        w.CameraY += Gfx.Height() / 2 - p.y;
        Gracz(s);
        if (mapa.NieznaneSkrypty.Count > 0) Game.Warn("Nieznany skrypt: " + string.Join(", ", mapa.NieznaneSkrypty) + " (brak w skrypty/?)");
        Game.Scripts = Skrypty.Globalne();      // skrypty calej gry (skrypty/ z ": GameScript")
        foreach (GameScript g in Game.Scripts) g.Start();
    }

    // ---------- mapy: wczytane raz i trzymane w pamieci (powrot = obiekty takie, jak je zostawiles) ----------
    static Dictionary<string, Mapa> mapy = new Dictionary<string, Mapa>();
    // "gra1" -> "mapy/gra1/mapa.json"
    static string Sciezka(string nazwa)
    {
        if (!nazwa.Contains("/")) nazwa = "mapy/" + nazwa;
        if (!nazwa.EndsWith(".json")) nazwa += "/mapa.json";
        return nazwa;
    }
    // mapa z pliku ze skryptami; blokady z edytora ("Invisible Tile") w grze nie widac
    static Mapa Wczytaj(string sciezka)
    {
        Mapa m = Mapa.Wczytaj(sciezka, Skrypty.Nowy);
        mapy[Sciezka(sciezka)] = m;
        foreach (MapObject o in m.Obiekty)
            if (o.Sprite != null && o.Sprite.Nazwa != null && o.Sprite.Nazwa.Contains("Invisible Tile"))
            {
                o.IsVisible = false;
                if (o.Script != null) continue;    // strefa: niewidzialny kafel ze skryptem (OnEnter)
                m.Swiat.Remove(o.Body);
            }
        return m;
    }
    // obrazy, kolejnosc rysowania i chodzenie: raz, zaraz po wczytaniu (zeby gra nie stawala w trakcie)
    static void Gotowa(Mapa m)
    {
        m.WczytajObrazy();
        m.Swiat.Sort(0, 0, 1, 1);
        m.Chodzenie(3);
    }
    // miejsce do stania najblizej srodka widoku mapy m
    static bool MiejsceNaSrodku(Mapa m, out Vector3 p)
    {
        p = new Vector3(0, 0, 0);
        for (int r = 0; r <= Gfx.Width(); r += 20)          // coraz szersze kola wokol srodka
            for (int k = 0; k < 16; k++)
            {
                float a = k * Mathf.PI / 8;
                if (m.MiejscePod(Gfx.Width() / 2 + r * Mathf.Cos(a), Gfx.Height() / 2 + r * Mathf.Sin(a), out p)) return true;
            }
        return false;
    }

    // Game.ChangeMap: gracz na znaczniku startu tamtej mapy (albo w podanym miejscu, albo jak najblizej srodka)
    static void ZmienMape()
    {
        string sc = Sciezka(Game.NextMap);
        Game.NextMap = null;
        if (gracz == null) return;
        Mapa nowa;
        if (!mapy.TryGetValue(sc, out nowa))
        {
            if (!File.Exists(sc)) { Game.Warn("Nie ma mapy " + sc); return; }
            nowa = Wczytaj(sc);
            Gotowa(nowa);
            if (nowa.NieznaneSkrypty.Count > 0) Game.Warn("Nieznany skrypt: " + string.Join(", ", nowa.NieznaneSkrypty) + " (brak w skrypty/?)");
        }
        if (nowa == mapa) return;
        Vector3 dokad = Game.NextMapHasPlace ? Game.NextMapPlace : nowa.Start;
        if ((!Game.NextMapHasPlace && !nowa.MaStart) || nowa.Swiat.NaviRegion(dokad) < 0)
            if (!MiejsceNaSrodku(nowa, out dokad)) { Game.Warn("Na mapie " + sc + " nie ma gdzie stanac"); return; }
        float zoom = mapa.Swiat.Zoom;
        mapa.Cursor(0, 0, false);               // obiekt pod kursorem zostaje na starej mapie
        mapa = nowa; Game.Map = nowa;
        gracz.Przenies(nowa, dokad);
        IsoWorld w = mapa.Swiat;
        w.Zoom = zoom;
        Vector2 p = w.ToScreen(gracz.X + gracz.Bok / 2f, gracz.Y + gracz.Bok / 2f, gracz.Z + 4);
        w.CameraX += Gfx.Width() / 2 - p.x;
        w.CameraY += Gfx.Height() / 2 - p.y;
        sledz = true; doUzycia = null; celCzas = 0; odStukniecia = 9;
        foreach (GameScript g in Game.Scripts) g.OnMapChanged();
        Events.Emit(Ev.MapChanged, nowa);
    }

    // gracz na znaczniku startu albo w miejscu do stania najblizej srodka widoku
    static void Gracz(Start s)
    {
        string plik = PostacPlik;
        if (plik.StartsWith("/")) { string ft = SprajtFT.FolderFT(); plik = ft == null ? null : ft + plik; }
        if (plik == null || !File.Exists(plik)) { Game.Warn("Nie ma postaci " + PostacPlik + " - tylko podglad mapy"); return; }
        Vector3 m = new Vector3(s.X, s.Y, s.Z);
        bool jest = s.Gracz && mapa.Swiat.NaviRegion(m) >= 0;
        if (!jest) jest = MiejsceNaSrodku(mapa, out m);
        if (!jest) { Game.Warn("Tu nie ma gdzie stanac - przesun widok w edytorze nad podloge"); return; }
        try { gracz = Postac.Nowa(mapa, plik, m); }
        catch (Exception e) { Game.Warn("Postac: " + e.Message); return; }
        Game.Player = gracz;
        gracz.Wczytaj("StandWalk");                 // od razu, zeby gra nie stawala przy pierwszym uzyciu
        gracz.Wczytaj("StandRun");
    }

    // stukniecie: obiekt ze skryptem = podejdz i uzyj; inaczej najwyzsze miejsce pod palcem, do ktorego gracz dojdzie
    static void Stukniecie(float ex, float ey)
    {
        bool bieg = odStukniecia < 0.4f;
        odStukniecia = 0;
        MapObject ob = mapa.Pod(ex, ey, true);
        if (ob != null) ob.Touch();
        if (gracz == null) return;
        sledz = true;
        doUzycia = null;
        if (ob != null) { Podejdz(ob, bieg); return; }
        IsoWorld w = mapa.Swiat;
        float b = gracz.Bok / 2f;
        Vector2 o0 = w.ToScreen(0, 0, 0), o1 = w.ToScreen(b, b, 0);
        ex -= o1.x - o0.x; ey -= o1.y - o0.y;   // palec wskazuje srodek postaci, droga liczy jej rog
        int obszar = w.NaviRegion(gracz.Miejsce);
        for (int r = 0; r <= 4; r += 2)         // najpierw dokladnie pod palcem, potem troche obok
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
        Game.Say("Tam nie dojde", 1.5f);
    }

    // idzie do obiektu ze skryptem, a na miejscu go uzywa (OnUse i zdarzenie Ev.Use)
    static void Podejdz(MapObject o, bool bieg)
    {
        IsoWorld w = mapa.Swiat;
        IsoObject c = o.Body;
        int b = gracz.Bok, obszar = w.NaviRegion(gracz.Miejsce);
        doUzycia = o;
        if (mapa.Odleglosc(gracz.Miejsce, b, o) <= 2.5f) { gracz.Stoj(); return; }
        var m = new List<Vector3>();            // miejsca dookola obiektu, od najblizszego
        for (float x = c.X - b - 1; x <= c.X + c.SizeX + 1; x += 1)
            for (float y = c.Y - b - 1; y <= c.Y + c.SizeY + 1; y += 1)
                if (x <= c.X - b || x >= c.X + c.SizeX || y <= c.Y - b || y >= c.Y + c.SizeY) m.Add(new Vector3(x, y, c.Z));
        float gx = gracz.X, gy = gracz.Y;
        m.Sort((p, q) => ((p.x - gx) * (p.x - gx) + (p.y - gy) * (p.y - gy)).CompareTo((q.x - gx) * (q.x - gx) + (q.y - gy) * (q.y - gy)));
        for (int dz = c.SizeZ <= 1 ? -1 : 0; dz <= 8; dz += dz < 0 ? 1 : 2)
            foreach (Vector3 p in m)
            {
                Vector3 q = new Vector3(p.x, p.y, p.z - dz);
                if (w.NaviRegion(q) != obszar) continue;
                List<Vector3> d = mapa.Droga(gracz.Miejsce, q);
                if (d.Count == 0 || mapa.Odleglosc(d[d.Count - 1], b, o) > 2.5f) continue;
                if (gracz.Idz(q, bieg)) { cel = d[d.Count - 1]; celCzas = 1; return; }
            }
        doUzycia = null;
        Game.Say("Nie dojde tam", 1.5f);
    }

    static void Uzyj(MapObject o)
    {
        doUzycia = null;
        gracz.PatrzNa(o.Body.X + o.Body.SizeX / 2, o.Body.Y + o.Body.SizeY / 2);
        o.Use();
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
            if (dotyka && !ciagne)
            {
                Stukniecie(startX, startY);
                if (!Input.HasMouse()) { kurX = startX; kurY = startY; kurCzas = 2; }   // na konsoli: opis tego, co stuknieto
            }
            dotyka = false;
        }
    }

    // kursor: prawa galka (zaczyna przy postaci, potem plynie za galka), inaczej mysz; obiekt pod nim -> mapa.Hovered
    static void RuchKursora()
    {
        float rx = Input.RightStickX(), ry = Input.RightStickY();
        if (Mathf.Abs(rx) + Mathf.Abs(ry) > 0.25f)
        {
            if (kurCzas <= 0)
            {
                if (gracz != null) { Vector2 p = mapa.Swiat.ToScreen(gracz.X + gracz.Bok / 2f, gracz.Y + gracz.Bok / 2f, gracz.Z); kurX = p.x; kurY = p.y; }
                else { kurX = Gfx.Width() / 2; kurY = Gfx.Height() / 2; }
            }
            float pr = 700 * Time.Delta();
            kurX = Mathf.Clamp(kurX + rx * pr, 0, Gfx.Width() - 1);
            kurY = Mathf.Clamp(kurY + ry * pr, 0, Gfx.Height() - 1);
            kurCzas = 4;
        }
        else if (kurCzas > 0) kurCzas -= Time.Delta();
        else if (Input.HasMouse()) { kurX = Input.MouseX(); kurY = Input.MouseY(); }
        kursor = kurCzas > 0 || Input.HasMouse();
        mapa.Cursor(kurX, kurY, kursor);
        // A / wcisniecie galki przy kursorze galki = stukniecie w nim
        if (kurCzas > 0 && !Input.HasMouse() && (Input.Pressed(Btn.A) || Input.Pressed(Btn.RightStick))) { kurCzas = 4; Stukniecie(kurX, kurY); }
    }

    static void Update()
    {
        if (Game.NextMap != null) ZmienMape();
        IsoWorld w = mapa.Swiat;
        Dotyk();
        float v = 12, kx = Input.StickX() * v, ky = Input.StickY() * v;
        if (Input.Held(Btn.Right)) kx += v;
        if (Input.Held(Btn.Left)) kx -= v;
        if (Input.Held(Btn.Down)) ky += v;
        if (Input.Held(Btn.Up)) ky -= v;
        if (Mathf.Abs(kx) + Mathf.Abs(ky) > 0.5f) { sledz = false; w.CameraX -= kx; w.CameraY -= ky; }
        if (Input.Pressed(Btn.Y)) sledz = true;
        if (Input.Pressed(Btn.L)) mapa.Zoom(Mathf.Clamp(w.Zoom / 1.25f, 0.1f, 6), Gfx.Width() / 2, Gfx.Height() / 2);
        if (Input.Pressed(Btn.R)) mapa.Zoom(Mathf.Clamp(w.Zoom * 1.25f, 0.1f, 6), Gfx.Width() / 2, Gfx.Height() / 2);
        if (Input.Pressed(Btn.Start)) pomoc = !pomoc;
        if (Input.Pressed(Btn.X)) dziennik = !dziennik;
        if (Input.Pressed(Btn.B)) { Kursor.Styl = (Kursor.Styl + 1) % Kursor.Style.Length; Game.Say("Kursor: " + Kursor.Style[Kursor.Styl], 2); }
        if (celCzas > 0) celCzas -= Time.Delta();
        if (Game.TextTime > 0) Game.TextTime -= Time.Delta();
        if (Game.WarningTime > 0) Game.WarningTime -= Time.Delta();
        foreach (GameScript g in Game.Scripts) g.Update();
        mapa.UpdateSkryptow();
        RuchKursora();
        if (gracz == null) return;
        gracz.Update();
        mapa.CheckPlayer(gracz.Miejsce, gracz.Bok);
        if (doUzycia != null && !gracz.Idzie)
        {
            if (mapa.Odleglosc(gracz.Miejsce, gracz.Bok, doUzycia) <= 2.6f) Uzyj(doUzycia);
            else doUzycia = null;
        }
        if (Input.Pressed(Btn.A) && !gracz.Idzie && !(kurCzas > 0 && !Input.HasMouse()))
        {
            MapObject n = mapa.NajblizszySkrypt(gracz.Miejsce, gracz.Bok, 4);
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

    // ---------- rysowanie ----------
    static void Ramka(float x, float y, float sz, float wy, int kolor, float alfa)
    {
        Gfx.Alpha(alfa);
        Gfx.Rect(x, y, sz, wy, kolor);
        Gfx.Alpha(1);
    }

    // sciagawka w prawym dolnym rogu: przycisk pada (klawisz PC) i co robi
    static void Sciagawka()
    {
        var l = new List<string>();
        l.Add("Klik             idz tam / uzyj");
        l.Add("Prawa galka + A   kursor: idz / uzyj tam");
        l.Add("A  (X)   uzyj najblizszego");
        l.Add("X  (S)   dziennik zdarzen");
        l.Add("B  (Z)   styl kursora");
        l.Add("Y  (A)   kamera na postac");
        l.Add("L / R  (Q / W)   zoom");
        l.Add("Strzalki   przesun widok");
        l.Add("Start  (Enter)   schowaj");
        float wy = l.Count * 26 + 34, sz = 0;
        foreach (string s in l) sz = Mathf.Max(sz, Gfx.TextWidth(s, 20));
        float x = Gfx.Width() - sz - 30, y = Gfx.Height() - wy - 90;
        Ramka(x - 10, y - 6, sz + 24, wy, Color.Black, 0.6f);
        Gfx.Text(x, y, "Pad  (klawiatura)", Color.Yellow, 20);
        for (int i = 0; i < l.Count; i++) Gfx.Text(x, y + 28 + i * 26, l[i], Color.White, 20);
    }

    // dziennik zdarzen w lewym gornym rogu: co nadano i ilu sluchalo
    static void Dziennik()
    {
        float x = 12, y = 12, wy = 30 + Game.Dziennik.Count * 24, sz = 260;
        foreach (string s in Game.Dziennik) sz = Mathf.Max(sz, Gfx.TextWidth(s, 18) + 16);
        Ramka(x, y, sz, wy, Color.Black, 0.6f);
        Gfx.Text(x + 8, y + 4, "Zdarzenia (X)", Color.Yellow, 18);
        for (int i = 0; i < Game.Dziennik.Count; i++) Gfx.Text(x + 8, y + 28 + i * 24, Game.Dziennik[i], Color.White, 18);
    }

    // krzyzyk galki; opis i ikona obiektu pod kursorem: Kursor.cs
    static void RysujKursor()
    {
        if (kurCzas > 0 && !Input.HasMouse() && !Kursor.WlasnyWskaznik)    // krzyzyk galki (mysz ma swoj kursor)
        {
            Gfx.Line(kurX - 14, kurY, kurX - 4, kurY, Color.White, 3); Gfx.Line(kurX + 4, kurY, kurX + 14, kurY, Color.White, 3);
            Gfx.Line(kurX, kurY - 14, kurX, kurY - 4, Color.White, 3); Gfx.Line(kurX, kurY + 4, kurX, kurY + 14, Color.White, 3);
        }
        Kursor.Rysuj(mapa.Hovered, kurX, kurY, kursor);     // co pokazac, mowi obiekt; jak, decyduje Kursor.cs
    }

    static void Napis(string t, float y, int tlo)
    {
        float tw = Gfx.TextWidth(t, 28), tx = (Gfx.Width() - tw) / 2;
        Ramka(tx - 16, y - 8, tw + 32, 46, tlo, 0.75f);
        Gfx.Text(tx, y, t, Color.White, 28);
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
        foreach (GameScript g in Game.Scripts) g.Draw();
        if (dziennik) Dziennik();
        if (pomoc) Sciagawka();
        if (Game.TextTime > 0) Napis(Game.Text, Gfx.Height() - 70, Color.Black);
        if (Game.WarningTime > 0) Napis(Game.Warning, Gfx.Height() - 130, Gfx.Rgb(110, 0, 0));
        RysujKursor();
    }
}
