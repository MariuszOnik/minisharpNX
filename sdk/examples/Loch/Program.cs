// LOCH: roguelike z liter. Zejdz na 8. poziom lochu i wynies Amulet (").
// Krzyzak / galka / stukniecie obok @ = ruch (wejdz na potwora = atak), A = czekaj / zejdz po schodach (>),
// B = wypij miksture. @ ty, ! mikstura, $ zloto, ) bron, [ zbroja, > schody.
// Potwory: r szczur, k kobold, g goblin, o ork, T troll, D smok - im glebiej, tym grozniejsze.
using System;
using System.Collections.Generic;

class Potwor
{
    public int X, Y, Hp, MaxHp, Atak, Obrona, Xp, Kolor;
    public string Znak, Nazwa;
    public bool Obudzony;
}

class Rzecz
{
    public int X, Y, Rodzaj, Ile;       // Rodzaj: 0 mikstura, 1 zloto, 2 bron, 3 zbroja, 4 amulet
}

class Pokoj
{
    public int X, Y, W, H;
    public int SrodekX => X + W / 2;
    public int SrodekY => Y + H / 2;
}

class Program
{
    const int W = 60, H = 21;                  // loch w kratkach
    const int KW = 20, KH = 28, OX = 40, OY = 46;   // kratka na ekranie i lewy gorny rog lochu
    const int SCIANA = 0, PODLOGA = 1, SCHODY = 2;
    const int OSTATNI = 8;                     // tu lezy amulet

    static int[,] mapa;
    static bool[,] widac, znane;
    static List<Pokoj> pokoje = new List<Pokoj>();
    static List<Potwor> potwory = new List<Potwor>();
    static List<Rzecz> rzeczy = new List<Rzecz>();
    static List<string> wiadomosci = new List<string>();

    static int px, py, hp, maxHp, atak, obrona, poziom, xp, nastepnyXp, glebokosc, zloto, zabite, mikstury;
    static int stan;                           // 0 gra, 1 smierc, 2 wygrana
    static int trzymane, czerwien;             // klatki trzymania kierunku, blysk po ranie

    // potwory: znak, nazwa, hp, atak, obrona, xp
    static string[] znaki = { "r", "k", "g", "o", "T", "D" };
    static string[] nazwy = { "szczur", "kobold", "goblin", "ork", "troll", "smok" };
    static int[] zycia = { 4, 6, 9, 14, 24, 40 };
    static int[] ataki = { 2, 3, 4, 6, 8, 11 };
    static int[] obrony = { 0, 1, 1, 2, 3, 5 };
    static int[] punkty = { 2, 3, 5, 9, 16, 40 };

    static void Main()
    {
        App.ShowButtons(false);     // Stop i Konsola zaslanialy gorny pasek; Stop: + i - razem (Esc na PC)
        NowaGra();
    }

    static void NowaGra()
    {
        hp = maxHp = 20; atak = 4; obrona = 0; poziom = 1; xp = 0; nastepnyXp = 10;
        glebokosc = 1; zloto = 0; zabite = 0; mikstury = 1; stan = 0;
        wiadomosci.Clear();
        Pisz("Witaj w lochu! Zejdź na poziom " + OSTATNI + " i wynieś Amulet.");
        NowyPoziom();
    }

    static void Pisz(string s)
    {
        wiadomosci.Add(s);
        if (wiadomosci.Count > 3) wiadomosci.RemoveAt(0);
    }

