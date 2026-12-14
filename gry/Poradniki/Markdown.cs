// Markdown.cs - zamienia plik .md na listę bloków (nagłówek, akapit, punkt listy, kod, tabela, obrazek...)
// i tekst akapitu na kawałki z różnym stylem (zwykły, **pogrubiony**, *kursywa*, `kod`, [odnośnik](plik.md)).
// To NIE jest pełny Markdown - tylko to, czego używają nasze poradniki. Czego parser nie zna, pokazuje
// jako zwykły tekst (lepiej zobaczyć gwiazdki niż zgubić zdanie).

class Blok
{
    public string Typ;              // naglowek, akapit, punkt, kod, tabela, obraz, cytat, linia
    public int Poziom;              // nagłówek: 1-3; punkt: wcięcie (0, 1, 2)
    public string Tekst = "";       // nagłówek, akapit, punkt, cytat; obraz: podpis
    public string Znacznik = "";    // punkt: "•" albo "3."; obraz: ścieżka pliku
    public List<string> Linie = new List<string>();                 // kod
    public List<List<string>> Wiersze = new List<List<string>>();   // tabela (pierwszy wiersz = nagłówek)
}

class Kawalek
{
    public string Tekst;
    public int Styl;                // 0 zwykły, 1 pogrubiony, 2 kursywa, 3 kod, 4 odnośnik
    public string Cel;              // odnośnik: plik .md (do spisu treści)
}

static class Markdown
{
    public static List<Blok> Bloki(string tekst)
    {
        List<Blok> wynik = new List<Blok>();
        Blok biezacy = null;            // akapit / punkt / cytat, do którego doklejamy kolejne linie
        Blok kod = null;                // otwarty blok ``` ... ```
        int wciecieKodu = 0;
        foreach (string surowa in tekst.Replace("\r", "").Replace("\t", "    ").Split('\n'))
        {
            string l = surowa.Trim();
            int wciecie = Wciecie(surowa);
            if (kod != null)            // wewnątrz bloku kodu wszystko jest dosłowne
            {
                if (l.StartsWith("```")) { kod = null; continue; }
                kod.Linie.Add(surowa.Length >= wciecieKodu && wciecie >= wciecieKodu ? surowa.Substring(wciecieKodu) : l);
                continue;
            }
            if (l.StartsWith("```"))
            {
                kod = new Blok { Typ = "kod" };
                wciecieKodu = wciecie;
                wynik.Add(kod);
                biezacy = null;
                continue;
            }
            if (l == "") { biezacy = null; continue; }
            if (l.StartsWith("#"))
            {
                int p = 0;
                while (p < l.Length && l.Substring(p, 1) == "#") p++;
                wynik.Add(new Blok { Typ = "naglowek", Poziom = p > 3 ? 3 : p, Tekst = l.Substring(p).Trim() });
                biezacy = null;
                continue;
            }
            if (l.StartsWith("|"))
            {
                Blok t = wynik.Count > 0 && wynik[wynik.Count - 1].Typ == "tabela" && biezacy == null ? wynik[wynik.Count - 1] : null;
                if (t == null) { t = new Blok { Typ = "tabela" }; wynik.Add(t); }
                List<string> komorki = Komorki(l);
                if (!CzySeparator(komorki)) t.Wiersze.Add(komorki);
                continue;
            }
            if (l.StartsWith("![") && l.EndsWith(")") && l.IndexOf("](") > 0)
            {
                int k = l.IndexOf("](");
                wynik.Add(new Blok { Typ = "obraz", Tekst = l.Substring(2, k - 2), Znacznik = l.Substring(k + 2, l.Length - k - 3) });
                biezacy = null;
                continue;
            }
            if (l == "---" || l == "***") { wynik.Add(new Blok { Typ = "linia" }); biezacy = null; continue; }
            string znacznik = ZnacznikListy(l);
            if (znacznik != null)
            {
                biezacy = new Blok { Typ = "punkt", Poziom = wciecie / 3 > 2 ? 2 : wciecie / 3, Znacznik = znacznik == "-" || znacznik == "*" ? "•" : znacznik,
                                     Tekst = l.Substring(znacznik.Length).Trim() };
                wynik.Add(biezacy);
                continue;
            }
            if (l.StartsWith(">"))
            {
                string t = l.Substring(1).Trim();
                if (biezacy != null && biezacy.Typ == "cytat") biezacy.Tekst += " " + t;
                else { biezacy = new Blok { Typ = "cytat", Tekst = t }; wynik.Add(biezacy); }
                continue;
            }
            // zwykła linia: dalszy ciąg akapitu / punktu albo nowy akapit
            if (biezacy != null) biezacy.Tekst += " " + l;
            else { biezacy = new Blok { Typ = "akapit", Tekst = l }; wynik.Add(biezacy); }
        }
        return wynik;
    }

