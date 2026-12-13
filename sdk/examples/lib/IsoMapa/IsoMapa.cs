// IsoMapa – mapy izometryczne z plików: katalog sprajtów (iso.json, rozdział 32) i mapa (mapa.json), obiekty ze skryptami.
// Gra pisze 'using IsoMapa;'; biblioteka leży w lib/IsoMapa (obok folderów projektów) i używa modułu Iso.
//
//   static Mapa mapa;
//   static void Main()   { mapa = Mapa.Wczytaj("mapa.json", Skrypty.Nowy); }
//   static void Update() { mapa.Update(); }
//   static void Draw()   { Gfx.Clear(Color.Black); mapa.Rysuj(); }
//
// Skrypt to klasa pochodna MapObject (Start, Update, OnTouch, OnUse, OnNear, OnEnter, Draw) i może słuchać zdarzeń (Events, niżej); Skrypty.Nowy to zwykły switch po nazwie:
//   static MapObject Nowy(string nazwa) { switch (nazwa) { case "Drzwi": return new Drzwi(); default: return null; } }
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
    public PunktPlik Pudlo { get; set; }    // strefa: samo pudełko X x Y x Z, bez obrazka (wtedy Obraz i Komorka puste)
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

// ---------- zdarzenia: skrypty rozmawiają ze sobą, nie wiedząc o sobie nawzajem ----------
//   Events.On("alarm", d => IsVisible = false);    słuchaj (zwraca numer do Events.Off)
//   Events.Emit("alarm", this);                  ogłoś; d w słuchaczu to te dane (albo null)
// W skrypcie obiektu lepiej On("alarm", d => ...): obiekt sam przestaje słuchać, gdy zniknie z mapy (Mapa.Usun).
// Silnik sam ogłasza zdarzenia z listy Ev; dane to obiekt, którego dotyczą:
//   Events.On(Ev.Use, d => { if (d is Drzwi) Game.Say("ktoś użył drzwi"); });
public static class Ev
{
    public const string Use = "use";                // gracz użył obiektu (MapObject)
    public const string Touch = "touch";            // stuknięcie w obiekt (MapObject)
    public const string Enter = "enter";            // gracz wszedł w pudełko obiektu, np. strefę (MapObject)
    public const string Exit = "exit";              // gracz z niego wyszedł (MapObject)
    public const string MapChanged = "mapchanged";  // gracz jest na nowej mapie (Mapa)

    public static bool Silnika(string nazwa)
    {
        return nazwa == Use || nazwa == Touch || nazwa == Enter || nazwa == Exit || nazwa == MapChanged;
    }
}

public class Sluchacz
{
    public int Id;
    public string Nazwa;
    public Action<object> Akcja;
    public object Wlasciciel;               // obiekt mapy (Events.OffAll przy Mapa.Usun) albo null
    public bool Aktywny = true;
}

public static class Events
{
    static Dictionary<string, List<Sluchacz>> sluchacze = new Dictionary<string, List<Sluchacz>>();
    static Dictionary<int, Sluchacz> poId = new Dictionary<int, Sluchacz>();
    static List<string> ostrzezone = new List<string>();
    static int nastepny = 1;
    // gra podpina tu swoje ostrzeżenie na ekranie (Game.Warn); bez tego ostrzeżenia idą tylko do konsoli
    public static Action<string> Warn;
    // podgląd: woła się przy każdym Emit (nazwa, dane, ilu słuchało), np. lista zdarzeń na ekranie
    public static Action<string, object, int> Log;

    public static int On(string name, Action<object> action, object owner = null)
    {
        var s = new Sluchacz();
        s.Id = nastepny++; s.Nazwa = name; s.Akcja = action; s.Wlasciciel = owner;
        List<Sluchacz> l;
        if (!sluchacze.TryGetValue(name, out l)) { l = new List<Sluchacz>(); sluchacze[name] = l; }
        l.Add(s);
        poId[s.Id] = s;
        return s.Id;
    }

    public static void Off(int id)
    {
        Sluchacz s;
        if (!poId.TryGetValue(id, out s)) return;
        s.Aktywny = false;
        poId.Remove(id);
        sluchacze[s.Nazwa].Remove(s);
    }

