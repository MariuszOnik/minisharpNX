// Izometryczne miasto: pierwszy test grafiki i sortowania glebokosci (modul Iso).
// Krzyzak / gałka / strzalki = Twoja postac (zolta), stukniecie w kafelek = idz tam,
// L / R (Q / W na PC) = zoom, A (X na PC) = nowe miasto. Stop = koniec.
using System;
using System.Collections.Generic;
using Iso;

class Ludzik
{
    public IsoObject Cialo;
    public float CelX, CelY;
    public float Predkosc;
}

class Program
{
    static IsoWorld swiat;
    static List<Ludzik> ludziki = new List<Ludzik>();
    static IsoObject gracz;
    static float celX = -1, celY = -1;          // gdzie idzie gracz po stuknieciu (-1 = nigdzie)
    static bool[,] zajete;
    static int seed = 7;
    const int N = 24;                           // miasto N x N kafelkow
    static int widoczne;
    static float fps = 60;
    static int ostatnio;

    static void Main()
    {
        Zbuduj();
    }

    static void Zbuduj()
    {
        Random.Seed(seed++);
        if (swiat == null) swiat = new IsoWorld(32, 0.5f, 45, 32);
        else swiat.Clear();
        swiat.Zoom = 1;
        swiat.CameraX = Gfx.Width() / 2;
        swiat.CameraY = Gfx.Height() / 2 + N * 8;
        ludziki.Clear();
        zajete = new bool[N, N];
        // podloga: szachownica trawy i chodnikow
        for (int x = 0; x < N; x++)
            for (int y = 0; y < N; y++)
            {
                bool ulica = x % 6 == 0 || y % 6 == 0;
                int kolor = ulica ? 0x6E6E78 : ((x + y) % 2 == 0 ? 0x3F8A46 : 0x37803F);
                swiat.Add(x, y, 0, 1, 1, 0, false, kolor);
            }
        // budynki: w kwartalach miedzy ulicami
        int[] kolory = { 0xC0583A, 0xD8B060, 0x6A8AC8, 0xB0B0B8, 0x9A6AB8, 0xE08848 };
        for (int bx = 0; bx < N; bx += 6)
            for (int by = 0; by < N; by += 6)
                for (int k = 0; k < 3; k++)
                {
                    int x = bx + 1 + Random.Next(4), y = by + 1 + Random.Next(4);
                    int sx = 1 + Random.Next(2), sy = 1 + Random.Next(2);
                    if (x + sx > bx + 6 || y + sy > by + 6 || Wolne(x, y, sx, sy) == false) continue;
                    float h = 1 + Random.Next(4) * 0.75f;
                    swiat.Add(x, y, 0, sx, sy, h, false, kolory[Random.Next(kolory.Length)]);
                    for (int i = x; i < x + sx; i++)
                        for (int j = y; j < y + sy; j++) zajete[i, j] = true;
                }
        // ludziki chodza po ulicach i trawie
        for (int i = 0; i < 60; i++)
        {
            Ludzik l = new Ludzik();
            int x, y;
            do { x = Random.Next(N); y = Random.Next(N); } while (zajete[x, y]);
            l.Cialo = swiat.Add(x + 0.3f, y + 0.3f, 0, 0.4f, 0.4f, 0.9f, true, Gfx.Rgb(80 + Random.Next(150), 80 + Random.Next(150), 200));
            l.Predkosc = 0.02f + Random.Next(100) * 0.0003f;
            NowyCel(l);
            ludziki.Add(l);
        }
        int gx, gy;
        do { gx = Random.Next(N); gy = Random.Next(N); } while (zajete[gx, gy]);
        gracz = swiat.Add(gx + 0.25f, gy + 0.25f, 0, 0.5f, 0.5f, 1.1f, true, 0xFFE040);
        celX = -1;
    }

    static bool Wolne(int x, int y, int sx, int sy)
    {
        for (int i = x; i < x + sx; i++)
            for (int j = y; j < y + sy; j++)
                if (zajete[i, j]) return false;
        return true;
    }

    static void NowyCel(Ludzik l)
    {
        int x, y;
        do { x = Random.Next(N); y = Random.Next(N); } while (zajete[x, y]);
        l.CelX = x + 0.3f;
        l.CelY = y + 0.3f;
    }

