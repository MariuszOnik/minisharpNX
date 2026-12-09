// IsoObrys - pudelka sortowania dla sprajtow izometrycznych (meta dane w iso.json). Poradnik: Pomoc, rozdzial 32.
//
// Sortowanie glebokosci (modul Iso) widzi tylko pudelka. Zeby nic nie migalo, pudelko musi obejmowac caly obrazek:
// tu widac obrys pudelka na sprajcie i mozna go dopasowac. Dziala z kazdym rzutem (Kenney 2:1 pod 45 stopniami,
// Fallout i inne): rzut ustawiasz tak, zeby niebieski romb lezal na narysowanym kafelku.
//
// Grafiki: wszystkie *.png z folderu "obrazy" obok tego programu (gdy go nie ma: ../IsoMiastoGrafika).
// Kazdy obrazek to jeden sprajt albo arkusz (siatka komorek: pola "Komorka szer./wys.").
// Wynik: iso.json w folderze z grafikami - jeden plik na caly folder.
//
// Sterowanie (PC w nawiasach):
//   L / R (Q / W)          poprzedni / nastepny sprajt (komorki arkusza, potem kolejne obrazki)
//   ZL + L / R (1 + Q / W) poprzedni / nastepny obrazek
//   gora / dol             wybor pola,  lewo / prawo = zmiana (trzymaj ZL (1) = 10x wiekszy krok)
//   palec / mysz           przeciaganie = przesuwa kotwice (caly obrys razem z nia), stukniecie w liste = wybor pola
//   B (Z) kopiuj pudelko,  Y (A) wklej,  ZR (2) + Y = wklej do reszty rzedu arkusza
//   A (X) podglad 3x3,     X (S) zapisz
using Iso;

// ---- meta dane (iso.json): te same klasy skopiuj do gry, zob. Pomoc, rozdzial 32 ----
class IsoSprajt
{
    public int Komorka { get; set; }        // numer komorki arkusza (0 = pierwsza; pojedynczy obrazek ma tylko 0)
    public float KotwicaX { get; set; }     // px w komorce: punkt, ktory lezy na rogu (x, y) na wysokosci 0
    public float KotwicaY { get; set; }
    public float DX { get; set; }           // pudelko w kafelkach, wzgledem punktu (x, y, 0)
    public float DY { get; set; }
    public float Z { get; set; }
    public float SX { get; set; }
    public float SY { get; set; }
    public float SZ { get; set; }
}

class IsoObraz
{
    public string Plik { get; set; }
    public int KomorkaSzer { get; set; }    // wielkosc komorki; rowna wielkosci obrazka = pojedynczy sprajt
    public int KomorkaWys { get; set; }
    public float Skala { get; set; }        // gra rysuje obrazek tyle razy wiekszy (0 = 1)
    public List<IsoSprajt> Sprajty { get; set; }
}

class IsoMeta
{
    public float Kafel { get; set; }        // IsoWorld: tileSize (polowa szerokosci kafelka w px przy 45 stopniach)
    public float Proporcja { get; set; }    //           tileRatio (0.5 = rzut 2:1)
    public float Kat { get; set; }          //           tileAngle (45 = romb)
    public float JednostkaZ { get; set; }   //           tileHeight (px na jednostke wysokosci)
    public List<IsoObraz> Obrazy { get; set; }
}

class Program
{
    static string folder;
    static string plik;                     // iso.json
    static IsoMeta m;
    static List<int> obrazki = new List<int>();     // uchwyty Gfx, w kolejnosci m.Obrazy
    static int obr, kom;                    // biezacy obrazek i komorka
    static int pole;
    static IsoSprajt schowek;
    static bool podglad;
    static string komunikat = "";
    static int komunikatDo;
    static int trzymaneOd;
    static float palecX, palecY;
    static float ciagX, ciagY, kotwStartX, kotwStartY;   // przeciaganie kotwicy palcem
    static float skala = 3;
    static IsoWorld swiat;                  // jeden swiat tylko do przeliczania punktow (naraz najwyzej 16 swiatow)

    const int WIERSZ = 30;                  // wysokosc wiersza listy pol
    static string[] NAZWY = { "Kotwica X (px)", "Kotwica Y (px)", "Przesuniecie X", "Przesuniecie Y", "Dol Z",
                              "Rozmiar X", "Rozmiar Y", "Wysokosc Z",
                              "Komorka szer. (px)", "Komorka wys. (px)",
                              "Kafel (px)", "Proporcja", "Kat (stopnie)", "Jednostka Z (px)" };

