// Strony.cs - skład: lista bloków -> strony gotowe do narysowania.
// Rozdział dzielimy na STRONY jak w książce, zamiast przewijać jeden długi ekran: na padzie L / R
// przewraca się wygodniej niż trzyma strzałkę, a silnik nie musi umieć przycinać rysunków do okna.
// Skład liczymy raz (po otwarciu rozdziału albo zmianie wielkości liter), a Draw tylko odtwarza listę Rys.
using System.IO;

class Rys
{
    public int Typ;                 // 0 tekst, 1 prostokąt, 2 obraz, 3 ramka
    public float X, Y, W, H;
    public string S;
    public int Kolor;
    public float R;                 // rozmiar liter
    public bool Grube;              // pogrubienie (tekst rysowany dwa razy z przesunięciem o piksel)
    public int Obraz;
    public float Skala;
}

static class Strony
{
    public const float L = 50, Szer = 1180, Gora = 30, Dol = 642;
    public static List<List<Rys>> Lista = new List<List<Rys>>();
    public static List<int> PierwszyBlok = new List<int>();     // który blok zaczyna stronę (do zmiany rozmiaru liter)

    static float y, r;
    static int blokNr;
    static Dictionary<string, int> obrazy = new Dictionary<string, int>();

    // kolory stylów: zwykły, pogrubiony, kursywa, kod, odnośnik
    static int[] kolory = { 0xE0E6F6, 0xFFFFFF, 0xB8D4FF, 0xFFC98A, 0x7CC8FF };

    public static void Zloz(List<Blok> bloki, string folder, float rozmiar)
    {
        Lista = new List<List<Rys>>();
        PierwszyBlok = new List<int>();
        r = rozmiar;
        blokNr = 0;
        NowaStrona();
        for (blokNr = 0; blokNr < bloki.Count; blokNr++) Blok(bloki[blokNr], folder);
        if (Lista[Lista.Count - 1].Count == 0 && Lista.Count > 1) { Lista.RemoveAt(Lista.Count - 1); PierwszyBlok.RemoveAt(PierwszyBlok.Count - 1); }
    }

    static List<Rys> Biezaca() { return Lista[Lista.Count - 1]; }

    static void NowaStrona()
    {
        Lista.Add(new List<Rys>());
        PierwszyBlok.Add(blokNr);
        y = Gora;
    }

    // zmieści się h pikseli? jeśli nie - nowa strona (pusta strona przyjmie wszystko)
    static void Miejsce(float h)
    {
        if (y + h > Dol && Biezaca().Count > 0) NowaStrona();
    }

    static void Odstep(float h) { if (y > Gora) y += h; }