    // wszystko, czego słuchał ten obiekt (Mapa.Usun woła to sama)
    public static void OffAll(object owner)
    {
        if (owner == null) return;
        var ids = new List<int>();
        foreach (Sluchacz s in poId.Values) if (s.Wlasciciel == owner) ids.Add(s.Id);
        foreach (int id in ids) Off(id);
    }

    // ilu słucha zdarzenia
    public static int Count(string name)
    {
        List<Sluchacz> l;
        return sluchacze.TryGetValue(name, out l) ? l.Count : 0;
    }

    // ogłasza zdarzenie wszystkim słuchaczom; zwraca, ilu ich było. Własne zdarzenie bez słuchaczy (literówka?)
    // daje ostrzeżenie (raz na nazwę). Błąd w słuchaczu też jest ostrzeżeniem, a pozostali słuchacze i tak słyszą.
    public static int Emit(string name, object data = null)
    {
        List<Sluchacz> l;
        var kopia = new List<Sluchacz>();          // słuchacz może dopisać albo wypisać innych w trakcie
        if (sluchacze.TryGetValue(name, out l)) kopia.AddRange(l);
        int n = 0;
        foreach (Sluchacz s in kopia)
        {
            if (!s.Aktywny) continue;
            n++;
            try { s.Akcja(data); }
            catch (Exception e) { Ostrzez("zdarzenie \"" + name + "\": " + e.Message); }
        }
        if (n == 0 && !Ev.Silnika(name) && !ostrzezone.Contains(name))
        {
            ostrzezone.Add(name);
            Ostrzez("nikt nie slucha zdarzenia \"" + name + "\" (literowka?)");
        }
        if (Log != null) Log(name, data, n);
        return n;
    }

    internal static void Ostrzez(string t)
    {
        if (Warn != null) Warn(t); else Console.WriteLine("UWAGA: " + t);
    }
}

// ---------- skrypt całej gry ----------
// Klasa w skrypty/ z ": GameScript" żyje przez całą grę, niezależnie od mapy (doba, głód, zadania...).
// Gra tworzy ją sama na starcie (edytor map dopisuje ją do Skrypty.Globalne) i woła te metody:
public class GameScript
{
    public virtual void Start() { }         // raz, po wczytaniu pierwszej mapy
    public virtual void Update() { }        // co klatkę, na każdej mapie
    public virtual void OnMapChanged() { } // gracz jest już na nowej mapie
    public virtual void Draw() { }          // co klatkę, na wierzchu mapy (napisy, liczniki)
}

