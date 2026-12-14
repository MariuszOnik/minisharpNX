// Zapis.cs - zapis i wczytanie partii.
// Stan gry ma w sobie odwołania (gracz -> układ, kontrakt -> karta). JSON tego nie zapisze wprost, więc
// przepisujemy stan na "płaskie" klasy: układ jako jego Id, karta jako numer w talii z dane/karty.json.
// Wczytanie robi odwrotnie: nowa partia z tymi samymi graczami, potem nadpisanie stanu z pliku.
using System.IO;
using System.Text.Json;

class ZapisGracza
{
    public string Nazwa { get; set; }
    public bool SI { get; set; }
    public int Styl { get; set; }
    public int Kasa { get; set; }
    public int Rep { get; set; }
    public string Gdzie { get; set; }
    public Dictionary<string, int> Ladunek { get; set; }
    public int Ladownia { get; set; }
    public int Zasieg { get; set; }
    public List<string> Ulepszenia { get; set; }
    public List<int> KontraktKarty { get; set; }
    public List<int> KontraktZostalo { get; set; }
    public bool WzialKontrakt { get; set; }
    public bool Przylecial { get; set; }
    public Dictionary<string, int> KupioneTeraz { get; set; }
}

class ZapisRynku
{
    public string Uklad { get; set; }
    public string Towar { get; set; }
    public int Cena { get; set; }
    public int Licznik { get; set; }
    public int Zmiana { get; set; }
}

class ZapisFabryki
{
    public string Uklad { get; set; }
    public int Wlasciciel { get; set; }              // numer gracza
    public int Magazyn { get; set; }
}

class ZapisGry
{
    public int Wersja { get; set; }
    public string Data { get; set; }
    public int Ludzi { get; set; }
    public int Rywali { get; set; }
    public int Cykl { get; set; }
    public int Ktory { get; set; }
    public string Stan { get; set; }                 // "Wybor" albo "Handel" - zapisujemy tylko w turze człowieka
    public List<int> Kolejnosc { get; set; }         // numery graczy
    public List<ZapisGracza> Gracze { get; set; }
    public List<ZapisRynku> Rynki { get; set; }
    public List<int> Zamkniete { get; set; }         // numery zamkniętych szlaków
    public int Oblawa { get; set; }
    public List<int> TaliaWiesci { get; set; }
    public List<int> TaliaKontraktow { get; set; }
    public List<int> Gielda { get; set; }
    public List<string> Dziennik { get; set; }
    public List<ZapisFabryki> Fabryki { get; set; }  // od wersji 2 (starszy zapis: null = brak fabryk)
}

static class Zapis
{
    // JEDNO miejsce, które wie, gdzie leżą zapisy. Folder z kropką: eksport Studia go pomija, więc zapisy
    // z PC nie trafiają do paczki. (Na konsoli nowa wersja gry usuwa stary folder razem z zapisem -
    // gdy silnik dostanie folder zapisów poza grą, zmieni się tylko ta funkcja.)
    static string Folder() { return ".zapisy"; }
    static string Plik() { return Folder() + "/zapis.json"; }

    public static bool Jest() { return File.Exists(Plik()); }

    // ustawienia gracza (wielkość liter) - osobny maleńki plik, niezależny od partii
    public static void UstawieniaZapisz()
    {
        if (!Directory.Exists(Folder())) Directory.CreateDirectory(Folder());
        File.WriteAllText(Folder() + "/ustawienia.txt", "litery " + R.Poziom);
    }

    public static void UstawieniaWczytaj()
    {
        string p = Folder() + "/ustawienia.txt";
        if (!File.Exists(p)) return;
        string[] a = File.ReadAllText(p).Trim().Split(' ');
        if (a.Length == 2 && a[0] == "litery") R.Ustaw(int.Parse(a[1]));
    }

    public static string Opis()
    {
        if (!Jest()) return "";
        ZapisGry z = JsonSerializer.Deserialize<ZapisGry>(File.ReadAllText(Plik()));
        return "cykl " + z.Cykl + " / " + Gra.Cykli + ", " + z.Data;
    }

    static int Nr<T>(List<T> l, T x) { return l.IndexOf(x); }

