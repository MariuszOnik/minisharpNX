// Poradniki - czytnik książek i poradników w Markdownie, na pad, dotyk i mysz.
//
// Poradnik to folder w poradniki/<nazwa>/:
//   README.md      - strona tytułowa: pierwszy nagłówek "# ..." = tytuł, linki [Tytuł](01-plik.md) = spis treści
//   01-*.md ...    - rozdziały (bez linków w README: wszystkie pliki .md po kolei)
//   obrazy/        - obrazki wstawiane jako ![podpis](obrazy/plik.jpg)
// Ten sam format czyta dział Help w Studiu - poradnik piszesz raz, czytasz na PC i na konsoli.
//
// Sterowanie: krzyżak / A / B w listach; w czytaniu L R (albo ← →) = strony, ZL ZR = wielkość liter, B = spis.
using System.IO;

enum Ekran { Biblioteka, Spis, Czytanie }

class Poradnik
{
    public string Folder;
    public string Tytul;
    public string Podtytul = "";
    public List<Kawalek> Rozdzialy = new List<Kawalek>();   // Tekst = tytuł, Cel = plik
}

class Program
{
    static Ekran ekran = Ekran.Biblioteka;
    static List<Poradnik> biblioteka = new List<Poradnik>();
    static Poradnik poradnik;
    static int wybor = 0;               // podświetlona pozycja listy (biblioteka / spis)
    static int rozdzial = 0;
    static int strona = 0;
    static float rozmiar = 22;          // litery tekstu; 22 px czyta się z kanapy na ekranie Switcha
    static List<Blok> bloki;
    static string blad = "";

    const string Folder = "poradniki";
    const float ListaY = 150, PozycjaH = 64;
    const int Widocznych = 8;

    static void Main()
    {
        Gfx.FrameRate(60);
        Wczytaj();
        if (File.Exists("test_start.txt")) TestStart(File.ReadAllText("test_start.txt").Trim());
    }

    // ---------- biblioteka: foldery z poradnikami ----------
    static void Wczytaj()
    {
        if (!Directory.Exists(Folder)) { blad = "BRAK folderu " + Folder + "/"; return; }
        List<string> foldery = new List<string>(Directory.GetDirectories(Folder));
        foldery.Sort((a, b) => a.CompareTo(b));
        foreach (string f in foldery)
        {
            Poradnik p = new Poradnik { Folder = f, Tytul = Nazwa(f) };
            string readme = f + "/README.md";
            List<string> pliki = new List<string>();
            foreach (string plik in Directory.GetFiles(f, "*.md")) pliki.Add(Nazwa(plik));
            pliki.Sort((a, b) => a.CompareTo(b));
            if (File.Exists(readme))
            {
                List<Blok> bl = Markdown.Bloki(File.ReadAllText(readme));
                foreach (Blok b in bl)
                {
                    if (b.Typ == "naglowek" && b.Poziom == 1 && p.Tytul == Nazwa(f)) p.Tytul = Markdown.Czysty(b.Tekst);
                    else if (b.Typ == "naglowek" && p.Podtytul == "" && p.Tytul != Nazwa(f)) p.Podtytul = Markdown.Czysty(b.Tekst);
                }
                p.Rozdzialy.Add(new Kawalek { Tekst = "Wstęp", Cel = "README.md" });
                foreach (Kawalek k in Markdown.Odnosniki(bl))
                    if (k.Cel == "README.md") continue;             // wstęp już jest
                    else if (pliki.Contains(k.Cel)) p.Rozdzialy.Add(k);
                    else p.Rozdzialy.Add(new Kawalek { Tekst = "BRAK pliku: " + k.Cel, Cel = k.Cel });
            }
            if (p.Rozdzialy.Count <= 1)             // README bez spisu (albo bez README): wszystkie pliki po kolei
                foreach (string plik in pliki)
                    if (plik != "README.md") p.Rozdzialy.Add(new Kawalek { Tekst = Tytul(f + "/" + plik), Cel = plik });
            if (p.Rozdzialy.Count > 0) biblioteka.Add(p);
        }
        if (biblioteka.Count == 0) blad = "Brak poradników w " + Folder + "/";
    }