// ---------- obiekt mapy: klasa bazowa skryptów ----------
public class MapObject
{
    public Mapa Map;                        // mapa, na której jest obiekt
    public IsoObject Body;                 // pudełko w świecie Iso (sortowanie)
    public IsoObraz Obraz;
    public IsoSprajt Sprite;
    public string Script;                   // nazwa skryptu z mapy (null = zwykły obiekt)
    public bool IsStatic => Script == null;
    internal bool _zone;
    public bool IsZone => _zone;            // strefa z edytora: samo pudełko (Body), bez obrazka
    // nazwa nadana w edytorze (właściwość "nazwa"), po niej inne skrypty znajdują ten obiekt: Map.Find("drzwi_wschod")
    public string Name => Prop("nazwa");     // zwykły kafel bez skryptu: silnik sortuje go raz, nie rusza się
    Dictionary<string, string> _props;     // powstaje dopiero, gdy potrzebny (mapa ma tysiące zwykłych kafli)
    public Dictionary<string, string> Props
    {
        get { if (_props == null) _props = new Dictionary<string, string>(); return _props; }
        set { _props = value; }
    }
    public bool HasProps => _props != null && _props.Count > 0;
    public bool IsVisible = true;
    public float X, Y, Z;                   // punkt kotwicy; skrypt może je zmieniać wprost (this.Z += 10), pudełko dogoni najpóźniej w następnej klatce
    // pozycja jako jeden wektor: Vector3 p = Position;  Position = new Vector3(10, 4, 0);
    public Vector3 Position
    {
        get { return new Vector3(X, Y, Z); }
        set { MoveTo(value.x, value.y, value.z); }
    }
    // pudełko obiektu w świecie (pola): Size = szerokość x, y i wysokość z; Center = środek podstawy
    public Vector3 Size => new Vector3(Body.SizeX, Body.SizeY, Body.SizeZ);
    public Vector3 Center => new Vector3(Body.X + Body.SizeX / 2, Body.Y + Body.SizeY / 2, Body.Z);
    // ile pól między pudełkami (0 = stykają się albo nachodzą), bez patrzenia na piętra:
    //   if (DistanceTo(Game.Player) < 3) Game.Say("Blisko!");
    public float DistanceTo(MapObject o)
    {
        IsoObject a = Body, b = o.Body;
        float dx = Mathf.Max(b.X - a.X - a.SizeX, a.X - b.X - b.SizeX);
        float dy = Mathf.Max(b.Y - a.Y - a.SizeY, a.Y - b.Y - b.SizeY);
        float d = Mathf.Max(dx, dy);
        return d > 0 ? d : 0;
    }
    // ile pól od punktu do pudełka (0 = w środku)
    public float DistanceTo(Vector3 p)
    {
        IsoObject a = Body;
        float dx = Mathf.Max(a.X - p.x, p.x - a.X - a.SizeX);
        float dy = Mathf.Max(a.Y - p.y, p.y - a.Y - a.SizeY);
        float d = Mathf.Max(dx, dy);
        return d > 0 ? d : 0;
    }
    // skrypt zmienił X / Y / Z wprost: pudełko idzie za kotwicą (Mapa woła po Update skryptów)
    internal void Dogon()
    {
        if ((Sprite == null && !_zone) || Body == null) return;
        float x = X, y = Y, z = Z;
        if (Sprite != null) { x += Sprite.DX; y += Sprite.DY; z += Sprite.Z; }
        if (Body.X != x || Body.Y != y || Body.Z != z) Body.MoveTo(x, y, z);
    }
    internal int _sheet = -1;               // Gfx.LoadImage obrazu, wczytany przy pierwszym rysowaniu
    public int Arkusz { get { if (_sheet < 0) _sheet = Map.Arkusz(Obraz.Plik); return _sheet; } }
    internal bool _started;
    internal bool _hidden;                 // dach nad postacią (Mapa.SchowajDach): nie rysuje się

    public virtual void Start() { }
    public virtual void Update() { }
    public virtual void OnTouch() { }     // stuknięcie palcem
    // zdarzenia z postacią gracza (gra woła Mapa.CheckPlayer co klatkę):
    public virtual void OnUse() { }      // gracz podszedł i użył
    public virtual void OnNear() { }   // gracz podszedł na Range pól (raz)
    public virtual void OnFar() { }    // gracz odszedł dalej niż Range
    public virtual void OnEnter() { }     // gracz wszedł w pudełko obiektu (strefa, podłoga)
    public virtual void OnExit() { }     // gracz z niego wyszedł
    // gra woła te dwie (nie OnUse / OnTouch wprost): metoda skryptu i zdarzenie Ev.Use / Ev.Touch dla słuchaczy
    public void Use() { OnUse(); Events.Emit(Ev.Use, this); }
    public void Touch() { OnTouch(); Events.Emit(Ev.Touch, this); }
    // opis pod kursorem; domyślnie właściwość "opis" z mapy ("" = bez opisu). Skrypt może dać własny:
    //   public override string Description() { return Otwarte ? "Drzwi (otwarte)" : "Drzwi"; }
    public virtual string Description() { return Prop("opis"); }
    // ikona kursora nad obiektem: nazwa ("use", "look", "talk", "door", "locked"...), rysunek wybiera gra (jej kursor).
    // Domyślnie właściwość "kursor" z mapy ("" = bez ikony). Skrypt może ją zmieniać ze stanem:
    //   public override string CursorIcon() { return Zamkniete ? "locked" : "door"; }
    public virtual string CursorIcon() { return Prop("kursor"); }
    // kursor najechał na ten obiekt / zjechał z niego (tylko dla tego obiektu, np. podświetlenie)
    public virtual void OnHoverIn() { }
    public virtual void OnHoverOut() { }
    // słuchaj zdarzenia, dopóki ten obiekt jest na mapie: On("alarm", d => IsVisible = !IsVisible);
    public int On(string name, Action<object> action) { return Events.On(name, action, this); }
    public float Range = 6;                // dla OnNear / OnFar
    public bool IsWalkable;                // obiekt ze skryptem: true = nie blokuje drogi, np. otwarte drzwi (po zmianie: Map.Chodzenie jeszcze raz)
    internal bool _near, _inside;          // pola silnika: z "_", żeby nie zajmowały nazw skryptom
    public bool IsShown => IsVisible && !_hidden;

