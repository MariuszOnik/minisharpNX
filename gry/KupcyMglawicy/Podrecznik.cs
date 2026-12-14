// Podrecznik.cs - instrukcja w grze: strony z dane/podrecznik.json (tytuł, tekst, opcjonalny obrazek).
// Treść to dane - poprawiasz ją w JSON-ie bez kompilowania. Strony przewija się przyciskami albo L / R.
using System.IO;
using System.Text.Json;

class StronaPodrecznika
{
    public string Tytul { get; set; }
    public string Tekst { get; set; }
    public string Obraz { get; set; }       // klucz z Obrazy ("karta_piraci", "tytul") albo null
}

class PodrecznikDef
{
    public List<StronaPodrecznika> Strony { get; set; }
}

static class Podrecznik
{
    static PodrecznikDef dane;
    public static int Strona = 0;

    public static void Wczytaj()
    {
        dane = JsonSerializer.Deserialize<PodrecznikDef>(File.ReadAllText("dane/podrecznik.json"));
    }

    // przyciski; true = zamknięto podręcznik
    // podręcznik zajmuje cały ekran - na konsoli liczy się każdy piksel wysokości liter
    const float x = 20, y = 20, w = 1240, h = 680;

    public static bool Przyciski()
    {
        int n = dane.Strony.Count;
        if ((Ui.Klik("pod_wstecz", x + 20, y + h - 62, 230, 48, "< Poprzednia (L)", Strona > 0) || Input.Pressed(Btn.L)) && Strona > 0) Strona--;
        if ((Ui.Klik("pod_dalej", x + 264, y + h - 62, 230, 48, "Następna (R) >", Strona < n - 1) || Input.Pressed(Btn.R)) && Strona < n - 1) Strona++;
        bool zamknij = Ui.Klik("pod_zamknij", x + w - 210, y + h - 62, 190, 48, "Zamknij (B)") || Ui.Wstecz();
        if (Ui.Fokus == "" || Ui.Fokus == "zasady") Ui.Fokus = "pod_dalej";
        return zamknij;
    }

    public static void Rysuj()
    {
        Gfx.Rect(x, y, w, h, 0x141B33);
        Gfx.RectLine(x, y, w, h, 0x6B7AA0, 2);
        StronaPodrecznika s = dane.Strony[Strona];
        Tekst.Cien("PODRĘCZNIK", x + 24, y + 16, 0x8090B0, R.Maly);
        string nr = (Strona + 1) + " / " + dane.Strony.Count;
        Gfx.Text(nr, x + w - 24 - Gfx.TextWidth(nr, R.Maly), y + 16, 0x8090B0, R.Maly);
        Tekst.Cien(s.Tytul, x + 24, y + 42, 0xFFE27A, 36);
        float szer = w - 48;
        float ty = y + 96;
        if (s.Obraz != null && Obrazy.Obraz(s.Obraz) >= 0)
        {
            Obrazy.WPole(s.Obraz, x + w - 404, ty, 380, 220);       // obrazek w prawym górnym rogu
            szer = w - 48 - 400;
        }
        // największa czcionka, przy której strona mieści się nad przyciskami (od 24 w dół do R.Maly)
        float rozmiar = 24;
        List<string> linie = Tekst.Zawin(s.Tekst, szer, rozmiar);
        while (rozmiar > R.Maly && linie.Count * (rozmiar + 8) > h - 96 - 100)
        {
            rozmiar -= 1;
            linie = Tekst.Zawin(s.Tekst, szer, rozmiar);
        }
        foreach (string l in linie)
        {
            Gfx.Text(l, x + 24, ty, 0xE0E6F6, rozmiar);
            ty += rozmiar + 8;
        }
        // kropki stron
        float kx = x + w / 2 - dane.Strony.Count * 7;
        for (int i = 0; i < dane.Strony.Count; i++)
            Gfx.Circle(kx + i * 14, y + h - 82, i == Strona ? 5 : 3, i == Strona ? 0xFFE27A : 0x4A5678);
    }
}