    static void Blok(Blok b, string folder)
    {
        float lh = r * 1.5f;
        if (b.Typ == "naglowek")
        {
            float rn = b.Poziom == 1 ? r * 1.6f : (b.Poziom == 2 ? r * 1.35f : r * 1.15f);
            int kol = b.Poziom == 3 ? 0x9FD0FF : 0xFFE27A;
            Odstep(r * 0.9f);
            List<List<Rys>> linie = Uloz(Markdown.Kawalki(b.Tekst), L, Szer, rn, kol, true);
            Miejsce(linie.Count * rn * 1.35f + lh * 2);          // nagłówek nie zostaje sam na dole strony
            Wstaw(linie, rn * 1.35f, rn);
            if (b.Poziom < 3) { Dodaj(new Rys { Typ = 1, X = L, Y = y + 2, W = Szer, H = 2, Kolor = 0x3A4A78 }); y += 8; }
            y += r * 0.4f;
            return;
        }
        if (b.Typ == "akapit")
        {
            Wstaw(Uloz(Markdown.Kawalki(b.Tekst), L, Szer, r, kolory[0], false), lh, r);
            y += r * 0.7f;
            return;
        }
        if (b.Typ == "punkt")
        {
            float mx = L + 8 + b.Poziom * 34;
            float tx = mx + Mathf.Max(28, Gfx.TextWidth(b.Znacznik, r) + 10);
            List<List<Rys>> linie = Uloz(Markdown.Kawalki(b.Tekst), tx, L + Szer - tx, r, kolory[0], false);
            Miejsce(lh);
            Dodaj(new Rys { Typ = 0, X = mx, Y = y + (lh - r) / 2, S = b.Znacznik, Kolor = 0xFFE27A, R = r });
            Wstaw(linie, lh, r);
            y += r * 0.3f;
            return;
        }
        if (b.Typ == "cytat")
        {
            List<List<Rys>> linie = Uloz(Markdown.Kawalki(b.Tekst), L + 26, Szer - 26, r, kolory[2], false);
            foreach (List<Rys> l in linie)
            {
                Miejsce(lh);
                Dodaj(new Rys { Typ = 1, X = L + 4, Y = y, W = 5, H = lh, Kolor = 0x6B7AA0 });
                WstawLinie(l, y + (lh - r) / 2);
                y += lh;
            }
            y += r * 0.7f;
            return;
        }
        if (b.Typ == "kod") { Kod(b); return; }
        if (b.Typ == "tabela") { Tabela(b); return; }
        if (b.Typ == "obraz") { Obraz(b, folder); return; }
        if (b.Typ == "linia")
        {
            Miejsce(r);
            Dodaj(new Rys { Typ = 1, X = L + Szer / 4, Y = y + r / 2, W = Szer / 2, H = 2, Kolor = 0x3A4A78 });
            y += r * 1.2f;
        }
    }

    static void Dodaj(Rys x) { Biezaca().Add(x); }

    // wstawia linie tekstu jedna pod drugą (każda może przejść na nową stronę)
    static void Wstaw(List<List<Rys>> linie, float lh, float rozmiar)
    {
        foreach (List<Rys> l in linie)
        {
            Miejsce(lh);
            WstawLinie(l, y + (lh - rozmiar) / 2);
            y += lh;
        }
    }

    static void WstawLinie(List<Rys> l, float ly)
    {
        foreach (Rys x in l) { x.Y += ly; Dodaj(x); }
    }

    // zawijanie słów: kawałki o różnych stylach -> linie (Y względem początku linii)
    public static List<List<Rys>> Uloz(List<Kawalek> kawalki, float x, float szer, float rozmiar, int kolorZwykly, bool wszystkoGrube)
    {
        List<List<Rys>> linie = new List<List<Rys>>();
        List<Rys> biez = new List<Rys>();
        float sp = Gfx.TextWidth("a a", rozmiar) - Gfx.TextWidth("aa", rozmiar);
        float cx = 0;
        bool spacja = false;
        foreach (Kawalek k in kawalki)
        {
            // kod w tekście to jedna całość (jeden prostokąt), chyba że nie zmieści się w linii
            string[] slowa = k.Styl == 3 && Gfx.TextWidth(k.Tekst, rozmiar) <= szer ? new string[] { k.Tekst } : k.Tekst.Split(' ');
            int kolor = k.Styl == 0 ? kolorZwykly : kolory[k.Styl];
            for (int j = 0; j < slowa.Length; j++)
            {
                if (j > 0) spacja = true;
                string s = slowa[j];
                if (s == "") continue;
                float w = Gfx.TextWidth(s, rozmiar);
                float dx = spacja && cx > 0 ? sp : 0;
                if (cx + dx + w > szer && cx > 0) { linie.Add(biez); biez = new List<Rys>(); cx = 0; dx = 0; }
                if (k.Styl == 3) biez.Add(new Rys { Typ = 1, X = x + cx + dx - 3, Y = -2, W = w + 6, H = rozmiar + 5, Kolor = 0x2A3352 });
                biez.Add(new Rys { Typ = 0, X = x + cx + dx, Y = 0, S = s, Kolor = kolor, R = rozmiar, Grube = wszystkoGrube || k.Styl == 1 });
                cx += dx + w;
                spacja = false;
            }
        }
        if (biez.Count > 0 || linie.Count == 0) linie.Add(biez);
        return linie;
    }