    static void Main()
    {
        folder = Directory.Exists("obrazy") ? "obrazy" : "../IsoMiastoGrafika";
        plik = Path.Combine(folder, "iso.json");
        if (File.Exists(plik))
        {
            m = JsonSerializer.Deserialize<IsoMeta>(File.ReadAllText(plik));
            Pokaz("wczytano " + plik);
        }
        if (m == null) m = new IsoMeta();
        if (m.Obrazy == null) m.Obrazy = new List<IsoObraz>();
        if (m.Kafel <= 0) m.Kafel = 66;
        if (m.Proporcja <= 0) m.Proporcja = 0.5f;
        if (m.Kat == 0) m.Kat = 45;
        if (m.JednostkaZ <= 0) m.JednostkaZ = 33;
        // obrazki z folderu: znane zostaja ze swoimi danymi, nowe dochodza jako pojedyncze sprajty
        List<string> pliki = new List<string>(Directory.GetFiles(folder, "*.png"));
        pliki.Sort();
        foreach (string p in pliki)
        {
            string n = Path.GetFileName(p);
            if (Obraz(n) == null)
            {
                IsoObraz o = new IsoObraz();
                o.Plik = n;
                m.Obrazy.Add(o);
            }
        }
        // obrazki, ktorych juz nie ma na karcie, wypadaja
        for (int i = m.Obrazy.Count - 1; i >= 0; i--)
            if (!File.Exists(Path.Combine(folder, m.Obrazy[i].Plik))) m.Obrazy.RemoveAt(i);
        foreach (IsoObraz o in m.Obrazy)
        {
            int h = Gfx.LoadImage(Path.Combine(folder, o.Plik));
            obrazki.Add(h);
            if (o.KomorkaSzer <= 0) o.KomorkaSzer = Gfx.ImageWidth(h);
            if (o.KomorkaWys <= 0) o.KomorkaWys = Gfx.ImageHeight(h);
            if (o.Sprajty == null) o.Sprajty = new List<IsoSprajt>();
            if (o.Skala <= 0) o.Skala = 1;
        }
        if (m.Obrazy.Count == 0) Pokaz("brak obrazkow *.png w " + folder);
    }

    static IsoObraz Obraz(string nazwa)
    {
        foreach (IsoObraz o in m.Obrazy) if (o.Plik == nazwa) return o;
        return null;
    }

    static int Kolumny(int i) { return Mathf.Max(1, Gfx.ImageWidth(obrazki[i]) / m.Obrazy[i].KomorkaSzer); }
    static int Komorek(int i) { return Kolumny(i) * Mathf.Max(1, Gfx.ImageHeight(obrazki[i]) / m.Obrazy[i].KomorkaWys); }

    static IsoWorld Swiat()
    {
        if (swiat == null) swiat = new IsoWorld();
        swiat.Setup(m.Kafel, m.Proporcja, m.Kat, m.JednostkaZ);
        swiat.Zoom = 1; swiat.CameraX = 0; swiat.CameraY = 0;
        return swiat;
    }

    static void Pokaz(string s) { komunikat = s; komunikatDo = Time.Millis() + 2500; }

    // dane komorki k obrazka o; nowa dostaje kopie najblizszej wczesniejszej albo plyte kafelka
    static IsoSprajt Dane(IsoObraz o, int k)
    {
        foreach (IsoSprajt s in o.Sprajty) if (s.Komorka == k) return s;
        IsoSprajt n = new IsoSprajt();
        IsoSprajt wzor = null;
        foreach (IsoSprajt s in o.Sprajty) if (s.Komorka < k && (wzor == null || s.Komorka > wzor.Komorka)) wzor = s;
        if (wzor != null) Kopiuj(wzor, n);
        else
        {
            // kotwica na srodku, w 3/4 wysokosci; pudelko: plyta kafelka od kotwicy w dol do konca obrazka
            n.KotwicaX = o.KomorkaSzer / 2;
            n.KotwicaY = Mathf.Round(o.KomorkaWys * 0.73f);
            n.SX = 1; n.SY = 1;
            n.SZ = Zaokr((o.KomorkaWys - n.KotwicaY) / m.JednostkaZ);
            n.Z = -n.SZ;
        }
        n.Komorka = k;
        o.Sprajty.Add(n);
        return n;
    }

