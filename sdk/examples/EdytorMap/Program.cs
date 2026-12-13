// Edytor map izometrycznych (biblioteka IsoMapa) – na Switchu palcem i padem, na PC myszą.
// Na starcie lista map: każdy folder obok (projekt) z iso.json (katalog sprajtów) – z mapa.json albo nowa – oraz mapy
// z FT/mapy (EksportFT). Zapis do mapa.json w tym folderze (poprzednia wersja zostaje w mapa.json.bak).
// Skrypty: lista klas ': MapObject' z plików .cs projektu; edytor ich nie uruchamia – tylko zapisuje nazwę i właściwości.
//
// Tryby (pasek z prawej albo Y): Wstaw – stuknięcie / A wstawia sprajt z palety; Zaznacz – stuknięcie wybiera obiekt,
// przeciągnięcie zaznaczonego przesuwa go po polach; Usuń – stuknięcie / A usuwa.
// Paleta na dole: stuknij sprajt (przeciągnij w bok, żeby przewinąć), L / R = poprzedni / następny.
// Pad: krzyżak = kursor pola, gałka = przesuwanie mapy, ZL / ZR = zoom, X = cofnij, B = odznacz.
// Przeciągnięcie palcem po mapie (nie po zaznaczonym obiekcie) przesuwa widok.
using IsoMapa;
using System.IO;

// jeden krok do cofnięcia: co się stało z którym obiektem
class Zmiana
{
    public int Typ;                     // 0 = wstawiony, 1 = usunięty, 2 = przesunięty, 3 = zmieniony skrypt
    public MapObject O;
    public string Obraz, Skrypt;
    public int Komorka;
    public float X, Y, Z;
    public Dictionary<string, string> Props;
}

class Program
{
    // ---------- wybór mapy ----------
    static List<string> folderyMap = new List<string>();    // folder z iso.json (ze ukośnikiem na końcu)
    static string[] nazwyMap = new string[0];
    static int wybranaMapa = 0;

    // ---------- edycja ----------
    static Mapa mapa;
    static string folder = "";          // folder mapy
    static string nazwa = "";
    static string[] skrypty = { "(brak)" };
    static int tryb = 0;                // 0 Wstaw, 1 Zaznacz, 2 Usuń
    static readonly string[] Tryby = { "Wstaw", "Zaznacz", "Usuń" };
    static int wysokosc = 0, krok = 1;
    static bool siatka = true;
    static float kx = 0, ky = 0;        // kursor: róg pola
    static MapObject zaznaczony;
    static List<Zmiana> historia = new List<Zmiana>();
    static int zmian = 0;               // zmiany od zapisu
    static string komunikat = "";

    // paleta: wszystkie sprajty katalogu (po filtrze nazwy)
    static List<IsoObraz> palObraz = new List<IsoObraz>();
    static List<IsoSprajt> palSprajt = new List<IsoSprajt>();
    static List<int> widoczne = new List<int>();
    static int pedzel = 0;              // indeks w widoczne
    static string filtr = "";
    static float palPrzesun = 0;
    const float PasekSzer = 400, PalWys = 120, PalKom = 110;

    // dotyk
    static bool dotyk, ciagnie, ciagnieObiekt, naPalecie;
    static float dx0, dy0, poprzX, poprzY;
    static float powtorz = 0;

    static void Main()
    {
        App.ShowButtons(true);
        SzukajMap();
    }

    static void SzukajMap()
    {
        var f = new List<string>();
        var n = new List<string>();
        foreach (string d in Posortowane(Directory.GetDirectories("..")))
        {
            string dir = d.Replace("\\", "/") + "/";
            if (!File.Exists(dir + "iso.json")) continue;
            f.Add(dir);
            n.Add(Path.GetFileName(d) + (File.Exists(dir + "mapa.json") ? "" : " (nowa)"));
        }
        if (Directory.Exists("../FT/mapy"))
            foreach (string d in Posortowane(Directory.GetDirectories("../FT/mapy")))
            {
                string dir = d.Replace("\\", "/") + "/";
                if (!File.Exists(dir + "iso.json")) continue;
                f.Add(dir);
                n.Add("FT: " + Path.GetFileName(d));
            }
        folderyMap = f;
        nazwyMap = n.ToArray();
    }

    static List<string> Posortowane(string[] a) { var l = new List<string>(a); l.Sort(); return l; }

