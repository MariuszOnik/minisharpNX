// Animacja: animowany zasob wyeksportowany w Studiu (Menu -> Zasoby -> sprajt .spr -> Eksportuj).
// Format neutralny (ten sam dla FT, Kenney i wlasnej grafiki): zasoby/<folder>/<nazwa>.json + arkusze PNG.
//   Ramki: wycinek arkusza + punkt (PX, PY) = miejsce, ktore stoi w rogu obiektu na ziemi.
//   Animacje: Kierunki x Ramek klatek od Pierwsza; Kroki = klatka, czas w ms, zdarzenia (np. "krok L", "strzal").
// OdtwarzaczAnim gra kroki i woła NaZdarzenie(nazwa) przy klatce, do ktorej zdarzenie jest przypiete.
using Iso;
using IsoMapa;
using System.IO;
using System.Text.Json;

class AnimRamka
{
    public int A { get; set; }
    public int X { get; set; }
    public int Y { get; set; }
    public int W { get; set; }
    public int H { get; set; }
    public int PX { get; set; }
    public int PY { get; set; }
}

class AnimZdarzenie
{
    public string Nazwa { get; set; }
    public List<int> P { get; set; }
    public string Plik { get; set; }        // dzwiek: zasoby/dzwieki/<Plik>.wav albo <Plik>1.wav, <Plik>2.wav... (losowy)
}

// Dzwieki zdarzen: wczytane raz, wariant losowy (FT: deathclawattack1..3)
static class Dzwieki
{
    public static string Folder = "zasoby/dzwieki/";
    static Dictionary<string, List<int>> wczytane = new Dictionary<string, List<int>>();

    // gra jeden wariant; zwraca dzwiek (Audio) albo -1. Dluzszy niz 3 s to nagranie calego ruchu (FT: walk = 16 s),
    // nie pojedynczy krok: gdy juz gra, nie zaczyna sie od nowa (inaczej naklada sie co krok)
    public static int Zagraj(string plik)
    {
        if (plik == null || plik == "") return -1;
        List<int> l;
        if (!wczytane.TryGetValue(plik, out l))
        {
            l = new List<int>();
            if (File.Exists(Folder + plik + ".wav")) l.Add(Audio.Load(Folder + plik + ".wav"));
            for (int i = 1; i <= 9; i++)
                if (File.Exists(Folder + plik + i + ".wav")) l.Add(Audio.Load(Folder + plik + i + ".wav"));
            wczytane[plik] = l;
        }
        if (l.Count == 0) return -1;
        foreach (int s in l) if (Dlugi(s) && Audio.Playing(s)) return -1;
        int k = Random.Next(l.Count);
        Audio.Play(l[k]);
        return l[k];
    }

    public static bool Dlugi(int s) { return s >= 0 && Audio.Length(s) > 3; }
}

class AnimKrok
{
    public int Klatka { get; set; }
    public int Czas { get; set; }
    public List<AnimZdarzenie> Zdarzenia { get; set; }
}

class AnimOpis
{
    public string Nazwa { get; set; }
    public int Kierunki { get; set; }
    public int Ramek { get; set; }
    public int Pierwsza { get; set; }
    public bool Petla { get; set; }
    public int Skok { get; set; }
    public List<AnimKrok> Kroki { get; set; }
}

class AnimPudlo
{
    public int X { get; set; }
    public int Y { get; set; }
    public int Z { get; set; }
}

class AnimPlik
{
    public string Zrodlo { get; set; }
    public List<string> Arkusze { get; set; }
    public List<AnimRamka> Ramki { get; set; }
    public AnimPudlo Pudlo { get; set; }
    public List<AnimOpis> Animacje { get; set; }
}

class AnimZasob
{
    public AnimPlik Plik;
    string folder;
    int[] obrazy;                       // arkusze wczytywane dopiero, gdy klatka z nich jest potrzebna (0 = jeszcze nie)

    // sciezka bez rozszerzenia, np. "zasoby/critters/deathclaw"; null = nie ma pliku
    public static AnimZasob Wczytaj(string sciezka)
    {
        if (!File.Exists(sciezka + ".json")) return null;
        var z = new AnimZasob();
        z.Plik = JsonSerializer.Deserialize<AnimPlik>(File.ReadAllText(sciezka + ".json"));
        int k = sciezka.Length - 1;
        while (k >= 0 && sciezka[k] != '/') k--;
        z.folder = k < 0 ? "" : sciezka.Substring(0, k + 1);
        z.obrazy = new int[z.Plik.Arkusze.Count];
        // dzwieki leza obok folderu zasobu: zasoby/critters/x.json -> zasoby/dzwieki/
        int j = k - 1;
        while (j >= 0 && sciezka[j] != '/') j--;
        Dzwieki.Folder = (j < 0 ? "" : sciezka.Substring(0, j + 1)) + "dzwieki/";
        return z;
    }

    public AnimOpis Wez(string nazwa)
    {
        if (Plik.Animacje == null) return null;
        string n = nazwa.ToLower();
        foreach (AnimOpis a in Plik.Animacje) if (a.Nazwa.ToLower() == n) return a;
        return null;
    }

