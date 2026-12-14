// Zasob: obrazek wyeksportowany przegladarka Zasoby w Studiu (Menu -> Zasoby -> Eksportuj).
// Format neutralny: zasoby/<folder>/<nazwa>.png + <nazwa>.json {"Zrodlo","W","H","Punkt":{"X","Y"}}.
// Gra nie czyta formatow FT (.zar, .bos) - tylko ten. Wlasna grafika z tymi samymi nazwami podmienia FT bez zmian w kodzie.
using System.IO;
using System.Text.Json;

class ZasobPunkt
{
    public int X { get; set; }
    public int Y { get; set; }
}

class ZasobOpis
{
    public string Zrodlo { get; set; }
    public int W { get; set; }
    public int H { get; set; }
    public ZasobPunkt Punkt { get; set; }
}

class Zasob
{
    public int Obraz;           // z Gfx.LoadImage
    public int W, H;
    public int PX, PY;          // punkt (np. czubek kursora); bez punktu w .json = lewy gorny rog

    static Dictionary<string, Zasob> wczytane = new Dictionary<string, Zasob>();

    // sciezka bez rozszerzenia, np. "zasoby/cursor/use"; null = nie ma takiego pliku (raz sprawdzone, potem pamietane)
    public static Zasob Wez(string sciezka)
    {
        if (wczytane.ContainsKey(sciezka)) return wczytane[sciezka];
        Zasob z = null;
        if (File.Exists(sciezka + ".png"))
        {
            z = new Zasob();
            z.Obraz = Gfx.LoadImage(sciezka + ".png");
            if (File.Exists(sciezka + ".json"))
            {
                ZasobOpis o = JsonSerializer.Deserialize<ZasobOpis>(File.ReadAllText(sciezka + ".json"));
                z.W = o.W; z.H = o.H;
                if (o.Punkt != null) { z.PX = o.Punkt.X; z.PY = o.Punkt.Y; }
            }
        }
        wczytane[sciezka] = z;
        return z;
    }

    // rysuje tak, zeby punkt byl w (x, y)
    public void Rysuj(float x, float y, float skala = 1)
    {
        Gfx.Image(Obraz, x - PX * skala, y - PY * skala, skala);
    }
}