    static void Otworz(int i)
    {
        folder = folderyMap[i];
        nazwa = nazwyMap[i];
        int t0 = Time.Millis();
        mapa = File.Exists(folder + "mapa.json") ? Mapa.Wczytaj(folder + "mapa.json") : Mapa.Nowa(folder + "iso.json");
        komunikat = "wczytano w " + (Time.Millis() - t0) + " ms";
        historia.Clear(); zmian = 0; zaznaczony = null; kx = 0; ky = 0;
        palObraz.Clear(); palSprajt.Clear();
        foreach (IsoObraz o in mapa.Katalog.Obrazy)
            if (o.Sprajty != null)
                foreach (IsoSprajt s in o.Sprajty) { palObraz.Add(o); palSprajt.Add(s); }
        Filtruj("");
        skrypty = SzukajSkryptow(folder);
        // kursor na środek ekranu
        Vector3 p = mapa.Pole((Gfx.Width() - PasekSzer) / 2, (Gfx.Height() - PalWys) / 2, 0);
        kx = p.x; ky = p.y;
    }

    // klasy ': MapObject' w plikach .cs folderu (bez parsera: "class Nazwa : MapObject")
    static string[] SzukajSkryptow(string dir)
    {
        var l = new List<string>();
        l.Add("(brak)");
        foreach (string plik in Directory.GetFiles(dir, "*.cs"))
        {
            string t = File.ReadAllText(plik);
            int i = 0;
            while ((i = t.IndexOf("class ", i)) >= 0)
            {
                i += 6;
                int a = i;
                while (i < t.Length && (char.IsLetter(t[i]) || char.IsDigit(t[i]) || t[i] == '_')) i++;
                string klasa = t.Substring(a, i - a);
                int j = i;
                while (j < t.Length && (t[j] == ' ' || t[j] == '\t')) j++;
                if (j < t.Length && t[j] == ':')
                {
                    j++;
                    while (j < t.Length && t[j] == ' ') j++;
                    if (t.Substring(j).StartsWith("MapObject")) l.Add(klasa);
                }
            }
        }
        return l.ToArray();
    }

    static void Filtruj(string f)
    {
        filtr = f;
        widoczne.Clear();
        string m = f.ToLower();
        for (int i = 0; i < palSprajt.Count; i++)
        {
            string n = palSprajt[i].Nazwa ?? "";
            if (m == "" || n.ToLower().Contains(m)) widoczne.Add(i);
        }
        pedzel = 0; palPrzesun = 0;
    }

    // ---------- zmiany (z historią do cofania) ----------
    static MapObject Wstaw(float x, float y, float z)
    {
        if (widoczne.Count == 0) return null;
        int i = widoczne[pedzel];
        MapObject o = mapa.Dodaj(palObraz[i].Plik, palSprajt[i].Komorka, x, y, z);
        var h = new Zmiana(); h.Typ = 0; h.O = o;
        Zapamietaj(h);
        return o;
    }

    static void Usun(MapObject o)
    {
        if (o.IsZone) return;              // strefy usuwa edytor map w Studio
        var h = new Zmiana(); h.Typ = 1; h.O = o;
        h.Obraz = o.Obraz.Plik; h.Komorka = o.Sprite.Komorka; h.Skrypt = o.Script;
        h.X = o.X; h.Y = o.Y; h.Z = o.Z; h.Props = o.Props;
        mapa.Usun(o);
        if (zaznaczony == o) zaznaczony = null;
        Zapamietaj(h);
    }

    static void Przesun(MapObject o, float x, float y, float z, bool nowyKrok)
    {
        if (o.X == x && o.Y == y && o.Z == z) return;
        if (nowyKrok) { var h = new Zmiana(); h.Typ = 2; h.O = o; h.X = o.X; h.Y = o.Y; h.Z = o.Z; Zapamietaj(h); }
        o.MoveTo(x, y, z);
        zmian++;
    }

    static void ZmienSkrypt(MapObject o, string s)
    {
        var h = new Zmiana(); h.Typ = 3; h.O = o; h.Skrypt = o.Script;
        Zapamietaj(h);
        o.Script = s;
    }

    static void Zapamietaj(Zmiana h)
    {
        historia.Add(h);
        if (historia.Count > 200) historia.RemoveAt(0);
        zmian++;
    }

