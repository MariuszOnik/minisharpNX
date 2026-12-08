// Dzwieki: pianinko bez zadnych plikow - kazdy ton robi Audio.Tone.
// Stuknij klawisz palcem albo graj przyciskami: krzyzak = do re mi fa, Y X B A = sol la si do.
// Galka w bok podnosi / obniza ton, ZL / ZR (1 / 2 na PC) = ksztalt fali, Start (Enter) = melodia w tle.
using System;

class Program
{
    static string[] nazwy = { "do", "re", "mi", "fa", "sol", "la", "si", "do" };
    static float[] czest = { 261.6f, 293.7f, 329.6f, 349.2f, 392.0f, 440.0f, 493.9f, 523.3f };
    static int[] przyciski = { Btn.Left, Btn.Up, Btn.Right, Btn.Down, Btn.Y, Btn.X, Btn.B, Btn.A };
    static string[] fale = { "kwadrat", "sinus", "trojkat", "pila", "szum" };
    static int fala = 0;
    static float[] swieci = new float[8];      // podswietlenie zagranego klawisza (gasnie)
    static bool melodia;
    static int krok, czekaj;
    // "Wlazl kotek na plotek": numery nut (0 = do), -1 = pauza
    static int[] nuty = { 4, 2, 2, 3, 1, 1, 0, 2, 4, -1, 4, 2, 2, 3, 1, 1, 0, 2, 0, -1 };

    static void Main() { }

    static void Graj(int i)
    {
        float bend = 1 + Input.StickX() * 0.06f;      // galka: o pol tonu w gore / w dol
        Audio.Tone(czest[i] * bend, 0.35f, 0.8f, fala);
        swieci[i] = 1;
    }

    static float KlawiszX(int i) { return 140 + i * 125; }

    static void Update()
    {
        for (int i = 0; i < 8; i++)
        {
            if (Input.Pressed(przyciski[i])) Graj(i);
            swieci[i] = Mathf.Max(0, swieci[i] - 0.04f);
        }
        if (Input.Touched())
        {
            int x = Input.TouchX(), y = Input.TouchY();
            for (int i = 0; i < 8; i++)
                if (x >= KlawiszX(i) && x < KlawiszX(i) + 115 && y >= 260 && y < 600) Graj(i);
        }
        if (Input.Pressed(Btn.ZL)) fala = (fala + 4) % 5;
        if (Input.Pressed(Btn.ZR)) fala = (fala + 1) % 5;
        if (Input.Pressed(Btn.Start)) { melodia = !melodia; krok = 0; czekaj = 0; }
        if (melodia && --czekaj <= 0)
        {
            int n = nuty[krok];
            if (n >= 0) { Audio.Tone(czest[n] / 2, 0.25f, 0.5f, Wave.Triangle); swieci[n] = 0.6f; }
            krok = (krok + 1) % nuty.Length;
            czekaj = 18;                                // 18 krokow Update = 0,3 s
        }
    }

    static void Draw()
    {
        Gfx.Clear(Gfx.Rgb(30, 32, 44));
        Gfx.Text(140, 60, "Pianinko", Color.White, 48);
        Gfx.Text(140, 130, "Fala: " + fale[fala] + "   (ZL / ZR)      Melodia: " + (melodia ? "gra" : "stoi") + "   (Start)", Color.Yellow, 28);
        Gfx.Text(140, 175, "Galka w bok: " + (int)(Input.StickX() * 100) + "%", Color.LightGray, 24);
        for (int i = 0; i < 8; i++)
        {
            float x = KlawiszX(i);
            int kolor = Gfx.Lerp(Color.White, Color.Orange, swieci[i]);
            Gfx.Rect(x, 260, 115, 340, kolor);
            Gfx.RectLine(x, 260, 115, 340, Color.DarkGray, 3);
            Gfx.Text(x + 30, 540, nazwy[i], Color.Black, 32);
        }
        Gfx.Text(140, 640, "krzyzak: do re mi fa    Y X B A: sol la si do    palec: klawisz", Color.LightGray, 24);
    }
}