    static string Nazwa(string sciezka)
    {
        string[] czesci = sciezka.Replace("\\", "/").Split('/');      // string nie ma LastIndexOf
        return czesci[czesci.Length - 1];
    }

    // tytuł rozdziału = jego pierwszy nagłówek
    static string Tytul(string plik)
    {
        foreach (Blok b in Markdown.Bloki(File.ReadAllText(plik)))
            if (b.Typ == "naglowek") return Markdown.Czysty(b.Tekst);
        return Nazwa(plik);
    }

    // ---------- otwieranie rozdziału ----------
    static void Otworz(int nr, bool odKonca)
    {
        rozdzial = nr;
        string plik = poradnik.Folder + "/" + poradnik.Rozdzialy[nr].Cel;
        if (File.Exists(plik)) bloki = Markdown.Bloki(File.ReadAllText(plik));
        else
        {
            bloki = new List<Blok>();
            bloki.Add(new Blok { Typ = "naglowek", Poziom = 1, Tekst = "BRAK pliku" });
            bloki.Add(new Blok { Typ = "akapit", Tekst = "Spis treści wskazuje `" + plik + "`, ale takiego pliku nie ma." });
        }
        Strony.Zloz(bloki, poradnik.Folder, rozmiar);
        strona = odKonca ? Strony.Lista.Count - 1 : 0;
        ekran = Ekran.Czytanie;
    }

    static void ZmienRozmiar(float o)
    {
        float nowy = Mathf.Max(16, Mathf.Min(34, rozmiar + o));
        if (nowy == rozmiar) return;
        int blok = Strony.PierwszyBlok[strona];
        rozmiar = nowy;
        Strony.Zloz(bloki, poradnik.Folder, rozmiar);
        strona = Strony.StronaBloku(blok);
    }

    static void Dalej()
    {
        if (strona < Strony.Lista.Count - 1) strona++;
        else if (rozdzial < poradnik.Rozdzialy.Count - 1) Otworz(rozdzial + 1, false);
    }

    static void Wstecz()
    {
        if (strona > 0) strona--;
        else if (rozdzial > 0) Otworz(rozdzial - 1, true);
    }

    // =====================================================================================
    static void Update()
    {
        if (ekran == Ekran.Czytanie) { Czytanie(); return; }
        int n = ekran == Ekran.Biblioteka ? biblioteka.Count + 1 : poradnik.Rozdzialy.Count;   // +1 = "Wyjdź"
        if (Input.Pressed(Btn.Up)) wybor = (wybor + n - 1) % n;
        if (Input.Pressed(Btn.Down)) wybor = (wybor + 1) % n;
        if (Input.Pressed(Btn.L)) wybor = Mathf.Max(0, wybor - Widocznych);
        if (Input.Pressed(Btn.R)) wybor = Mathf.Min(n - 1, wybor + Widocznych);
        bool otworz = Input.Pressed(Btn.A);
        if (Input.Touched())                        // dotyk / mysz: pozycja pod palcem
        {
            int k = Pierwsza(n) + (int)((Input.TouchY() - ListaY) / PozycjaH);
            if (Input.TouchY() >= ListaY && k >= 0 && k < n && k < Pierwsza(n) + Widocznych && Input.TouchX() > 140 && Input.TouchX() < 1140) { wybor = k; otworz = true; }
            if (ekran == Ekran.Spis && Input.TouchY() < 110) { ekran = Ekran.Biblioteka; return; }
        }
        if (ekran == Ekran.Biblioteka)
        {
            if (otworz && wybor == biblioteka.Count) App.Quit();
            else if (otworz) { poradnik = biblioteka[wybor]; ekran = Ekran.Spis; wybor = 0; }
            else if (Input.Pressed(Btn.B) && biblioteka.Count == 0) App.Quit();
        }
        else
        {
            if (otworz) Otworz(wybor, false);
            else if (Input.Pressed(Btn.B)) { ekran = Ekran.Biblioteka; wybor = biblioteka.IndexOf(poradnik); }
        }
    }

