// GrajMapa - plik z edytora map (nadpisywany przy "Graj", dopoki Program.cs ma swoja pierwsza linie)
// Gra: to, czego skrypty mapy uzywaja do rozmowy z gra, oraz gotowe skrypty (Drzwi).
using Iso;
using IsoMapa;
using System.IO;

static class Gra
{
    public static Mapa Mapa;
    public static bool WBazie;          // gracz jest w podziemnej bazie (Baza.cs)
    public static Postac Gracz;         // null, gdy nie ma postaci
    public static Dictionary<string, string> Zmienne = new Dictionary<string, string>();    // pamiec wspolna skryptow
    public static string Tekst = "";
    public static float TekstCzas;

    // napis na dole ekranu
    public static void Napisz(string t, float sekund = 3) { Tekst = t; TekstCzas = sekund; Console.WriteLine(t); }

    // Gra.Ustaw("klucz", "mam"); ... if (Gra.Zmienna("klucz") == "mam")
    public static void Ustaw(string nazwa, string wartosc) { Zmienne[nazwa] = wartosc; }
    public static string Zmienna(string nazwa, string domyslnie = "")
    {
        string v;
        return Zmienne.TryGetValue(nazwa, out v) ? v : domyslnie;
    }

    // po zmianie tego, co blokuje droge (IsoObiekt.Blokuje)
    public static void PrzeliczDroge() { Mapa.Chodzenie(Gracz != null ? Gracz.Bok : 3); }
}

// Gotowy skrypt: drzwi. Kafel z kategorii "Drzwi" otwiera sie animacja, kazdy inny po prostu znika i wraca.
class Drzwi : IsoObiekt
{
    public bool Otwarte;
    OdtwarzaczFT odt;
    int kierunek;
    float poprawka;

    public override void Start()
    {
        // nazwa kafla: Drzwi/<plik .spr>_Object_<kierunek>
        string n = Sprajt.Nazwa ?? "";
        int k = n.IndexOf("_Object_");
        string ft = SprajtFT.FolderFT();
        if (!n.StartsWith("Drzwi/") || k < 0 || ft == null) return;
        string plik = n.Substring(6, k - 6).ToLower();
        kierunek = int.Parse(n.Substring(k + 8));
        foreach (string f in Directory.GetFiles(ft + "/sprajty/doors", "*.spr", SearchOption.AllDirectories))
        {
            if (Path.GetFileNameWithoutExtension(f).Replace("_", " ").ToLower() != plik) continue;
            odt = new OdtwarzaczFT(SprajtFT.Wczytaj(f));
            FtSprite s = odt.Sprajt.Spr;
            odt.Graj("Closed", true);
            if (odt.Sprajt.Wez("Closed").Kol.Dirs == 4 && kierunek % 2 == 1) poprawka = 6 * (s.BoxZ - s.BoxX);
            odt.Sprajt.Wez("OpeningIn"); odt.Sprajt.Wez("OpenedIn"); odt.Sprajt.Wez("ClosingIn");
            return;
        }
    }

    public override void PoUzyciu()
    {
        if (Otwarte) Zamknij(); else Otworz();
    }

    public void Otworz()
    {
        if (Otwarte) return;
        Otwarte = true;
        Blokuje = false;
        if (odt != null) odt.Graj("OpeningIn", true);
        Cialo.Resize(Sprajt.SX, Sprajt.SY, 0.5f);       // postac w przejsciu rysuje sie przed skrzydlem
        Gra.PrzeliczDroge();
    }

    public void Zamknij()
    {
        if (!Otwarte) return;
        if (Gra.Gracz != null && Mapa.Odleglosc(Gra.Gracz.Miejsce, Gra.Gracz.Bok, this) < 0.5f)
        {
            Gra.Napisz("Stoisz w drzwiach");
            return;
        }
        Otwarte = false;
        Blokuje = true;
        if (odt != null) odt.Graj("ClosingIn", true);
        Cialo.Resize(Sprajt.SX, Sprajt.SY, Sprajt.SZ);
        Gra.PrzeliczDroge();
    }

    public override void Update()
    {
        if (odt == null) return;
        odt.Update(Time.Delta());
        if (!odt.Koniec) return;
        if (odt.Nazwa == "OpeningIn") odt.Graj("OpenedIn", true);
        else if (odt.Nazwa == "ClosingIn") odt.Graj("Closed", true);
    }

    public override void Rysuj()
    {
        if (odt != null) { if (Widac) odt.Rysuj(Mapa.Swiat, X, Y, Z, kierunek, poprawka); }
        else if (!Otwarte) RysujSprajt();
    }
}