    static void Kopiuj(IsoSprajt z, IsoSprajt d)
    {
        d.KotwicaX = z.KotwicaX; d.KotwicaY = z.KotwicaY;
        d.DX = z.DX; d.DY = z.DY; d.Z = z.Z; d.SX = z.SX; d.SY = z.SY; d.SZ = z.SZ;
    }

    static float Wartosc(IsoObraz o, IsoSprajt s, int i)
    {
        if (i == 0) return s.KotwicaX;
        if (i == 1) return s.KotwicaY;
        if (i == 2) return s.DX;
        if (i == 3) return s.DY;
        if (i == 4) return s.Z;
        if (i == 5) return s.SX;
        if (i == 6) return s.SY;
        if (i == 7) return s.SZ;
        if (i == 8) return o.KomorkaSzer;
        if (i == 9) return o.KomorkaWys;
        if (i == 10) return m.Kafel;
        if (i == 11) return m.Proporcja;
        if (i == 12) return m.Kat;
        return m.JednostkaZ;
    }

    static void Zmien(IsoObraz o, IsoSprajt s, int i, int kierunek, bool duzy)
    {
        float krok = 0.05f;
        if (i <= 1 || i == 8 || i == 9 || i == 10 || i == 13) krok = 1;
        if (i == 11) krok = 0.01f;
        if (i == 12) krok = 0.5f;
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
        if (i == 8) { o.KomorkaSzer = (int)Mathf.Clamp(o.KomorkaSzer + d, 8, Gfx.ImageWidth(obrazki[obr])); kom = 0; }
        if (i == 9) { o.KomorkaWys = (int)Mathf.Clamp(o.KomorkaWys + d, 8, Gfx.ImageHeight(obrazki[obr])); kom = 0; }
        if (i == 10) m.Kafel = Mathf.Max(4, m.Kafel + d);
        if (i == 11) m.Proporcja = Mathf.Clamp(Zaokr(m.Proporcja + d), 0.05f, 1);
        if (i == 12) m.Kat = Mathf.Clamp(m.Kat + d, 1, 89);
        if (i == 13) m.JednostkaZ = Mathf.Max(1, m.JednostkaZ + d);
    }

    static float Zaokr(float v) { return Mathf.Round(v * 100) / 100; }
    static string Tekst(float v) { return "" + Mathf.Round(v * 100) / 100; }

    static void Zapisz()
    {
        foreach (IsoObraz o in m.Obrazy)
        {
            // komorki spoza siatki (po zmianie jej wielkosci) wypadaja
            int ile = Komorek(m.Obrazy.IndexOf(o));
            o.Sprajty.RemoveAll(s => s.Komorka >= ile);
            o.Sprajty.Sort((p, q) => p.Komorka - q.Komorka);
        }
        JsonSerializerOptions op = new JsonSerializerOptions();
        op.WriteIndented = true;
        File.WriteAllText(plik, JsonSerializer.Serialize(m, op));
        Pokaz("zapisano " + plik);
    }

    static void Update()
    {
        if (m.Obrazy.Count == 0) return;
        IsoObraz o = m.Obrazy[obr];
        int ile = Komorek(obr);
        if (Input.Held(Btn.ZL))
        {
            if (Input.Pressed(Btn.L)) { obr = (obr + m.Obrazy.Count - 1) % m.Obrazy.Count; kom = 0; }
            if (Input.Pressed(Btn.R)) { obr = (obr + 1) % m.Obrazy.Count; kom = 0; }
        }
        else
        {
            if (Input.Pressed(Btn.L))
            {
                if (kom > 0) kom--;
                else { obr = (obr + m.Obrazy.Count - 1) % m.Obrazy.Count; kom = Komorek(obr) - 1; }
            }
            if (Input.Pressed(Btn.R))
            {
                if (kom < ile - 1) kom++;
                else { obr = (obr + 1) % m.Obrazy.Count; kom = 0; }
            }
        }
        o = m.Obrazy[obr];
        if (Input.Pressed(Btn.Up)) pole = (pole + NAZWY.Length - 1) % NAZWY.Length;
        if (Input.Pressed(Btn.Down)) pole = (pole + 1) % NAZWY.Length;
        IsoSprajt s = Dane(o, kom);
        // lewo / prawo: krok przy wcisnieciu, po 0.4 s trzymania powtarza
        int kier = Input.Held(Btn.Right) ? 1 : (Input.Held(Btn.Left) ? -1 : 0);
        if (Input.Pressed(Btn.Right) || Input.Pressed(Btn.Left)) { trzymaneOd = Time.Millis(); Zmien(o, s, pole, kier, Input.Held(Btn.ZL)); }
        else if (kier != 0 && Time.Millis() - trzymaneOd > 400) Zmien(o, s, pole, kier, Input.Held(Btn.ZL));
        if (Input.Pressed(Btn.B)) { schowek = new IsoSprajt(); Kopiuj(s, schowek); Pokaz("skopiowano pudelko"); }
        if (Input.Pressed(Btn.Y) && schowek != null)
        {
            if (Input.Held(Btn.ZR))
            {
                int kol = Kolumny(obr);
                int koniec = Mathf.Min((kom / kol + 1) * kol, Komorek(obr));
                for (int k = kom; k < koniec; k++) Kopiuj(schowek, Dane(o, k));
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
                int i = (int)((ty - 120) / WIERSZ);
                if (Input.Touched() && i >= 0 && i < NAZWY.Length) pole = i;
            }
            else if (!Input.Touched())
            {
                // obrazek stoi, obrys idzie za palcem (kotwica w px komorki, na ekranie powiekszona o skala)
                ciagX += (tx - palecX) / (skala * o.Skala);
                ciagY += (ty - palecY) / (skala * o.Skala);
                s.KotwicaX = Mathf.Round(kotwStartX + ciagX);
                s.KotwicaY = Mathf.Round(kotwStartY + ciagY);
            }
            palecX = tx; palecY = ty;
        }
    }