    // ruch po prostej z zatrzymaniem na budynkach (os po osi, zeby slizgac sie po scianach)
    static bool Idz(IsoObject o, float dx, float dy)
    {
        float nx = o.X + dx, ny = o.Y + dy;
        bool ruszyl = false;
        if (MoznaStac(nx, o.Y, o.SizeX, o.SizeY)) { o.MoveTo(nx, o.Y, 0); ruszyl = true; }
        if (MoznaStac(o.X, ny, o.SizeX, o.SizeY)) { o.MoveTo(o.X, ny, 0); ruszyl = true; }
        return ruszyl;
    }

    static bool MoznaStac(float x, float y, float sx, float sy)
    {
        if (x < 0 || y < 0 || x + sx > N || y + sy > N) return false;
        for (int i = (int)x; i <= (int)(x + sx - 0.001f); i++)
            for (int j = (int)y; j <= (int)(y + sy - 0.001f); j++)
                if (zajete[i, j]) return false;
        return true;
    }

    static void Update()
    {
        // gracz: krzyzak w kierunkach ekranu (gora = w glab mapy)
        float s = 0.06f, dx = 0, dy = 0;
        if (Input.Held(Btn.Up)) { dx += s; dy += s; }
        if (Input.Held(Btn.Down)) { dx -= s; dy -= s; }
        if (Input.Held(Btn.Left)) { dx -= s; dy += s; }
        if (Input.Held(Btn.Right)) { dx += s; dy -= s; }
        if (dx != 0 || dy != 0) { Idz(gracz, dx * 0.7f, dy * 0.7f); celX = -1; }
        if (Input.Touched())
        {
            Vector3 p = swiat.FromScreen(Input.TouchX(), Input.TouchY());
            if (p.x >= 0 && p.y >= 0 && p.x < N && p.y < N) { celX = Mathf.Floor(p.x) + 0.25f; celY = Mathf.Floor(p.y) + 0.25f; }
        }
        if (celX >= 0)
        {
            float ex = celX - gracz.X, ey = celY - gracz.Y, d = Mathf.Sqrt(ex * ex + ey * ey);
            if (d < 0.08f || !Idz(gracz, ex / d * 0.08f, ey / d * 0.08f)) celX = -1;
        }
        // kamera idzie za graczem
        Vector2 g = swiat.ToScreen(gracz.X, gracz.Y, 0);
        swiat.CameraX += (Gfx.Width() / 2 - g.x) * 0.08f;
        swiat.CameraY += (Gfx.Height() / 2 - g.y) * 0.08f;
        if (Input.Held(Btn.L)) swiat.Zoom = Mathf.Max(0.4f, swiat.Zoom - 0.02f);
        if (Input.Held(Btn.R)) swiat.Zoom = Mathf.Min(3f, swiat.Zoom + 0.02f);
        if (Input.Pressed(Btn.A)) Zbuduj();
        // ludziki
        foreach (Ludzik l in ludziki)
        {
            float ex = l.CelX - l.Cialo.X, ey = l.CelY - l.Cialo.Y, d = Mathf.Sqrt(ex * ex + ey * ey);
            if (d < 0.1f || !Idz(l.Cialo, ex / d * l.Predkosc, ey / d * l.Predkosc)) NowyCel(l);
        }
    }

    static void Draw()
    {
        Gfx.Clear(Gfx.Rgb(24, 26, 34));
        List<IsoObject> lista = swiat.Sort();
        widoczne = lista.Count;
        foreach (IsoObject o in lista) swiat.Draw(o);
        if (celX >= 0)
        {
            Vector2 c = swiat.ToScreen(celX + 0.25f, celY + 0.25f, 0);
            Gfx.Circle(c.x, c.y, 6 * swiat.Zoom, Color.White);
        }
        int teraz = Time.Millis();
        if (ostatnio > 0 && teraz > ostatnio) fps = fps * 0.9f + 1000f / (teraz - ostatnio) * 0.1f;
        ostatnio = teraz;
        Gfx.Rect(10, 10, 470, 96, Gfx.Rgb(0, 0, 0));
        Gfx.Text(20, 16, "Obiekty: " + swiat.Count + "   widoczne: " + widoczne, Color.White, 24);
        Gfx.Text(20, 44, "Pary sprawdzone: " + swiat.Pairs + "   kl/s: " + (int)fps, Color.White, 24);
        Gfx.Text(20, 72, "Krzyzak / stuk = idz, L R = zoom, A = nowe", Color.Yellow, 22);
    }
}
