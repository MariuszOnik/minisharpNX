// IsoMapa – mapy izometryczne z plików: katalog sprajtów (iso.json, rozdział 32) i mapa (mapa.json), obiekty ze skryptami.
// Gra pisze 'using IsoMapa;'; biblioteka leży w lib/IsoMapa (obok folderów projektów) i używa modułu Iso.
//
//   static Mapa mapa;
//   static void Main()   { mapa = Mapa.Wczytaj("mapa.json", Skrypty.Nowy); }
//   static void Update() { mapa.Update(); }
//   static void Draw()   { Gfx.Clear(Color.Black); mapa.Rysuj(); }
//
// Skrypt to klasa pochodna IsoObiekt (Start, Update, Dotkniety, PoUzyciu, PoPodejsciu, PoWejsciu, Rysuj); Skrypty.Nowy to zwykły switch po nazwie:
//   static IsoObiekt Nowy(string nazwa) { switch (nazwa) { case "Drzwi": return new Drzwi(); default: return null; } }
//
// mapa.json: { "Katalog": "iso.json", "Obiekty": [ { "Obraz": "miasto.png", "Komorka": 7, "X": 3, "Y": 4, "Z": 0,
//              "Skrypt": "Dom", "Wlasciwosci": { "nazwa": "Ratusz" } }, ... ] }
// X, Y, Z obiektu to punkt, w którym stoi kotwica sprajta; pudełko sortowania = punkt + (DX, DY, Z) sprajta.
using Iso;
using System.IO;

namespace IsoMapa;

// ---------- katalog sprajtów (iso.json) ----------
public class IsoSprajt
{
    public int Komorka { get; set; }
    public string Nazwa { get; set; }       // opcjonalna (paleta edytora, import FT)
    public float KotwicaX { get; set; }
    public float KotwicaY { get; set; }
    public float DX { get; set; }
    public float DY { get; set; }
    public float Z { get; set; }
    public float SX { get; set; }
    public float SY { get; set; }
    public float SZ { get; set; }
    // opcjonalny prostokąt w obrazku (arkusz z kaflami różnej wielkości); PW = 0: komórka siatki KomorkaSzer x KomorkaWys
    public int PX { get; set; }
    public int PY { get; set; }
    public int PW { get; set; }
    public int PH { get; set; }
    // opcjonalne (katalog kafli FT): rodzaj powierzchni (stone, gravel, metal, wood, water, snow) i dalsze klatki
    // animacji; klatka 0 to sam sprajt, wspólny licznik klatek jak w FreeFT (klatka = licznik % (1 + Klatki.Count))
    public string Powierzchnia { get; set; }
    public List<IsoKlatka> Klatki { get; set; }
}

// klatka animacji kafla: prostokąt w arkuszu Plik (z tego samego iso.json) i jej własna kotwica
public class IsoKlatka
{
    public string Plik { get; set; }
    public int PX { get; set; }
    public int PY { get; set; }
    public int PW { get; set; }
    public int PH { get; set; }
    public float KotwicaX { get; set; }
    public float KotwicaY { get; set; }
}

public class IsoObraz
{
    public string Plik { get; set; }
    public int KomorkaSzer { get; set; }
    public int KomorkaWys { get; set; }
    public float Skala { get; set; }        // 0 (brak w pliku) = 1
    public List<IsoSprajt> Sprajty { get; set; }
}

public class IsoMeta
{
    public float Kafel { get; set; }
    public float Proporcja { get; set; }
    public float Kat { get; set; }
    public float JednostkaZ { get; set; }
    public List<IsoObraz> Obrazy { get; set; }
}

// ---------- plik mapy (mapa.json) ----------
public class ObiektPlik
{
    public string Obraz { get; set; }
    public int Komorka { get; set; }
    public float X { get; set; }
    public float Y { get; set; }
    public float Z { get; set; }
    public string Skrypt { get; set; }
    public Dictionary<string, string> Wlasciwosci { get; set; }
}

public class MapaPlik
{
    public string Katalog { get; set; }
    public List<ObiektPlik> Obiekty { get; set; }
    public PunktPlik Start { get; set; }    // znacznik startu gracza z edytora (null = brak)
}
public class PunktPlik
{
    public float X { get; set; }
    public float Y { get; set; }
    public float Z { get; set; }
}