    static void Czytanie()
    {
        if (Input.Pressed(Btn.R) || Input.Pressed(Btn.Right) || Input.Pressed(Btn.Down) || Input.Pressed(Btn.A)) Dalej();
        else if (Input.Pressed(Btn.L) || Input.Pressed(Btn.Left) || Input.Pressed(Btn.Up)) Wstecz();
        if (Input.Pressed(Btn.ZR) || Input.Pressed(Btn.X)) ZmienRozmiar(2);
        if (Input.Pressed(Btn.ZL) || Input.Pressed(Btn.Y)) ZmienRozmiar(-2);
        if (Input.Pressed(Btn.B)) { ekran = Ekran.Spis; wybor = rozdzial; return; }
        if (Input.Touched())
        {
            float tx = Input.TouchX(), ty = Input.TouchY();
            if (ty >= 660)                          // pasek na dole: przyciski
            {
                if (tx < 170) { ekran = Ekran.Spis; wybor = rozdzial; }
                else if (tx >= 180 && tx < 260) ZmienRozmiar(-2);
                else if (tx >= 270 && tx < 350) ZmienRozmiar(2);
            }
            else if (tx < 427) Wstecz();            // lewa trzecia ekranu = poprzednia strona, prawa = następna
            else if (tx > 853) Dalej();
        }
    }

    static int Pierwsza(int n)
    {
        int p = wybor - Widocznych / 2;
        if (p > n - Widocznych) p = n - Widocznych;
        return p < 0 ? 0 : p;
    }

    // =====================================================================================
    static void Draw()
    {
        Gfx.Clear(0x0E1428);
        if (ekran == Ekran.Czytanie) { CzytanieRysuj(); return; }
        if (ekran == Ekran.Biblioteka)
        {
            Srodek("PORADNIKI", 640, 34, 0xFFE27A, 44);
            Srodek(blad != "" ? blad : "Wybierz książkę", 640, 92, blad != "" ? 0xFF9A8A : 0xB8C4E0, 22);
            List<string> t = new List<string>();
            List<string> pod = new List<string>();
            foreach (Poradnik p in biblioteka) { t.Add(p.Tytul); pod.Add(p.Podtytul != "" ? p.Podtytul : p.Rozdzialy.Count + " rozdz."); }
            t.Add("Wyjdź"); pod.Add("");
            Lista(t, pod);
            Pasek("A – otwórz   ↑↓ – wybór", "");
        }
        else
        {
            Srodek(poradnik.Tytul, 640, 30, 0xFFE27A, 34);
            Srodek("Spis treści", 640, 84, 0xB8C4E0, 22);
            List<string> t = new List<string>();
            List<string> pod = new List<string>();
            for (int i = 0; i < poradnik.Rozdzialy.Count; i++) { t.Add(poradnik.Rozdzialy[i].Tekst); pod.Add(""); }
            Lista(t, pod);
            Pasek("A – czytaj   B – biblioteka   L/R – o stronę listy", "");
        }
    }

    static void Lista(List<string> teksty, List<string> podpisy)
    {
        int n = teksty.Count, od = Pierwsza(n);
        for (int i = od; i < n && i < od + Widocznych; i++)
        {
            float y = ListaY + (i - od) * PozycjaH;
            bool f = i == wybor;
            Gfx.Rect(140, y, 1000, PozycjaH - 8, f ? 0x34456E : 0x1C2546);
            if (f) Gfx.RectLine(140, y, 1000, PozycjaH - 8, 0xFFE27A, 3);
            bool brak = teksty[i].StartsWith("BRAK");
            string t = Skroc(teksty[i], 940, 24);
            float ty = podpisy[i] != "" ? y + 4 : y + 15;
            Gfx.Text(t, 166, ty, brak ? 0xFF9A8A : 0xFFFFFF, 24);
            if (podpisy[i] != "") Gfx.Text(Skroc(podpisy[i], 940, 17), 166, y + 32, 0x9AA4C0, 17);
        }
        if (od > 0) Srodek("▲", 640, ListaY - 26, 0x8090B0, 20);
        if (od + Widocznych < n) Srodek("▼", 640, ListaY + Widocznych * PozycjaH - 4, 0x8090B0, 20);
    }