    // blok kodu: ciemne tło linia po linii (blok może przejść na następną stronę), bez zawijania słów -
    // za długą linię tniemy po znakach, bo w kodzie liczy się każdy znak
    static void Kod(Blok b)
    {
        float rk = r * 0.85f, lh = rk * 1.4f;
        Odstep(r * 0.2f);
        Miejsce(lh * Mathf.Min(3, b.Linie.Count) + 16);         // nie zaczynaj kodu jedną linią na dole strony
        Dodaj(new Rys { Typ = 1, X = L, Y = y, W = Szer, H = 8, Kolor = 0x0B1020 });
        y += 8;
        foreach (string linia in b.Linie)
        {
            string reszta = linia;
            bool pierwsza = true;
            while (pierwsza || reszta != "")
            {
                string kawalek = reszta;
                while (kawalek.Length > 1 && Gfx.TextWidth(kawalek, rk) > Szer - 28) kawalek = kawalek.Substring(0, kawalek.Length - 1);
                reszta = reszta.Substring(kawalek.Length);
                Miejsce(lh);
                Dodaj(new Rys { Typ = 1, X = L, Y = y, W = Szer, H = lh + 1, Kolor = 0x0B1020 });
                float tx = L + 14 + (pierwsza ? 0 : 28);
                int kom = kawalek.IndexOf("//");                     // komentarz na szaro, w kolumnie liczonej po znakach
                if (kom >= 0)
                {
                    string kod = kawalek.Substring(0, kom);
                    Dodaj(new Rys { Typ = 0, X = tx, Y = y + (lh - rk) / 2, S = kod, Kolor = 0xC8F0C0, R = rk });
                    Dodaj(new Rys { Typ = 0, X = tx + kom * Gfx.TextWidth("0000000000", rk) / 10, Y = y + (lh - rk) / 2, S = kawalek.Substring(kom), Kolor = 0x7A86A8, R = rk });
                }
                else Dodaj(new Rys { Typ = 0, X = tx, Y = y + (lh - rk) / 2, S = kawalek, Kolor = 0xC8F0C0, R = rk });
                y += lh;
                pierwsza = false;
            }
        }
        Dodaj(new Rys { Typ = 1, X = L, Y = y, W = Szer, H = 8, Kolor = 0x0B1020 });
        y += 8 + r * 0.7f;
    }

    // tabela: szerokości kolumn według najdłuższego tekstu; za szeroka - kolumny ściskamy proporcjonalnie
    static void Tabela(Blok b)
    {
        float rt = r * 0.9f, lh = rt * 1.45f;
        int n = 0;
        foreach (List<string> w in b.Wiersze) if (w.Count > n) n = w.Count;
        float[] szer = new float[n];
        float suma = 0;
        for (int c = 0; c < n; c++)
        {
            float m = 40;
            foreach (List<string> w in b.Wiersze)
                if (c < w.Count) m = Mathf.Max(m, Gfx.TextWidth(Markdown.Czysty(w[c]), rt) + 28 + 6 * Kody(w[c]));
            szer[c] = m;
            suma += m;
        }
        if (suma > Szer) for (int c = 0; c < n; c++) szer[c] = szer[c] * Szer / suma;
        bool pustyNaglowek = true;
        foreach (string c in b.Wiersze[0]) if (c != "") pustyNaglowek = false;
        Odstep(r * 0.2f);
        for (int i = pustyNaglowek ? 1 : 0; i < b.Wiersze.Count; i++)
        {
            List<string> w = b.Wiersze[i];
            bool naglowek = i == 0;
            List<List<List<Rys>>> komorki = new List<List<List<Rys>>>();
            int wys = 1;
            float cx = L;
            for (int c = 0; c < n; c++)
            {
                string t = c < w.Count ? w[c] : "";
                List<List<Rys>> linie = Uloz(Markdown.Kawalki(t), cx + 12, szer[c] - 24, rt, naglowek ? 0xFFE27A : kolory[0], naglowek);
                komorki.Add(linie);
                if (linie.Count > wys) wys = linie.Count;
                cx += szer[c];
            }
            float h = wys * lh + 10;
            Miejsce(h);
            cx = L;
            for (int c = 0; c < n; c++)
            {
                Dodaj(new Rys { Typ = 1, X = cx, Y = y, W = szer[c], H = h, Kolor = naglowek ? 0x2A3352 : (i % 2 == 0 ? 0x161D36 : 0x1B2340) });
                Dodaj(new Rys { Typ = 3, X = cx, Y = y, W = szer[c], H = h, Kolor = 0x3A4A78 });
                float ly = y + 5;
                foreach (List<Rys> l in komorki[c]) { WstawLinie(l, ly + (lh - rt) / 2); ly += lh; }
                cx += szer[c];
            }
            y += h;
        }
        y += r * 0.8f;
    }

