// Przeglądarka animacji Fallout Tactics: sprajty .spr z folderu FT/sprajty (zrobi go EksportFT na PC; na kartę do
// sdmc:/minisharpnx/FT/). Program rozpakowuje tylko oglądaną animację (FtSprite.Open + Decode) i robi z niej obrazek
// Gfx.MakeImage – tak samo może robić gra: postać ma ok. 100 animacji, potrzebne są naraz tylko niektóre.
//
// Animacja gra się jak w grze: kroki z pliku (kolejność klatek) i zdarzenia po drodze – krok lewą / prawą nogą,
// dźwięk, strzał (z miejscem wylotu lufy), trafienie... Plik mówi tylko KIEDY; jaki dźwięk – decyduje gra.
// Pad: góra / dół = poprzedni / następny sprajt, L / R = poprzednia / następna animacja,
//      lewo / prawo = kierunek, A = pauza, B = następny krok (w pauzie). Reszta na pasku z prawej.
// Krzyżyk = miejsce, w którym stoi obiekt (kotwica: róg jego pudełka w świecie gry).
using System.IO;

class Program
{
    static string Folder;                       // .../FT/sprajty
    static string[] rodzaje = new string[0];    // podfoldery: characters, critters, ...
    static string[] pliki = new string[0];      // .spr w wybranym rodzaju
    static string[] animacje = new string[0];
    static int rodzaj = -1, plik = -1, anim = -1;

    static FtSprite sprajt;
    static FtCollection kol;
    static int kolNr = -1, obrazek = 0, kolumny = 1;
    static int kierunek = 0, klatka = 0;
    static FtAnimation animacja;                // kroki: klatki w kolejności grania i zdarzenia (krok, strzał, dźwięk...)
    static int krok = -1, klatekAnim = 0;
    static List<string> dziennik = new List<string>();     // ostatnie zdarzenia
    static string blysk = "";                   // zdarzenie pokazywane chwilę przy postaci
    static float blyskCzas = 0;
    static float czas = 0, fps = 10, zoom = 2;
    static bool pauza = false, tlo = true;
    static string info = "", blad = "";
    static int msPlik = 0, msAnim = 0;

    static void Main()
    {
        Log("--- start");
        string[] gdzie = { "FT/sprajty", "../FT/sprajty", "../EksportFT/FT/sprajty", "sdmc:/minisharpnx/FT/sprajty" };
        foreach (string g in gdzie) if (Folder == null && Directory.Exists(g)) Folder = g;
        if (Folder == null) { blad = "Nie ma folderu FT/sprajty (zrob go EksportFT na PC i skopiuj FT/ na karte)."; return; }
        rodzaje = Nazwy(Directory.GetDirectories(Folder));
        int r = 0;
        for (int i = 0; i < rodzaje.Length; i++) if (rodzaje[i] == "characters") r = i;   // na start postacie
        if (rodzaje.Length > 0) WybierzRodzaj(r);
    }

    static string[] Nazwy(string[] sciezki)
    {
        var l = new List<string>();
        foreach (string s in sciezki) l.Add(Path.GetFileName(s));
        l.Sort();
        return l.ToArray();
    }

    // .spr rodzaju razem z podfolderami (np. doors/generic doors/), ścieżki względem folderu rodzaju
    static void WybierzRodzaj(int r)
    {
        rodzaj = r;
        string dir = Folder + "/" + rodzaje[r];
        var l = new List<string>();
        foreach (string f in Directory.GetFiles(dir, "*.spr", SearchOption.AllDirectories))
            l.Add(f.Substring(dir.Length + 1).Replace("\\", "/"));
        l.Sort();
        pliki = l.ToArray();
        plik = -1;
        if (pliki.Length > 0) WybierzPlik(0);
    }

    // Gui.Lista pokazuje najwyżej 256 pozycji: długie listy po Strona pozycji, numer strony suwakiem
    const int Strona = 200;
    static int Lista(string nazwa, int nr, string[] el)
    {
        if (el.Length <= Strona) return Gui.Lista(nazwa, nr, el);
        int stron = (el.Length + Strona - 1) / Strona;
        int s = Math.Max(nr, 0) / Strona;
        int ns = Gui.Suwak("Strona##" + nazwa, s + 1, 1, stron) - 1;
        if (ns != s) return ns * Strona;
        int od = s * Strona, ile = Math.Min(Strona, el.Length - od);
        string[] cz = new string[ile];
        Array.Copy(el, od, cz, 0, ile);
        return od + Gui.Lista(nazwa, nr - od, cz);
    }