    // własne rysowanie (np. podświetlenie); domyślnie sam sprajt
    public virtual void Draw() { DrawSprite(); }

    public void DrawSprite()
    {
        if (!IsVisible || _hidden || Sprite == null) return;
        IsoWorld w = Map.Swiat;
        float s = (Obraz.Skala > 0 ? Obraz.Skala : 1) * w.Zoom;
        // to samo co w.ToScreen(X, Y, Z), ale bez tworzenia obiektu dla każdego kafla (tysiące na klatkę)
        Mapa m = Map;
        float px = m.ekr0x + m.ekrXx * X + m.ekrYx * Y, py = m.ekr0y + m.ekrXy * X + m.ekrYy * Y + m.ekrZy * Z;
        if (Sprite.Klatki != null && Sprite.Klatki.Count > 0)
        {
            // animowany kafel: wspólny licznik mapy wybiera klatkę (0 = sam sprajt)
            int k = Map.Licznik % (1 + Sprite.Klatki.Count);
            if (k > 0)
            {
                IsoKlatka kl = Sprite.Klatki[k - 1];
                Gfx.ImagePart(Map.Arkusz(kl.Plik), kl.PX, kl.PY, kl.PW, kl.PH, px - kl.KotwicaX * s, py - kl.KotwicaY * s, s);
                return;
            }
        }
        if (Sprite.PW > 0)          // prostokąt wprost: 'out' niżej też tworzy obiekty
        {
            Gfx.ImagePart(Arkusz, Sprite.PX, Sprite.PY, Sprite.PW, Sprite.PH, px - Sprite.KotwicaX * s, py - Sprite.KotwicaY * s, s);
            return;
        }
        int sx, sy, sw, sh;
        Map.Prostokat(this, out sx, out sy, out sw, out sh);
        Gfx.ImagePart(Arkusz, sx, sy, sw, sh, px - Sprite.KotwicaX * s, py - Sprite.KotwicaY * s, s);
    }

    public void MoveTo(float x, float y, float z)
    {
        X = x; Y = y; Z = z;
        if (Sprite == null) Body.MoveTo(x, y, z);       // strefa
        else Body.MoveTo(x + Sprite.DX, y + Sprite.DY, z + Sprite.Z);
    }
    public void MoveBy(float dx, float dy, float dz) { MoveTo(X + dx, Y + dy, Z + dz); }

    // inny sprajt z tego samego obrazu (drzwi otwarte / zamknięte, auto w innym kierunku); pudełko idzie za nim
    public void SetSprite(int komorka)
    {
        IsoSprajt s = Map.Znajdz(Obraz, komorka);
        if (s == null) throw new ArgumentException("no sprite " + komorka + " in " + Obraz.Plik);
        Sprite = s;
        Body.Resize(s.SX, s.SY, s.SZ);
        MoveTo(X, Y, Z);
    }

    public string Prop(string klucz, string domyslnie = "")
    {
        string v;
        return _props != null && _props.TryGetValue(klucz, out v) ? v : domyslnie;
    }
}

// ---------- mapa ----------
public class Mapa
{
    public IsoWorld Swiat;
    public IsoMeta Katalog;
    public List<MapObject> Obiekty = new List<MapObject>();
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
    List<MapObject> skryptowe = new List<MapObject>();
    List<IsoObject> ostatnie = new List<IsoObject>();
    Dictionary<int, MapObject> poId = new Dictionary<int, MapObject>();
    Func<string, MapObject> skrypty;
    string plik = "";                       // skąd wczytana (do komunikatów)
    // skrypty z mapy, których gra nie zna (literówka, brak pliku w skrypty/, mapa bez nich w grze):
    // obiekt zostaje zwykłym kaflem, a nazwa trafia tu i do konsoli; gra może je pokazać na ekranie
    public List<string> NieznaneSkrypty = new List<string>();