    // arkusze animacji wczytane od razu (inaczej przy pierwszej klatce, a to na konsoli chwila)
    public void Przygotuj(string nazwa)
    {
        AnimOpis a = Wez(nazwa);
        if (a == null) return;
        for (int i = a.Pierwsza; i < a.Pierwsza + a.Kierunki * a.Ramek && i < Plik.Ramki.Count; i++)
        {
            int k = Plik.Ramki[i].A;
            if (obrazy[k] == 0) obrazy[k] = Gfx.LoadImage(folder + Plik.Arkusze[k]);
        }
    }

    // ramka i tak, zeby jej punkt byl w (x, y)
    public void Rysuj(int i, float x, float y, float s)
    {
        AnimRamka r = Plik.Ramki[i];
        if (obrazy[r.A] == 0) obrazy[r.A] = Gfx.LoadImage(folder + Plik.Arkusze[r.A]);
        Gfx.ImagePart(obrazy[r.A], r.X, r.Y, r.W, r.H, x - r.PX * s, y - r.PY * s, s);
    }
}

class OdtwarzaczAnim
{
    public AnimZasob Zasob;
    public AnimOpis Anim;
    public bool Koniec;                     // animacja bez petli doszla do ostatniego kroku
    public float Skala = 1;                 // Kenney rysuje pole 256 px szerokie, FT duzo mniejsze
    public Action<AnimZdarzenie> NaZdarzenie;   // zdarzenie z kroku, ktory sie wlasnie zaczal (dzwiek z Plik gra sam)
    int krok;
    float czas;                             // ms w biezacym kroku
    List<int> dlugie = new List<int>();     // dlugie nagrania (chod) tej animacji: cichna przy zmianie animacji

    public OdtwarzaczAnim(AnimZasob z) { Zasob = z; }

    public bool Graj(string nazwa)
    {
        AnimOpis a = Zasob.Wez(nazwa);
        if (a == null) return false;
        if (a == Anim && !Koniec) return true;
        if (a != Anim) { foreach (int s in dlugie) Audio.Stop(s); dlugie.Clear(); }   // chod ucicha, gdy stwor przestaje isc
        Anim = a; krok = 0; czas = 0; Koniec = false;
        Zdarzenia();
        return true;
    }

    void Zdarzenia()
    {
        List<AnimZdarzenie> l = Anim.Kroki[krok].Zdarzenia;
        if (l == null) return;
        foreach (AnimZdarzenie e in l)
        {
            if (e.Plik != null && e.Plik != "")
            {
                int s = Dzwieki.Zagraj(e.Plik);
                if (Dzwieki.Dlugi(s)) dlugie.Add(s);
            }
            if (NaZdarzenie != null) NaZdarzenie(e);
        }
    }

    public void Update(float dt)
    {
        if (Anim == null || Koniec) return;
        czas += dt * 1000;
        for (int straz = 0; straz < 64 && czas >= Anim.Kroki[krok].Czas; straz++)
        {
            czas -= Anim.Kroki[krok].Czas;
            if (krok + 1 < Anim.Kroki.Count) krok++;
            else if (Anim.Petla) krok = Anim.Skok;
            else { Koniec = true; return; }
            Zdarzenia();
        }
    }

    // (x, y, z) = rog obiektu na ziemi
    public void Rysuj(IsoWorld w, float x, float y, float z, int kierunek)
    {
        if (Anim == null) return;
        int d = ((kierunek % Anim.Kierunki) + Anim.Kierunki) % Anim.Kierunki;
        Vector2 p = w.ToScreen(x, y, z);
        Zasob.Rysuj(Anim.Pierwsza + d * Anim.Ramek + Anim.Kroki[krok].Klatka, p.x, p.y, w.Zoom * Skala);
    }
}

// obiekt mapy z animacja z zasobu (pudelko z pliku, sortuje sie z reszta mapy jak postac)
class Stwor : MapObject
{
    public OdtwarzaczAnim Odt;
    public int Kierunek;
    int bx = 3, by = 3, bz = 3;

    public static Stwor Nowy(Mapa mapa, AnimZasob z, float x, float y, float zz)
    {
        var o = new Stwor();
        o.Map = mapa;
        o.Script = "Stwor";
        o.Odt = new OdtwarzaczAnim(z);
        if (z.Plik.Pudlo != null) { o.bx = z.Plik.Pudlo.X; o.by = z.Plik.Pudlo.Y; o.bz = z.Plik.Pudlo.Z; }
        o.X = x; o.Y = y; o.Z = zz;
        // cialo od razu na miejscu (MoveTo z (0,0,0) zatrzymuje sie na pierwszej przeszkodzie po drodze)
        o.Body = mapa.Swiat.Add(x + 0.2f, y + 0.2f, zz + 1.05f, o.bx - 0.4f, o.bz - 0.4f, o.by, true);
        o.Body.Tag = o;
        return o;
    }

    public override void Update() { Odt.Update(Time.Delta()); }

    public override void Draw()
    {
        if (!IsShown) return;
        Odt.Rysuj(Map.Swiat, X, Y, Z, Kierunek);
    }
}