    static void CzytanieRysuj()
    {
        Strony.Rysuj(strona);
        // pasek: [Spis] [A-] [A+]  tytuł rozdziału  strona
        Gfx.Rect(0, 660, 1280, 60, 0x141B33);
        Gfx.Line(0, 660, 1280, 660, 0x3A4A78, 2);
        Przycisk(10, 668, 160, "Spis (B)");
        Przycisk(180, 668, 80, "A− ZL");
        Przycisk(270, 668, 80, "A+ ZR");
        string nr = "str. " + (strona + 1) + "/" + Strony.Lista.Count;
        Gfx.Text(nr, 1262 - Gfx.TextWidth(nr, 20), 677, 0xFFE27A, 20);
        string tytul = Skroc((rozdzial + 1) + "/" + poradnik.Rozdzialy.Count + "  " + poradnik.Rozdzialy[rozdzial].Tekst, 1250 - 370 - Gfx.TextWidth(nr, 20) - 20, 18);
        Gfx.Text(tytul, 370, 679, 0xB8C4E0, 18);
        // znaczki przewracania stron przy krawędziach
        if (strona > 0 || rozdzial > 0) Gfx.Text("‹", 14, 330, 0x4A5678, 40);
        if (strona < Strony.Lista.Count - 1 || rozdzial < poradnik.Rozdzialy.Count - 1) Gfx.Text("›", 1248, 330, 0x4A5678, 40);
    }

    static void Przycisk(float x, float y, float w, string napis)
    {
        Gfx.Rect(x, y, w, 44, 0x2A3550);
        Gfx.RectLine(x, y, w, 44, 0x6B7AA0, 1);
        Gfx.Text(napis, x + (w - Gfx.TextWidth(napis, 17)) / 2, y + 12, 0xFFFFFF, 17);
    }

    static void Pasek(string lewy, string prawy)
    {
        Gfx.Rect(0, 672, 1280, 48, 0x141B33);
        Gfx.Text(lewy, 24, 684, 0x9AA4C0, 18);
    }

    static void Srodek(string t, float x, float y, int kolor, float r)
    {
        Gfx.Text(t, x - Gfx.TextWidth(t, r) / 2, y, kolor, r);
    }

    static string Skroc(string t, float szer, float r)
    {
        if (Gfx.TextWidth(t, r) <= szer) return t;
        while (t.Length > 1 && Gfx.TextWidth(t + "…", r) > szer) t = t.Substring(0, t.Length - 1);
        return t + "…";
    }

    // test_start.txt: "<nr poradnika> <nr rozdziału> <strona> [rozmiar]" albo "spis" / "strony" (liczba stron każdego rozdziału)
    static void TestStart(string co)
    {
        if (biblioteka.Count == 0) return;
        poradnik = biblioteka[0];
        if (co == "spis") { ekran = Ekran.Spis; return; }
        if (co == "strony")
        {
            foreach (Poradnik p in biblioteka)
            {
                poradnik = p;
                for (int i = 0; i < p.Rozdzialy.Count; i++)
                {
                    Otworz(i, false);
                    Console.WriteLine(p.Tytul + " | " + p.Rozdzialy[i].Cel + ": " + bloki.Count + " bloków, " + Strony.Lista.Count + " stron");
                }
            }
            return;
        }
        string[] a = co.Split(' ');
        if (a.Length < 3) return;
        poradnik = biblioteka[int.Parse(a[0])];
        if (a.Length > 3) rozmiar = int.Parse(a[3]);
        Otworz(int.Parse(a[1]), false);
        strona = Mathf.Min(int.Parse(a[2]), Strony.Lista.Count - 1);
    }
}
