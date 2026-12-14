// Obrazy.cs - wszystkie grafiki gry wczytane raz, na starcie, pod krótkimi kluczami ("planeta_zenit", "kosc_3").
// Brakujący plik NIE wywraca gry: Obraz() zwraca -1, a rysujący rysuje wtedy zastępczy kształt.
// Dzięki temu prototyp działa, zanim powstaną grafiki (książka, rozdział 10).
using System.IO;

static class Obrazy
{
    static Dictionary<string, int> mapa = new Dictionary<string, int>();
    public static List<string> Brakuje = new List<string>();

    static void Laduj(string klucz, string plik)
    {
        if (File.Exists(plik)) mapa[klucz] = Gfx.LoadImage(plik);
        else Brakuje.Add(plik);
    }

    public static void Wczytaj()
    {
        Laduj("tlo", "grafika/tlo.jpg");
        Laduj("tytul", "grafika/tytul.jpg");
        foreach (UkladDef u in Dane.Swiat.Uklady) Laduj("planeta_" + u.Id, "grafika/planety/" + u.Id + ".png");
        foreach (TowarDef t in Dane.Swiat.Towary) Laduj("towar_" + t.Id, "grafika/towary/" + t.Id + ".png");
        foreach (string k in new string[] { "piraci", "burza", "festiwal", "strajk", "zaraza", "oblawa", "boom", "zloze", "kontrakt" })
            Laduj("karta_" + k, "grafika/karty/" + k + ".jpg");
        string[] kier = { "NE", "SE", "SW", "NW" };
        for (int s = 0; s < 4; s++)
            foreach (string k in kier) Laduj("statek" + s + "_" + k, "grafika/statki/" + s + "_" + k + ".png");
        for (int i = 1; i <= 6; i++) Laduj("kosc_" + i, "grafika/kosci/" + i + ".png");
    }

    public static int Obraz(string klucz)
    {
        return mapa.ContainsKey(klucz) ? mapa[klucz] : -1;
    }

    // obrazek wyśrodkowany w punkcie (x, y) w danej skali; false = brak obrazka
    public static bool Srodek(string klucz, float x, float y, float skala = 1)
    {
        int im = Obraz(klucz);
        if (im < 0) return false;
        Gfx.Image(im, x - Gfx.ImageWidth(im) * skala / 2, y - Gfx.ImageHeight(im) * skala / 2, skala);
        return true;
    }

    // obrazek wpasowany w prostokąt (zachowuje proporcje)
    public static bool WPole(string klucz, float x, float y, float w, float h)
    {
        int im = Obraz(klucz);
        if (im < 0) return false;
        float s = Mathf.Min(w / Gfx.ImageWidth(im), h / Gfx.ImageHeight(im));
        Gfx.Image(im, x + (w - Gfx.ImageWidth(im) * s) / 2, y + (h - Gfx.ImageHeight(im) * s) / 2, s);
        return true;
    }

    // ikona towaru albo kolorowe kółko z literą
    public static void Towar(string id, float x, float y, float rozmiar)
    {
        int im = Obraz("towar_" + id);
        if (im >= 0) { Gfx.Image(im, x - rozmiar / 2, y - rozmiar / 2, rozmiar / Gfx.ImageWidth(im)); return; }
        TowarDef t = Dane.Towar(id);
        Gfx.Circle(x, y, rozmiar / 2, t.Kolor);
        Gfx.Text(t.Nazwa.Substring(0, 1), x - rozmiar / 5, y - rozmiar / 3, 0x000000, rozmiar * 0.6f);
    }
}
