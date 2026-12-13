// Wykrywacz (projekt gry): kod gry; edytor map go nie nadpisuje. Sciezki wzgledne = od folderu projektu.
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
    const string Poszukiwacz = "sprajty/poszukiwacz.spr";   // postac z wykrywaczem metalu (w projekcie)
    static Mapa mapa;
    static Postac gracz;
    static bool sledz = true;
    static string info = "";
    static float infoCzas;
    static bool dotyka, ciagne;                 // palec na ekranie; przesuwa widok
    static float startX, startY, poprzX, poprzY;
    static float odStukniecia = 9;
    static MapObject doUzycia;                  // gracz idzie do tego obiektu
    static Vector3 cel;
    static float celCzas;
    static bool celujCewka, celCewki;      // wariant: stukniecie = tu ma byc cewka (B, klawisz Z)
    static Vector3 punktCewki;
    static bool piksel;                         // tryb piksela: celownik przy cewce, X = sprawdz / kop, B = wyjdz
    static Vector3 kursor;
    static float zoomPrzed;
    static float kurX, kurY, kurCzas;          // kursor prawej galki (ekran); > 0: widac go, A = stukniecie w nim
    static bool pomoc = true;                  // sciagawka przyciskow (Start / Enter chowa)

    static void Main()
    {
        Start s = JsonSerializer.Deserialize<Start>(File.ReadAllText("start.json"));
        int t0 = Time.Millis();
        Game.WBazie = s.Mapa.Contains("mapy/baza/");   // "Graj" na samej mapie bazy
        mapa = Wczytaj(s.Mapa);
        Game.Map = mapa;
        if (s.Gracz && !Game.WBazie && File.Exists(Poszukiwacz)) Baza.Wkop(mapa, s.X, s.Y, s.Z);
        if (Baza.Mapa != null) mapy[Sciezka("baza")] = Baza.Mapa;
        Gotowa(mapa);
        Console.WriteLine("mapa " + (Time.Millis() - t0) + " ms");
        IsoWorld w = mapa.Swiat;
        if (s.Zoom > 0) w.Zoom = s.Zoom;
        Vector2 p = w.ToScreen(s.X, s.Y, s.Z);
        w.CameraX += Gfx.Width() / 2 - p.x;
        w.CameraY += Gfx.Height() / 2 - p.y;
        Gracz(s);
        // skrypty z map, ktorych gra nie zna: od razu na ekranie (inaczej obiekt cicho zostaje zwyklym kaflem)
        var nieznane = new List<string>(mapa.NieznaneSkrypty);
        if (Baza.Mapa != null) foreach (string n in Baza.Mapa.NieznaneSkrypty) if (!nieznane.Contains(n)) nieznane.Add(n);
        if (nieznane.Count > 0) Game.Warn("Nieznany skrypt: " + string.Join(", ", nieznane) + " (brak w skrypty/?)");
        Game.Scripts = Skrypty.Globalne();        // skrypty calej gry (skrypty/ z ": GameScript")
        Events.Warn = t => Game.Warn(t);        // bledy zdarzen (literowka, wyjatek w sluchaczu) na czerwono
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
        Mapa m = Mapa.Wczytaj(sciezka, Baza.SkryptPustkowia);
        mapy[Sciezka(sciezka)] = m;
        foreach (MapObject o in m.Obiekty)
            if (o.Sprite != null && o.Sprite.Nazwa != null && o.Sprite.Nazwa.Contains("Invisible Tile"))
            {
                o.IsVisible = false;
                if (o.Script != null) continue;    // strefa: niewidzialny kafel ze skryptem (OnEnter)
                m.Swiat.Remove(o.Body);           // i nie laczy ze soba dachow sasiednich domow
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
        // wlaz i drabina pamietaja tylko przejscie pustkowie <-> baza
        if (nowa == Baza.Mapa) { inna = mapa; inneMiejsce = gracz.Miejsce; } else inna = null;
        Wejdz(nowa, dokad);
    }
    // gracz przechodzi na mape nowa w miejsce dokad: kamera za nim, znaleziska tej mapy, skrypty calej gry dostaja OnMapChanged
    static void Wejdz(Mapa nowa, Vector3 dokad)
    {
        float zoom = mapa.Swiat.Zoom;
        mapa = nowa; Game.Map = nowa;
        Game.WBazie = nowa == Baza.Mapa;
        gracz.Przenies(nowa, dokad);
        IsoWorld w = mapa.Swiat;
        w.Zoom = zoom;
        Vector2 p = w.ToScreen(gracz.X + gracz.Bok / 2f, gracz.Y + gracz.Bok / 2f, gracz.Z + 4);
        w.CameraX += Gfx.Width() / 2 - p.x;
        w.CameraY += Gfx.Height() / 2 - p.y;
        sledz = true; doUzycia = null; celCzas = 0; odStukniecia = 9;
        if (!Game.WBazie && gracz.UmieKopac) Znaleziska.NaMapie(nowa, gracz);
        foreach (GameScript g in Game.Scripts) g.OnMapChanged();
        Events.Emit(Ev.MapChanged, nowa);
        Baza.Zapisz();
    }

    // gracz w miejscu do stania najblizej srodka widoku
    static void Gracz(Start s)
    {
        string plik = File.Exists(Poszukiwacz) ? Poszukiwacz : SprajtFT.FolderFT() + PostacPlik;   // bez niej: zwykla postac FT
        if (!File.Exists(plik)) { Napisz("Nie ma postaci " + PostacPlik + " - tylko podglad mapy", 10); return; }
        Vector3 m = new Vector3(s.X, s.Y, s.Z);
        bool jest = s.Gracz && mapa.Swiat.NaviRegion(m) >= 0;
        if (!jest) jest = MiejsceNaSrodku(mapa, out m);
        if (!jest) { Napisz("Tu nie ma gdzie stanac - przesun widok w edytorze nad podloge", 10); return; }
        int t = Time.Millis();
        try { gracz = Postac.Nowa(mapa, plik, m); }
        catch (Exception e) { Napisz("Postac: " + e.Message, 10); return; }
        Game.Player = gracz;
        string m3d = "modele/poszukiwacz.m3d";
        // postac 3D (modul M3D, smoke test 2026-12-11) na razie wylaczona: true = wczytaj, B przelacza 3D / sprajt
        bool z3D = false;
        if (z3D && gracz.UmieKopac && File.Exists(m3d)) gracz.Wczytaj3D(m3d);
        gracz.Wczytaj("StandWalk");                 // od razu, zeby gra nie stawala przy pierwszym uzyciu
        gracz.Wczytaj("StandRun");
        if (gracz.UmieKopac) Baza.Wczytaj();
        if (gracz.UmieKopac && !Game.WBazie) { gracz.Wczytaj("Kopie"); Znaleziska.Ukryj(mapa, gracz); Game.Say("Chodz i sluchaj: buczy, gdy cewka jest nad metalem (nisko = zelazo, wysoko = cos cennego). X (S) = wskaz miejsce i kop, ZL / ZR (1 / 2) = obrot, B (Z) = celowanie cewka", 8); }
        bool drabiny = false;
        foreach (MapObject o in mapa.Obiekty) if (o.Sprite != null && o.Sprite.Nazwa != null && o.Sprite.Nazwa.Contains("Ladder")) drabiny = true;
        if (drabiny) { gracz.Wczytaj("StandClimbup"); gracz.Wczytaj("StandClimbdown"); }
        Console.WriteLine("postac " + (Time.Millis() - t) + " ms, miejsce " + m.x + " " + m.y + " " + m.z);
    }

    static void Napisz(string t, float ile) { info = t; infoCzas = ile; Console.WriteLine(t); }

    // stukniecie: najwyzsze miejsce pod palcem, do ktorego gracz dojdzie (dach nad glowa odpada, podloga pod nim nie)
    static void Stukniecie(float ex, float ey)
    {
        bool bieg = odStukniecia < 0.4f;
        odStukniecia = 0;
        if (piksel) { if (gracz != null) UstawKursor(mapa.Swiat.FromScreen(ex, ey, gracz.Z)); return; }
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
                    if (!IdzTam(q, bieg)) continue;
                    cel = q; celCzas = 1;
                    return;
                }
            }
        Napisz("Tam nie dojde", 1.5f);
    }

    // sciagawka w prawym dolnym rogu: przycisk pada (klawisz PC) i co robi, zalezy od sytuacji
    static void Sciagawka()
    {
        var l = new List<string>();
        if (piksel)
        {
            l.Add("Strzalki / prawa galka / klik   celownik");
            l.Add("X  (S)   sprawdz i kop");
            l.Add("B  (Z)   wyjdz");
        }
        else
        {
            l.Add("Klik             idz tam");
            l.Add("Prawa galka + A   kursor: idz / uzyj tam");
            l.Add("A  (X)   uzyj");
            if (gracz != null && gracz.UmieKopac && !Game.WBazie)
            {
                l.Add("X  (S)   wskaz miejsce i kop");
                l.Add("B  (Z)   celowanie: " + (celujCewka ? "cewka" : "stopy"));
                l.Add("ZL / ZR  (1 / 2)   obrot");
            }
            l.Add("Y  (A)   kamera na postac");
            l.Add("L / R  (Q / W)   zoom");
            l.Add("Strzalki   przesun widok");
        }
        l.Add("Start  (Enter)   schowaj");
        float r = 20, wy = l.Count * 26 + 34, sz = 0;
        foreach (string s in l) sz = Mathf.Max(sz, Gfx.TextWidth(s, 20));
        float x = Gfx.Width() - sz - 30, y = Gfx.Height() - wy - 90;
        Gfx.Alpha(0.6f);
        Gfx.Rect(x - 10, y - 6, sz + 24, wy, Color.Black);
        Gfx.Alpha(1);
        Gfx.Text(x, y, "Pad  (klawiatura)", Color.Yellow, 20);
        for (int i = 0; i < l.Count; i++) Gfx.Text(x, y + 28 + i * 26, l[i], Color.White, r);
    }

    // kolko na ziemi (r w polach mapy)
    static void Kolko(IsoWorld w, Vector3 c, float r, int kolor, float grubosc)
    {
        for (int i = 0; i < 24; i++)
        {
            float a0 = i * Mathf.PI / 12, a1 = (i + 1) * Mathf.PI / 12;
            Vector2 q0 = w.ToScreen(c.x + r * Mathf.Cos(a0), c.y + r * Mathf.Sin(a0), c.z);
            Vector2 q1 = w.ToScreen(c.x + r * Mathf.Cos(a1), c.y + r * Mathf.Sin(a1), c.z);
            Gfx.Line(q0.x, q0.y, q1.x, q1.y, kolor, grubosc);
        }
    }

    // tryb piksela: przyblizenie i celownik w miejscu cewki
    static void Piksel(bool wl)
    {
        IsoWorld w = mapa.Swiat;
        if (wl == piksel) return;
        piksel = wl;
        if (wl)
        {
            kursor = gracz.CewkaPrzy(0);
            zoomPrzed = w.Zoom;
            Vector2 s = w.ToScreen(kursor.x, kursor.y, kursor.z);
            mapa.Zoom(Mathf.Min(6, zoomPrzed * 1.8f), s.x, s.y);
            Game.Say("Wskaz miejsce (strzalki albo palec), X = sprawdz, B = wyjdz", 4);
        }
        else mapa.Zoom(zoomPrzed, Gfx.Width() / 2, Gfx.Height() / 2);
    }

    // celownik nie dalej niz Znaleziska.Wskazywanie od cewki
    static void UstawKursor(Vector3 p)
    {
        Vector3 c = gracz.CewkaPrzy(0);
        float dx = p.x - c.x, dy = p.y - c.y, d = Mathf.Sqrt(dx * dx + dy * dy), r = Znaleziska.Wskazywanie;
        if (d > r) { dx *= r / d; dy *= r / d; }
        kursor = new Vector3(c.x + dx, c.y + dy, c.z);
    }

    static void Sprawdz()
    {
        if (Znaleziska.Bateria <= 0) { Game.Say("Bateria pusta", 2); return; }
        if (Znaleziska.Tu(kursor) == null) { Znaleziska.Pudlo(); return; }
        Znaleziska.MaPunkt = true; Znaleziska.Punkt = kursor;
        Piksel(false);
        gracz.Kop();
    }

    // zwykle: srodek postaci w stuknietym miejscu; z celowaniem cewka: cewka tam, a postac przed nia
    static bool IdzTam(Vector3 q, bool bieg)
    {
        celCewki = false;
        if (!celujCewka || Game.WBazie || !gracz.UmieKopac) return gracz.Idz(q, bieg);
        float b = gracz.Bok / 2f;
        punktCewki = new Vector3(q.x + b, q.y + b, q.z);
        if (gracz.CelujCewka(punktCewki.x, punktCewki.y, q.z, bieg)) { celCewki = true; return true; }
        return gracz.Idz(q, bieg);
    }

    // idzie do obiektu ze skryptem, a na miejscu go uzywa (OnUse)
    static void Podejdz(MapObject o, bool bieg)
    {
        IsoWorld w = mapa.Swiat;
        IsoObject c = o.Body;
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
        inna = mapa; inneMiejsce = skad;
        Wejdz(nowa, dokad);
        Game.Say(Game.WBazie ? "Baza. Stuknij grzadke, zeby sadzic i zbierac" : "Pustkowie", 3);
    }

    static void Update()
    {
        if (Baza.Przejscie) { Baza.Przejscie = false; if (gracz != null && Baza.Mapa != null) Przejdz(); else Game.Say("Pustkowie jest, gdy Graj zaczyna sie na nim"); }
        if (Game.NextMap != null) ZmienMape();
        Baza.Update();
        IsoWorld w = mapa.Swiat;
        Dotyk();
        float v = 12, kx = Input.StickX() * v, ky = Input.StickY() * v;
        if (Input.Held(Btn.Right)) kx += v;
        if (Input.Held(Btn.Left)) kx -= v;
        if (Input.Held(Btn.Down)) ky += v;
        if (Input.Held(Btn.Up)) ky -= v;
        float rx = Input.RightStickX(), ry = Input.RightStickY();
        bool galka = Mathf.Abs(rx) + Mathf.Abs(ry) > 0.25f;
        if (piksel && galka) { kx += rx * v; ky += ry * v; }   // w trybie piksela prawa galka tez prowadzi celownik
        else if (galka && gracz != null)        // kursor: zaczyna przy postaci, potem plynie za galka
        {
            if (kurCzas <= 0) { Vector2 p = w.ToScreen(gracz.X + gracz.Bok / 2f, gracz.Y + gracz.Bok / 2f, gracz.Z); kurX = p.x; kurY = p.y; }
            float pr = 700 * Time.Delta();
            kurX = Mathf.Clamp(kurX + rx * pr, 0, Gfx.Width() - 1);
            kurY = Mathf.Clamp(kurY + ry * pr, 0, Gfx.Height() - 1);
            kurCzas = 4;
        }
        else if (kurCzas > 0) kurCzas -= Time.Delta();
        if (piksel && gracz != null)            // strzalki przesuwaja celownik (ekran w prawo = +X -Y, w dol = -X -Y)
        {
            float k = 0.04f;
            if (Mathf.Abs(kx) + Mathf.Abs(ky) > 0.5f) UstawKursor(new Vector3(kursor.x + (kx / 12 - ky / 6) * k * 2, kursor.y + (-kx / 12 - ky / 6) * k * 2, kursor.z));
        }
        else if (Mathf.Abs(kx) + Mathf.Abs(ky) > 0.5f) { sledz = false; w.CameraX -= kx; w.CameraY -= ky; }
        if (Input.Pressed(Btn.Y)) sledz = true;
        if (Input.Pressed(Btn.L)) mapa.Zoom(Mathf.Clamp(w.Zoom / 1.25f, 0.1f, 6), Gfx.Width() / 2, Gfx.Height() / 2);
        if (Input.Pressed(Btn.R)) mapa.Zoom(Mathf.Clamp(w.Zoom * 1.25f, 0.1f, 6), Gfx.Width() / 2, Gfx.Height() / 2);
        if (celCzas > 0) celCzas -= Time.Delta();
        if (infoCzas > 0) infoCzas -= Time.Delta();
        if (Game.TextTime > 0) Game.TextTime -= Time.Delta();
        if (Game.WarningTime > 0) Game.WarningTime -= Time.Delta();
        if (Input.Pressed(Btn.Start)) pomoc = !pomoc;
        foreach (GameScript g in Game.Scripts) g.Update();
        mapa.UpdateSkryptow();
        if (gracz == null) return;
        gracz.Update();
        if (gracz.UmieKopac && !Game.WBazie) Znaleziska.Update(gracz);
        mapa.CheckPlayer(gracz.Miejsce, gracz.Bok);
        if (doUzycia != null && !gracz.Idzie)
        {
            if (mapa.Odleglosc(gracz.Miejsce, gracz.Bok, doUzycia) <= 2.6f) Uzyj(doUzycia);
            else doUzycia = null;
        }
        if (piksel && (gracz.Idzie || gracz.Kopie)) Piksel(false);
        if (piksel && Input.Pressed(Btn.B)) Piksel(false);
        else if (Input.Pressed(Btn.B)) { celujCewka = !celujCewka; Game.Say(celujCewka ? "Stukniecie: tu stanie cewka" : "Stukniecie: tu stanie postac", 2); }
        if (Input.Pressed(Btn.ZL)) gracz.Obroc(1);       // obrot w miejscu o 45 stopni (klawisze 1 / 2)
        if (Input.Pressed(Btn.ZR)) gracz.Obroc(-1);
        if (Input.Pressed(Btn.X))
        {
            if (Game.WBazie) Game.Say("Tu podloga jest z metalu", 1.5f);
            else if (piksel) Sprawdz();
            else if (gracz.UmieKopac && !gracz.Idzie && !gracz.Kopie) Piksel(true);
        }
        if (!piksel && kurCzas > 0 && (Input.Pressed(Btn.A) || Input.Pressed(Btn.RightStick))) { kurCzas = 4; Stukniecie(kurX, kurY); }
        else if (Input.Pressed(Btn.A) && !gracz.Idzie)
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

    static void Draw()
    {
        Gfx.Clear(Color.Black);
        mapa.Rysuj();
        IsoWorld w = mapa.Swiat;
        if (celCzas > 0 && gracz != null && celCewki)   // gdzie stanie cewka: kolko z krzyzykiem
        {
            Vector2 s0 = w.ToScreen(punktCewki.x, punktCewki.y, punktCewki.z);
            for (int i = 0; i < 16; i++)
            {
                float a0 = i * Mathf.PI / 8, a1 = (i + 1) * Mathf.PI / 8;
                Vector2 q0 = w.ToScreen(punktCewki.x + 1.4f * Mathf.Cos(a0), punktCewki.y + 1.4f * Mathf.Sin(a0), punktCewki.z);
                Vector2 q1 = w.ToScreen(punktCewki.x + 1.4f * Mathf.Cos(a1), punktCewki.y + 1.4f * Mathf.Sin(a1), punktCewki.z);
                Gfx.Line(q0.x, q0.y, q1.x, q1.y, Color.Yellow, 2);
            }
            Gfx.Line(s0.x - 4 * w.Zoom, s0.y, s0.x + 4 * w.Zoom, s0.y, Color.Yellow, 2);
            Gfx.Line(s0.x, s0.y - 2 * w.Zoom, s0.x, s0.y + 2 * w.Zoom, Color.Yellow, 2);
        }
        else if (celCzas > 0 && gracz != null)  // gdzie idzie: romb na podlodze
        {
            float b = gracz.Bok;
            Vector2 p0 = w.ToScreen(cel.x, cel.y, cel.z), p1 = w.ToScreen(cel.x + b, cel.y, cel.z);
            Vector2 p2 = w.ToScreen(cel.x + b, cel.y + b, cel.z), p3 = w.ToScreen(cel.x, cel.y + b, cel.z);
            Gfx.Line(p0.x, p0.y, p1.x, p1.y, Color.Yellow, 2);
            Gfx.Line(p1.x, p1.y, p2.x, p2.y, Color.Yellow, 2);
            Gfx.Line(p2.x, p2.y, p3.x, p3.y, Color.Yellow, 2);
            Gfx.Line(p3.x, p3.y, p0.x, p0.y, Color.Yellow, 2);
        }
        if (Game.WBazie) Baza.Rysuj();
        else if (gracz != null && gracz.UmieKopac) Znaleziska.Rysuj(gracz);
        if (piksel && gracz != null)            // obszar, w ktorym mozna wskazac, i celownik
        {
            Vector3 c = gracz.CewkaPrzy(0);
            Kolko(w, c, Znaleziska.Wskazywanie, Gfx.Rgb(255, 255, 255), 1);
            Kolko(w, kursor, 0.8f, Color.Yellow, 2);
            Vector2 s0 = w.ToScreen(kursor.x, kursor.y, kursor.z);
            Gfx.Line(s0.x - 3 * w.Zoom, s0.y, s0.x + 3 * w.Zoom, s0.y, Color.Yellow, 1);
            Gfx.Line(s0.x, s0.y - 1.5f * w.Zoom, s0.x, s0.y + 1.5f * w.Zoom, Color.Yellow, 1);
        }
        if (kurCzas > 0 && !piksel)             // kursor prawej galki
        {
            Gfx.Line(kurX - 14, kurY, kurX - 4, kurY, Color.White, 3); Gfx.Line(kurX + 4, kurY, kurX + 14, kurY, Color.White, 3);
            Gfx.Line(kurX, kurY - 14, kurX, kurY - 4, Color.White, 3); Gfx.Line(kurX, kurY + 4, kurX, kurY + 14, Color.White, 3);
            Gfx.Line(kurX - 13, kurY, kurX - 5, kurY, Color.Black, 1); Gfx.Line(kurX + 5, kurY, kurX + 13, kurY, Color.Black, 1);
            Gfx.Line(kurX, kurY - 13, kurX, kurY - 5, Color.Black, 1); Gfx.Line(kurX, kurY + 5, kurX, kurY + 13, Color.Black, 1);
        }
        if (pomoc) Sciagawka();
        if (Game.TextTime > 0)
        {
            float tw = Gfx.TextWidth(Game.Text, 28), tx = (Gfx.Width() - tw) / 2, ty = Gfx.Height() - 70;
            Gfx.Alpha(0.7f);
            Gfx.Rect(tx - 16, ty - 8, tw + 32, 46, Color.Black);
            Gfx.Alpha(1);
            Gfx.Text(tx, ty, Game.Text, Color.White, 28);
        }
        if (Game.WarningTime > 0)
        {
            float tw = Gfx.TextWidth(Game.Warning, 28), tx = (Gfx.Width() - tw) / 2, ty = Gfx.Height() - 130;
            Gfx.Alpha(0.8f);
            Gfx.Rect(tx - 16, ty - 8, tw + 32, 46, Gfx.Rgb(110, 0, 0));
            Gfx.Alpha(1);
            Gfx.Text(tx, ty, Game.Warning, Color.White, 28);
        }
        if (infoCzas > 0) Gfx.Text(12, 12, info, Color.Orange, 24);
    }
}