    static void Cofnij()
    {
        if (historia.Count == 0) return;
        Zmiana h = historia[historia.Count - 1];
        historia.RemoveAt(historia.Count - 1);
        zmian++;
        if (h.Typ == 0) { if (zaznaczony == h.O) zaznaczony = null; mapa.Usun(h.O); }
        else if (h.Typ == 1)
        {
            MapObject o = mapa.Dodaj(h.Obraz, h.Komorka, h.X, h.Y, h.Z, h.Skrypt);
            o.Props = h.Props;
            foreach (Zmiana z in historia) if (z.O == h.O) z.O = o;    // wcześniejsze kroki o tym obiekcie
        }
        else if (h.Typ == 2) h.O.MoveTo(h.X, h.Y, h.Z);
        else if (h.Typ == 3) h.O.Script = h.Skrypt;
    }

    static void Zapisz()
    {
        string plik = folder + "mapa.json";
        if (File.Exists(plik)) File.WriteAllText(plik + ".bak", File.ReadAllText(plik));
        int t0 = Time.Millis();
        mapa.Zapisz(plik);
        zmian = 0;
        komunikat = "zapisano " + mapa.Obiekty.Count + " obiektów (" + (Time.Millis() - t0) + " ms)";
    }

    // ---------- pola i obiekty ----------
    static float Siatka(float v) => Mathf.Floor(v / krok) * krok + 0;

    static Vector3 PolePod(float sx, float sy)
    {
        Vector3 p = mapa.Swiat.FromScreen(sx, sy, wysokosc);
        return new Vector3(Siatka(p.x), Siatka(p.y), wysokosc);
    }

    // najwyższy obiekt, którego punkt leży na polu kursora
    static MapObject NaPolu(float x, float y)
    {
        MapObject best = null;
        foreach (MapObject o in mapa.Obiekty)
            if (o.X >= x && o.X < x + krok && o.Y >= y && o.Y < y + krok && (best == null || o.Z >= best.Z)) best = o;
        return best;
    }

    static void Akcja(float x, float y, MapObject podPalcem)
    {
        if (tryb == 0) zaznaczony = Wstaw(x, y, wysokosc);
        else if (tryb == 1) zaznaczony = podPalcem;
        else if (podPalcem != null) Usun(podPalcem);
    }

