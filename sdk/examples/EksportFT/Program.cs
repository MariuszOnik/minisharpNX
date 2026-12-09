// Eksport zasobów Fallout Tactics do formatów MiniSharpa – narzędzie na PC (gra musi być zainstalowana).
// Uruchom w Studio albo: build\minisharp.exe <folder z tym projektem> --frames 1. Wynik w folderze FT/ obok Program.cs:
//   FT/mapy/<misja>/      kafle_N.png + iso.json + mapa.json (jak w MapaFT; wczytuje Mapa.Wczytaj z IsoMapa)
//   FT/sprajty/<rodzaj>/<nazwa>.spr   sprajty jak w grze (gra rozpakowuje potrzebne animacje sama, zob. AnimacjeFT)
//   FT/dzwieki/...        pliki WAV skopiowane z archiwów (MP3 pomijane – MiniSharp ich nie odtwarza)
// Potem cały folder FT/ na kartę Switcha (np. do sdmc:/minisharpnx/FT/). Dane gry są tylko dla Ciebie – nie do repo.
// Czytniki formatów: ../MapaFT/czytnik (misje, kafle, archiwa .bos) i ../SprajtyFT/czytnik (sprajty) – zob. uses.txt.
using IsoMapa;
using System.IO;

class Program
{
    static string Gra = "C:/Program Files (x86)/Steam/steamapps/common/Fallout Tactics/core";
    static string Wyjscie = "FT";
    static bool Mapy = true, Sprajty = true, Dzwieki = true;
    static int Proba = 0;                  // > 0: tylko tyle pierwszych misji / sprajtów / dźwięków (żeby policzyć czas)

    static int bledy = 0;

    static void Main()
    {
        if (!Directory.Exists(Gra)) { Console.WriteLine("nie ma gry w " + Gra + " (popraw Gra w Program.cs)"); return; }
        Directory.CreateDirectory(Wyjscie);
        if (Dzwieki) EksportDzwiekow();
        if (Mapy) EksportMap();
        if (Sprajty) EksportSprajtow();
        Console.WriteLine("KONIEC, bledow: " + bledy);
    }

    // ---------- mapy: misje luzem w campaigns/missions/core i w archiwach Mis-*.bos, mis-*.bos ----------
    static void EksportMap()
    {
        FtImport.Gadaj = false;
        var kafle = new FtBos(Gra + "/tiles_0.bos");
        var gotowe = new Dictionary<string, bool>();
        int n = 0;
        foreach (string p in Posortowane(Directory.GetFiles(Gra + "/campaigns/missions/core", "*.mis")))
        {
            if (Proba > 0 && n >= Proba) break;
            n++;
            Mapa(File.ReadAllBytes(p), NazwaPliku(p), kafle, gotowe);
        }
        foreach (string a in Posortowane(Directory.GetFiles(Gra, "*.bos")))
        {
            string an = NazwaPliku(a).ToLower();
            if (!an.StartsWith("mis-")) continue;
            var bos = new FtBos(a);
            foreach (string m in bos.Pliki(".mis"))
            {
                if (Proba > 0 && n >= Proba) break;
                n++;
                Mapa(bos.Czytaj(m), NazwaPliku(m), kafle, gotowe);
            }
            bos.Zamknij();
        }
        kafle.Zamknij();
        Console.WriteLine("mapy: " + gotowe.Count);
    }

    static void Mapa(byte[] mis, string plik, FtBos kafle, Dictionary<string, bool> gotowe)
    {
        string nazwa = plik.ToLower();
        if (nazwa.EndsWith(".mis")) nazwa = nazwa.Substring(0, nazwa.Length - 4);
        if (gotowe.ContainsKey(nazwa)) { Console.WriteLine("  " + nazwa + ": druga kopia, pomijam"); return; }
        gotowe[nazwa] = true;
        try
        {
            int ile = FtImport.Mapa(mis, plik, kafle, Wyjscie + "/mapy/" + nazwa);
            Console.WriteLine("mapa " + nazwa + ": " + ile + " obiektow");
        }
        catch (Exception e) { bledy++; Console.WriteLine("BLAD mapa " + nazwa + ": " + e.Message); }
    }

    // ---------- sprajty: spr-*.bos, w środku sprites/<rodzaj>/<nazwa>.spr – kopiowane bez zmian ----------
    // Gra rozpakowuje z nich tylko potrzebne animacje (FtSprite.Open + Decode, obrazek: Gfx.MakeImage) – zob.
    // przykład AnimacjeFT. Zamiana wszystkiego na PNG dawała ok. 2x więcej danych niż oryginał.
    static void EksportSprajtow()
    {
        int n = 0;
        foreach (string a in Posortowane(Directory.GetFiles(Gra, "*.bos")))
        {
            if (!NazwaPliku(a).ToLower().StartsWith("spr-")) continue;
            var bos = new FtBos(a);
            int tu = 0;
            foreach (string s in bos.Pliki(".spr"))
            {
                if (Proba > 0 && n >= Proba) break;
                string wzgl = s.StartsWith("sprites/") ? s.Substring(8) : s;
                string cel = Wyjscie + "/sprajty/" + wzgl;
                try
                {
                    Directory.CreateDirectory(Folder(cel));
                    File.WriteAllBytes(cel, bos.Czytaj(s));
                    n++; tu++;
                }
                catch (Exception e) { bledy++; Console.WriteLine("BLAD sprajt " + s + ": " + e.Message); }
            }
            Console.WriteLine("archiwum " + NazwaPliku(a) + ": " + tu + " sprajtow");
            bos.Zamknij();
        }
        Console.WriteLine("sprajty: " + n);
    }

    // ---------- dźwięki: WAV z sound_*.bos kopiowane bez zmian ----------
    static void EksportDzwiekow()
    {
        int wav = 0, mp3 = 0;
        foreach (string a in Posortowane(Directory.GetFiles(Gra, "*.bos")))
        {
            if (!NazwaPliku(a).ToLower().StartsWith("sound")) continue;
            var bos = new FtBos(a);
            mp3 += bos.Pliki(".mp3").Count;
            foreach (string s in bos.Pliki(".wav"))
            {
                if (Proba > 0 && wav >= Proba) break;
                string wzgl = s.StartsWith("sound/") ? s.Substring(6) : s;
                string cel = Wyjscie + "/dzwieki/" + wzgl;
                try
                {
                    Directory.CreateDirectory(Folder(cel));
                    File.WriteAllBytes(cel, bos.Czytaj(s));
                    wav++;
                }
                catch (Exception e) { bledy++; Console.WriteLine("BLAD dzwiek " + s + ": " + e.Message); }
            }
            bos.Zamknij();
        }
        Console.WriteLine("dzwieki: " + wav + " WAV skopiowanych, " + mp3 + " MP3 pominietych");
    }

    // ---------- ścieżki (bez LastIndexOf, którego MiniSharp nie ma) ----------
    static int OstatniUkosnik(string p)
    {
        for (int i = p.Length - 1; i >= 0; i--) if (p[i] == '/' || p[i] == '\\') return i;
        return -1;
    }
    static string NazwaPliku(string p) => p.Substring(OstatniUkosnik(p) + 1);
    static string Folder(string p) { int i = OstatniUkosnik(p); return i < 0 ? "." : p.Substring(0, i); }

    static List<string> Posortowane(string[] pliki)
    {
        var l = new List<string>(pliki);
        l.Sort();
        return l;
    }
}