    static void WybierzPlik(int p)
    {
        Zwolnij();
        plik = p;
        blad = "";
        int t0 = Time.Millis();
        try { sprajt = FtSprite.Open(Folder + "/" + rodzaje[rodzaj] + "/" + pliki[p]); }
        catch (Exception e) { sprajt = null; animacje = new string[0]; blad = pliki[p] + ": " + e.Message; return; }
        msPlik = Time.Millis() - t0;
        Log("plik " + rodzaje[rodzaj] + "/" + pliki[p] + ": wczytanie " + msPlik + " ms, animacji " +
            sprajt.Anims.Count + ", kolekcji " + sprajt.Collections.Count);
        animacje = sprajt.AnimNames.ToArray();
        anim = -1;
        // na start coś, co stoi i oddycha (jak w grze), inaczej pierwsza animacja
        int start = 0;
        for (int i = 0; i < animacje.Length; i++) if (animacje[i].ToLower() == "standbreathe") start = i;
        if (animacje.Length > 0) WybierzAnim(start);
    }

    static void WybierzAnim(int a)
    {
        anim = a;
        animacja = sprajt.Anims[a];
        klatekAnim = 0;
        foreach (FtFrame f in animacja.Steps) if (!f.IsEvent) klatekAnim++;
        dziennik.Clear(); blysk = "";
        krok = -1; czas = 0;
        int c = sprajt.AnimCollections[a];
        if (c == kolNr) { Nastepny(); return; }
        Zwolnij();
        blad = "";
        int t0 = Time.Millis();
        try
        {
            kol = sprajt.Decode(c);
            int t1 = Time.Millis();
            int w, h;
            byte[] px = kol.Sheet(4096, out w, out h);
            int t2 = Time.Millis();
            obrazek = Gfx.MakeImage(px, w, h);
            int t3 = Time.Millis();
            kolumny = Math.Max(1, w / kol.CellW);
            kolNr = c;
            msAnim = Time.Millis() - t0;
            info = kol.Frames + " klatek x " + kol.Dirs + " kierunkow, komorka " + kol.CellW + " x " + kol.CellH +
                   ", obrazek " + w + " x " + h;
            Log("  " + animacje[a] + ": " + kol.Frames + "x" + kol.Dirs + ", obrazek " + w + "x" + h + ", razem " + msAnim +
                " ms (rozpakowanie " + (t1 - t0) + ", arkusz " + (t2 - t1) + ", MakeImage " + (t3 - t2) + ")");
        }
        catch (Exception e) { kol = null; blad = "kolekcja " + c + ": " + e.Message; }
        if (kol != null && kierunek >= kol.Dirs) kierunek = 0;
        klatka = 0;
        if (kol != null) Nastepny();
    }

    // następny krok animacji jak w grze: zdarzenia po drodze (do dziennika), aż do klatki do pokazania
    static void Nastepny()
    {
        var kroki = animacja.Steps;
        for (int straz = 0; straz < kroki.Count + 2; straz++)
        {
            krok++;
            if (krok >= kroki.Count) krok = 0;           // koniec: w przeglądarce od nowa
            FtFrame f = kroki[krok];
            if (!f.IsEvent) { klatka = Math.Min(f.Id, kol.Frames - 1); return; }
            if (f.Id == FtFrame.EvRepeat) { krok = -1; continue; }
            if (f.Id == FtFrame.EvJump) { krok = f.P0 - 1; continue; }
            Zdarzenie(f.ToString());
        }
    }

    // czasy do pliku czasy.txt obok programu (na konsoli: sdmc:/minisharpnx/AnimacjeFT/czasy.txt, do odczytu przez FTP)
    static void Log(string s)
    {
        Console.WriteLine(s);
        try { File.AppendAllText("czasy.txt", s + "\n"); } catch (Exception) { }
    }

    static void Zdarzenie(string z)
    {
        dziennik.Add(z);
        if (dziennik.Count > 6) dziennik.RemoveAt(0);
        blysk = z; blyskCzas = 0.5f;
    }

    // zwalnia obrazek i rozpakowane klatki poprzedniej animacji (pamięć i limit 256 obrazków)
    static void Zwolnij()
    {
        if (obrazek != 0) Gfx.FreeImage(obrazek);
        obrazek = 0;
        if (sprajt != null && kolNr >= 0) sprajt.Forget(kolNr);
        kolNr = -1; kol = null;
    }

    static void Update()
    {
        if (Input.Pressed(Btn.Down) && plik + 1 < pliki.Length) WybierzPlik(plik + 1);
        if (Input.Pressed(Btn.Up) && plik > 0) WybierzPlik(plik - 1);
        if (Input.Pressed(Btn.R) && anim + 1 < animacje.Length) WybierzAnim(anim + 1);
        if (Input.Pressed(Btn.L) && anim > 0) WybierzAnim(anim - 1);
        if (kol == null) return;
        if (Input.Pressed(Btn.Right)) kierunek = (kierunek + 1) % kol.Dirs;
        if (Input.Pressed(Btn.Left)) kierunek = (kierunek + kol.Dirs - 1) % kol.Dirs;
        if (Input.Pressed(Btn.A)) pauza = !pauza;
        if (Input.Pressed(Btn.B)) Nastepny();
        if (!pauza)
        {
            czas += Time.Delta();
            while (czas >= 1 / fps) { czas -= 1 / fps; Nastepny(); }
        }
        if (blyskCzas > 0) blyskCzas -= Time.Delta();
    }