// ---------- skrypt całej gry ----------
// Klasa w skrypty/ z ": SkryptGlobalny" żyje przez całą grę, niezależnie od mapy (doba, głód, zadania...).
// Gra tworzy ją sama na starcie (edytor map dopisuje ją do Skrypty.Globalne) i woła te metody:
public class SkryptGlobalny
{
    public virtual void Start() { }         // raz, po wczytaniu pierwszej mapy
    public virtual void Update() { }        // co klatkę, na każdej mapie
    public virtual void PoZmianieMapy() { } // gracz jest już na nowej mapie
}

// ---------- obiekt mapy: klasa bazowa skryptów ----------
public class IsoObiekt
{
    public Mapa Mapa;
    public IsoObject Cialo;                 // pudełko w świecie Iso (sortowanie)
    public IsoObraz Obraz;
    public IsoSprajt Sprajt;
    public string Skrypt;                   // nazwa z mapy (null = zwykły obiekt)
    Dictionary<string, string> wlasciwosci;     // powstaje dopiero, gdy potrzebny (mapa ma tysiące zwykłych kafli)
    public Dictionary<string, string> Wlasciwosci
    {
        get { if (wlasciwosci == null) wlasciwosci = new Dictionary<string, string>(); return wlasciwosci; }
        set { wlasciwosci = value; }
    }
    public bool MaWlasciwosci => wlasciwosci != null && wlasciwosci.Count > 0;
    public bool Widoczny = true;
    public float X, Y, Z;                   // punkt kotwicy
    internal int arkusz = -1;               // Gfx.LoadImage obrazu, wczytany przy pierwszym rysowaniu
    public int Arkusz { get { if (arkusz < 0) arkusz = Mapa.Arkusz(Obraz.Plik); return arkusz; } }
    internal bool wystartowal;
    internal bool schowany;                 // dach nad postacią (Mapa.SchowajDach): nie rysuje się

    public virtual void Start() { }
    public virtual void Update() { }
    public virtual void Dotkniety() { }     // stuknięcie palcem
    // zdarzenia z postacią gracza (gra woła Mapa.Zdarzenia co klatkę):
    public virtual void PoUzyciu() { }      // gracz podszedł i użył
    public virtual void PoPodejsciu() { }   // gracz podszedł na Zasieg pól (raz)
    public virtual void PoOdejsciu() { }    // gracz odszedł dalej niż Zasieg
    public virtual void PoWejsciu() { }     // gracz wszedł w pudełko obiektu (strefa, podłoga)
    public virtual void PoWyjsciu() { }     // gracz z niego wyszedł
    public float Zasieg = 6;                // dla PoPodejsciu / PoOdejsciu
    public bool Blokuje = true;             // czy liczy się do chodzenia (po zmianie: Mapa.Chodzenie jeszcze raz)
    internal bool blisko, wSrodku;
    public bool Widac => Widoczny && !schowany;

    // własne rysowanie (np. podświetlenie); domyślnie sam sprajt
    public virtual void Rysuj() { RysujSprajt(); }

    public void RysujSprajt()
    {
        if (!Widoczny || schowany || Sprajt == null) return;
        IsoWorld w = Mapa.Swiat;
        float s = (Obraz.Skala > 0 ? Obraz.Skala : 1) * w.Zoom;
        // to samo co w.ToScreen(X, Y, Z), ale bez tworzenia obiektu dla każdego kafla (tysiące na klatkę)
        Mapa m = Mapa;
        float px = m.ekr0x + m.ekrXx * X + m.ekrYx * Y, py = m.ekr0y + m.ekrXy * X + m.ekrYy * Y + m.ekrZy * Z;
        if (Sprajt.Klatki != null && Sprajt.Klatki.Count > 0)
        {
            // animowany kafel: wspólny licznik mapy wybiera klatkę (0 = sam sprajt)
            int k = Mapa.Licznik % (1 + Sprajt.Klatki.Count);
            if (k > 0)
            {
                IsoKlatka kl = Sprajt.Klatki[k - 1];
                Gfx.ImagePart(Mapa.Arkusz(kl.Plik), kl.PX, kl.PY, kl.PW, kl.PH, px - kl.KotwicaX * s, py - kl.KotwicaY * s, s);
                return;
            }
        }
        if (Sprajt.PW > 0)          // prostokąt wprost: 'out' niżej też tworzy obiekty
        {
            Gfx.ImagePart(Arkusz, Sprajt.PX, Sprajt.PY, Sprajt.PW, Sprajt.PH, px - Sprajt.KotwicaX * s, py - Sprajt.KotwicaY * s, s);
            return;
        }
        int sx, sy, sw, sh;
        Mapa.Prostokat(this, out sx, out sy, out sw, out sh);
        Gfx.ImagePart(Arkusz, sx, sy, sw, sh, px - Sprajt.KotwicaX * s, py - Sprajt.KotwicaY * s, s);
    }