    // ---------- loch: pokoje polaczone korytarzami ----------
    static void NowyPoziom()
    {
        mapa = new int[W, H];
        widac = new bool[W, H];
        znane = new bool[W, H];
        pokoje.Clear(); potwory.Clear(); rzeczy.Clear();
        for (int proba = 0; proba < 80 && pokoje.Count < 9; proba++)
        {
            Pokoj p = new Pokoj();
            p.W = 5 + Random.Next(9); p.H = 3 + Random.Next(4);
            p.X = 1 + Random.Next(W - p.W - 2); p.Y = 1 + Random.Next(H - p.H - 2);
            bool wolne = true;
            foreach (Pokoj q in pokoje)
                if (p.X - 1 < q.X + q.W && q.X - 1 < p.X + p.W && p.Y - 1 < q.Y + q.H && q.Y - 1 < p.Y + p.H) wolne = false;
            if (!wolne) continue;
            for (int x = p.X; x < p.X + p.W; x++)
                for (int y = p.Y; y < p.Y + p.H; y++) mapa[x, y] = PODLOGA;
            if (pokoje.Count > 0) Korytarz(pokoje[pokoje.Count - 1], p);
            pokoje.Add(p);
        }
        if (pokoje.Count < 4) { NowyPoziom(); return; }    // za ciasno wylosowane: jeszcze raz
        px = pokoje[0].SrodekX; py = pokoje[0].SrodekY;
        Pokoj ostatni = pokoje[pokoje.Count - 1];
        if (glebokosc < OSTATNI) mapa[ostatni.SrodekX, ostatni.SrodekY] = SCHODY;
        else Poloz(ostatni.SrodekX, ostatni.SrodekY, 4, 0);

        int ile = Math.Min(3 + glebokosc * 2, 16);
        for (int i = 0; i < ile; i++) NowyPotwor();
        for (int i = 0; i < 3 + Random.Next(3); i++)
        {
            int x, y;
            WolneMiejsce(out x, out y);
            int r = Random.Next(10);
            if (r < 4) Poloz(x, y, 1, 5 + Random.Next(10) * glebokosc);
            else if (r < 7) Poloz(x, y, 0, 0);
            else if (r < 9) Poloz(x, y, 3, 0);
            else Poloz(x, y, 2, 0);
        }
        Patrz();
    }

    static void Korytarz(Pokoj a, Pokoj b)
    {
        int x = a.SrodekX, y = a.SrodekY;
        bool najpierwPoziomo = Random.Next(2) == 0;
        for (int krok = 0; krok < 2; krok++)
        {
            if (najpierwPoziomo == (krok == 0))
                while (x != b.SrodekX) { mapa[x, y] = PODLOGA; x += Math.Sign(b.SrodekX - x); }
            else
                while (y != b.SrodekY) { mapa[x, y] = PODLOGA; y += Math.Sign(b.SrodekY - y); }
        }
        mapa[x, y] = PODLOGA;
    }

    static void Poloz(int x, int y, int rodzaj, int ile)
    {
        Rzecz r = new Rzecz();
        r.X = x; r.Y = y; r.Rodzaj = rodzaj; r.Ile = ile;
        rzeczy.Add(r);
    }

    // wolna podloga w pokoju innym niz pierwszy (tam zaczynasz)
    static void WolneMiejsce(out int x, out int y)
    {
        do
        {
            Pokoj p = pokoje[1 + Random.Next(pokoje.Count - 1)];
            x = p.X + Random.Next(p.W);
            y = p.Y + Random.Next(p.H);
        } while (mapa[x, y] != PODLOGA || PotworNa(x, y) != null || RzeczNa(x, y) != null);
    }

    static void NowyPotwor()
    {
        int typ = Random.Next(Math.Min(glebokosc, 6));       // poziom 1: same szczury
        if (glebokosc > 3 && Random.Next(3) == 0) typ = Math.Min(typ + 1, 5);
        Potwor m = new Potwor();
        int x, y;
        WolneMiejsce(out x, out y);
        m.X = x; m.Y = y;
        m.Znak = znaki[typ]; m.Nazwa = nazwy[typ];
        m.Hp = m.MaxHp = zycia[typ]; m.Atak = ataki[typ]; m.Obrona = obrony[typ]; m.Xp = punkty[typ];
        int[] kolory = { Gfx.Rgb(190, 140, 90), Gfx.Rgb(120, 200, 120), Gfx.Rgb(80, 220, 60), Gfx.Rgb(170, 170, 60), Gfx.Rgb(60, 200, 200), Gfx.Rgb(255, 70, 50) };
        m.Kolor = kolory[typ];
        potwory.Add(m);
    }

