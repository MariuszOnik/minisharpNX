// TestSkryptow (projekt gry): kod gry; edytor map go nie nadpisuje. Sciezki wzgledne = od folderu projektu.
// Game: to, czego skrypty mapy uzywaja do rozmowy z gra, oraz gotowe skrypty (Drzwi).
using Iso;
using IsoMapa;
using System.IO;

static class Game
{
    public static Mapa Map;
    public static Postac Player;         // null, gdy nie ma postaci
    public static Dictionary<string, string> Vars = new Dictionary<string, string>();    // pamiec wspolna skryptow
    public static string Text = "";
    public static float TextTime;

    // napis na dole ekranu
    public static void Say(string t, float sekund = 3) { Text = t; TextTime = sekund; Console.WriteLine(t); }

    // zmiana mapy, np. w strefie: public override void OnEnter() { Game.ChangeMap("gra1"); }
    // nazwa = folder w mapy/ ("gra1") albo sciezka ("mapy/gra1/mapa.json"); gracz staje na znaczniku "Start gracza"
    // tamtej mapy albo w (x, y, z). Odwiedzona mapa zostaje w pamieci: po powrocie obiekty sa takie, jak je zostawiles.
    public static string NextMap;          // czeka na zmiane (robi ja Program na poczatku nastepnej klatki)
    public static bool NextMapHasPlace;
    public static Vector3 NextMapPlace;
    public static void ChangeMap(string nazwa) { NextMap = nazwa; NextMapHasPlace = false; }
    public static void ChangeMap(string nazwa, float x, float y, float z) { NextMap = nazwa; NextMapHasPlace = true; NextMapPlace = new Vector3(x, y, z); }

    // skrypty calej gry (klasy ": GameScript" w skrypty/): zyja na kazdej mapie, gra tworzy je sama na starcie
    public static List<GameScript> Scripts = new List<GameScript>();

    // ostrzezenie (np. blad w mapie): osobna czerwona linia nad napisem, zwykle napisy jej nie zakrywaja
    public static string Warning = "";
    public static float WarningTime;
    public static void Warn(string t, float sekund = 10) { Warning = t; WarningTime = sekund; Console.WriteLine("UWAGA: " + t); }

    // Game.Set("klucz", "mam"); ... if (Game.Get("klucz") == "mam")
    public static void Set(string nazwa, string wartosc) { Vars[nazwa] = wartosc; }
    public static string Get(string nazwa, string domyslnie = "")
    {
        string v;
        return Vars.TryGetValue(nazwa, out v) ? v : domyslnie;
    }

    // dziennik zdarzen (podglad w rogu ekranu): ostatnie Events.Emit, najnowsze na koncu
    public static List<string> Dziennik = new List<string>();
    public static void Zapisz(string nazwa, object dane, int ilu)
    {
        string d = "";
        MapObject o = dane as MapObject;
        if (o != null) d = " " + (o.Script ?? "obiekt");
        else if (dane is Mapa) d = " " + ((Mapa)dane).Plik;
        else if (dane != null) d = " " + dane;
        Dziennik.Add(nazwa + d + "  (slucha " + ilu + ")");
        if (Dziennik.Count > 10) Dziennik.RemoveAt(0);
    }

    // po zmianie tego, co blokuje droge (MapObject.IsWalkable)
    public static void RecalcPaths() { Map.Chodzenie(Player != null ? Player.Bok : 3); }
}

// dzwieki: najpierw wlasne z projektu (dzwieki/), potem z plikow FT (FT/dzwieki/game); bez nich gra jest po prostu cicha
static class Sound
{
    static Dictionary<string, List<int>> grupy = new Dictionary<string, List<int>>();

    // nazwa bez numeru: "standnormalleathgravel" wczytuje standnormalleathgravel1..4.wav (do 9)
    static List<int> Grupa(string n)
    {
        List<int> l;
        if (grupy.TryGetValue(n, out l)) return l;
        l = new List<int>();
        grupy[n] = l;
        string ft = SprajtFT.FolderFT();
        foreach (string f in new string[] { "dzwieki/", ft == null ? null : ft + "/dzwieki/game/" })
        {
            if (f == null || l.Count > 0) continue;
            if (File.Exists(f + n + ".wav")) l.Add(Audio.Load(f + n + ".wav"));
            for (int i = 1; i <= 9; i++) if (File.Exists(f + n + i + ".wav")) l.Add(Audio.Load(f + n + i + ".wav"));
        }
        return l;
    }

    // jeden z wariantow, troche inna wysokosc za kazdym razem (nie brzmi jak tasma)
    public static void Play(string n, float glosnosc = 1)
    {
        List<int> l = Grupa(n);
        if (l.Count == 0) return;
        Audio.Play(l[Random.Range(0, l.Count)], glosnosc, 0.94f + Random.Range(0, 13) / 100f);
    }
}

// Gotowy skrypt: drzwi. Kafel z kategorii "Drzwi" otwiera sie animacja, kazdy inny po prostu znika i wraca.
class Drzwi : MapObject
{
    public bool Otwarte;
    OdtwarzaczFT odt;
    int kierunek;
    float poprawka;

    public override void Start()
    {
        // nazwa kafla: Drzwi/<plik .spr>_Object_<kierunek>
        string n = Sprite.Nazwa ?? "";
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

    public override void OnUse()
    {
        if (Otwarte) Zamknij(); else Otworz();
    }

    public void Otworz()
    {
        if (Otwarte) return;
        Otwarte = true;
        IsWalkable = true;
        if (odt != null) odt.Graj("OpeningIn", true);
        Body.Resize(Sprite.SX, Sprite.SY, 0.5f);       // postac w przejsciu rysuje sie przed skrzydlem
        Game.RecalcPaths();
    }

    public void Zamknij()
    {
        if (!Otwarte) return;
        if (Game.Player != null && Map.Odleglosc(Game.Player.Miejsce, Game.Player.Bok, this) < 0.5f)
        {
            Game.Say("Stoisz w drzwiach");
            return;
        }
        Otwarte = false;
        IsWalkable = false;
        if (odt != null) odt.Graj("ClosingIn", true);
        Body.Resize(Sprite.SX, Sprite.SY, Sprite.SZ);
        Game.RecalcPaths();
    }

    public override void Update()
    {
        if (odt == null) return;
        odt.Update(Time.Delta());
        if (!odt.Koniec) return;
        if (odt.Nazwa == "OpeningIn") odt.Graj("OpenedIn", true);
        else if (odt.Nazwa == "ClosingIn") odt.Graj("Closed", true);
    }

    public override void Draw()
    {
        if (odt != null) { if (IsShown) odt.Rysuj(Map.Swiat, X, Y, Z, kierunek, poprawka); }
        else if (!Otwarte) DrawSprite();
    }
}
