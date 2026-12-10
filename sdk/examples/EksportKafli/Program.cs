// Katalog wszystkich kafli Fallout Tactics – narzędzie na PC (gra musi być zainstalowana).
// Uruchom w Studio albo: build\minisharp.exe <folder z tym projektem> --frames 1. Czyta tiles_0.bos (29 957 .til)
// i zapisuje do FT/kafle/ obok Program.cs:
//   FT/kafle/kategorie.json             spis kategorii (folder, liczba kafli, klatek, arkuszy)
//   FT/kafle/<kat1>/<kat2>/kafle_N.png  arkusze 2048 x 2048 (ostatni przycięty do zajętej wysokości)
//   FT/kafle/<kat1>/<kat2>/iso.json     katalog IsoMapa: każdy kafel z nazwą (ścieżka FT jak w misjach), pudełkiem,
//                                       kotwicą, powierzchnią i wszystkimi klatkami animacji (Klatki)
// Kategoria = dwa pierwsze poziomy folderów FT (np. "Ruined City/Ruined city walls"), żeby paleta edytora wczytywała
// mało naraz (zwykle 1 arkusz). Mapa wskazuje kafel po nazwie; przy zapisie mapy edytor składa z katalogu arkusze
// tylko z użytymi kaflami. Dane gry są tylko dla Ciebie – nie do repo.
using IsoMapa;
using System.IO;

class KategoriaKafli
{
    public string Nazwa { get; set; }       // = folder względem FT/kafle
    public int Kafli { get; set; }
    public int Klatek { get; set; }
    public int Arkuszy { get; set; }
}

class Program
{
    static string Gra = "C:/Program Files (x86)/Steam/steamapps/common/Fallout Tactics/core";
    static string Wyjscie = "FT/kafle";
    static string Tylko = "";              // np. "generic tiles/generic objects" = tylko ta kategoria (małe litery)
    const int Rozmiar = 2048;

    static int bledy = 0;

    static void Main()
    {
        if (!Directory.Exists(Gra)) { Console.WriteLine("nie ma gry w " + Gra + " (popraw Gra w Program.cs)"); return; }
        var bos = new FtBos(Gra + "/tiles_0.bos");

        // pliki .til pogrupowane według kategorii (klucz małymi literami, nazwa z pisowni pierwszego pliku)
        var kolejnosc = new List<string>();
        var pliki = new Dictionary<string, List<string>>();
        var nazwy = new Dictionary<string, string>();
        foreach (string p in bos.Pliki(".til"))
        {
            string kat = Kategoria(bos.Pisownia(p));
            string klucz = kat.ToLower();
            if (Tylko != "" && klucz != Tylko) continue;
            if (!pliki.ContainsKey(klucz)) { pliki[klucz] = new List<string>(); nazwy[klucz] = kat; kolejnosc.Add(klucz); }
            pliki[klucz].Add(p);
        }
        kolejnosc.Sort();

        var spis = new List<KategoriaKafli>();
        int razemKafli = 0, razemArk = 0;
        foreach (string klucz in kolejnosc)
        {
            KategoriaKafli k = Eksport(bos, nazwy[klucz], pliki[klucz]);
            spis.Add(k);
            razemKafli += k.Kafli; razemArk += k.Arkuszy;
            Console.WriteLine(k.Nazwa + ": " + k.Kafli + " kafli, " + k.Klatek + " klatek, " + k.Arkuszy + " ark.");
        }
        bos.Zamknij();
        if (Tylko == "") File.WriteAllText(Wyjscie + "/kategorie.json", JsonSerializer.Serialize(spis));
        Console.WriteLine("KONIEC: kategorii " + spis.Count + ", kafli " + razemKafli + ", arkuszy " + razemArk +
                          ", bledow " + bledy);
    }

    // "tiles/Ruined City/Ruined city walls/Brick/X.til" -> "Ruined City/Ruined city walls"; plik luzem -> "Inne"
    static string Kategoria(string plik)
    {
        string[] cz = plik.Split('/');
        int foldery = cz.Length - 2;       // bez "tiles" i nazwy pliku
        if (foldery <= 0) return "Inne";
        if (foldery == 1) return cz[1];
        return cz[1] + "/" + cz[2];
    }

