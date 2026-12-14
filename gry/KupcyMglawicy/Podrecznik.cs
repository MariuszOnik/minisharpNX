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
    public static bool Przyciski(float x, float y, float w, float h)
    {
        int n = dane.Strony.Count;
        if ((Ui.Klik("pod_wstecz", x + 20, y + h - 56, 170, 40, "< Poprzednia (L)", Strona > 0) || Input.Pressed(Btn.L)) && Strona > 0) Strona--;
        if ((Ui.Klik("pod_dalej", x + 200, y + h - 56, 170, 40, "Następna (R) >", Strona < n - 1) || Input.Pressed(Btn.R)) && Strona < n - 1) Strona++;
        bool zamknij = Ui.Klik("pod_zamknij", x + w - 170, y + h - 56, 150, 40, "Zamknij (B)") || Ui.Wstecz();
        if (Ui.Fokus == "" || Ui.Fokus == "zasady") Ui.Fokus = "pod_dalej";
        return zamknij;
    }

    public static void Rysuj(float x, float y, float w, float h)
    {
        Gfx.Rect(x, y, w, h, 0x141B33);
        Gfx.RectLine(x, y, w, h, 0x6B7AA0, 2);
        StronaPodrecznika s = dane.Strony[Strona];
        Tekst.Cien("PODRĘCZNIK", x + 24, y + 16, 0x8090B0, 14);
        Gfx.Text((Strona + 1) + " / " + dane.Strony.Count, x + w - 70, y + 16, 0x8090B0, 14);
        Tekst.Cien(s.Tytul, x + 24, y + 38, 0xFFE27A, 28);
        float szer = w - 48;
        float ty = y + 84;
        if (s.Obraz != null && Obrazy.Obraz(s.Obraz) >= 0)
        {
            Obrazy.WPole(s.Obraz, x + w - 284, ty, 260, 150);       // obrazek w prawym górnym rogu
            szer = w - 48 - 280;
        }
        float rozmiar = 16;
        List<string> linie = Tekst.Zawin(s.Tekst, szer, rozmiar);
        if (linie.Count > 19) { rozmiar = 14; linie = Tekst.Zawin(s.Tekst, szer, rozmiar); }
        foreach (string l in linie)
        {
            Gfx.Text(l, x + 24, ty, 0xE0E6F6, rozmiar);
            ty += rozmiar + 6;
        }
        // kropki stron
        float kx = x + w / 2 - dane.Strony.Count * 7;
        for (int i = 0; i < dane.Strony.Count; i++)
            Gfx.Circle(kx + i * 14, y + h - 72, i == Strona ? 5 : 3, i == Strona ? 0xFFE27A : 0x4A5678);
    }
}
