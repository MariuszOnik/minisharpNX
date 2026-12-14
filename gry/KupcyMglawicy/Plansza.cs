// Plansza.cs - rysowanie planszy w rzucie izometrycznym.
// Plansza w pamięci to tylko lista układów z pozycją (Gx, Gy) na siatce i lista szlaków.
// Rzut izometryczny to jedna para wzorów (Ekran): siatka obrócona o 45° i spłaszczona o połowę.

static class Plansza
{
    public const float KafelW = 152, KafelH = 76;       // romb jednego pola siatki na ekranie
    public static float SrodekX = 440, SrodekY = 384;   // gdzie na ekranie leży pole (5, 5)

    // siatka -> ekran (serce rzutu izometrycznego)
    public static float EkranX(float gx, float gy) { return SrodekX + (gx - gy) * KafelW / 2; }
    public static float EkranY(float gx, float gy) { return SrodekY + (gx + gy - 10) * KafelH / 2; }
    public static float X(Uklad u) { return EkranX(u.Def.Gx, u.Def.Gy); }
    public static float Y(Uklad u) { return EkranY(u.Def.Gx, u.Def.Gy); }

    // romb (pole siatki) o środku w (x, y) i rozmiarze s pól
    public static void Romb(float x, float y, float s, int kolor)
    {
        float w = KafelW / 2 * s, h = KafelH / 2 * s;
        Gfx.Quad(x, y - h, x + w, y, x, y + h, x - w, y, kolor);
    }
    public static void RombLinia(float x, float y, float s, int kolor, float grub)
    {
        float w = KafelW / 2 * s, h = KafelH / 2 * s;
        Gfx.Line(x, y - h, x + w, y, kolor, grub);
        Gfx.Line(x + w, y, x, y + h, kolor, grub);
        Gfx.Line(x, y + h, x - w, y, kolor, grub);
        Gfx.Line(x - w, y, x, y - h, kolor, grub);
    }

    public static void Tlo()
    {
        if (!Obrazy.WPole("tlo", 0, 0, Gfx.Width(), Gfx.Height()))
        {
            Gfx.Clear(0x0B1024);
            Random.Seed(7);                                    // gwiazdy zawsze w tych samych miejscach
            for (int i = 0; i < 150; i++) Gfx.Pixel(Random.Range(0, 1280), Random.Range(0, 720), 0x8090C0);
            Random.Seed(Time.Millis());
        }
    }

    // "stół": holograficzna siatka 11 x 11 pól
    static void Siatka()
    {
        Gfx.Alpha(0.10f);
        for (int i = 0; i <= 11; i++)
        {
            float g = i - 0.5f;
            Gfx.Line(EkranX(g, -0.5f), EkranY(g, -0.5f), EkranX(g, 10.5f), EkranY(g, 10.5f), 0x7FD4FF, 1);
            Gfx.Line(EkranX(-0.5f, g), EkranY(-0.5f, g), EkranX(10.5f, g), EkranY(10.5f, g), 0x7FD4FF, 1);
        }
        Gfx.Alpha(1);
    }

    // szlak: przerywana linia "płynąca" od A do B; kolor = ryzyko
    static void Szlak(Szlak s, bool podswietl)
    {
        float ax = X(s.A), ay = Y(s.A), bx = X(s.B), by = Y(s.B);
        int kolor = s.Ryzyko == 0 ? 0x5FD3FF : (s.Ryzyko == 1 ? 0xFFB347 : 0xFF5A5A);
        if (s.Zamkniety) kolor = 0x505868;
        float dl = Mathf.Sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
        float krok = 18, przes = s.Zamkniety ? 0 : (Time.Millis() / 60) % krok;
        Gfx.Alpha(podswietl ? 1.0f : 0.6f);
        for (float d = przes; d < dl; d += krok)
        {
            float t0 = d / dl, t1 = Mathf.Min(1, (d + krok * 0.55f) / dl);
            Gfx.Line(ax + (bx - ax) * t0, ay + (by - ay) * t0, ax + (bx - ax) * t1, ay + (by - ay) * t1, kolor, podswietl ? 4 : 3);
        }
        Gfx.Alpha(1);
        if (s.Ryzyko > 0 && !s.Zamkniety)               // czaszki = poziom ryzyka, na środku szlaku
        {
            float mx = (ax + bx) / 2, my = (ay + by) / 2;
            Gfx.Circle(mx, my, 11, 0x1A1A24);
            Gfx.Text(s.Ryzyko == 1 ? "!" : "!!", mx - (s.Ryzyko == 1 ? 3 : 6), my - 10, kolor, 18);
        }
        if (s.Zamkniety)                                // burza: szary zygzak zamiast napisu (napis nie mieścił się między planetami)
        {
            float nx = -(by - ay) / dl, ny = (bx - ax) / dl;  // wektor prostopadły do szlaku
            float px = ax, py = ay;
            for (float d = 14; d < dl; d += 14)
            {
                float t = d / dl, o = ((int)(d / 14) % 2 == 0 ? 6 : -6);
                float qx = ax + (bx - ax) * t + nx * o, qy = ay + (by - ay) * t + ny * o;
                Gfx.Line(px, py, qx, qy, 0x8A93B0, 2);
                px = qx; py = qy;
            }
        }
    }