    // obrys pudelka s; (ox, oy) = gdzie na ekranie jest lewy gorny rog komorki, z = powiekszenie
    static void Obrys(IsoSprajt s, float ox, float oy, float z)
    {
        IsoWorld w = Swiat();
        w.Zoom = z;
        float S = m.Obrazy[obr].Skala;
        w.CameraX = ox + s.KotwicaX * z * S;
        w.CameraY = oy + s.KotwicaY * z * S;
        Vector2[] r = new Vector2[8];
        for (int i = 0; i < 8; i++)
            r[i] = w.ToScreen(s.DX + ((i & 1) != 0 ? s.SX : 0), s.DY + ((i & 2) != 0 ? s.SY : 0), s.Z + ((i & 4) != 0 ? s.SZ : 0));
        // kafelek (x, y) na wysokosci 0 - odniesienie do ustawienia rzutu
        Vector2 k0 = w.ToScreen(0, 0, 0), k1 = w.ToScreen(1, 0, 0), k2 = w.ToScreen(1, 1, 0), k3 = w.ToScreen(0, 1, 0);
        Gfx.Alpha(0.25f);
        Gfx.Quad(k0.x, k0.y, k1.x, k1.y, k2.x, k2.y, k3.x, k3.y, Color.Cyan);
        Gfx.Alpha(1);
        Gfx.Line(k0.x, k0.y, k1.x, k1.y, Color.Cyan); Gfx.Line(k1.x, k1.y, k2.x, k2.y, Color.Cyan);
        Gfx.Line(k2.x, k2.y, k3.x, k3.y, Color.Cyan); Gfx.Line(k3.x, k3.y, k0.x, k0.y, Color.Cyan);
        // tylny dolny rog (najwyzej na ekranie sposrod dolnych) - jego krawedzie sa schowane, rysujemy je przerywane;
        // przy kazdym kacie rzutu to moze byc inny rog
        int tyl = 0;
        for (int i = 1; i < 4; i++) if (r[i].y < r[tyl].y) tyl = i;
        int[] e = { 0, 1, 0, 2, 0, 4, 1, 3, 1, 5, 2, 3, 2, 6, 3, 7, 4, 5, 4, 6, 5, 7, 6, 7 };
        for (int i = 0; i < e.Length; i += 2)
        {
            Vector2 p = r[e[i]], q = r[e[i + 1]];
            if (e[i] == tyl || e[i + 1] == tyl) Przerywana(p, q, Color.Orange, 2);
            else Gfx.Line(p.x, p.y, q.x, q.y, Color.Yellow, 3);
        }
        Gfx.Line(k0.x - 12, k0.y, k0.x + 12, k0.y, Color.Red, 2);
        Gfx.Line(k0.x, k0.y - 12, k0.x, k0.y + 12, Color.Red, 2);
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

    static void Komorka(float x, float y, float z)
    {
        IsoObraz o = m.Obrazy[obr];
        int kol = Kolumny(obr);
        Gfx.ImagePart(obrazki[obr], (kom % kol) * o.KomorkaSzer, (kom / kol) * o.KomorkaWys, o.KomorkaSzer, o.KomorkaWys, x, y, z * o.Skala);
    }

    static void Draw()
    {
        Gfx.Clear(Gfx.Rgb(40, 44, 52));
        if (m.Obrazy.Count == 0) { Gfx.Text(20, 20, komunikat, Color.Yellow, 28); return; }
        IsoObraz o = m.Obrazy[obr];
        IsoSprajt s = Dane(o, kom);
        // duzy widok komorki z obrysem; z podgladem zajmuje lewa polowe
        float obszar = podglad ? 400 : 800;
        // skala = px ekranu na px gry; komorka w grze jest Skala razy wieksza od obrazka
        float cs = o.KomorkaSzer * o.Skala, ch = o.KomorkaWys * o.Skala;
        skala = Mathf.Min(560f / ch, (obszar - 40) / cs);
        float vx = 440 + (obszar - cs * skala) / 2, vy = 110 + (580 - ch * skala) / 2;
        Gfx.Rect(vx, vy, cs * skala, ch * skala, Gfx.Rgb(70, 76, 88));
        Gfx.RectLine(vx, vy, cs * skala, ch * skala, Color.Gray);
        Komorka(vx, vy, skala);
        Obrys(s, vx, vy, skala);

        if (podglad)
        {
            // 3x3 tych samych sprajtow od najdalszego (najwyzej na ekranie): tak samo ustawi je sortowanie
            IsoWorld w = Swiat();
            w.CameraX = 1060; w.CameraY = 430;
            Gfx.Rect(850, 110, 420, 580, Gfx.Rgb(30, 30, 36));
            List<Vector2> pola = new List<Vector2>();
            for (int x = 0; x < 3; x++) for (int y = 0; y < 3; y++) pola.Add(new Vector2(x, y));
            pola.Sort((p, q) => (int)Mathf.Sign(w.ToScreen(p.x + 0.5f, p.y + 0.5f, 0).y - w.ToScreen(q.x + 0.5f, q.y + 0.5f, 0).y));
            foreach (Vector2 p in pola)
            {
                Vector2 e = w.ToScreen(p.x, p.y, 0);
                Komorka(e.x - s.KotwicaX * o.Skala, e.y - s.KotwicaY * o.Skala, 1);
            }
            Gfx.Text(860, 116, "podglad 3x3 (A zamyka)", Color.LightGray, 20);
        }

        // lewy panel
        Gfx.Text(20, 12, "IsoObrys  -  " + folder, Color.White, 26);
        int kol = Kolumny(obr);
        string gdzie = Komorek(obr) > 1 ? "  komorka " + kom + " / " + (Komorek(obr) - 1) + " (kol. " + (kom % kol) + ", rzad " + (kom / kol) + ")" : "  (pojedynczy obrazek)";
        Gfx.Text(20, 46, "obrazek " + (obr + 1) + "/" + m.Obrazy.Count + ": " + o.Plik, Color.Yellow, 22);
        Gfx.Text(20, 74, gdzie, Color.Yellow, 20);
        for (int i = 0; i < NAZWY.Length; i++)
        {
            float y = 120 + i * WIERSZ;
            if (i == 8 || i == 10) Gfx.Line(20, y - 2, 410, y - 2, Color.DarkGray);
            if (i == pole) Gfx.Rect(14, y - 1, 400, WIERSZ - 2, Gfx.Rgb(60, 90, 140));
            Gfx.Text(24, y + 2, NAZWY[i], i >= 8 ? Color.LightGray : Color.White, 20);
            Gfx.Text(300, y + 2, Tekst(Wartosc(o, s, i)), Color.Yellow, 20);
        }
        float yy = 120 + NAZWY.Length * WIERSZ + 8;
        Gfx.Text(20, yy, "L R sprajt, ZL+L R obrazek, gora/dol pole", Color.LightGray, 17);
        Gfx.Text(20, yy + 22, "lewo/prawo zmiana (ZL x10), palec = kotwica", Color.LightGray, 17);
        Gfx.Text(20, yy + 44, "B kopiuj, Y wklej, ZR+Y do konca rzedu", Color.LightGray, 17);
        Gfx.Text(20, yy + 66, "A podglad 3x3, X zapisz iso.json", Color.LightGray, 17);
        Gfx.Text(20, yy + 88, "zolty = pudelko, niebieski = kafelek, krzyz = kotwica", Color.LightGray, 17);
        if (Time.Millis() < komunikatDo) Gfx.Text(440, 692, komunikat, Color.Green, 22);
    }
}