    public void Przesun(float x, float y, float z)
    {
        X = x; Y = y; Z = z;
        Cialo.MoveTo(x + Sprajt.DX, y + Sprajt.DY, z + Sprajt.Z);
    }
    public void PrzesunO(float dx, float dy, float dz) { Przesun(X + dx, Y + dy, Z + dz); }

    // inny sprajt z tego samego obrazu (drzwi otwarte / zamknięte, auto w innym kierunku); pudełko idzie za nim
    public void ZmienSprajt(int komorka)
    {
        IsoSprajt s = Mapa.Znajdz(Obraz, komorka);
        if (s == null) throw new ArgumentException("no sprite " + komorka + " in " + Obraz.Plik);
        Sprajt = s;
        Cialo.Resize(s.SX, s.SY, s.SZ);
        Przesun(X, Y, Z);
    }

    public string Wlasciwosc(string klucz, string domyslnie = "")
    {
        string v;
        return wlasciwosci != null && wlasciwosci.TryGetValue(klucz, out v) ? v : domyslnie;
    }
}

// ---------- mapa ----------
public class Mapa
{
    public IsoWorld Swiat;
    public IsoMeta Katalog;
    public List<IsoObiekt> Obiekty = new List<IsoObiekt>();
    public string Plik => plik;             // ścieżka mapa.json, z której wczytana ("" = zrobiona w kodzie)
    public bool MaStart;                    // mapa ma znacznik startu gracza (edytor: "Start gracza")
    public Vector3 Start;                   // róg pola startu (jak w edytorze)
    public int Widoczne;                    // ile obiektów narysował ostatni Rysuj()
    public float Margines = 300;            // o tyle pikseli poza ekranem szuka obiektów (wysokie obrazki)
    public float KlatkiNaSekunde = 10;      // animacje kafli (woda, maź): tempo wspólnego licznika
    public int Licznik;                     // wspólny licznik klatek animacji (liczony w Rysuj)
    internal float ekr0x, ekr0y, ekrXx, ekrXy, ekrYx, ekrYy, ekrZy;     // rzut na ekran w tej klatce (Przelicz)
    string folder;                          // folder katalogu: tam leżą obrazy
    string katalogPlik;
    Dictionary<string, int> arkusze = new Dictionary<string, int>();
    Dictionary<string, IsoObraz> obrazy = new Dictionary<string, IsoObraz>();
    Dictionary<string, Dictionary<int, IsoSprajt>> sprajty = new Dictionary<string, Dictionary<int, IsoSprajt>>();   // obraz -> komórka -> sprajt
    List<IsoObiekt> skryptowe = new List<IsoObiekt>();
    List<IsoObject> ostatnie = new List<IsoObject>();
    Dictionary<int, IsoObiekt> poId = new Dictionary<int, IsoObiekt>();
    Func<string, IsoObiekt> skrypty;
    string plik = "";                       // skąd wczytana (do komunikatów)
    // skrypty z mapy, których gra nie zna (literówka, brak pliku w skrypty/, mapa bez nich w grze):
    // obiekt zostaje zwykłym kaflem, a nazwa trafia tu i do konsoli; gra może je pokazać na ekranie
    public List<string> NieznaneSkrypty = new List<string>();

