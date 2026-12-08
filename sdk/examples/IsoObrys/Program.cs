// IsoObrys - ustawianie pudelek sortowania dla sprajtow izometrycznych (meta dane arkusza).
// Sortowanie glebokosci (modul Iso) widzi tylko pudelka. Zeby nic nie migalo, pudelko musi obejmowac caly obrazek:
// tu widac obrys pudelka na sprajcie i mozna go dopasowac. Wynik: <arkusz>.iso.json obok obrazka.
//
// Sterowanie (PC w nawiasach):
//   L / R (Q / W)          poprzednia / nastepna komorka arkusza
//   gora / dol             wybor pola,  lewo / prawo = zmiana (trzymaj ZL (1) = 10x wiekszy krok)
//   palec / mysz           przeciaganie = przesuwa kotwice (caly obrys razem z nia)
//   B (Z) kopiuj pudelko,  Y (A) wklej,  ZR (2) + Y = wklej do reszty rzedu arkusza
//   A (X) podglad 3x3 (ten sam sprajt na sasiednich kafelkach, w kolejnosci sortowania)
//   X (S) zapisz
//
// Jak uzyc w grze (dane jednej komorki k):
//   IsoObject o = swiat.Add(x + k.DX, y + k.DY, k.Z, k.SX, k.SY, k.SZ);
//   Vector2 p = swiat.ToScreen(o.X - k.DX, o.Y - k.DY, 0);
//   Gfx.ImagePart(arkusz, ..., p.x - k.KotwicaX * zoom, p.y - k.KotwicaY * zoom, zoom);

using Iso;

class Sprajt
{
    public int Komorka { get; set; }
    public float KotwicaX { get; set; }     // px w komorce: punkt na bliskim rogu kafelka (x, y) na wysokosci 0
    public float KotwicaY { get; set; }
    public float DX { get; set; }           // pudelko w kafelkach, wzgledem tego rogu
    public float DY { get; set; }
    public float Z { get; set; }
    public float SX { get; set; }
    public float SY { get; set; }
    public float SZ { get; set; }
}

class Arkusz
{
    public string Obraz { get; set; }
    public int KomorkaSzer { get; set; }
    public int KomorkaWys { get; set; }
    public float Kafel { get; set; }        // polowa szerokosci kafelka w px (IsoWorld tileSize)
    public float JednostkaZ { get; set; }   // ile px na jednostke wysokosci (IsoWorld tileHeight)
    public List<Sprajt> Sprajty { get; set; }
}

class Program
{
    static string obraz;
    static string plik;                     // meta dane
    static int img;
    static Arkusz a;
    static int kom;                         // biezaca komorka
    static int kolumny, wiersze;
    static int pole;
    static Sprajt schowek;
    static bool podglad;
    static string komunikat = "";
    static int komunikatDo;
    static int trzymaneOd;
    static float palecX, palecY;
    static float ciagX, ciagY, kotwStartX, kotwStartY;   // przeciaganie kotwicy palcem
    static float skala = 3;

    static string[] NAZWY = { "Kotwica X (px)", "Kotwica Y (px)", "Przesuniecie X", "Przesuniecie Y", "Dol Z",
                              "Rozmiar X", "Rozmiar Y", "Wysokosc Z",
                              "Kafel (pol szer., px)", "Jednostka Z (px)", "Komorka szer. (px)", "Komorka wys. (px)" };

    static void Main()
    {
        obraz = File.Exists("arkusz.png") ? "arkusz.png" : "../IsoMiastoGrafika/miasto.png";
        img = Gfx.LoadImage(obraz);
        plik = Path.ChangeExtension(obraz, ".iso.json");
        if (File.Exists(plik))
        {
            a = JsonSerializer.Deserialize<Arkusz>(File.ReadAllText(plik));
            Pokaz("wczytano " + Path.GetFileName(plik));
        }
        if (a == null) a = new Arkusz();
        if (a.Sprajty == null) a.Sprajty = new List<Sprajt>();
        a.Obraz = Path.GetFileName(obraz);
        if (a.KomorkaSzer <= 0) a.KomorkaSzer = 132;
        if (a.KomorkaWys <= 0) a.KomorkaWys = 128;
        if (a.Kafel <= 0) a.Kafel = a.KomorkaSzer / 2;
        if (a.JednostkaZ <= 0) a.JednostkaZ = 36;
        Siatka();
    }

    static void Siatka()
    {
        kolumny = Gfx.ImageWidth(img) / a.KomorkaSzer;
        wiersze = Gfx.ImageHeight(img) / a.KomorkaWys;
        if (kolumny < 1) kolumny = 1;
        if (wiersze < 1) wiersze = 1;
        if (kom >= kolumny * wiersze) kom = kolumny * wiersze - 1;
    }