    static int Wciecie(string s)
    {
        int n = 0;
        while (n < s.Length && s.Substring(n, 1) == " ") n++;
        return n;
    }

    // "- ", "* " albo "12. " na początku linii; zwraca znacznik bez spacji albo null
    static string ZnacznikListy(string l)
    {
        if (l.StartsWith("- ") || l.StartsWith("* ")) return l.Substring(0, 1);
        int i = 0;
        while (i < l.Length && "0123456789".Contains(l.Substring(i, 1))) i++;
        if (i > 0 && i < l.Length - 1 && l.Substring(i, 2) == ". ") return l.Substring(0, i + 1);
        return null;
    }

    static List<string> Komorki(string l)
    {
        List<string> k = new List<string>();
        string s = l.Trim();
        if (s.StartsWith("|")) s = s.Substring(1);
        if (s.EndsWith("|")) s = s.Substring(0, s.Length - 1);
        foreach (string c in s.Split('|')) k.Add(c.Trim());
        return k;
    }

    static bool CzySeparator(List<string> komorki)
    {
        foreach (string c in komorki)
            if (c.Replace("-", "").Replace(":", "").Trim() != "" || c == "") return false;
        return true;
    }

    // ---------- style wewnątrz tekstu ----------
    public static List<Kawalek> Kawalki(string t)
    {
        List<Kawalek> wynik = new List<Kawalek>();
        string biez = "";
        bool grube = false, pochyle = false;
        int i = 0;
        while (i < t.Length)
        {
            string c = t.Substring(i, 1);
            if (c == "`")                                   // `kod` - do następnego `, bez dalszego parsowania
            {
                int k = t.IndexOf("`", i + 1);
                if (k > i)
                {
                    Dodaj(wynik, biez, grube, pochyle); biez = "";
                    wynik.Add(new Kawalek { Tekst = t.Substring(i + 1, k - i - 1), Styl = 3 });
                    i = k + 1;
                    continue;
                }
            }
            if (c == "*" && i + 1 < t.Length && t.Substring(i + 1, 1) == "*")
            {
                Dodaj(wynik, biez, grube, pochyle); biez = "";
                grube = !grube;
                i += 2;
                continue;
            }
            if (c == "*" && (pochyle || (i + 1 < t.Length && t.Substring(i + 1, 1) != " ")))
            {
                Dodaj(wynik, biez, grube, pochyle); biez = "";
                pochyle = !pochyle;
                i += 1;
                continue;
            }
            if (c == "[")                                   // [tekst](cel)
            {
                int k = t.IndexOf("](", i);
                int z = k > 0 ? t.IndexOf(")", k) : -1;
                if (k > i && z > k)
                {
                    Dodaj(wynik, biez, grube, pochyle); biez = "";
                    foreach (Kawalek w in Kawalki(t.Substring(i + 1, k - i - 1)))
                    {
                        if (w.Styl == 0) w.Styl = 4;
                        w.Cel = t.Substring(k + 2, z - k - 2);
                        wynik.Add(w);
                    }
                    i = z + 1;
                    continue;
                }
            }
            biez += c;
            i++;
        }
        Dodaj(wynik, biez, grube, pochyle);
        return wynik;
    }

    static void Dodaj(List<Kawalek> lista, string t, bool grube, bool pochyle)
    {
        if (t == "") return;
        lista.Add(new Kawalek { Tekst = t, Styl = grube ? 1 : (pochyle ? 2 : 0) });
    }

    // sam tekst bez znaczników (szerokość kolumny tabeli, tytuły w spisie)
    public static string Czysty(string t)
    {
        string s = "";
        foreach (Kawalek k in Kawalki(t)) s += k.Tekst;
        return s;
    }

    // odnośniki do rozdziałów: [tytuł](plik.md) - z nich powstaje spis treści
    public static List<Kawalek> Odnosniki(List<Blok> bloki)
    {
        List<Kawalek> wynik = new List<Kawalek>();
        foreach (Blok b in bloki)
        {
            if (b.Typ != "punkt" && b.Typ != "akapit") continue;
            string poprzedni = "";
            foreach (Kawalek k in Kawalki(b.Tekst))
            {
                if (k.Cel == null || !k.Cel.EndsWith(".md") || k.Cel.Contains("/")) { poprzedni = ""; continue; }
                if (k.Cel == poprzedni) { wynik[wynik.Count - 1].Tekst += k.Tekst; continue; }   // tytuł z kilku stylów
                bool jest = false;
                foreach (Kawalek w in wynik) if (w.Cel == k.Cel) jest = true;
                if (!jest) { wynik.Add(new Kawalek { Tekst = k.Tekst, Cel = k.Cel }); poprzedni = k.Cel; }
                else poprzedni = "";
            }
        }
        return wynik;
    }
}