    static int Kody(string t)               // ile kawałków `kodu` - każdy ma ramkę szerszą o 6 px
    {
        int n = 0;
        foreach (Kawalek k in Markdown.Kawalki(t)) if (k.Styl == 3) n++;
        return n;
    }

    static void Obraz(Blok b, string folder)
    {
        string plik = folder + "/" + b.Znacznik;
        int id = 0;
        if (obrazy.ContainsKey(plik)) id = obrazy[plik];
        else if (File.Exists(plik)) { id = Gfx.LoadImage(plik); obrazy[plik] = id; }
        Odstep(r * 0.3f);
        if (id <= 0)                        // brak pliku widać od razu, zamiast pustego miejsca
        {
            Miejsce(r * 3);
            Dodaj(new Rys { Typ = 1, X = L, Y = y, W = Szer, H = r * 2.4f, Kolor = 0x4A1C1C });
            Dodaj(new Rys { Typ = 0, X = L + 16, Y = y + r * 0.7f, S = "BRAK obrazka: " + b.Znacznik, Kolor = 0xFF9A8A, R = r });
            y += r * 3;
            return;
        }
        float w = Gfx.ImageWidth(id), h = Gfx.ImageHeight(id);
        float s = Mathf.Min(1.0f, Mathf.Min(Szer / w, (Dol - Gora) * 0.72f / h));
        float podpis = b.Tekst != "" ? r * 1.6f : 0;
        Miejsce(h * s + podpis + 6);
        float x = L + (Szer - w * s) / 2;
        Dodaj(new Rys { Typ = 2, X = x, Y = y, Obraz = id, Skala = s });
        Dodaj(new Rys { Typ = 3, X = x, Y = y, W = w * s, H = h * s, Kolor = 0x3A4A78 });
        y += h * s + 6;
        if (podpis > 0)
        {
            float rp = r * 0.85f;
            string t = Markdown.Czysty(b.Tekst);
            Dodaj(new Rys { Typ = 0, X = L + (Szer - Gfx.TextWidth(t, rp)) / 2, Y = y + 4, S = t, Kolor = 0x9AA4C0, R = rp });
            y += podpis;
        }
        y += r * 0.5f;
    }

    public static void Rysuj(int strona)
    {
        if (strona < 0 || strona >= Lista.Count) return;
        foreach (Rys x in Lista[strona])
        {
            if (x.Typ == 0)
            {
                Gfx.Text(x.S, x.X, x.Y, x.Kolor, x.R);
                if (x.Grube) Gfx.Text(x.S, x.X + 1, x.Y, x.Kolor, x.R);
            }
            else if (x.Typ == 1) Gfx.Rect(x.X, x.Y, x.W, x.H, x.Kolor);
            else if (x.Typ == 2) Gfx.Image(x.Obraz, x.X, x.Y, x.Skala);
            else Gfx.RectLine(x.X, x.Y, x.W, x.H, x.Kolor, 1);
        }
    }

    // strona, na której jest blok nr (po zmianie rozmiaru liter wracamy w to samo miejsce tekstu)
    public static int StronaBloku(int nr)
    {
        int s = 0;
        for (int i = 0; i < PierwszyBlok.Count; i++) if (PierwszyBlok[i] <= nr) s = i;
        return s;
    }
}
