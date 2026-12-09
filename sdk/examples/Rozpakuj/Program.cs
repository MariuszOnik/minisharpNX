// Rozpakowuje paczki ZIP leżące obok programu (np. paczka_01.zip) do folderu wyżej (na konsoli: sdmc:/minisharpnx/).
// Po co: przez kabel USB (MTP) tysiące małych plików kopiują się godzinami, kilkanaście dużych paczek – minuty.
// Paczka najwyżej ok. 200 MB (MiniSharp trzyma otwarty plik w pamięci, na Switchu limit 256 MB). Rozpakowana bez
// błędów paczka jest kasowana (miejsce na karcie). Postęp na ekranie i w pliku rozpakuj.txt.
using System.IO;
using System.IO.Compression;
using System.Text;

// ZIP: spis plików z końca archiwum, każdy plik czytany osobno (bez kompresji albo deflate)
class Zip
{
    FileStream plik;
    BinaryReader r;
    public List<string> Nazwy = new List<string>();
    List<int> wpisy = new List<int>();

    public Zip(string sciezka)
    {
        plik = File.OpenRead(sciezka);
        r = new BinaryReader(plik);
        int dl = (int)plik.Length;
        int ogon = Math.Min(dl, 65536 + 22);
        plik.Position = dl - ogon;
        byte[] b = r.ReadBytes(ogon);
        int e = -1;
        for (int i = b.Length - 22; i >= 0 && e < 0; i--)
            if (b[i] == 0x50 && b[i + 1] == 0x4b && b[i + 2] == 5 && b[i + 3] == 6) e = i;
        if (e < 0) throw new InvalidDataException("to nie jest ZIP: " + sciezka);
        int ile = b[e + 10] | (b[e + 11] << 8);
        int spis = b[e + 16] | (b[e + 17] << 8) | (b[e + 18] << 16) | (b[e + 19] << 24);
        plik.Position = spis;
        for (int i = 0; i < ile; i++)
        {
            int at = (int)plik.Position;
            if (r.ReadInt32() != 0x02014b50) throw new InvalidDataException("zly wpis ZIP " + i);
            plik.Position = at + 28;
            int n = r.ReadUInt16(), extra = r.ReadUInt16(), kom = r.ReadUInt16();
            plik.Position = at + 46;
            Nazwy.Add(Encoding.UTF8.GetString(r.ReadBytes(n)).Replace("\\", "/"));
            wpisy.Add(at);
            plik.Position = at + 46 + n + extra + kom;
        }
    }

    public byte[] Czytaj(int i)
    {
        int at = wpisy[i];
        plik.Position = at + 10;
        int metoda = r.ReadUInt16();
        plik.Position = at + 20;
        int spak = r.ReadInt32(), cale = r.ReadInt32();
        plik.Position = at + 42;
        int lokalny = r.ReadInt32();
        plik.Position = lokalny + 26;
        int n = r.ReadUInt16(), extra = r.ReadUInt16();
        plik.Position = lokalny + 30 + n + extra;
        byte[] dane = r.ReadBytes(spak);
        if (metoda == 0) return dane;
        if (metoda != 8) throw new InvalidDataException(Nazwy[i] + ": metoda ZIP " + metoda);
        var wynik = new MemoryStream();
        using (var z = new DeflateStream(new MemoryStream(dane), CompressionMode.Decompress))
            z.CopyTo(wynik);
        byte[] w = wynik.ToArray();
        if (w.Length != cale) throw new InvalidDataException(Nazwy[i] + ": " + w.Length + " bajtow zamiast " + cale);
        return w;
    }

    public void Zamknij() { plik.Close(); }
}

class Program
{
    static string Cel = "..";              // dokąd rozpakować (folder nad programem)
    static List<string> paczki = new List<string>();
    static int paczka = -1, wpis = 0, bledy = 0, plikow = 0;
    static Zip zip;
    static string stan = "";
    static int start;
    static bool koniec = false;