    // ---------- pętla ----------
    static void Update()
    {
        if (mapa == null) return;
        IsoWorld w = mapa.Swiat;
        float mapaSzer = Gfx.Width() - PasekSzer, palY = Gfx.Height() - PalWys;

        // pad
        if (Input.Pressed(Btn.Y)) tryb = (tryb + 1) % 3;
        if (Input.Pressed(Btn.X)) Cofnij();
        if (Input.Pressed(Btn.B)) zaznaczony = null;
        if (Input.Pressed(Btn.R) && pedzel + 1 < widoczne.Count) { pedzel++; PokazPedzel(); }
        if (Input.Pressed(Btn.L) && pedzel > 0) { pedzel--; PokazPedzel(); }
        if (Input.Held(Btn.ZR)) mapa.Zoom(Mathf.Min(w.Zoom * 1.03f, 6), mapaSzer / 2, palY / 2);
        if (Input.Held(Btn.ZL)) mapa.Zoom(Mathf.Max(w.Zoom / 1.03f, 0.1f), mapaSzer / 2, palY / 2);
        w.CameraX -= Input.StickX() * 12;
        w.CameraY -= Input.StickY() * 12;
        // krzyżak: kursor po polach (przytrzymany powtarza)
        float ddx = 0, ddy = 0;
        bool jest = Input.Held(Btn.Left) || Input.Held(Btn.Right) || Input.Held(Btn.Up) || Input.Held(Btn.Down);
        bool nowy = Input.Pressed(Btn.Left) || Input.Pressed(Btn.Right) || Input.Pressed(Btn.Up) || Input.Pressed(Btn.Down);
        if (jest) powtorz -= Time.Delta(); else powtorz = 0;
        if (nowy || (jest && powtorz <= 0))
        {
            powtorz = nowy ? 0.35f : 0.08f;
            // na ekranie: prawo = +x -y, dół = +x +y (rzut obrócony o 45°)
            if (Input.Held(Btn.Right)) { ddx += krok; ddy -= krok; }
            if (Input.Held(Btn.Left)) { ddx -= krok; ddy += krok; }
            if (Input.Held(Btn.Down)) { ddx += krok; ddy += krok; }
            if (Input.Held(Btn.Up)) { ddx -= krok; ddy -= krok; }
            kx += ddx; ky += ddy;
            if (zaznaczony != null && tryb == 1) Przesun(zaznaczony, kx, ky, zaznaczony.Z, true);
        }
        if (Input.Pressed(Btn.A)) Akcja(kx, ky, NaPolu(kx, ky));

        // dotyk
        bool palec = Input.Touching();
        float tx = Input.TouchX(), ty = Input.TouchY();
        if (palec && !dotyk)
        {
            dotyk = !Gui.ZajmujeDotyk() && tx < mapaSzer;
            ciagnie = false; ciagnieObiekt = false;
            naPalecie = ty >= palY;
            dx0 = tx; dy0 = ty; poprzX = tx; poprzY = ty;
            if (dotyk && !naPalecie && tryb == 1 && zaznaczony != null && mapa.Pod(tx, ty) == zaznaczony)
            {
                ciagnieObiekt = true;
                var h = new Zmiana(); h.Typ = 2; h.O = zaznaczony; h.X = zaznaczony.X; h.Y = zaznaczony.Y; h.Z = zaznaczony.Z;
                Zapamietaj(h);
            }
        }
        else if (palec && dotyk)
        {
            if (!ciagnie && Mathf.Abs(tx - dx0) + Mathf.Abs(ty - dy0) > 18) ciagnie = true;
            if (ciagnie)
            {
                if (naPalecie) palPrzesun = Mathf.Max(0, palPrzesun - (tx - poprzX));
                else if (ciagnieObiekt)
                {
                    // punkt obiektu idzie za palcem (przesunięcie od miejsca chwytu), po polach siatki
                    Vector3 a = mapa.Swiat.FromScreen(dx0, dy0, zaznaczony.Z);
                    Vector3 b = mapa.Swiat.FromScreen(tx, ty, zaznaczony.Z);
                    float nx = Siatka(historia[historia.Count - 1].X + b.x - a.x + krok * 0.5f);
                    float ny = Siatka(historia[historia.Count - 1].Y + b.y - a.y + krok * 0.5f);
                    zaznaczony.MoveTo(nx, ny, zaznaczony.Z);
                    kx = nx; ky = ny;
                }
                else { w.CameraX += tx - poprzX; w.CameraY += ty - poprzY; }
            }
            poprzX = tx; poprzY = ty;
        }
        else if (!palec && dotyk)
        {
            dotyk = false;
            if (!ciagnie)
            {
                if (naPalecie) WybierzZPalety(dx0);
                else
                {
                    Vector3 p = PolePod(dx0, dy0);
                    kx = p.x; ky = p.y;
                    Akcja(p.x, p.y, mapa.Pod(dx0, dy0));
                }
            }
            if (ciagnieObiekt && !ciagnie) historia.RemoveAt(historia.Count - 1);   // tylko stuknięcie
        }
    }

    static void WybierzZPalety(float x)
    {
        int i = (int)((x + palPrzesun) / PalKom);
        if (i >= 0 && i < widoczne.Count) { pedzel = i; if (tryb != 0) tryb = 0; }
    }

    static void PokazPedzel()
    {
        float szer = Gfx.Width() - PasekSzer;
        float l = pedzel * PalKom;
        if (l < palPrzesun) palPrzesun = l;
        if (l + PalKom > palPrzesun + szer) palPrzesun = l + PalKom - szer;
    }

    // ---------- rysowanie ----------
    static void Draw()
    {
        Gfx.Clear(Gfx.Rgb(24, 28, 36));
        if (mapa == null) return;
        IsoWorld w = mapa.Swiat;
        mapa.Rysuj();
        // kursor: romb pola i (w trybie Wstaw) półprzezroczysty sprajt
        if (tryb == 0 && widoczne.Count > 0)
        {
            int i = widoczne[pedzel];
            Gfx.Alpha(0.55f);
            DrawSprite(palObraz[i], palSprajt[i], kx, ky, wysokosc);
            Gfx.Alpha(1);
        }
        Romb(kx, ky, wysokosc, krok, tryb == 2 ? Color.Red : Color.Yellow);
        if (siatka) Siatka3x3();
        if (zaznaczony != null) Pudelko(zaznaczony.Body, Color.Cyan);
        RysujPalete();
    }