    // pusta mapa z katalogiem sprajtów (ścieżka iso.json)
    public static Mapa Nowa(string katalog, Func<string, MapObject> skrypty = null)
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
    public static Mapa Wczytaj(string sciezka, Func<string, MapObject> skrypty = null)
    {
        MapaPlik p = JsonSerializer.Deserialize<MapaPlik>(File.ReadAllText(sciezka));
        string dir = Folder(sciezka);
        Mapa m = Nowa(dir + (p.Katalog ?? "iso.json"), skrypty);
        m.plik = sciezka;
        if (p.Start != null) { m.MaStart = true; m.Start = new Vector3(p.Start.X, p.Start.Y, p.Start.Z); }
        if (p.Obiekty != null)
            foreach (ObiektPlik o in p.Obiekty)
            {
                MapObject ob = o.Pudlo != null ? m.DodajStrefe(o.X, o.Y, o.Z, o.Pudlo.X, o.Pudlo.Y, o.Pudlo.Z, o.Skrypt)
                                               : m.Dodaj(o.Obraz, o.Komorka, o.X, o.Y, o.Z, o.Skrypt);
                if (o.Wlasciwosci != null) ob.Props = o.Wlasciwosci;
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
        foreach (MapObject o in Obiekty)
        {
            var f = new ObiektPlik();
            if (o.IsZone) { f.Pudlo = new PunktPlik(); f.Pudlo.X = o.Body.SizeX; f.Pudlo.Y = o.Body.SizeY; f.Pudlo.Z = o.Body.SizeZ; }
            else { f.Obraz = o.Obraz.Plik; f.Komorka = o.Sprite.Komorka; }
            f.X = o.X; f.Y = o.Y; f.Z = o.Z;
            f.Skrypt = o.Script;
            f.Wlasciwosci = o.HasProps ? o.Props : null;
            p.Obiekty.Add(f);
        }
        var op = new JsonSerializerOptions();
        op.DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull;
        File.WriteAllText(sciezka, JsonSerializer.Serialize(p, op));
    }

    public MapObject Dodaj(string obraz, int komorka, float x, float y, float z, string skrypt = null)
    {
        IsoObraz im;
        if (!obrazy.TryGetValue(obraz, out im)) throw new ArgumentException("no image " + obraz + " in the catalogue");
        IsoSprajt s = Znajdz(im, komorka);
        if (s == null) throw new ArgumentException("no sprite " + komorka + " in " + obraz);
        MapObject o = null;
        if (skrypt != null && skrypt != "" && skrypty != null)
        {
            o = skrypty(skrypt);
            if (o == null && !NieznaneSkrypty.Contains(skrypt))
            {
                NieznaneSkrypty.Add(skrypt);
                Console.WriteLine("Mapa " + plik + ": nieznany skrypt " + skrypt + " (obiekt bez skryptu)");
            }
        }
        if (o == null) o = new MapObject();
        o.Map = this; o.Obraz = im; o.Sprite = s;
        o.Script = skrypt == "" ? null : skrypt;
        o.X = x; o.Y = y; o.Z = z;
        // obiekty ze skryptem mogą się ruszać, reszta jest sortowana raz (tysiące kafli dalej płynnie)
        o.Body = Swiat.Add(x + s.DX, y + s.DY, z + s.Z, s.SX, s.SY, s.SZ, o.Script != null);
        o.Body.Tag = o;
        Obiekty.Add(o);
        if (o.Script != null) skryptowe.Add(o);
        return o;
    }

    // strefa: samo pudełko (wyzwalacz OnEnter / OnExit), niewidoczna, nie blokuje drogi, kursor jej nie łapie
    public MapObject DodajStrefe(float x, float y, float z, float sx, float sy, float sz, string skrypt = null)
    {
        MapObject o = null;
        if (skrypt != null && skrypt != "" && skrypty != null) o = skrypty(skrypt);
        if (o == null)
        {
            if (skrypt != null && skrypt != "" && !NieznaneSkrypty.Contains(skrypt))
            {
                NieznaneSkrypty.Add(skrypt);
                Console.WriteLine("Mapa " + plik + ": nieznany skrypt " + skrypt + " (strefa bez skryptu)");
            }
            o = new MapObject();
        }
        o.Map = this; o._zone = true;
        o.Script = skrypt == "" ? null : skrypt;
        o.X = x; o.Y = y; o.Z = z;
        o.IsWalkable = true;
        o.Body = new IsoObject(Swiat, -1, x, y, z, sx, sy, sz, 0);     // poza sortowaniem: nic nie rysuje
        o.Body.Tag = o;
        Obiekty.Add(o);
        if (o.Script != null) skryptowe.Add(o);
        return o;
    }

    public void Usun(MapObject o)
    {
        if (!o.IsZone) Swiat.Remove(o.Body);
        Obiekty.Remove(o);
        skryptowe.Remove(o);
        Events.OffAll(o);              // obiekt, którego nie ma, niczego już nie słyszy
        if (Hovered == o) Hovered = null;
    }

    // sam Start (raz) i Update obiektów ze skryptem, bez stuknięć
    public void UpdateSkryptow()
    {
        for (int i = 0; i < skryptowe.Count; i++)
        {
            MapObject o = skryptowe[i];
            if (!o._started) { o._started = true; o.Start(); }
            o.Update();
            o.Dogon();
        }
    }

    // ile pól od postaci (róg p, a x a pól) do obiektu; float.MaxValue = na innym piętrze
    public float Odleglosc(Vector3 p, int postac, MapObject o)
    {
        IsoObject c = o.Body;
        float gora = c.Z + (o.Sprite != null ? o.Sprite.SZ : c.SizeZ);
        if (p.z + 8 <= c.Z || p.z >= gora + 2) return float.MaxValue;
        float dx = Mathf.Max(c.X - p.x - postac, p.x - c.X - c.SizeX);
        float dy = Mathf.Max(c.Y - p.y - postac, p.y - c.Y - c.SizeY);
        float d = Mathf.Max(dx, dy);
        return d > 0 ? d : 0;
    }

    // ---------- szukanie obiektów (odwołania między skryptami) ----------
    // obiekt o nazwie (właściwość "nazwa" z edytora): Drzwi d = Map.Find(Prop("cel")) as Drzwi;
    // nie ma albo jest dwa razy = ostrzeżenie na ekranie (literówka w edytorze nie przechodzi po cichu)
    public MapObject Find(string name)
    {
        if (name == null || name == "") { Events.Ostrzez("Find: pusta nazwa (obiekt bez właściwości \"cel\"?)"); return null; }
        MapObject z = null;
        foreach (MapObject o in Obiekty)
        {
            if (!o.HasProps || o.Prop("nazwa") != name) continue;
            if (z != null) { Events.Ostrzez("Find: dwa obiekty o nazwie \"" + name + "\""); return z; }
            z = o;
        }
        if (z == null) Events.Ostrzez("Find: nie ma obiektu o nazwie \"" + name + "\"");
        return z;
    }

    // wszystkie obiekty z tym skryptem: foreach (MapObject o in Map.FindAll("Drzwi")) ((Drzwi)o).Zamknij();
    public List<MapObject> FindAll(string script)
    {
        var l = new List<MapObject>();
        foreach (MapObject o in skryptowe) if (o.Script == script) l.Add(o);
        return l;
    }

    // najbliższy obiekt ze skryptem w zasięgu (null = nie ma)
    public MapObject NajblizszySkrypt(Vector3 p, int postac, float zasieg)
    {
        MapObject n = null;
        foreach (MapObject o in skryptowe)
        {
            float d = Odleglosc(p, postac, o);
            if (!o.IsShown || d > zasieg) continue;
            zasieg = d; n = o;
        }
        return n;
    }

    // OnNear, OnFar, OnEnter, OnExit dla gracza stojącego w p; wołać co klatkę
    public void CheckPlayer(Vector3 p, int postac)
    {
        for (int i = 0; i < skryptowe.Count; i++)
        {
            MapObject o = skryptowe[i];
            if (!o._started) continue;
            IsoObject c = o.Body;
            float d = Odleglosc(p, postac, o);
            bool blisko = d <= o.Range;
            bool wSrodku = d == 0 && p.x + postac > c.X && p.x < c.X + c.SizeX && p.y + postac > c.Y && p.y < c.Y + c.SizeY;
            if (blisko != o._near) { o._near = blisko; if (blisko) o.OnNear(); else o.OnFar(); }     // tylko w obiekcie: zdarzenie dla wszystkich byłoby szumem
            if (wSrodku != o._inside) { o._inside = wSrodku; if (wSrodku) { o.OnEnter(); Events.Emit(Ev.Enter, o); } else { o.OnExit(); Events.Emit(Ev.Exit, o); } }
        }
    }

    // Start (raz) i Update obiektów ze skryptem; stuknięcie (nie w okno Gui) = OnTouch najbliższego obiektu ze skryptem
    public void Update()
    {
        UpdateSkryptow();
        if (Input.Touched() && !Gui.ZajmujeDotyk())
        {
            MapObject o = Pod(Input.TouchX(), Input.TouchY(), true);
            if (o != null) o.Touch();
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
        foreach (MapObject o in Obiekty)
        {
            if (o.Sprite == null || o.Obraz == null) continue;     // strefa, postać
            int a = o.Arkusz;
            if (o.Sprite.Klatki != null) foreach (IsoKlatka k in o.Sprite.Klatki) a = Arkusz(k.Plik);
        }
    }

    public void Rysuj()
    {
        Przelicz();
        Licznik = (int)(Time.Millis() * KlatkiNaSekunde / 1000);
        float m = Margines * Swiat.Zoom;
        ostatnie = Swiat.Sort(-m, -m, Gfx.Width() + 2 * m, Gfx.Height() + 2 * m);
        Widoczne = ostatnie.Count;
        foreach (IsoObject c in ostatnie) ((MapObject)c.Tag).Draw();
    }

    // obiekt, którego obrazek jest pod punktem ekranu (najbliższy, z ostatniego Rysuj); tylkoSkrypty: pomija zwykłe
    public MapObject Pod(float x, float y, bool tylkoSkrypty = false)
    {
        for (int i = ostatnie.Count - 1; i >= 0; i--)
        {
            MapObject o = (MapObject)ostatnie[i].Tag;
            if (!o.IsVisible || o._hidden || o.Sprite == null || (tylkoSkrypty && o.Script == null)) continue;
            float s = (o.Obraz.Skala > 0 ? o.Obraz.Skala : 1) * Swiat.Zoom;
            Vector2 p = Swiat.ToScreen(o.X, o.Y, o.Z);
            int sx, sy, sw, sh;
            Prostokat(o, out sx, out sy, out sw, out sh);
            float l = p.x - o.Sprite.KotwicaX * s, t = p.y - o.Sprite.KotwicaY * s;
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
        foreach (MapObject o in Obiekty) { sx += o.X; sy += o.Y; sz += o.Z; }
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
        foreach (MapObject o in Obiekty)
        {
            IsoSprajt s = o.Sprite;
            if (s == null || (o.Script != null && o.IsWalkable)) continue;      // np. otwarte drzwi
            Swiat.NaviAdd(o.X + s.DX, o.Y + s.DY, o.Z + s.Z, s.SX, s.SY, s.SZ, s.Nazwa);
        }
        Obszary = Swiat.NaviBuild(postac);
        return Obszary;
    }

    // droga od - do (pierwszy punkt = start); pusta lista = nie dojdzie
    public List<Vector3> Droga(Vector3 skad, Vector3 dokad) { return Swiat.FindPath(skad, dokad); }

    // najwyższe miejsce do stania pod punktem ekranu (stuknięcie); false = nic tam nie ma
    public bool MiejscePod(float ekranX, float ekranY, out Vector3 p) { return Swiat.NaviPick(ekranX, ekranY, out p); }

    // ---------- kursor ----------
    public MapObject Hovered;               // obiekt ze skryptem pod kursorem (null = nic)

    // wołać co klatkę (po Rysuj) z punktem kursora na ekranie; on = false: kursora nie ma (nic pod nim).
    // Zmiana obiektu pod kursorem: stary.OnHoverOut(), nowy.OnHoverIn() (bez zdarzeń dla wszystkich: to sprawa kursora).
    public void Cursor(float x, float y, bool on = true)
    {
        MapObject o = on ? Pod(x, y, true) : null;
        if (o == Hovered) return;
        MapObject stary = Hovered;
        Hovered = o;
        if (stary != null) stary.OnHoverOut();
        if (o != null) o.OnHoverIn();
    }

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
        foreach (IsoObject c in dach) ((MapObject)c.Tag)._hidden = false;
        DachOd = float.MaxValue;
        foreach (IsoObject c in nowyDach)
        {
            MapObject o = (MapObject)c.Tag;
            o._hidden = true;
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
    public void Prostokat(MapObject o, out int x, out int y, out int w, out int h)
    {
        ProstokatSprajtu(o.Obraz, o.Sprite, out x, out y, out w, out h);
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