    // pusta mapa z katalogiem sprajtów (ścieżka iso.json)
    public static Mapa Nowa(string katalog, Func<string, IsoObiekt> skrypty = null)
    {
        var m = new Mapa();
        m.skrypty = skrypty;
        m.katalogPlik = katalog;
        m.Katalog = JsonSerializer.Deserialize<IsoMeta>(File.ReadAllText(katalog));
        if (m.Katalog.Proporcja <= 0) m.Katalog.Proporcja = 0.5f;
        if (m.Katalog.Kat == 0) m.Katalog.Kat = 45;
        if (m.Katalog.Kafel <= 0) m.Katalog.Kafel = 32;
        if (m.Katalog.JednostkaZ <= 0) m.Katalog.JednostkaZ = 32;
        m.Swiat = new IsoWorld(m.Katalog.Kafel, m.Katalog.Proporcja, m.Katalog.Kat, m.Katalog.JednostkaZ);
        m.folder = Folder(katalog);
        foreach (IsoObraz o in m.Katalog.Obrazy)
        {
            m.obrazy[o.Plik] = o;
            var d = new Dictionary<int, IsoSprajt>();
            if (o.Sprajty != null) foreach (IsoSprajt s in o.Sprajty) d[s.Komorka] = s;
            m.sprajty[o.Plik] = d;
        }
        m.Swiat.CameraX = Gfx.Width() / 2;
        m.Swiat.CameraY = Gfx.Height() / 2;
        return m;
    }

    // mapa z pliku; skrypty: nazwa skryptu -> nowy obiekt (null = zwykły obiekt)
    public static Mapa Wczytaj(string sciezka, Func<string, IsoObiekt> skrypty = null)
    {
        MapaPlik p = JsonSerializer.Deserialize<MapaPlik>(File.ReadAllText(sciezka));
        string dir = Folder(sciezka);
        Mapa m = Nowa(dir + (p.Katalog ?? "iso.json"), skrypty);
        m.plik = sciezka;
        if (p.Start != null) { m.MaStart = true; m.Start = new Vector3(p.Start.X, p.Start.Y, p.Start.Z); }
        if (p.Obiekty != null)
            foreach (ObiektPlik o in p.Obiekty)
            {
                IsoObiekt ob = m.Dodaj(o.Obraz, o.Komorka, o.X, o.Y, o.Z, o.Skrypt);
                if (o.Wlasciwosci != null) ob.Wlasciwosci = o.Wlasciwosci;
            }
        m.Wysrodkuj();
        return m;
    }

    public void Zapisz(string sciezka)
    {
        var p = new MapaPlik();
        string dir = Folder(sciezka);
        p.Katalog = katalogPlik.StartsWith(dir) ? katalogPlik.Substring(dir.Length) : katalogPlik;
        p.Obiekty = new List<ObiektPlik>();
        foreach (IsoObiekt o in Obiekty)
        {
            var f = new ObiektPlik();
            f.Obraz = o.Obraz.Plik; f.Komorka = o.Sprajt.Komorka;
            f.X = o.X; f.Y = o.Y; f.Z = o.Z;
            f.Skrypt = o.Skrypt;
            f.Wlasciwosci = o.MaWlasciwosci ? o.Wlasciwosci : null;
            p.Obiekty.Add(f);
        }
        var op = new JsonSerializerOptions();
        op.DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull;
        File.WriteAllText(sciezka, JsonSerializer.Serialize(p, op));
    }