    static KategoriaKafli Eksport(FtBos bos, string kat, List<string> pliki)
    {
        string folder = Wyjscie + "/" + kat;
        var kafle = new List<KafelFT>();
        var klatki = new List<List<FtObrazek>>();
        var wszystkie = new List<FtObrazek>();
        foreach (string p in pliki)
        {
            string oryg = bos.Pisownia(p);
            var k = new KafelFT();
            k.Nazwa = oryg.Substring(6, oryg.Length - 6 - 4);     // bez "tiles/" i ".til", jak w misjach
            List<FtObrazek> l;
            try { l = FtCzytnik.Klatki(bos.Czytaj(p), k, 1000); }
            catch (Exception e) { bledy++; Console.WriteLine(oryg + ": " + e.Message); continue; }
            if (l.Count == 0 || l[0].W == 0) continue;
            kafle.Add(k);
            klatki.Add(l);
            foreach (FtObrazek im in l) if (im.W > 0) wszystkie.Add(im);
        }

        // półki od najwyższych; każda klatka osobno (może trafić na inny arkusz niż klatka 0)
        var kolej = new List<int>();
        for (int i = 0; i < wszystkie.Count; i++) kolej.Add(i);
        kolej.Sort((a, b) => wszystkie[b].H != wszystkie[a].H ? wszystkie[b].H - wszystkie[a].H : a - b);
        int arkusz = 0, x = 0, y = 0, polka = 0;
        foreach (int i in kolej)
        {
            FtObrazek im = wszystkie[i];
            if (im.W + 1 > Rozmiar || im.H + 1 > Rozmiar) throw new InvalidDataException(kat + ": too big " + im.W + "x" + im.H);
            if (x + im.W + 1 > Rozmiar) { x = 0; y += polka; polka = 0; }
            if (y + im.H + 1 > Rozmiar) { arkusz++; x = 0; y = 0; polka = 0; }
            im.Arkusz = arkusz; im.X = x; im.Y = y;
            x += im.W + 1;
            if (im.H + 1 > polka) polka = im.H + 1;
        }
        int ile = wszystkie.Count == 0 ? 0 : arkusz + 1;
        int ostatniaWys = y + polka;

        Directory.CreateDirectory(folder);
        for (int a = 0; a < ile; a++)
        {
            int wys = a == ile - 1 ? ostatniaWys : Rozmiar;
            byte[] px = new byte[Rozmiar * wys * 4];
            foreach (FtObrazek im in wszystkie)
            {
                if (im.Arkusz != a) continue;
                for (int r = 0; r < im.H; r++)
                    Array.Copy(im.Rgba, r * im.W * 4, px, ((im.Y + r) * Rozmiar + im.X) * 4, im.W * 4);
            }
            Png.Save(folder + "/kafle_" + a + ".png", px, Rozmiar, wys);
        }

        // iso.json: sprajt = kafel (Komorka = numer w kategorii), pudełko FT (x, z, y) -> IsoWorld (SZ, SX, SY)
        var meta = new IsoMeta();
        meta.Kafel = 6; meta.Proporcja = 0.5f; meta.Kat = 45; meta.JednostkaZ = 7;
        meta.Obrazy = new List<IsoObraz>();
        for (int a = 0; a < ile; a++)
        {
            var o = new IsoObraz();
            o.Plik = "kafle_" + a + ".png"; o.Skala = 1; o.Sprajty = new List<IsoSprajt>();
            meta.Obrazy.Add(o);
        }
        int klatek = 0;
        for (int i = 0; i < kafle.Count; i++)
        {
            KafelFT k = kafle[i];
            FtObrazek im = klatki[i][0];
            var s = new IsoSprajt();
            s.Komorka = i; s.Nazwa = k.Nazwa; s.Powierzchnia = k.Powierzchnia;
            s.KotwicaX = im.KotwicaX; s.KotwicaY = im.KotwicaY;
            s.SX = k.SZ; s.SY = k.SX; s.SZ = k.SY;
            s.PX = im.X; s.PY = im.Y; s.PW = im.W; s.PH = im.H;
            klatek++;
            if (klatki[i].Count > 1)
            {
                s.Klatki = new List<IsoKlatka>();
                for (int n = 1; n < klatki[i].Count; n++)
                {
                    FtObrazek f = klatki[i][n];
                    var kl = new IsoKlatka();
                    kl.Plik = "kafle_" + f.Arkusz + ".png";
                    kl.PX = f.X; kl.PY = f.Y; kl.PW = f.W; kl.PH = f.H;
                    kl.KotwicaX = f.KotwicaX; kl.KotwicaY = f.KotwicaY;
                    s.Klatki.Add(kl);
                    klatek++;
                }
            }
            meta.Obrazy[im.Arkusz].Sprajty.Add(s);
        }
        var op = new JsonSerializerOptions();
        op.DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull;
        File.WriteAllText(folder + "/iso.json", JsonSerializer.Serialize(meta, op));

        var wynik = new KategoriaKafli();
        wynik.Nazwa = kat; wynik.Kafli = kafle.Count; wynik.Klatek = klatek; wynik.Arkuszy = ile;
        return wynik;
    }
}