    static void Main()
    {
        foreach (string p in Directory.GetFiles(".", "*.zip")) paczki.Add(p);
        paczki.Sort();
        start = Time.Millis();
        Log("--- paczek: " + paczki.Count);
        Nastepna();
    }

    static void Nastepna()
    {
        if (zip != null)
        {
            zip.Zamknij();
            zip = null;
            if (bledy == 0) File.Delete(paczki[paczka]);     // rozpakowana bez błędów – miejsce na karcie
        }
        paczka++;
        wpis = 0;
        if (paczka >= paczki.Count) { koniec = true; Log("KONIEC: " + plikow + " plikow, bledow " + bledy + ", " + Sekundy() + " s"); return; }
        int t0 = Time.Millis();
        try { zip = new Zip(paczki[paczka]); }
        catch (Exception e) { bledy++; Log("BLAD " + paczki[paczka] + ": " + e.Message); Nastepna(); return; }
        Log(Path.GetFileName(paczki[paczka]) + ": " + zip.Nazwy.Count + " plikow, otwarcie " + (Time.Millis() - t0) + " ms");
    }

    static void Update()
    {
        if (koniec || zip == null) return;
        int t0 = Time.Millis();
        while (Time.Millis() - t0 < 100 && zip != null)      // tyle plików, ile się zmieści w 0,1 s (ekran żyje)
        {
            if (wpis >= zip.Nazwy.Count) { Nastepna(); return; }
            string n = zip.Nazwy[wpis];
            stan = n;
            try
            {
                string cel = Cel + "/" + n;
                if (n.EndsWith("/")) Directory.CreateDirectory(cel);
                else
                {
                    Directory.CreateDirectory(Folder(cel));
                    File.WriteAllBytes(cel, zip.Czytaj(wpis));
                    plikow++;
                }
            }
            catch (Exception e) { bledy++; Log("BLAD " + n + ": " + e.Message); }
            wpis++;
        }
    }

    static void Draw()
    {
        Gfx.Clear(Color.Black);
        Gfx.Text(40, 40, "Rozpakuj", Color.Yellow, 40);
        if (paczki.Count == 0) { Gfx.Text(40, 120, "Brak paczek .zip obok programu.", Color.White, 28); return; }
        int nr = Math.Min(paczka + 1, paczki.Count);
        Gfx.Text(40, 120, "paczka " + nr + " / " + paczki.Count + (zip != null ? ", plik " + wpis + " / " + zip.Nazwy.Count : ""), Color.White, 28);
        Gfx.Text(40, 170, "plikow: " + plikow + ", bledow: " + bledy + ", " + Sekundy() + " s", Color.White, 28);
        // pasek postępu (paczki)
        float czesc = paczki.Count == 0 ? 1 : (paczka + (zip != null && zip.Nazwy.Count > 0 ? (float)wpis / zip.Nazwy.Count : 0)) / paczki.Count;
        Gfx.Rect(40, 230, 1200, 30, Color.DarkGray);
        Gfx.Rect(40, 230, 1200 * Math.Min(czesc, 1), 30, Color.Green);
        if (koniec) Gfx.Text(40, 300, bledy == 0 ? "Gotowe. Paczki skasowane." : "Gotowe z bledami - zobacz rozpakuj.txt", bledy == 0 ? Color.Green : Color.Red, 32);
        else Gfx.Text(40, 300, stan, Color.LightGray, 22);
    }

    static int Sekundy() => (Time.Millis() - start) / 1000;

    static string Folder(string p)
    {
        for (int i = p.Length - 1; i >= 0; i--) if (p[i] == '/') return p.Substring(0, i);
        return ".";
    }

    static void Log(string s)
    {
        Console.WriteLine(s);
        try { File.AppendAllText("rozpakuj.txt", s + "\n"); } catch (Exception) { }
    }
}
