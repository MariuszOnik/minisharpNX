// Wykrywacz (projekt gry): kod gry; edytor map go nie nadpisuje. Sciezki wzgledne = od folderu projektu.
// Podziemna baza z grzadkami: na mape wchodzi sie wlazem przy starcie, w bazie wychodzi sie po drabinie. Dziala, gdy
// obok sprajtow FT jest folder baza (mapa.json, iso.json, wlaz.png). Nasiona z pustkowia rosna takze, gdy gracz szuka dalej.
using Iso;
using IsoMapa;
using System.IO;

// wlaz na pustkowiu i drabina w bazie
class Wlaz : IsoObiekt
{
    public override void PoPodejsciu() { Gra.Napisz(Gra.WBazie ? "Drabina: wyjscie na pustkowie" : "Wlaz do bazy (stuknij albo A)", 2); }
    public override void PoUzyciu() { Baza.Przejscie = true; Dzwiek.Graj("trapdooropen", 0.8f); }

    public override void Rysuj()
    {
        if (Baza.ObrazWlazu < 0 || Mapa == Baza.Mapa) { RysujSprajt(); return; }
        IsoWorld w = Mapa.Swiat;
        Vector2 p = w.ToScreen(X, Y, Z);
        Gfx.ImagePart(Baza.ObrazWlazu, 0, 0, Gfx.ImageWidth(Baza.ObrazWlazu), Gfx.ImageHeight(Baza.ObrazWlazu),
                      p.x - 37 * w.Zoom, p.y - 44 * w.Zoom, w.Zoom);
    }
}

class Grzadka : IsoObiekt
{
    int nr;
    int widac = -1;         // ktory obrazek jest teraz

    public override void Start() { nr = Baza.Nowa(); Pokaz(); }
    public override void PoPodejsciu()
    {
        int r = Baza.Roslina[nr];
        Gra.Napisz(r < 0 ? "Grzadka - stuknij, zeby posadzic" : Baza.Etap(nr) < 2 ? "Rosnie: " + Baza.Rosliny[r] : Baza.Rosliny[r] + " gotowa do zbioru!", 2);
    }
    public override void Update() { Pokaz(); }

    // obrazki: 0 sama ziemia, potem po 3 etapy na rosline
    void Pokaz()
    {
        int o = Baza.Roslina[nr] < 0 ? 0 : 1 + 3 * Baza.Roslina[nr] + Baza.Etap(nr);
        if (o == widac) return;
        widac = o;
        ZmienSprajt(o);
    }

    public override void PoUzyciu()
    {
        int r = Baza.Roslina[nr];
        if (r < 0)
        {
            for (int i = 0; i < 3; i++)
            {
                if (Baza.Nasiona[i] == 0) continue;
                Baza.Nasiona[i]--;
                Baza.Roslina[nr] = i; Baza.Wiek[nr] = 0;
                Audio.Tone(330, 0.1f, 0.3f);
                Gra.Napisz("Posadzone: " + Baza.Rosliny[i]);
                Baza.Zapisz();
                return;
            }
            Gra.Napisz("Pusta grzadka. Znajdz na pustkowiu kapsule z DNA roslin!", 4);
        }
        else if (Baza.Etap(nr) < 2)
            Gra.Napisz(Baza.Rosliny[r] + " rosnie... " + (int)(100 * Baza.Wiek[nr] / Baza.Rosnie) + "%", 2);
        else
        {
            int ile = Random.Range(3, 6);
            Baza.Plony[r] += ile;
            Baza.Nasiona[r]++;
            Baza.Roslina[nr] = -1;
            Audio.Tone(880, 0.15f, 0.3f);
            Gra.Napisz("Zebrane: " + Baza.Rosliny[r] + " x " + ile + " i nasiona na nastepny raz", 4);
            Baza.Zapisz();
        }
    }
}

static class Baza
{
    const string Plik = "zapis/baza.txt";     // zapasy i grzadki; skasowany = gra od poczatku
    const int Grzadek = 3;
    public const float Rosnie = 60;     // sekund do zbiorow
    public static string[] Rosliny = new string[] { "Marchewka", "Ziemniak", "Kukurydza" };
    public static int[] Nasiona = new int[3];
    public static int[] Plony = new int[3];
    public static int[] Roslina = new int[] { -1, -1, -1 };     // co rosnie na grzadce (-1 = nic)
    public static float[] Wiek = new float[Grzadek];            // od ilu sekund
    public static Mapa Mapa;            // null = nie ma bazy
    public static int ObrazWlazu = -1;
    public static bool Przejscie;       // gracz uzyl wlazu albo drabiny (przejscie robi Program)
    static int ilu;

    public static int Nowa() { return ilu++ % Grzadek; }
    public static int Etap(int nr) { return Wiek[nr] >= Rosnie ? 2 : Wiek[nr] >= Rosnie / 3 ? 1 : 0; }