    static Potwor PotworNa(int x, int y)
    {
        foreach (Potwor m in potwory) if (m.X == x && m.Y == y) return m;
        return null;
    }

    static Rzecz RzeczNa(int x, int y)
    {
        foreach (Rzecz r in rzeczy) if (r.X == x && r.Y == y) return r;
        return null;
    }

    // ---------- pole widzenia: promienie od gracza, sciana zatrzymuje ----------
    static void Patrz()
    {
        for (int x = 0; x < W; x++)
            for (int y = 0; y < H; y++) widac[x, y] = false;
        for (int k = 0; k < 240; k++)
        {
            float kat = k * Mathf.PI * 2 / 240;
            float dx = Mathf.Cos(kat), dy = Mathf.Sin(kat);
            for (float d = 0; d < 9; d += 0.5f)
            {
                int x = (int)Mathf.Round(px + dx * d), y = (int)Mathf.Round(py + dy * d);
                if (x < 0 || y < 0 || x >= W || y >= H) break;
                widac[x, y] = true;
                znane[x, y] = true;
                if (mapa[x, y] == SCIANA) break;
            }
        }
    }

    // ---------- tura ----------
    static void Krok(int dx, int dy)
    {
        int nx = px + dx, ny = py + dy;
        if (nx < 0 || ny < 0 || nx >= W || ny >= H) return;
        Potwor m = PotworNa(nx, ny);
        if (m != null) { Uderz(m); TuraPotworow(); return; }
        if (mapa[nx, ny] == SCIANA) { Audio.Tone(90, 0.05f, 0.3f, Wave.Noise); return; }   // bez tury: to tylko sciana
        px = nx; py = ny;
        Podnies();
        TuraPotworow();
    }

    static void Podnies()
    {
        Rzecz r = RzeczNa(px, py);
        if (r == null) return;
        rzeczy.Remove(r);
        if (r.Rodzaj == 0) { mikstury++; Pisz("Mikstura! (B = wypij)"); Melodia(600, 800, 0); }
        if (r.Rodzaj == 1) { zloto += r.Ile; Pisz("Złoto: +" + r.Ile); Melodia(1200, 1600, 0); }
        if (r.Rodzaj == 2) { atak++; Pisz("Lepszy miecz: atak " + atak); Melodia(400, 700, 3); }
        if (r.Rodzaj == 3) { obrona++; Pisz("Mocniejsza zbroja: obrona " + obrona); Melodia(300, 500, 3); }
        if (r.Rodzaj == 4)
        {
            stan = 2;
            Pisz("AMULET! Wygrałeś!");
            for (int i = 0; i < 6; i++) Audio.Tone(523 + i * 130, 0.15f + i * 0.08f, 0.6f, Wave.Triangle);
        }
    }

    static void Melodia(float a, float b, int fala)
    {
        Audio.Tone(a, 0.08f, 0.6f, fala);
        Audio.Tone(b, 0.18f, 0.4f, fala);
    }

    static int Obrazenia(int atk, int obr)
    {
        return Math.Max(1, atk + Random.Next(3) - 1 - obr);
    }

    static void Uderz(Potwor m)
    {
        int ile = Obrazenia(atak, m.Obrona);
        m.Hp -= ile;
        m.Obudzony = true;
        Audio.Tone(330, 0.07f, 0.6f, Wave.Square);
        if (m.Hp > 0) { Pisz("Trafiasz: " + m.Nazwa + " -" + ile); return; }
        potwory.Remove(m);
        zabite++;
        xp += m.Xp;
        Pisz("Pokonany: " + m.Nazwa + " (+" + m.Xp + " xp)");
        Audio.Tone(160, 0.2f, 0.6f, Wave.Noise);
        if (Random.Next(4) == 0) Poloz(m.X, m.Y, 1, 3 + Random.Next(6) * glebokosc);
        while (xp >= nastepnyXp)
        {
            poziom++; maxHp += 6; hp = maxHp; atak++;
            nastepnyXp *= 2;
            Pisz("Nowy poziom " + poziom + "! Życie " + maxHp + ", atak " + atak);
            Melodia(523, 784, 1);
        }
    }