    public static void Zapisz(string stan, int ludzi, int rywali)
    {
        ZapisGry z = new ZapisGry();
        z.Wersja = 2;
        z.Data = "tura: " + Gra.Aktywny.Nazwa;        // (silnik nie ma DateTime)
        z.Ludzi = ludzi; z.Rywali = rywali;
        z.Cykl = Gra.Cykl; z.Ktory = Gra.Ktory; z.Stan = stan; z.Oblawa = Gra.Oblawa;
        z.Kolejnosc = new List<int>();
        foreach (Gracz g in Gra.Kolejnosc) z.Kolejnosc.Add(Gra.Gracze.IndexOf(g));
        z.Gracze = new List<ZapisGracza>();
        foreach (Gracz g in Gra.Gracze)
        {
            ZapisGracza zg = new ZapisGracza();
            zg.Nazwa = g.Nazwa; zg.SI = g.SI; zg.Styl = g.Styl; zg.Kasa = g.Kasa; zg.Rep = g.Rep;
            zg.Gdzie = g.Gdzie.Id; zg.Ladunek = g.Ladunek; zg.Ladownia = g.Ladownia; zg.Zasieg = g.Zasieg;
            zg.Ulepszenia = g.Ulepszenia; zg.WzialKontrakt = g.WzialKontrakt; zg.Przylecial = g.Przylecial;
            zg.KupioneTeraz = g.KupioneTeraz;
            zg.KontraktKarty = new List<int>(); zg.KontraktZostalo = new List<int>();
            foreach (Kontrakt k in g.Kontrakty)
            {
                zg.KontraktKarty.Add(Nr(Dane.Talie.Kontrakty, k.Karta));
                zg.KontraktZostalo.Add(k.Zostalo);
            }
            z.Gracze.Add(zg);
        }
        z.Rynki = new List<ZapisRynku>();
        foreach (Uklad u in Gra.Uklady)
            foreach (Rynek r in u.Rynki)
                z.Rynki.Add(new ZapisRynku { Uklad = u.Id, Towar = r.Towar.Id, Cena = r.Cena, Licznik = r.Licznik, Zmiana = r.Zmiana });
        z.Zamkniete = new List<int>();
        for (int i = 0; i < Gra.Szlaki.Count; i++) if (Gra.Szlaki[i].Zamkniety) z.Zamkniete.Add(i);
        z.TaliaWiesci = new List<int>();
        foreach (KartaWiesci k in Gra.TaliaWiesci) z.TaliaWiesci.Add(Nr(Dane.Talie.Wiesci, k));
        z.TaliaKontraktow = new List<int>();
        foreach (KartaKontraktu k in Gra.TaliaKontraktow) z.TaliaKontraktow.Add(Nr(Dane.Talie.Kontrakty, k));
        z.Gielda = new List<int>();
        foreach (KartaKontraktu k in Gra.Gielda) z.Gielda.Add(Nr(Dane.Talie.Kontrakty, k));
        z.Dziennik = Gra.Dziennik;
        z.Fabryki = new List<ZapisFabryki>();
        foreach (Uklad u in Gra.Uklady)
            if (u.Wlasciciel != null) z.Fabryki.Add(new ZapisFabryki { Uklad = u.Id, Wlasciciel = Gra.Gracze.IndexOf(u.Wlasciciel), Magazyn = u.Magazyn });
        if (!Directory.Exists(Folder())) Directory.CreateDirectory(Folder());
        File.WriteAllText(Plik(), JsonSerializer.Serialize(z));
    }

    // zwraca zapisany stan ("Wybor"/"Handel") albo null, gdy zapisu nie ma
    public static ZapisGry Wczytaj()
    {
        if (!Jest()) return null;
        ZapisGry z = JsonSerializer.Deserialize<ZapisGry>(File.ReadAllText(Plik()));
        Gra.Nowa(z.Ludzi, z.Rywali);
        Gra.Dziennik.Clear();
        Gra.Cykl = z.Cykl; Gra.Oblawa = z.Oblawa;
        for (int i = 0; i < Gra.Gracze.Count && i < z.Gracze.Count; i++)
        {
            Gracz g = Gra.Gracze[i];
            ZapisGracza zg = z.Gracze[i];
            g.Nazwa = zg.Nazwa; g.SI = zg.SI; g.Styl = zg.Styl; g.Kasa = zg.Kasa; g.Rep = zg.Rep;
            g.Gdzie = Gra.Znajdz(zg.Gdzie); g.Ladunek = zg.Ladunek; g.Ladownia = zg.Ladownia; g.Zasieg = zg.Zasieg;
            g.Ulepszenia = zg.Ulepszenia; g.WzialKontrakt = zg.WzialKontrakt; g.Przylecial = zg.Przylecial;
            g.KupioneTeraz = zg.KupioneTeraz;
            g.Kontrakty.Clear();
            for (int k = 0; k < zg.KontraktKarty.Count; k++)
                g.Kontrakty.Add(new Kontrakt { Karta = Dane.Talie.Kontrakty[zg.KontraktKarty[k]], Zostalo = zg.KontraktZostalo[k] });
        }
        Gra.Kolejnosc = new List<Gracz>();
        foreach (int i in z.Kolejnosc) Gra.Kolejnosc.Add(Gra.Gracze[i]);
        Gra.Ktory = z.Ktory;
        foreach (ZapisRynku zr in z.Rynki)
        {
            Rynek r = Gra.Znajdz(zr.Uklad).Rynek(zr.Towar);
            r.Cena = zr.Cena; r.Licznik = zr.Licznik; r.Zmiana = zr.Zmiana;
        }
        foreach (Szlak s in Gra.Szlaki) s.Zamkniety = false;
        foreach (int i in z.Zamkniete) Gra.Szlaki[i].Zamkniety = true;
        Gra.TaliaWiesci = new List<KartaWiesci>();
        foreach (int i in z.TaliaWiesci) Gra.TaliaWiesci.Add(Dane.Talie.Wiesci[i]);
        Gra.TaliaKontraktow = new List<KartaKontraktu>();
        foreach (int i in z.TaliaKontraktow) Gra.TaliaKontraktow.Add(Dane.Talie.Kontrakty[i]);
        Gra.Gielda = new List<KartaKontraktu>();
        foreach (int i in z.Gielda) Gra.Gielda.Add(Dane.Talie.Kontrakty[i]);
        foreach (string t in z.Dziennik) Gra.Dziennik.Add(t);
        if (z.Fabryki != null)
            foreach (ZapisFabryki f in z.Fabryki)
            {
                Uklad u = Gra.Znajdz(f.Uklad);
                u.Wlasciciel = Gra.Gracze[f.Wlasciciel];
                u.Magazyn = f.Magazyn;
            }
        Gra.Okna.Clear();
        Gra.Zapisz("Wczytano zapis.");
        return z;
    }
}