    static void DrawSprite(IsoObraz im, IsoSprajt s, float x, float y, float z)
    {
        IsoWorld w = mapa.Swiat;
        float sc = (im.Skala > 0 ? im.Skala : 1) * w.Zoom;
        Vector2 p = w.ToScreen(x, y, z);
        int sx, sy, sw, sh;
        mapa.ProstokatSprajtu(im, s, out sx, out sy, out sw, out sh);
        Gfx.ImagePart(mapa.Arkusz(im.Plik), sx, sy, sw, sh, p.x - s.KotwicaX * sc, p.y - s.KotwicaY * sc, sc);
    }

    static void Linia(float x1, float y1, float z1, float x2, float y2, float z2, int c)
    {
        Vector2 a = mapa.Swiat.ToScreen(x1, y1, z1), b = mapa.Swiat.ToScreen(x2, y2, z2);
        Gfx.Line(a.x, a.y, b.x, b.y, c, 2);
    }

    static void Romb(float x, float y, float z, float k, int c)
    {
        Linia(x, y, z, x + k, y, z, c); Linia(x + k, y, z, x + k, y + k, z, c);
        Linia(x + k, y + k, z, x, y + k, z, c); Linia(x, y + k, z, x, y, z, c);
    }

    // kilka pól siatki wokół kursora (cała siatka na dużej mapie byłaby za gęsta)
    static void Siatka3x3()
    {
        int c = Gfx.Rgb(90, 100, 120);
        for (int i = -3; i <= 4; i++)
        {
            Linia(kx + i * krok, ky - 3 * krok, wysokosc, kx + i * krok, ky + 4 * krok, wysokosc, c);
            Linia(kx - 3 * krok, ky + i * krok, wysokosc, kx + 4 * krok, ky + i * krok, wysokosc, c);
        }
        Romb(kx, ky, wysokosc, krok, tryb == 2 ? Color.Red : Color.Yellow);
    }

    static void Pudelko(IsoObject o, int c)
    {
        float x = o.X, y = o.Y, z = o.Z, a = o.SizeX, b = o.SizeY, h = o.SizeZ;
        Romb2(x, y, z, a, b, c); Romb2(x, y, z + h, a, b, c);
        Linia(x, y, z, x, y, z + h, c); Linia(x + a, y, z, x + a, y, z + h, c);
        Linia(x, y + b, z, x, y + b, z + h, c); Linia(x + a, y + b, z, x + a, y + b, z + h, c);
    }

    static void Romb2(float x, float y, float z, float a, float b, int c)
    {
        Linia(x, y, z, x + a, y, z, c); Linia(x + a, y, z, x + a, y + b, z, c);
        Linia(x + a, y + b, z, x, y + b, z, c); Linia(x, y + b, z, x, y, z, c);
    }

    static void RysujPalete()
    {
        float szer = Gfx.Width() - PasekSzer, y0 = Gfx.Height() - PalWys;
        Gfx.Rect(0, y0, szer, PalWys, Gfx.Rgb(16, 18, 24));
        int od = (int)(palPrzesun / PalKom), doo = Math.Min(widoczne.Count, od + (int)(szer / PalKom) + 2);
        for (int k = od; k < doo; k++)
        {
            int i = widoczne[k];
            IsoObraz im = palObraz[i];
            IsoSprajt s = palSprajt[i];
            float x0 = k * PalKom - palPrzesun;
            if (k == pedzel) Gfx.Rect(x0 + 2, y0 + 2, PalKom - 4, PalWys - 4, Gfx.Rgb(60, 80, 120));
            int sx, sy, sw, sh;
            mapa.ProstokatSprajtu(im, s, out sx, out sy, out sw, out sh);
            if (sw <= 0 || sh <= 0) continue;
            float sc = Mathf.Min(Mathf.Min((PalKom - 14) / sw, (PalWys - 14) / sh), 2);
            Gfx.ImagePart(mapa.Arkusz(im.Plik), sx, sy, sw, sh, x0 + (PalKom - sw * sc) / 2, y0 + (PalWys - sh * sc) / 2, sc);
        }
    }