    static void Draw()
    {
        Gfx.Clear(0x282C34);
        float sx = (Gfx.Width() - 380) / 2, sy = Gfx.Height() * 0.6f;
        if (tlo)    // siatka na ziemi w rzucie FT: jednostka x = (6, 3) px, z = (-6, 3) px; linie co 6 jednostek
            for (int i = -5; i <= 5; i++)
            {
                float g = 6 * 5;
                Gfx.Line(Ex(sx, i * 6, -g), Ey(sy, i * 6, -g), Ex(sx, i * 6, g), Ey(sy, i * 6, g), 0x464C58);
                Gfx.Line(Ex(sx, -g, i * 6), Ey(sy, -g, i * 6), Ex(sx, g, i * 6), Ey(sy, g, i * 6), 0x464C58);
            }
        if (kol != null && obrazek != 0)
        {
            int i = kierunek * kol.Frames + klatka;
            int r = klatka * kol.Dirs + kierunek;
            float kx = sprajt.OffsetX - kol.RectL[r] - kol.MinX;
            float ky = sprajt.OffsetY - kol.RectT[r] - kol.MinY;
            Gfx.ImagePart(obrazek, i % kolumny * kol.CellW, i / kolumny * kol.CellH, kol.CellW, kol.CellH,
                          sx - kx * zoom, sy - ky * zoom, zoom);
        }
        Gfx.Line(sx - 8, sy, sx + 8, sy, Color.Yellow, 2);
        Gfx.Line(sx, sy - 8, sx, sy + 8, Color.Yellow, 2);
        if (blyskCzas > 0) Gfx.Text(sx + 30, sy - 40, blysk, Color.Orange, 26);
        if (blad != "") Gfx.Text(20, 20, blad, Color.Red, 22);
    }

    // punkt (x, z) na ziemi świata FT na ekranie, gdy (0, 0) jest w (sx, sy)
    static float Ex(float sx, float x, float z) => sx + 6 * (x - z) * zoom;
    static float Ey(float sy, float x, float z) => sy + 3 * (x + z) * zoom;

    static void OnGui()
    {
        if (!Gui.Pasek("Animacje FT", 380)) return;
        if (Folder == null) { Gui.Napis(blad); Gui.Koniec(); return; }
        Gui.Napis("Rodzaj, sprajt, animacja:");
        int r = Gui.Lista("##rodzaj", rodzaj, rodzaje);
        if (r != rodzaj) WybierzRodzaj(r);
        int p = Lista("##sprajt", plik, pliki);
        if (p != plik) WybierzPlik(p);
        if (sprajt != null)
        {
            int a = Lista("##animacja", anim, animacje);
            if (a != anim) WybierzAnim(a);
            Gui.Napis("animacji: " + animacje.Length + ", kolekcji: " + sprajt.Collections.Count);
            Gui.Napis("pudelko: " + sprajt.BoxX + " x " + sprajt.BoxY + " x " + sprajt.BoxZ);
        }
        Gui.Linia();
        if (kol != null)
        {
            Gui.Napis(info);
            Gui.Napis("kierunek " + (kierunek + 1) + "/" + kol.Dirs + ", krok " + (krok + 1) + "/" + animacja.Steps.Count +
                      " (klatka " + klatka + ")");
            if (Gui.Przycisk("< kier.")) kierunek = (kierunek + kol.Dirs - 1) % kol.Dirs;
            Gui.Obok();
            if (Gui.Przycisk("kier. >")) kierunek = (kierunek + 1) % kol.Dirs;
            Gui.Obok();
            if (Gui.Przycisk(pauza ? "Graj" : "Pauza")) pauza = !pauza;
            Gui.Obok();
            if (Gui.Przycisk("Krok")) Nastepny();
            Gui.Napis("Zdarzenia (dźwięk wybiera gra: krok - podłoże, strzał - broń):");
            foreach (string z in dziennik) Gui.Napis("  " + z);
        }
        fps = Gui.Suwak("Klatek/s", fps, 1, 30);
        zoom = Gui.Suwak("Zoom", zoom, 0.5f, 6);
        tlo = Gui.Zaznacz("Siatka", tlo);
        Gui.Linia();
        Gui.Napis("wczytanie pliku: " + msPlik + " ms");
        Gui.Napis("rozpakowanie animacji: " + msAnim + " ms");
        Gui.Koniec();
    }
}