    public IsoObiekt Dodaj(string obraz, int komorka, float x, float y, float z, string skrypt = null)
    {
        IsoObraz im;
        if (!obrazy.TryGetValue(obraz, out im)) throw new ArgumentException("no image " + obraz + " in the catalogue");
        IsoSprajt s = Znajdz(im, komorka);
        if (s == null) throw new ArgumentException("no sprite " + komorka + " in " + obraz);
        IsoObiekt o = null;
        if (skrypt != null && skrypt != "" && skrypty != null)
        {
            o = skrypty(skrypt);
            if (o == null && !NieznaneSkrypty.Contains(skrypt))
            {
                NieznaneSkrypty.Add(skrypt);
                Console.WriteLine("Mapa " + plik + ": nieznany skrypt " + skrypt + " (obiekt bez skryptu)");
            }
        }
        if (o == null) o = new IsoObiekt();
        o.Mapa = this; o.Obraz = im; o.Sprajt = s;
        o.Skrypt = skrypt == "" ? null : skrypt;
        o.X = x; o.Y = y; o.Z = z;
        // obiekty ze skryptem mogą się ruszać, reszta jest sortowana raz (tysiące kafli dalej płynnie)
        o.Cialo = Swiat.Add(x + s.DX, y + s.DY, z + s.Z, s.SX, s.SY, s.SZ, o.Skrypt != null);
        o.Cialo.Tag = o;
        Obiekty.Add(o);
        if (o.Skrypt != null) skryptowe.Add(o);
        return o;
    }

    public void Usun(IsoObiekt o)
    {
        Swiat.Remove(o.Cialo);
        Obiekty.Remove(o);
        skryptowe.Remove(o);
    }

    // sam Start (raz) i Update obiektów ze skryptem, bez stuknięć
    public void UpdateSkryptow()
    {
        for (int i = 0; i < skryptowe.Count; i++)
        {
            IsoObiekt o = skryptowe[i];
            if (!o.wystartowal) { o.wystartowal = true; o.Start(); }
            o.Update();
        }
    }

    // ile pól od postaci (róg p, a x a pól) do obiektu; float.MaxValue = na innym piętrze
    public float Odleglosc(Vector3 p, int postac, IsoObiekt o)
    {
        IsoObject c = o.Cialo;
        float gora = c.Z + (o.Sprajt != null ? o.Sprajt.SZ : c.SizeZ);
        if (p.z + 8 <= c.Z || p.z >= gora + 2) return float.MaxValue;
        float dx = Mathf.Max(c.X - p.x - postac, p.x - c.X - c.SizeX);
        float dy = Mathf.Max(c.Y - p.y - postac, p.y - c.Y - c.SizeY);
        float d = Mathf.Max(dx, dy);
        return d > 0 ? d : 0;
    }

    // najbliższy obiekt ze skryptem w zasięgu (null = nie ma)
    public IsoObiekt NajblizszySkrypt(Vector3 p, int postac, float zasieg)
    {
        IsoObiekt n = null;
        foreach (IsoObiekt o in skryptowe)
        {
            float d = Odleglosc(p, postac, o);
            if (!o.Widac || d > zasieg) continue;
            zasieg = d; n = o;
        }
        return n;
    }

    // PoPodejsciu, PoOdejsciu, PoWejsciu, PoWyjsciu dla gracza stojącego w p; wołać co klatkę
    public void Zdarzenia(Vector3 p, int postac)
    {
        for (int i = 0; i < skryptowe.Count; i++)
        {
            IsoObiekt o = skryptowe[i];
            if (!o.wystartowal) continue;
            IsoObject c = o.Cialo;
            float d = Odleglosc(p, postac, o);
            bool blisko = d <= o.Zasieg;
            bool wSrodku = d == 0 && p.x + postac > c.X && p.x < c.X + c.SizeX && p.y + postac > c.Y && p.y < c.Y + c.SizeY;
            if (blisko != o.blisko) { o.blisko = blisko; if (blisko) o.PoPodejsciu(); else o.PoOdejsciu(); }
            if (wSrodku != o.wSrodku) { o.wSrodku = wSrodku; if (wSrodku) o.PoWejsciu(); else o.PoWyjsciu(); }
        }
    }

    // Start (raz) i Update obiektów ze skryptem; stuknięcie (nie w okno Gui) = Dotkniety najbliższego obiektu ze skryptem
    public void Update()
    {
        UpdateSkryptow();
        if (Input.Touched() && !Gui.ZajmujeDotyk())
        {
            IsoObiekt o = Pod(Input.TouchX(), Input.TouchY(), true);
            if (o != null) o.Dotkniety();
        }
    }