    // jeden swiat tylko do przeliczania punktow (ToScreen); naraz moze byc najwyzej 16 swiatow
    static IsoWorld swiat;
    static IsoWorld Swiat()
    {
        if (swiat == null) swiat = new IsoWorld();
        swiat.Setup(a.Kafel, 0.5f, 45, a.JednostkaZ);
        swiat.Zoom = 1; swiat.CameraX = 0; swiat.CameraY = 0;
        return swiat;
    }

    static void Pokaz(string s) { komunikat = s; komunikatDo = Time.Millis() + 2500; }

    // dane komorki; nowa dostaje kopie poprzedniej (sasiednie komorki zwykle sa podobne) albo plyte kafelka
    static Sprajt Dane(int k)
    {
        foreach (Sprajt s in a.Sprajty) if (s.Komorka == k) return s;
        Sprajt n = new Sprajt();
        Sprajt wzor = null;
        foreach (Sprajt s in a.Sprajty) if (s.Komorka < k && (wzor == null || s.Komorka > wzor.Komorka)) wzor = s;
        if (wzor != null) Kopiuj(wzor, n);
        else
        {
            n.KotwicaX = a.KomorkaSzer / 2;
            n.KotwicaY = a.KomorkaWys * 94 / 128;
            // plyta kafelka: od kotwicy (wierzch) w dol do konca obrazka
            n.SX = 1; n.SY = 1;
            n.SZ = Zaokr((a.KomorkaWys - n.KotwicaY) / a.JednostkaZ);
            n.Z = -n.SZ;
        }
        n.Komorka = k;
        a.Sprajty.Add(n);
        return n;
    }

    static void Kopiuj(Sprajt z, Sprajt d)
    {
        d.KotwicaX = z.KotwicaX; d.KotwicaY = z.KotwicaY;
        d.DX = z.DX; d.DY = z.DY; d.Z = z.Z; d.SX = z.SX; d.SY = z.SY; d.SZ = z.SZ;
    }

    static float Wartosc(Sprajt s, int i)
    {
        if (i == 0) return s.KotwicaX;
        if (i == 1) return s.KotwicaY;
        if (i == 2) return s.DX;
        if (i == 3) return s.DY;
        if (i == 4) return s.Z;
        if (i == 5) return s.SX;
        if (i == 6) return s.SY;
        if (i == 7) return s.SZ;
        if (i == 8) return a.Kafel;
        if (i == 9) return a.JednostkaZ;
        if (i == 10) return a.KomorkaSzer;
        return a.KomorkaWys;
    }

    static void Zmien(Sprajt s, int i, int kierunek, bool duzy)
    {
        float krok = (i <= 1 || i >= 8) ? 1 : 0.05f;
        if (duzy) krok *= 10;
        float d = krok * kierunek;
        if (i == 0) s.KotwicaX += d;
        if (i == 1) s.KotwicaY += d;
        if (i == 2) s.DX = Zaokr(s.DX + d);
        if (i == 3) s.DY = Zaokr(s.DY + d);
        if (i == 4) s.Z = Zaokr(s.Z + d);
        if (i == 5) s.SX = Mathf.Max(0, Zaokr(s.SX + d));
        if (i == 6) s.SY = Mathf.Max(0, Zaokr(s.SY + d));
        if (i == 7) s.SZ = Mathf.Max(0, Zaokr(s.SZ + d));
        if (i == 8) a.Kafel = Mathf.Max(4, a.Kafel + d);
        if (i == 9) a.JednostkaZ = Mathf.Max(1, a.JednostkaZ + d);
        if (i == 10) { a.KomorkaSzer = (int)Mathf.Max(8, a.KomorkaSzer + d); Siatka(); }
        if (i == 11) { a.KomorkaWys = (int)Mathf.Max(8, a.KomorkaWys + d); Siatka(); }
    }

    static float Zaokr(float v) { return Mathf.Round(v * 100) / 100; }

    static string Tekst(float v)
    {
        float r = Mathf.Round(v * 100) / 100;
        return "" + r;
    }

    static void Zapisz()
    {
        a.Sprajty.Sort((p, q) => p.Komorka - q.Komorka);
        JsonSerializerOptions o = new JsonSerializerOptions();
        o.WriteIndented = true;
        File.WriteAllText(plik, JsonSerializer.Serialize(a, o));
        Pokaz("zapisano " + Path.GetFileName(plik) + " (" + a.Sprajty.Count + " sprajtow)");
    }