    // ---------- pasek ----------
    static void OnGui()
    {
        if (mapa == null) { OknoWyboru(); return; }
        if (!Gui.Pasek("Edytor", PasekSzer)) return;
        Gui.Napis(nazwa + ": " + mapa.Obiekty.Count + " obiektów" + (zmian > 0 ? " *" : ""));
        for (int i = 0; i < 3; i++)
        {
            if (i > 0) Gui.Obok();
            if (Gui.Przycisk((tryb == i ? "[" + Tryby[i] + "]" : Tryby[i]) + "##t" + i)) tryb = i;
        }
        if (Gui.Przycisk("Cofnij (" + historia.Count + ")")) Cofnij();
        Gui.Obok();
        if (Gui.Przycisk("Zapisz")) Zapisz();
        wysokosc = Gui.Suwak("Wysokość", wysokosc, 0, 20);
        krok = Gui.Suwak("Krok pola", krok, 1, 16);
        siatka = Gui.Zaznacz("Siatka", siatka);
        string f = Gui.Tekst("Szukaj", filtr);
        if (f != filtr) Filtruj(f);
        if (widoczne.Count > 0)
        {
            IsoSprajt s = palSprajt[widoczne[pedzel]];
            Gui.Napis("pędzel " + (pedzel + 1) + "/" + widoczne.Count + ": " + (s.Nazwa ?? ("komórka " + s.Komorka)));
        }
        Gui.Linia();
        if (zaznaczony != null) PanelObiektu();
        else Gui.Napis("Tryb Zaznacz: stuknij obiekt, żeby zobaczyć skrypt i właściwości.");
        Gui.Linia();
        if (komunikat != "") Gui.Napis(komunikat);
        if (Gui.Przycisk("Inna mapa")) { mapa = null; SzukajMap(); }
        Gui.Koniec();
    }

    static string nowyKlucz = "", nowaWartosc = "";

    static void PanelObiektu()
    {
        MapObject o = zaznaczony;
        Gui.Napis("Obiekt: " + (o.IsZone ? "strefa" : o.Sprite.Nazwa ?? ("komórka " + o.Sprite.Komorka)));
        Gui.Napis("pole " + o.X + ", " + o.Y + ", wysokość " + o.Z);
        if (Gui.Przycisk("Z -")) Przesun(o, o.X, o.Y, o.Z - 1, true);
        Gui.Obok();
        if (Gui.Przycisk("Z +")) Przesun(o, o.X, o.Y, o.Z + 1, true);
        Gui.Obok();
        if (Gui.Przycisk("Usuń obiekt")) { Usun(o); return; }
        int nr = 0;
        for (int i = 1; i < skrypty.Length; i++) if (skrypty[i] == o.Script) nr = i;
        int nn = Gui.Lista("Skrypt", nr, skrypty);
        if (nn != nr) ZmienSkrypt(o, nn == 0 ? null : skrypty[nn]);
        if (o.Script != null && nr == 0) Gui.Napis("(skrypt " + o.Script + " – nie ma takiej klasy w .cs)");
        Gui.Napis("Właściwości:");
        string usun = null;
        var klucze = new List<string>(o.Props.Keys);
        foreach (string k in klucze)
        {
            string v = Gui.Tekst(k + "##w", o.Props[k]);
            if (v != o.Props[k]) { o.Props[k] = v; zmian++; }
            Gui.Obok();
            if (Gui.Przycisk("x##" + k)) usun = k;
        }
        if (usun != null) { o.Props.Remove(usun); zmian++; }
        nowyKlucz = Gui.Tekst("nowa: nazwa", nowyKlucz);
        nowaWartosc = Gui.Tekst("wartość", nowaWartosc);
        if (Gui.Przycisk("Dodaj właściwość") && nowyKlucz != "")
        {
            if (o.Props.Count == 0) o.Props = new Dictionary<string, string>();
            o.Props[nowyKlucz] = nowaWartosc; nowyKlucz = ""; nowaWartosc = ""; zmian++;
        }
    }

    static void OknoWyboru()
    {
        if (!Gui.Okno("Edytor map", 340, 140, 600, 420)) return;
        if (nazwyMap.Length == 0)
            Gui.Napis("Nie ma map: potrzebny folder obok z iso.json (katalog sprajtów), np. MiastoSkrypty albo FT/mapy.");
        else
        {
            Gui.Napis("Mapa (folder z iso.json):");
            wybranaMapa = Gui.Lista("##mapa", wybranaMapa, nazwyMap);
            if (Gui.Przycisk("Otwórz")) Otworz(wybranaMapa);
            Gui.Napis("Duże mapy FT wczytują się kilka sekund.");
        }
        Gui.Koniec();
    }
}