    // cała plansza; osiagalne = układy, do których można lecieć (podświetlone), może być null
    public static void Rysuj(List<Uklad> osiagalne)
    {
        Siatka();
        foreach (Szlak s in Gra.Szlaki)
        {
            bool p = osiagalne != null && (osiagalne.Contains(s.A) || osiagalne.Contains(s.B));
            Szlak(s, p);
        }
        foreach (Uklad u in Gra.Uklady) Pole(u, osiagalne);
        Statki();
        foreach (Uklad u in Gra.Uklady)                 // fabryki na wierzchu: statki nie mogą ich zasłonić
            if (u.Def.Fabryka != null && Gra.Fabryki) Fabryka(u, X(u) - KafelW / 2 - 4, Y(u) + 4);
    }

    static void Pole(Uklad u, List<Uklad> osiagalne)
    {
        float x = X(u), y = Y(u);
        bool cel = osiagalne != null && osiagalne.Contains(u);
        bool fokus = Ui.MaFokus("uklad_" + u.Id);
        // podstawa: kolorowy romb
        Gfx.Alpha(0.35f);
        Romb(x, y, 1.0f, u.Def.Kolor);
        Gfx.Alpha(1);
        RombLinia(x, y, 1.0f, cel ? 0xFFE27A : u.Def.Kolor, cel ? 3 : 2);
        if (fokus) RombLinia(x, y, 1.15f + 0.05f * Mathf.Sin(Time.Millis() / 150.0f), 0xFFFFFF, 3);
        // planeta unosi się nad polem (lekkie bujanie)
        float unos = 46 + 4 * Mathf.Sin(Time.Millis() / 700.0f + u.Indeks);
        Gfx.Alpha(0.35f);
        Romb(x, y, 0.45f, 0x000000);                         // cień
        Gfx.Alpha(1);
        if (!Obrazy.Srodek("planeta_" + u.Id, x, y - unos, 0.85f)) Gfx.Circle(x, y - unos, 42, u.Def.Kolor);
        // nazwa i ochrona
        Tekst.Srodek(u.Nazwa, x, y - unos - 76 - R.Duzy, 0xFFFFFF, R.Duzy - 2);
        string znaczki = (u.Def.Ochrona > 0 ? "ochrona " + u.Def.Ochrona : "bez policji") + (u.Def.Stocznia ? " · stocznia" : "");
        Tekst.Srodek(znaczki, x, y - unos - 55 - R.Maly, 0xB8C4E0, R.Maly - 1);
        // ceny: małe żetony pod polem
        float krok = 37 + R.Maly;                            // szerokość żetonu rośnie z literami
        float w = u.Rynki.Count * krok;
        float px = x - w / 2 + krok / 2, py = y + KafelH / 2 + 16;
        Gfx.Alpha(0.75f);
        Gfx.Rect(x - w / 2 - 4, py - 15, w + 8, 30, 0x0A0E1C);
        Gfx.Alpha(1);
        foreach (Rynek r in u.Rynki)
        {
            Obrazy.Towar(r.Towar.Id, px - 12, py, 24);
            int kol = r.Zmiana > 0 ? 0x7CFF8A : (r.Zmiana < 0 ? 0xFF8A7C : 0xFFFFFF);
            Gfx.Text("" + r.Cena, px + 2, py - (R.Maly + 2) / 2 - 1, kol, R.Maly + 2);
            px += krok;
        }
    }