    static void Update()
    {
        int ile = kolumny * wiersze;
        if (Input.Pressed(Btn.L)) kom = (kom + ile - 1) % ile;
        if (Input.Pressed(Btn.R)) kom = (kom + 1) % ile;
        if (Input.Pressed(Btn.Up)) pole = (pole + NAZWY.Length - 1) % NAZWY.Length;
        if (Input.Pressed(Btn.Down)) pole = (pole + 1) % NAZWY.Length;
        Sprajt s = Dane(kom);
        // lewo / prawo: krok przy wcisnieciu, po 0.4 s trzymania powtarza
        int kier = Input.Held(Btn.Right) ? 1 : (Input.Held(Btn.Left) ? -1 : 0);
        if (Input.Pressed(Btn.Right) || Input.Pressed(Btn.Left)) { trzymaneOd = Time.Millis(); Zmien(s, pole, kier, Input.Held(Btn.ZL)); }
        else if (kier != 0 && Time.Millis() - trzymaneOd > 400) Zmien(s, pole, kier, Input.Held(Btn.ZL));
        if (Input.Pressed(Btn.B)) { schowek = new Sprajt(); Kopiuj(s, schowek); Pokaz("skopiowano pudelko komorki " + kom); }
        if (Input.Pressed(Btn.Y) && schowek != null)
        {
            if (Input.Held(Btn.ZR))
            {
                int koniec = (kom / kolumny + 1) * kolumny;
                for (int k = kom; k < koniec; k++) Kopiuj(schowek, Dane(k));
                Pokaz("wklejono do komorek " + kom + ".." + (koniec - 1));
            }
            else { Kopiuj(schowek, s); Pokaz("wklejono"); }
        }
        if (Input.Pressed(Btn.A)) podglad = !podglad;
        if (Input.Pressed(Btn.X)) Zapisz();
        // dotyk: lista pol po lewej = wybor pola, reszta ekranu = przesuwanie kotwicy
        if (Input.Touching())
        {
            float tx = Input.TouchX(), ty = Input.TouchY();
            if (Input.Touched()) { ciagX = 0; ciagY = 0; kotwStartX = s.KotwicaX; kotwStartY = s.KotwicaY; }
            if (tx < 420)
            {
                int i = (int)((ty - 130) / 34);
                if (Input.Touched() && i >= 0 && i < NAZWY.Length) pole = i;
            }
            else if (!Input.Touched())
            {
                // obrazek stoi, obrys idzie za palcem (kotwica w px komorki, na ekranie powiekszona o skala)
                ciagX += (tx - palecX) / skala;
                ciagY += (ty - palecY) / skala;
                s.KotwicaX = Mathf.Round(kotwStartX + ciagX);
                s.KotwicaY = Mathf.Round(kotwStartY + ciagY);
            }
            palecX = tx; palecY = ty;
        }
    }

    // obrys pudelka s; (ox, oy) = gdzie na ekranie jest lewy gorny rog komorki, z = powiekszenie
    static void Obrys(Sprajt s, float ox, float oy, float z, bool cienki)
    {
        IsoWorld w = Swiat();
        w.Zoom = z;
        w.CameraX = ox + s.KotwicaX * z;
        w.CameraY = oy + s.KotwicaY * z;
        Vector2[] r = new Vector2[8];
        for (int i = 0; i < 8; i++)
            r[i] = w.ToScreen(s.DX + ((i & 1) != 0 ? s.SX : 0), s.DY + ((i & 2) != 0 ? s.SY : 0), s.Z + ((i & 4) != 0 ? s.SZ : 0));
        // kafelek (x, y) na wysokosci 0 - odniesienie
        if (!cienki)
        {
            Vector2 k0 = w.ToScreen(0, 0, 0), k1 = w.ToScreen(1, 0, 0), k2 = w.ToScreen(1, 1, 0), k3 = w.ToScreen(0, 1, 0);
            Gfx.Alpha(0.25f);
            Gfx.Quad(k0.x, k0.y, k1.x, k1.y, k2.x, k2.y, k3.x, k3.y, Color.Cyan);
            Gfx.Alpha(1);
        }
        // krawedzie: 12 par rogow; rog 3 (x1, y1, z0) jest z tylu, jego krawedzie przerywane
        int[] e = { 0, 1, 0, 2, 0, 4, 1, 3, 1, 5, 2, 3, 2, 6, 3, 7, 4, 5, 4, 6, 5, 7, 6, 7 };
        float gr = cienki ? 1 : 3;
        for (int i = 0; i < e.Length; i += 2)
        {
            Vector2 p = r[e[i]], q = r[e[i + 1]];
            if (e[i] == 3 || e[i + 1] == 3) Przerywana(p, q, Color.Orange, cienki ? 1 : 2);
            else Gfx.Line(p.x, p.y, q.x, q.y, Color.Yellow, gr);
        }
        if (!cienki)
        {
            Vector2 k = w.ToScreen(0, 0, 0);
            Gfx.Line(k.x - 12, k.y, k.x + 12, k.y, Color.Red, 2);
            Gfx.Line(k.x, k.y - 12, k.x, k.y + 12, Color.Red, 2);
        }
    }