    static IsoObiekt Skrypt(string nazwa)
    {
        switch (nazwa)
        {
            case "Wlaz": return new Wlaz();
            case "Grzadka": return new Grzadka();
            default: return Skrypty.Nowy(nazwa);    // skrypty z edytora (skrypty/ projektu)
        }
    }

    // skrypty pustkowia: te z edytora i wlaz
    public static IsoObiekt SkryptPustkowia(string nazwa)
    {
        if (Gra.WBazie) return Skrypt(nazwa);
        if (nazwa == "#wlaz") return new Wlaz();
        return Skrypty.Nowy(nazwa);
    }

    static bool Jest => File.Exists("mapy/baza/mapa.json");

    // wlaz zamiast kafla podlogi kawalek od startu; wolac przed policzeniem chodzenia
    public static void Wkop(Mapa m, float x, float y, float z)
    {
        if (!Jest) return;
        IsoObiekt n = null;
        float odl = 12;
        foreach (IsoObiekt o in m.Obiekty)
        {
            IsoSprajt s = o.Sprajt;
            if (o.Skrypt != null || s.SX != 6 || s.SY != 6 || s.SZ > 1 || Mathf.Abs(o.Z + s.Z + s.SZ - z) > 0.5f) continue;
            float d = Mathf.Abs(o.X + s.DX - x + 9) + Mathf.Abs(o.Y + s.DY - y);
            if (d < odl) { odl = d; n = o; }
        }
        if (n == null) return;
        m.Usun(n);
        m.Dodaj(n.Obraz.Plik, n.Sprajt.Komorka, n.X, n.Y, n.Z, "#wlaz");
        ObrazWlazu = Gfx.LoadImage("mapy/baza/wlaz.png");
        Mapa = Mapa.Wczytaj("mapy/baza/mapa.json", Skrypt);
        Mapa.WczytajObrazy();
        Mapa.Chodzenie(3);
    }

    // miejsce, w ktorym gracz staje po zejsciu: najblizej drabiny
    public static Vector3 Wejscie()
    {
        foreach (IsoObiekt o in Mapa.Obiekty)
        {
            if (o.Skrypt != "Wlaz") continue;
            for (float d = 0; d < 10; d++)
            {
                var p = new Vector3(o.X, o.Y - 4 - d, o.Z);
                if (Mapa.Swiat.NaviRegion(p) >= 0) return p;
            }
        }
        return new Vector3(20, 4, 1);
    }

    public static void Update()
    {
        for (int i = 0; i < Grzadek; i++) if (Roslina[i] >= 0 && Wiek[i] < Rosnie) Wiek[i] += Time.Delta();
        if (Gra.WBazie) Znaleziska.Laduj(Time.Delta());     // panel sloneczny nad wlazem laduje baterie wykrywacza
    }

    public static void Zapisz()
    {
        string t = "";
        for (int i = 0; i < 3; i++) t += Nasiona[i] + " " + Plony[i] + " " + Znaleziska.Mam[i] + " ";
        for (int i = 0; i < Grzadek; i++) t += Roslina[i] + " " + (int)Wiek[i] + " ";
        t += (int)(Znaleziska.Bateria * 100);
        Directory.CreateDirectory("zapis");
        File.WriteAllText(Plik, t);
    }

    public static void Wczytaj()
    {
        if (!File.Exists(Plik)) return;
        string[] t = File.ReadAllText(Plik).Trim().Split(' ');
        if (t.Length != 9 + 2 * Grzadek && t.Length != 10 + 2 * Grzadek) return;   // stary zapis: bez baterii
        var l = new int[t.Length];
        for (int i = 0; i < t.Length; i++) { int v; if (!int.TryParse(t[i], out v)) return; l[i] = v; }
        for (int i = 0; i < 3; i++) { Nasiona[i] = l[3 * i]; Plony[i] = l[3 * i + 1]; Znaleziska.Mam[i] = l[3 * i + 2]; }
        for (int i = 0; i < Grzadek; i++) { Roslina[i] = l[9 + 2 * i]; Wiek[i] = l[10 + 2 * i]; }
        if (t.Length == 10 + 2 * Grzadek) Znaleziska.Bateria = Mathf.Clamp(l[9 + 2 * Grzadek] / 100f, 0, 1);
    }

    // pasek u gory ekranu w bazie
    public static void Rysuj()
    {
        string t = "";
        for (int i = 0; i < 3; i++) t += Rosliny[i] + ": " + Plony[i] + " (nasiona " + Nasiona[i] + ")   ";
        float tw = Gfx.TextWidth(t, 24);
        Gfx.Alpha(0.6f);
        Gfx.Rect(8, 8, tw + 20, 38, Color.Black);
        Gfx.Alpha(1);
        Gfx.Text(18, 13, t, Color.White, 24);
        Gfx.Alpha(0.6f);
        Gfx.Rect(10, 54, 250, 40, Color.Black);
        Gfx.Alpha(1);
        Znaleziska.RysujBaterie(16, 60);
    }
}
