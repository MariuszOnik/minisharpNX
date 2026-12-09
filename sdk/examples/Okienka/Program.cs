// Okienka – okna, przyciski i suwaki w programie (klasa Gui).
// Stuknij w obraz, żeby malować albo stawiać stempel; z prawej pasek narzędzi, na dole szuflada ze stemplami.
// Wszystko z Gui.* idzie w OnGui() – Studio woła ją w każdej klatce, po obrazie z Draw().
using System.Collections.Generic;

class Kropka
{
    public float X, Y, R;
    public int Kolor, Obrazek;      // Obrazek -1 = zwykła kropka
}

class Program
{
    static List<Kropka> kropki = new List<Kropka>();
    static string[] nazwyKolorow = { "Czerwony", "Zielony", "Niebieski", "Żółty", "Biały" };
    static int[] kolory = { Color.Red, Color.Green, Color.Blue, Color.Yellow, Color.White };
    static int kolor = 0;
    static float pedzel = 12;
    static bool siatka = true;
    static string tytul = "Mój obrazek";
    static int[] stemple = new int[2];
    static int stempel = -1;        // -1 = pędzel
    static bool poStemplu = false;  // palec, który postawił stempel, jeszcze nie maluje

    static void Main()
    {
        stemple[0] = Gfx.LoadImage("moneta.png");
        stemple[1] = Gfx.LoadImage("gracz.png");
    }

    static void Update()
    {
        // stuknięcie w okno Gui nie maluje (Studio samo odcina taki dotyk; Gui.ZajmujeDotyk() mówi to samo)
        if (!Input.Touching()) { poStemplu = false; return; }
        if (Gui.ZajmujeDotyk() || poStemplu) return;
        Kropka k = new Kropka();
        k.X = Input.TouchX(); k.Y = Input.TouchY(); k.R = pedzel;
        k.Kolor = kolory[kolor]; k.Obrazek = stempel;
        kropki.Add(k);
        if (stempel >= 0) { stempel = -1; poStemplu = true; }   // stempel stawiamy raz, do podniesienia palca
    }

    static void Draw()
    {
        Gfx.Clear(Gfx.Rgb(30, 34, 44));
        if (siatka)
        {
            for (int x = 0; x < 1280; x += 40) Gfx.Line(x, 0, x, 720, Gfx.Rgb(45, 50, 62));
            for (int y = 0; y < 720; y += 40) Gfx.Line(0, y, 1280, y, Gfx.Rgb(45, 50, 62));
        }
        foreach (Kropka k in kropki)
        {
            if (k.Obrazek >= 0) Gfx.Image(stemple[k.Obrazek], k.X - 16, k.Y - 16, 2);   // Obrazek = numer stempla w szufladzie
            else Gfx.Circle(k.X, k.Y, k.R, k.Kolor);
        }
        Gfx.Text(20, 20, tytul, Color.White, 32);
    }

    static void OnGui()
    {
        if (Gui.Pasek("Narzędzia", 300))
        {
            Gui.Napis("Narzędzia");
            Gui.Linia();
            kolor = Gui.Lista("Kolor", kolor, nazwyKolorow);
            pedzel = Gui.Suwak("Pędzel", pedzel, 2, 40);
            siatka = Gui.Zaznacz("Siatka", siatka);
            tytul = Gui.Tekst("Tytuł", tytul);
            Gui.Linia();
            if (Gui.Przycisk("Cofnij", 120) && kropki.Count > 0) kropki.RemoveAt(kropki.Count - 1);
            Gui.Obok();
            if (Gui.Przycisk("Wyczyść", 120)) kropki.Clear();
            Gui.Napis("Kropek: " + kropki.Count);
            Gui.Koniec();
        }
        if (Gui.Szuflada("Stemple", 120))
        {
            for (int i = 0; i < stemple.Length; i++)
            {
                if (i > 0) Gui.Obok();
                if (Gui.Obrazek(stemple[i], 64)) stempel = i;
            }
            Gui.Obok();
            Gui.Napis(stempel < 0 ? "Wybierz stempel, potem stuknij w obraz" : "Stuknij w obraz");
            Gui.Koniec();
        }
    }
}