    static void Przerywana(Vector2 p, Vector2 q, int kolor, float gr)
    {
        float dx = q.x - p.x, dy = q.y - p.y;
        float dl = Mathf.Sqrt(dx * dx + dy * dy);
        int n = (int)(dl / 8) + 1;
        for (int i = 0; i < n; i += 2)
        {
            float t0 = (float)i / n, t1 = (float)(i + 1) / n;
            Gfx.Line(p.x + dx * t0, p.y + dy * t0, p.x + dx * t1, p.y + dy * t1, kolor, gr);
        }
    }

    static void Komorka(int k, float x, float y, float z)
    {
        Gfx.ImagePart(img, (k % kolumny) * a.KomorkaSzer, (k / kolumny) * a.KomorkaWys, a.KomorkaSzer, a.KomorkaWys, x, y, z);
    }

    static void Draw()
    {
        Gfx.Clear(Gfx.Rgb(40, 44, 52));
        Sprajt s = Dane(kom);
        // duzy widok komorki z obrysem
        float obszar = podglad ? 400 : 800;     // z podgladem duzy widok zajmuje lewa polowe
        skala = Mathf.Min(560f / a.KomorkaWys, (obszar - 40) / a.KomorkaSzer);
        float vx = 440 + (obszar - a.KomorkaSzer * skala) / 2, vy = 100 + (600 - a.KomorkaWys * skala) / 2;
        Gfx.Rect(vx, vy, a.KomorkaSzer * skala, a.KomorkaWys * skala, Gfx.Rgb(70, 76, 88));
        Gfx.RectLine(vx, vy, a.KomorkaSzer * skala, a.KomorkaWys * skala, Color.Gray);
        Komorka(kom, vx, vy, skala);
        Obrys(s, vx, vy, skala, false);

        if (podglad)
        {
            // 3x3 tych samych sprajtow, najdalszy pierwszy (dla jednakowych pudelek tak samo ustawi je sortowanie)
            float z = 1;
            IsoWorld w = Swiat();
            w.CameraX = 1060; w.CameraY = 520;
            Gfx.Rect(850, 130, 420, 560, Gfx.Rgb(30, 30, 36));
            for (int suma = 4; suma >= 0; suma--)
                for (int x = 2; x >= 0; x--)
                {
                    int y = suma - x;
                    if (y < 0 || y > 2) continue;
                    Vector2 p = w.ToScreen(x, y, 0);
                    Komorka(kom, p.x - s.KotwicaX * z, p.y - s.KotwicaY * z, z);
                }
            Gfx.Text(860, 136, "podglad 3x3 (A zamyka)", Color.LightGray, 20);
        }

        // lewy panel: pola
        Gfx.Text(20, 16, "IsoObrys  -  " + a.Obraz, Color.White, 28);
        Gfx.Text(20, 52, "komorka " + kom + " / " + (kolumny * wiersze - 1) + "   (kolumna " + (kom % kolumny) + ", rzad " + (kom / kolumny) + ")", Color.Yellow, 22);
        Gfx.Text(20, 84, "L R komorka, gora/dol pole, lewo/prawo zmiana (ZL x10)", Color.LightGray, 18);
        for (int i = 0; i < NAZWY.Length; i++)
        {
            float y = 130 + i * 34;
            if (i == 8) Gfx.Line(20, y - 3, 410, y - 3, Color.DarkGray);
            if (i == pole) Gfx.Rect(14, y - 2, 400, 32, Gfx.Rgb(60, 90, 140));
            Gfx.Text(24, y + 2, NAZWY[i], i >= 8 ? Color.LightGray : Color.White, 22);
            Gfx.Text(300, y + 2, Tekst(Wartosc(s, i)), Color.Yellow, 22);
        }
        float yy = 130 + NAZWY.Length * 34 + 10;
        Gfx.Text(20, yy, "B kopiuj, Y wklej, ZR+Y do konca rzedu", Color.LightGray, 18);
        Gfx.Text(20, yy + 24, "A podglad 3x3, X zapisz, palec = kotwica", Color.LightGray, 18);
        Gfx.Text(20, yy + 48, "zolty = pudelko, pomaranczowy = krawedzie z tylu,", Color.LightGray, 18);
        Gfx.Text(20, yy + 72, "niebieski = kafelek, czerwony krzyz = kotwica", Color.LightGray, 18);
        if (Time.Millis() < komunikatDo) Gfx.Text(440, 680, komunikat, Color.Green, 24);
    }
}