    static bool Wolne(int x, int y)
    {
        return mapa[x, y] != SCIANA && PotworNa(x, y) == null && !(x == px && y == py);
    }

    static void TuraPotworow()
    {
        Patrz();
        foreach (Potwor m in potwory)
        {
            if (widac[m.X, m.Y]) m.Obudzony = true;
            if (!m.Obudzony) continue;
            int dx = px - m.X, dy = py - m.Y;
            if (Math.Abs(dx) + Math.Abs(dy) == 1)
            {
                int ile = Obrazenia(m.Atak, obrona);
                hp -= ile;
                czerwien = 12;
                Pisz(m.Nazwa + " gryzie: -" + ile);
                Audio.Tone(110, 0.12f, 0.7f, Wave.Saw);
                if (hp <= 0)
                {
                    hp = 0; stan = 1;
                    Pisz("Zginąłeś. Zabił cię " + m.Nazwa + ".");
                    for (int i = 0; i < 4; i++) Audio.Tone(300 - i * 60, 0.3f + i * 0.15f, 0.6f, Wave.Saw);
                    return;
                }
                continue;
            }
            // krok w strone gracza: najpierw po dluzszej osi, potem po drugiej
            int sx = Math.Sign(dx), sy = Math.Sign(dy);
            bool poziomo = Math.Abs(dx) >= Math.Abs(dy);
            if (poziomo && sx != 0 && Wolne(m.X + sx, m.Y)) m.X += sx;
            else if (sy != 0 && Wolne(m.X, m.Y + sy)) m.Y += sy;
            else if (sx != 0 && Wolne(m.X + sx, m.Y)) m.X += sx;
        }
    }

    static void Update()
    {
        if (czerwien > 0) czerwien--;
        if (stan != 0)
        {
            if (Input.Pressed(Btn.A) || Input.Touched()) NowaGra();
            return;
        }
        // kierunek: krzyzak albo galka; trzymany powtarza ruch co 6 klatek
        int dx = 0, dy = 0;
        if (Input.Held(Btn.Left)) dx = -1;
        else if (Input.Held(Btn.Right)) dx = 1;
        else if (Input.Held(Btn.Up)) dy = -1;
        else if (Input.Held(Btn.Down)) dy = 1;
        if (dx != 0 || dy != 0)
        {
            if (trzymane == 0 || (trzymane > 14 && trzymane % 6 == 0)) Krok(dx, dy);
            trzymane++;
        }
        else trzymane = 0;
        // stukniecie: krok w strone palca
        if (Input.Touched())
        {
            float tx = Input.TouchX() - (OX + px * KW + KW / 2), ty = Input.TouchY() - (OY + py * KH + KH / 2);
            if (Mathf.Abs(tx) > Mathf.Abs(ty)) Krok(Math.Sign((int)tx), 0);
            else Krok(0, Math.Sign((int)ty));
        }
        if (Input.Pressed(Btn.A))
        {
            if (mapa[px, py] == SCHODY)
            {
                glebokosc++;
                Pisz("Schodzisz na poziom " + glebokosc + "...");
                for (int i = 0; i < 4; i++) Audio.Tone(400 - i * 70, 0.1f + i * 0.05f, 0.5f, Wave.Triangle);
                NowyPoziom();
            }
            else TuraPotworow();                   // czekasz ture
        }
        if (Input.Pressed(Btn.B))
        {
            if (mikstury > 0 && hp < maxHp)
            {
                mikstury--;
                hp = Math.Min(maxHp, hp + 10 + glebokosc * 2);
                Pisz("Glug, glug... życie " + hp);
                Melodia(500, 1000, 1);
                TuraPotworow();
            }
            else Pisz(mikstury == 0 ? "Nie masz mikstur." : "Masz pełne życie.");
        }
    }

