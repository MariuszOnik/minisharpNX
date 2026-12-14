// Ui.cs - przyciski, które działają tak samo z padem (krzyżak + A), dotykiem i myszą.
// Zasada "trybu natychmiastowego": co klatkę Update() od nowa ogłasza, jakie przyciski są na ekranie
// (Ui.Przycisk zwraca true, gdy go kliknięto), a Draw() je rysuje. Nie trzeba niczego tworzyć ani kasować.

// Rozmiary tekstu w jednym miejscu. Ekran Switcha (720p na 6-7 calach albo telewizor z kanapy)
// potrzebuje większych liter niż monitor - nic w grze nie powinno być mniejsze niż R.Maly.
// Gracz wybiera jeden z trzech poziomów w menu ("Litery"). Poziomów jest mało celowo: układ ekranu
// (wysokość wierszy panelu, szerokość kart) jest policzony na te rozmiary, a nie na dowolne.
static class R
{
    public static float Maly = 17, Tekst = 20, Przycisk = 20, Duzy = 24, Tytul = 32;
    public static int Poziom = 1;                                       // 0 mniejsze (PC), 1 normalne, 2 większe
    static string[] nazwy = { "mniejsze", "normalne", "większe" };

    public static string Nazwa() { return nazwy[Poziom]; }

    public static void Ustaw(int poziom)
    {
        Poziom = poziom < 0 ? 0 : (poziom > 2 ? 2 : poziom);
        float d = (Poziom - 1) * 2;                                     // co poziom: o 2 px
        Maly = 17 + d; Tekst = 20 + d; Przycisk = 20 + d; Duzy = 24 + d; Tytul = 32 + d;
    }
}

class Przycisk
{
    public string Id;
    public float X, Y, W, H;
    public string Napis;
    public bool Aktywny;
    public int Kolor;
    public int Warstwa;         // 0 plansza i panel, 1 nakładka (giełda, stocznia), 2 okno komunikatu
    public bool Niewidoczny;    // np. planeta na planszy: rysuje ją Plansza, Ui tylko obsługuje klik i fokus
    public string Ikona;        // klucz obrazka (Obrazy) albo null
}

static class Ui
{
    public static List<Przycisk> Lista = new List<Przycisk>();
    static List<Przycisk> poprzednie = new List<Przycisk>();
    public static string Fokus = "";
    public static int Warstwa = 0;
    static int myszX = -1, myszY = -1;

    // początek klatki: nawigacja krzyżakiem po przyciskach z poprzedniej klatki
    public static void Poczatek()
    {
        poprzednie = Lista;
        Lista = new List<Przycisk>();
        Warstwa = 0;
        Przycisk f = Znajdz(Fokus);
        if (f == null || !f.Aktywny) f = Pierwszy();
        if (f != null)
        {
            if (Input.Pressed(Btn.Up)) f = Najblizszy(f, 0, -1);
            if (Input.Pressed(Btn.Down)) f = Najblizszy(f, 0, 1);
            if (Input.Pressed(Btn.Left)) f = Najblizszy(f, -1, 0);
            if (Input.Pressed(Btn.Right)) f = Najblizszy(f, 1, 0);
            Fokus = f.Id;
        }
        // mysz: przycisk pod kursorem dostaje fokus (tylko gdy mysz się ruszyła - inaczej "kradłaby" pad)
        if (Input.HasMouse())
        {
            int mx = Input.MouseX(), my = Input.MouseY();
            if (mx != myszX || my != myszY)
            {
                foreach (Przycisk p in poprzednie)
                    if (p.Aktywny && Wewnatrz(p, mx, my)) Fokus = p.Id;
                myszX = mx; myszY = my;
            }
        }
    }

    static Przycisk Znajdz(string id)
    {
        foreach (Przycisk p in poprzednie) if (p.Id == id) return p;
        return null;
    }
    static Przycisk Pierwszy()
    {
        // najwyższa warstwa wygrywa (okno komunikatu przykrywa resztę)
        Przycisk best = null;
        foreach (Przycisk p in poprzednie)
            if (p.Aktywny && (best == null || p.Warstwa > best.Warstwa)) best = p;
        return best;
    }
    // najbliższy aktywny przycisk w kierunku (dx, dy); odchylenie w bok liczy się podwójnie
    static Przycisk Najblizszy(Przycisk z, int dx, int dy)
    {
        float cx = z.X + z.W / 2, cy = z.Y + z.H / 2;
        Przycisk best = z; float bestD = 1e9f;
        foreach (Przycisk p in poprzednie)
        {
            if (p == z || !p.Aktywny) continue;
            float px = p.X + p.W / 2 - cx, py = p.Y + p.H / 2 - cy;
            float wprzod = px * dx + py * dy;
            float bok = Mathf.Abs(px * dy) + Mathf.Abs(py * dx);
            if (wprzod <= 4) continue;
            float d = wprzod + bok * 2;
            if (d < bestD) { bestD = d; best = p; }
        }
        return best;
    }
    static bool Wewnatrz(Przycisk p, int x, int y)
    {
        return x >= p.X && x < p.X + p.W && y >= p.Y && y < p.Y + p.H;
    }