    // kamera i zoom tej klatki: ekran = ekr0 + X * ekrX + Y * ekrY + Z * ekrZ
    void Przelicz()
    {
        Vector2 o = Swiat.ToScreen(0, 0, 0), x = Swiat.ToScreen(1, 0, 0), y = Swiat.ToScreen(0, 1, 0), z = Swiat.ToScreen(0, 0, 1);
        ekr0x = o.x; ekr0y = o.y;
        ekrXx = x.x - o.x; ekrXy = x.y - o.y;
        ekrYx = y.x - o.x; ekrYy = y.y - o.y;
        ekrZy = z.y - o.y;
    }

    // wczytuje od razu wszystkie obrazki użyte na mapie (inaczej każdy wczytuje się, gdy pierwszy raz widać jego kafel,
    // i gra wtedy na chwilę staje)
    public void WczytajObrazy()
    {
        foreach (IsoObiekt o in Obiekty)
        {
            int a = o.Arkusz;
            if (o.Sprajt.Klatki != null) foreach (IsoKlatka k in o.Sprajt.Klatki) a = Arkusz(k.Plik);
        }
    }

    public void Rysuj()
    {
        Przelicz();
        Licznik = (int)(Time.Millis() * KlatkiNaSekunde / 1000);
        float m = Margines * Swiat.Zoom;
        ostatnie = Swiat.Sort(-m, -m, Gfx.Width() + 2 * m, Gfx.Height() + 2 * m);
        Widoczne = ostatnie.Count;
        foreach (IsoObject c in ostatnie) ((IsoObiekt)c.Tag).Rysuj();
    }

    // obiekt, którego obrazek jest pod punktem ekranu (najbliższy, z ostatniego Rysuj); tylkoSkrypty: pomija zwykłe
    public IsoObiekt Pod(float x, float y, bool tylkoSkrypty = false)
    {
        for (int i = ostatnie.Count - 1; i >= 0; i--)
        {
            IsoObiekt o = (IsoObiekt)ostatnie[i].Tag;
            if (!o.Widoczny || o.schowany || o.Sprajt == null || (tylkoSkrypty && o.Skrypt == null)) continue;
            float s = (o.Obraz.Skala > 0 ? o.Obraz.Skala : 1) * Swiat.Zoom;
            Vector2 p = Swiat.ToScreen(o.X, o.Y, o.Z);
            int sx, sy, sw, sh;
            Prostokat(o, out sx, out sy, out sw, out sh);
            float l = p.x - o.Sprajt.KotwicaX * s, t = p.y - o.Sprajt.KotwicaY * s;
            if (x >= l && x < l + sw * s && y >= t && y < t + sh * s) return o;
        }
        return null;
    }

    // pole siatki pod punktem ekranu na wysokości z: róg pola (liczby całkowite) – do wstawiania z przyciąganiem
    public Vector3 Pole(float ekranX, float ekranY, float z = 0)
    {
        Vector3 p = Swiat.FromScreen(ekranX, ekranY, z);
        return new Vector3(Mathf.Floor(p.x) + 0, Mathf.Floor(p.y) + 0, z);   // + 0: bez "-0"
    }

    // "a/b/mapa.json" -> "a/b/" (z ukośnikiem na końcu), "mapa.json" -> ""
    static string Folder(string sciezka)
    {
        for (int i = sciezka.Length - 1; i >= 0; i--)
            if (sciezka[i] == '/' || sciezka[i] == '\\') return sciezka.Substring(0, i + 1);
        return "";
    }

    // kamera na środek obiektów
    public void Wysrodkuj()
    {
        if (Obiekty.Count == 0) return;
        float sx = 0, sy = 0, sz = 0;
        foreach (IsoObiekt o in Obiekty) { sx += o.X; sy += o.Y; sz += o.Z; }
        int n = Obiekty.Count;
        Vector2 p = Swiat.ToScreen(sx / n, sy / n, sz / n);
        Swiat.CameraX += Gfx.Width() / 2 - p.x;
        Swiat.CameraY += Gfx.Height() / 2 - p.y;
    }

    // ---------- chodzenie (moduł Iso: mapa chodzenia jak FreeFT, prostokąty, drabiny FT, A*) ----------
    public int Obszary;                     // ile osobnych obszarów (po Chodzenie)