    // ---------- rysowanie: kazda kratka to jedna litera ----------
    static void Znak(int x, int y, string s, int kolor)
    {
        float w = Gfx.TextWidth(s, 26);
        Gfx.Text(OX + x * KW + (KW - w) / 2, OY + y * KH, s, kolor, 26);
    }

    static void Draw()
    {
        Gfx.Clear(Color.Black);
        for (int x = 0; x < W; x++)
            for (int y = 0; y < H; y++)
            {
                if (!znane[x, y]) continue;
                bool w = widac[x, y];
                int t = mapa[x, y];
                if (t == SCIANA) Znak(x, y, "#", w ? Gfx.Rgb(150, 135, 110) : Gfx.Rgb(60, 55, 50));
                else if (t == SCHODY) Znak(x, y, ">", w ? Color.Yellow : Gfx.Rgb(100, 100, 40));
                else Znak(x, y, ".", w ? Gfx.Rgb(110, 110, 125) : Gfx.Rgb(40, 40, 48));
            }
        string[] rz = { "!", "$", ")", "[", "\"" };
        int[] rk = { Color.Magenta, Color.Yellow, Color.Cyan, Color.LightGray, Color.Orange };
        foreach (Rzecz r in rzeczy)
            if (znane[r.X, r.Y]) Znak(r.X, r.Y, rz[r.Rodzaj], widac[r.X, r.Y] ? rk[r.Rodzaj] : Gfx.Rgb(70, 70, 70));
        foreach (Potwor m in potwory)
            if (widac[m.X, m.Y]) Znak(m.X, m.Y, m.Znak, m.Kolor);
        Znak(px, py, "@", stan == 1 ? Color.Red : Color.White);

        // pasek u gory
        int kolorZycia = hp * 3 < maxHp ? Color.Red : (hp * 3 < maxHp * 2 ? Color.Yellow : Color.Green);
        Gfx.Text(OX, 8, "Poziom lochu " + glebokosc + "/" + OSTATNI, Color.White, 26);
        Gfx.Text(OX + 280, 8, "Życie " + hp + "/" + maxHp, kolorZycia, 26);
        Gfx.Text(OX + 470, 8, "Atak " + atak + " Obr. " + obrona + " Poz. " + poziom + " (" + xp + "/" + nastepnyXp + ")", Color.LightGray, 26);
        Gfx.Text(OX + 880, 8, "$" + zloto + "  !" + mikstury, Color.Yellow, 26);

        // wiadomosci na dole: najnowsza najjasniejsza
        for (int i = 0; i < wiadomosci.Count; i++)
        {
            int jasnosc = 255 - (wiadomosci.Count - 1 - i) * 70;
            Gfx.Text(OX, OY + H * KH + 6 + i * 25, wiadomosci[i], Gfx.Rgb(jasnosc, jasnosc, jasnosc), 22);
        }
        if (czerwien > 0)
        {
            Gfx.Alpha(czerwien / 40f);
            Gfx.Rect(0, 0, Gfx.Width(), Gfx.Height(), Color.Red);
            Gfx.Alpha(1);
        }
        if (stan != 0)
        {
            Gfx.Alpha(0.8f);
            Gfx.Rect(340, 220, 600, 240, Color.Black);
            Gfx.Alpha(1);
            Gfx.RectLine(340, 220, 600, 240, stan == 2 ? Color.Yellow : Color.Red, 3);
            string tytul = stan == 2 ? "AMULET JEST TWÓJ!" : "ZGINĄŁEŚ";
            Gfx.Text(640 - Gfx.TextWidth(tytul, 48) / 2, 250, tytul, stan == 2 ? Color.Yellow : Color.Red, 48);
            string wynik = "Poziom lochu " + glebokosc + "   złoto " + zloto + "   pokonani " + zabite;
            Gfx.Text(640 - Gfx.TextWidth(wynik, 26) / 2, 330, wynik, Color.White, 26);
            Gfx.Text(640 - Gfx.TextWidth("A albo stuknij = nowa gra", 26) / 2, 390, "A albo stuknij = nowa gra", Color.LightGray, 26);
        }
    }
}