    // znacznik fabryki w lewym rogu pola: izometryczny klocek w kolorze właściciela (szary kontur = wolne miejsce)
    // i liczba sztuk w magazynie
    static void Fabryka(Uklad u, float x, float y)
    {
        float a = 13, h = 14;
        int kol = u.Wlasciciel != null ? u.Wlasciciel.Kolor : 0x6A7494;
        Gfx.Quad(x - a, y - a / 2 - h, x, y - a - h, x + a, y - a / 2 - h, x, y - h, Gfx.Lerp(kol, 0xFFFFFF, 0.3f));   // dach
        Gfx.Quad(x - a, y - a / 2 - h, x, y - h, x, y, x - a, y - a / 2, kol);                                   // lewa ściana
        Gfx.Quad(x, y - h, x + a, y - a / 2 - h, x + a, y - a / 2, x, y, Gfx.Lerp(kol, 0x000000, 0.35f));      // prawa ściana
        Gfx.Rect(x + 4, y - a - h - 8, 4, 8, Gfx.Lerp(kol, 0x000000, 0.2f));                                      // komin
        if (u.Wlasciciel != null)
            Tekst.Cien("" + u.Magazyn, x + a + 4, y - h - 10, u.Magazyn >= Gra.MagazynMax() ? 0xFF8A7C : 0xFFFFFF, R.Maly);
        else Obrazy.Towar(u.Def.Fabryka.Towar, x + a + 12, y - h, 18);
    }

    // ---------- statki graczy ----------
    // kierunek obrazka statku: Kenney space-kit ma 4 rzuty ukośne (NE = w prawo do góry ekranu itd.)
    public static string Kierunek(float dx, float dy)
    {
        if (dx >= 0) return dy < 0 ? "NE" : "SE";
        return dy < 0 ? "NW" : "SW";
    }

    // pozycje i kierunki statków (Program ustawia lot)
    public static Gracz LotGracz;
    public static Uklad LotZ, LotDo;
    public static float LotT;

    static void Statki()
    {
        // stojące statki: rozstawione wokół pola, żeby się nie zasłaniały
        List<Gracz> kolej = new List<Gracz>(Gra.Gracze);
        kolej.Sort((a, b) => (int)(PozY(a) - PozY(b)));       // dalsze (wyżej) najpierw
        foreach (Gracz g in kolej) Statek(g);
    }

    static float OffX(Gracz g) { float[] o = { -38, 38, -20, 20 }; return o[g.Statek]; }
    static float OffY(Gracz g) { float[] o = { 6, 6, 22, 22 }; return o[g.Statek]; }

    static float PozX(Gracz g)
    {
        if (g == LotGracz) return X(LotZ) + (X(LotDo) - X(LotZ)) * LotT;
        return X(g.Gdzie) + OffX(g);
    }
    static float PozY(Gracz g)
    {
        if (g == LotGracz) return Y(LotZ) + (Y(LotDo) - Y(LotZ)) * LotT - 30 * Mathf.Sin(LotT * Mathf.PI);
        return Y(g.Gdzie) + OffY(g);
    }

    static Dictionary<Gracz, string> zwrot = new Dictionary<Gracz, string>();

    static void Statek(Gracz g)
    {
        float x = PozX(g), y = PozY(g);
        if (!zwrot.ContainsKey(g)) zwrot[g] = "SW";
        if (g == LotGracz) zwrot[g] = Kierunek(X(LotDo) - X(LotZ), Y(LotDo) - Y(LotZ));
        bool akt = Gra.Kolejnosc.Count > 0 && g == Gra.Aktywny;
        // podstawka w kolorze gracza (jak pionek)
        Gfx.Alpha(0.85f);
        Gfx.Circle(x, y, akt ? 15 + 2 * Mathf.Sin(Time.Millis() / 120.0f) : 13, g.Kolor);
        Gfx.Alpha(1);
        Gfx.Circle(x, y, 9, 0x10141F);
        if (!Obrazy.Srodek("statek" + g.Statek + "_" + zwrot[g], x, y - 14, 0.5f))
            Gfx.Triangle(x - 12, y, x + 12, y, x, y - 26, g.Kolor);
    }
}