    // liczy, gdzie postać o boku 'postac' pól może stać i chodzić (FT: człowiek 3); po zmianie mapy wołać jeszcze raz
    public int Chodzenie(int postac = 3)
    {
        Swiat.NaviClear();
        foreach (IsoObiekt o in Obiekty)
        {
            IsoSprajt s = o.Sprajt;
            if (s == null || (o.Skrypt != null && !o.Blokuje)) continue;      // np. otwarte drzwi
            Swiat.NaviAdd(o.X + s.DX, o.Y + s.DY, o.Z + s.Z, s.SX, s.SY, s.SZ, s.Nazwa);
        }
        Obszary = Swiat.NaviBuild(postac);
        return Obszary;
    }

    // droga od - do (pierwszy punkt = start); pusta lista = nie dojdzie
    public List<Vector3> Droga(Vector3 skad, Vector3 dokad) { return Swiat.FindPath(skad, dokad); }

    // najwyższe miejsce do stania pod punktem ekranu (stuknięcie); false = nic tam nie ma
    public bool MiejscePod(float ekranX, float ekranY, out Vector3 p) { return Swiat.NaviPick(ekranX, ekranY, out p); }

    // ---------- dach nad głową ----------
    List<IsoObject> dach = new List<IsoObject>(), nowyDach = new List<IsoObject>();
    int dachX = -99999, dachY, dachZ;
    public float DachOd = float.MaxValue;   // wysokość, od której coś jest schowane (nic: float.MaxValue)

    // chowa dach i piętra nad postacią stojącą w p (a x a pól) i pokazuje poprzednie; wołać co klatkę
    public void SchowajDach(Vector3 p, int postac = 3)
    {
        int x = Mathf.FloorToInt(p.x), y = Mathf.FloorToInt(p.y), z = Mathf.FloorToInt(p.z);
        if (x == dachX && y == dachY && z == dachZ) return;
        dachX = x; dachY = y; dachZ = z;
        if (!Swiat.Roof(p, postac, nowyDach)) return;
        foreach (IsoObject c in dach) ((IsoObiekt)c.Tag).schowany = false;
        DachOd = float.MaxValue;
        foreach (IsoObject c in nowyDach)
        {
            IsoObiekt o = (IsoObiekt)c.Tag;
            o.schowany = true;
            if (c.Z < DachOd) DachOd = c.Z;
        }
        var t = dach; dach = nowyDach; nowyDach = t;
    }

    // zoom wokół punktu ekranu (np. środka)
    public void Zoom(float z, float wokolX, float wokolY)
    {
        Swiat.CameraX = wokolX + (Swiat.CameraX - wokolX) * z / Swiat.Zoom;
        Swiat.CameraY = wokolY + (Swiat.CameraY - wokolY) * z / Swiat.Zoom;
        Swiat.Zoom = z;
    }

    public IsoObraz Obraz(string plik) { IsoObraz o; return obrazy.TryGetValue(plik, out o) ? o : null; }

    public IsoSprajt Znajdz(IsoObraz im, int komorka)
    {
        IsoSprajt s;
        return sprajty[im.Plik].TryGetValue(komorka, out s) ? s : null;
    }

    public int Arkusz(string plik)
    {
        int a;
        if (!arkusze.TryGetValue(plik, out a)) { a = Gfx.LoadImage(folder + plik); arkusze[plik] = a; }
        return a;
    }

    // gdzie w obrazku leży sprajt obiektu
    public void Prostokat(IsoObiekt o, out int x, out int y, out int w, out int h)
    {
        ProstokatSprajtu(o.Obraz, o.Sprajt, out x, out y, out w, out h);
    }

    // to samo dla sprajta z katalogu (np. paleta edytora)
    public void ProstokatSprajtu(IsoObraz im, IsoSprajt s, out int x, out int y, out int w, out int h)
    {
        if (s.PW > 0) { x = s.PX; y = s.PY; w = s.PW; h = s.PH; return; }
        int kol = Math.Max(1, Gfx.ImageWidth(Arkusz(im.Plik)) / im.KomorkaSzer);
        x = (s.Komorka % kol) * im.KomorkaSzer; y = (s.Komorka / kol) * im.KomorkaWys;
        w = im.KomorkaSzer; h = im.KomorkaWys;
    }
}