    // ogłasza przycisk; true = kliknięty w tej klatce
    public static bool Klik(string id, float x, float y, float w, float h, string napis, bool aktywny = true, int kolor = 0x34415E)
    {
        Przycisk p = new Przycisk { Id = id, X = x, Y = y, W = w, H = h, Napis = napis, Aktywny = aktywny, Kolor = kolor, Warstwa = Warstwa };
        Lista.Add(p);
        if (!aktywny) return false;
        if (Fokus == id && Input.Pressed(Btn.A)) return true;
        if (Input.Touched() && Wewnatrz(p, Input.TouchX(), Input.TouchY())) { Fokus = id; return true; }
        return false;
    }

    // obszar bez rysowania (planeta na planszy)
    public static bool Obszar(string id, float x, float y, float w, float h, bool aktywny = true)
    {
        bool k = Klik(id, x, y, w, h, "", aktywny);
        Lista[Lista.Count - 1].Niewidoczny = true;
        return k;
    }

    public static bool Wstecz() { return Input.Pressed(Btn.B); }

    public static void Rysuj(int warstwa)
    {
        foreach (Przycisk p in Lista)
        {
            if (p.Warstwa != warstwa || p.Niewidoczny) continue;
            bool f = p.Id == Fokus && p.Aktywny;
            Gfx.Alpha(p.Aktywny ? 1.0f : 0.45f);
            Gfx.Rect(p.X, p.Y, p.W, p.H, f ? Gfx.Lerp(p.Kolor, 0xFFFFFF, 0.25f) : p.Kolor);
            Gfx.RectLine(p.X, p.Y, p.W, p.H, f ? 0xFFE27A : 0x6B7AA0, f ? 3 : 1);
            float r = R.Przycisk;                                   // za długi napis: mniejsza czcionka, nie ucięty tekst
            while (r > 14 && Gfx.TextWidth(p.Napis, r) > p.W - 12) r -= 1;
            float tw = Gfx.TextWidth(p.Napis, r);
            Gfx.Text(p.Napis, p.X + (p.W - tw) / 2, p.Y + (p.H - r) / 2 - 1, p.Aktywny ? 0xFFFFFF : 0xA0A0A0, r);
            Gfx.Alpha(1);
        }
    }

    public static bool MaFokus(string id) { return Fokus == id; }
}

// pomocnicze funkcje tekstu
static class Tekst
{
    public static string BezKonca(string s, string koniec)
    {
        while (s.Length > 0 && koniec.Contains(s.Substring(s.Length - 1))) s = s.Substring(0, s.Length - 1);
        return s;
    }

    // dzieli tekst na linie nie szersze niż szer (zawijanie słów); \n wymusza nową linię
    public static List<string> Zawin(string t, float szer, float rozmiar)
    {
        List<string> wynik = new List<string>();
        foreach (string akapit in t.Split('\n'))
        {
            string linia = "";
            foreach (string slowo in akapit.Split(' '))
            {
                string proba = linia == "" ? slowo : linia + " " + slowo;
                if (Gfx.TextWidth(proba, rozmiar) > szer && linia != "")
                {
                    wynik.Add(linia);
                    linia = slowo;
                }
                else linia = proba;
            }
            wynik.Add(linia);
        }
        return wynik;
    }

    // tekst z cieniem - czytelny na kolorowym tle
    public static void Cien(string t, float x, float y, int kolor, float rozmiar)
    {
        Gfx.Text(t, x + 1, y + 1, 0x000000, rozmiar);
        Gfx.Text(t, x, y, kolor, rozmiar);
    }

    public static void Srodek(string t, float x, float y, int kolor, float rozmiar)
    {
        Cien(t, x - Gfx.TextWidth(t, rozmiar) / 2, y, kolor, rozmiar);
    }
}
