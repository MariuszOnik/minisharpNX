// Zasady.cs - "instrukcja" przepisana na kod. Każda funkcja odpowiada jednemu akapitowi zasad
// (patrz gry/Poradniki/poradniki/kupcy-mglawicy/03-zasady.md). Tu NIE MA rysowania ani przycisków: same reguły. Dzięki temu
// gracza komputerowego (SI.cs) obowiązują dokładnie te same zasady co człowieka.

// Komunikat dla gracza: karta wieści, wynik rzutu, raport z rynku. Gra pokazuje je po kolei (kolejka).
class Okno
{
    public string Tytul;
    public string Tekst;
    public string Obraz;        // klucz obrazka karty ("piraci", "kontrakt"...) albo null
    public List<int> Kosci;     // wyrzucone oczka (animowane) albo null
    public int Kolor = 0x2A3550;
}

static class Gra
{
    public const int Cykli = 10;            // tyle "rund" trwa partia
    public const int RepMax = 10;

    public static List<Uklad> Uklady = new List<Uklad>();
    public static List<Szlak> Szlaki = new List<Szlak>();
    public static List<Gracz> Gracze = new List<Gracz>();
    public static List<Gracz> Kolejnosc = new List<Gracz>();   // kolejność w tym cyklu
    public static int Cykl = 1;
    public static int Ktory = 0;                                 // indeks w Kolejnosc
    public static Gracz Aktywny { get { return Kolejnosc[Ktory < Kolejnosc.Count ? Ktory : Kolejnosc.Count - 1]; } }

    public static List<KartaWiesci> TaliaWiesci = new List<KartaWiesci>();
    public static List<KartaKontraktu> TaliaKontraktow = new List<KartaKontraktu>();
    public static List<KartaKontraktu> Gielda = new List<KartaKontraktu>();   // 3 odkryte kontrakty
    public static int Oblawa = 0;                                // dodatkowa ochrona w tym cyklu

    public static List<string> Dziennik = new List<string>();
    public static List<Okno> Okna = new List<Okno>();

    public static bool Echo = false;        // dziennik także na konsolę (testy)
    public static void Zapisz(string t)
    {
        if (Echo) Console.WriteLine("[" + Cykl + "] " + t);
        Dziennik.Add(t);
        if (Dziennik.Count > 40) Dziennik.RemoveAt(0);
    }
    public static void Pokaz(Okno o) { Okna.Add(o); }
    public static int K6() { return Random.Range(1, 7); }

    // ---------- przygotowanie partii (w planszówce: rozłożenie planszy i żetonów) ----------
    // ludzi = gracze przy padzie (gorące krzesło), rywali = kupcy komputerowi; razem 2..4
    public static void Nowa(int ludzi, int rywali)
    {
        Uklady.Clear(); Szlaki.Clear(); Gracze.Clear(); Dziennik.Clear(); Okna.Clear(); Gielda.Clear();
        Cykl = 1; Ktory = 0; Oblawa = 0;
        foreach (UkladDef d in Dane.Swiat.Uklady)
        {
            Uklad u = new Uklad();
            u.Def = d;
            u.Indeks = Uklady.Count;
            foreach (RynekDef rd in d.Rynki)
            {
                Rynek r = new Rynek();
                r.Towar = Dane.Towar(rd.Towar);
                r.Cena = rd.Cena; r.Baza = rd.Cena;
                u.Rynki.Add(r);
            }
            Uklady.Add(u);
        }
        foreach (SzlakDef sd in Dane.Swiat.Szlaki)
        {
            Szlak s = new Szlak();
            s.A = Znajdz(sd.A); s.B = Znajdz(sd.B); s.Ryzyko = sd.Ryzyko;
            s.A.Sasiedzi.Add(s.B); s.B.Sasiedzi.Add(s.A);
            Szlaki.Add(s);
        }
        // talie: kopia i tasowanie
        TaliaWiesci = new List<KartaWiesci>(Dane.Talie.Wiesci);
        Tasuj(TaliaWiesci);
        TaliaKontraktow = new List<KartaKontraktu>(Dane.Talie.Kontrakty);
        Tasuj(TaliaKontraktow);
        while (Gielda.Count < 3) DobierzKontrakt();

        // kolejność, w jakiej dochodzą rywale: najpierw przemytnik (z nim najciekawiej grać solo)
        string[] imionaSI = { "Kapitan Brzęk", "Mirka Kontrakt", "Vera Ostrożna", "Nova Szybka" };
        int[] stylSI = { 1, 2, 0, 0 };
        int[] kolory = { 0x3FA9F5, 0xE8504A, 0xF2C230, 0x5CCB5F };
        string[] start = { "zenit", "ogrod", "lodowiec", "kuznia" };
        for (int i = 0; i < ludzi + rywali && i < 4; i++)
        {
            Gracz g = new Gracz();
            g.SI = i >= ludzi;
            int s = i - ludzi;
            g.Nazwa = g.SI ? imionaSI[s] : (ludzi == 1 ? "Ty" : "Gracz " + (i + 1));
            g.Styl = g.SI ? stylSI[s] : 0;
            g.Kolor = kolory[i];
            g.Statek = i;
            g.Gdzie = Znajdz(start[i]);
            Gracze.Add(g);
        }
        UstalKolejnosc();
        Zapisz("Nowa partia. " + Cykli + " cykli handlu.");
    }

    public static Uklad Znajdz(string id)
    {
        foreach (Uklad u in Uklady) if (u.Id == id) return u;
        return null;
    }

    public static void Tasuj<T>(List<T> l)
    {
        for (int i = l.Count - 1; i > 0; i--)
        {
            int j = Random.Range(0, i + 1);
            T t = l[i]; l[i] = l[j]; l[j] = t;
        }
    }

    // biedniejszy gracz rusza pierwszy (zamiast licytacji inicjatywy) - wyrównuje szanse
    public static void UstalKolejnosc()
    {
        Kolejnosc = new List<Gracz>(Gracze);
        Kolejnosc.Sort((a, b) => a.Kasa - b.Kasa);
        Ktory = 0;
    }

    // ---------- szlaki i ruch ----------
    public static Szlak SzlakMiedzy(Uklad a, Uklad b)
    {
        foreach (Szlak s in Szlaki)
            if ((s.A == a && s.B == b) || (s.A == b && s.B == a)) return s;
        return null;
    }

    // przeszukiwanie wszerz (BFS): odległość w skokach do każdego układu po otwartych szlakach
    public static Dictionary<Uklad, int> Odleglosci(Uklad skad)
    {
        Dictionary<Uklad, int> odl = new Dictionary<Uklad, int>();
        Queue<Uklad> kolejka = new Queue<Uklad>();
        odl[skad] = 0;
        kolejka.Enqueue(skad);
        while (kolejka.Count > 0)
        {
            Uklad u = kolejka.Dequeue();
            foreach (Uklad v in u.Sasiedzi)
            {
                if (odl.ContainsKey(v)) continue;
                if (SzlakMiedzy(u, v).Zamkniety) continue;
                odl[v] = odl[u] + 1;
                kolejka.Enqueue(v);
            }
        }
        return odl;
    }

    // najkrótsza droga; przy remisie wybiera bezpieczniejszą (mniejsza suma ryzyka)
    public static List<Uklad> Droga(Uklad skad, Uklad dokad)
    {
        Dictionary<Uklad, int> odl = Odleglosci(dokad);      // liczone od celu: idziemy "w dół"
        List<Uklad> d = new List<Uklad>();
        if (!odl.ContainsKey(skad)) return d;
        Uklad u = skad;
        while (u != dokad)
        {
            Uklad best = null; int bestR = 99;
            foreach (Uklad v in u.Sasiedzi)
            {
                Szlak s = SzlakMiedzy(u, v);
                if (s.Zamkniety || !odl.ContainsKey(v) || odl[v] != odl[u] - 1) continue;
                if (s.Ryzyko < bestR) { best = v; bestR = s.Ryzyko; }
            }
            d.Add(best);
            u = best;
        }
        return d;
    }

    public static List<Uklad> Osiagalne(Gracz g)
    {
        List<Uklad> l = new List<Uklad>();
        foreach (var kv in Odleglosci(g.Gdzie))
            if (kv.Value >= 1 && kv.Value <= g.Zasieg) l.Add(kv.Key);
        return l;
    }

    public static int RyzykoSzlaku(Gracz g, Szlak s)
    {
        int r = s.Ryzyko - (g.Ma("oslony") ? 1 : 0);
        return r < 0 ? 0 : r;
    }

    // jeden skok po szlaku; zwraca opis wydarzenia albo null
    public static void Skok(Gracz g, Uklad dokad)
    {
        Szlak s = SzlakMiedzy(g.Gdzie, dokad);
        g.Gdzie = dokad;
        g.Przylecial = true;
        int r = RyzykoSzlaku(g, s);
        if (r <= 0) return;
        int k = K6();
        bool atak = k <= r;
        string t = "Szlak " + s.A.Nazwa + " – " + s.B.Nazwa + ": ryzyko " + r + " (atak na 1" + (r > 1 ? "–" + r : "") + "). ";
        if (atak) t += Napad(g);
        else t += "Piraci nie zauważyli statku.";
        Zapisz(g.Nazwa + ": " + (atak ? "napad piratów!" : "szlak bezpieczny (k6=" + k + ")"));
        if (!g.SI) Pokaz(new Okno { Tytul = atak ? "Piraci!" : "Spokojny przelot", Tekst = t, Obraz = atak ? "piraci" : null, Kosci = new List<int> { k }, Kolor = atak ? 0x5A2020 : 0x20402A });
    }

    // piraci zabierają 1/3 każdego towaru (zaokrąglone w górę); pusty statek płaci 20 kr okupu
    public static string Napad(Gracz g)
    {
        if (g.Zajete() == 0)
        {
            int o = g.Kasa < 20 ? g.Kasa : 20;
            g.Kasa -= o;
            return "Ładownia pusta - piraci zabrali " + o + " kr okupu.";
        }
        string t = "Piraci zabrali:";
        foreach (string id in new List<string>(g.Ladunek.Keys))
        {
            int n = (g.Ile(id) + 2) / 3;
            g.Dodaj(id, -n);
            t += " " + n + " " + Dane.Towar(id).Nazwa + ",";
        }
        return Tekst.BezKonca(t, ",") + ".";
    }

    public static int Ochrona(Gracz g, Uklad u)
    {
        if (u.Def.Ochrona == 0) return 0;
        int o = u.Def.Ochrona + Oblawa - (g.Ma("skrytka") ? 2 : 0);
        return o < 0 ? 0 : o;
    }

    // kontrola celna po przylocie: tylko gdy statek wiezie Pył Snów
    public static void Kontrola(Gracz g)
    {
        int pyl = g.Ile("pyl");
        if (pyl == 0) return;
        int o = Ochrona(g, g.Gdzie);
        if (o == 0) return;
        int k = K6();
        string t = g.Gdzie.Nazwa + ": ochrona " + o + " (wpadka na 1" + (o > 1 ? "–" + o : "") + "). ";
        bool wpadka = k <= o;
        if (wpadka)
        {
            int kara = 60 < g.Kasa ? 60 : g.Kasa;
            g.Dodaj("pyl", -pyl);
            g.Kasa -= kara;
            ZmienRep(g, -2);
            t += "Celnicy znaleźli " + pyl + " Pyłu Snów! Konfiskata, grzywna " + kara + " kr, reputacja -2.";
        }
        else t += "Celnik przeciągnął się, ziewnął i przepuścił statek.";
        Zapisz(g.Nazwa + ": kontrola celna - " + (wpadka ? "WPADKA" : "czysto"));
        if (!g.SI) Pokaz(new Okno { Tytul = wpadka ? "Wpadka na kontroli" : "Kontrola celna", Tekst = t, Obraz = wpadka ? "oblawa" : null, Kosci = new List<int> { k }, Kolor = wpadka ? 0x5A2020 : 0x20402A });
    }

    public static void ZmienRep(Gracz g, int o)
    {
        g.Rep += o;
        if (g.Rep < 0) g.Rep = 0;
        if (g.Rep > RepMax) g.Rep = RepMax;
    }

    // ---------- handel ----------
    public static bool MozeKupic(Gracz g, string towar)
    {
        Rynek r = g.Gdzie.Rynek(towar);
        return r != null && g.Kasa >= r.CenaKupna() && g.Wolne() > 0;
    }
    public static bool MozeSprzedac(Gracz g, string towar)
    {
        return g.Gdzie.Rynek(towar) != null && g.Ile(towar) > 0;
    }
    public static void Kup(Gracz g, string towar)
    {
        if (!MozeKupic(g, towar)) return;
        Rynek r = g.Gdzie.Rynek(towar);
        g.Kasa -= r.CenaKupna();
        g.Dodaj(towar, 1);
        g.KupioneTeraz[towar] = (g.KupioneTeraz.ContainsKey(towar) ? g.KupioneTeraz[towar] : 0) + 1;
        r.Kupiono();
    }
    public static void Sprzedaj(Gracz g, string towar)
    {
        if (!MozeSprzedac(g, towar)) return;
        Rynek r = g.Gdzie.Rynek(towar);
        g.Kasa += r.CenaSprzedazy();
        g.Dodaj(towar, -1);
        r.Sprzedano();
    }

    // ---------- kontrakty ----------
    public static void DobierzKontrakt()
    {
        if (TaliaKontraktow.Count == 0) return;
        Gielda.Add(TaliaKontraktow[0]);
        TaliaKontraktow.RemoveAt(0);
    }
    public static bool MozeWziac(Gracz g, KartaKontraktu k)
    {
        return !g.WzialKontrakt && g.Kontrakty.Count < 2 && g.Rep >= k.MinRep;
    }
    public static void WezKontrakt(Gracz g, KartaKontraktu k)
    {
        if (!MozeWziac(g, k)) return;
        g.Kontrakty.Add(new Kontrakt { Karta = k, Zostalo = k.Termin });
        g.WzialKontrakt = true;
        Gielda.Remove(k);
        DobierzKontrakt();
        Zapisz(g.Nazwa + " bierze kontrakt: " + k.Ile + " " + Dane.Towar(k.Towar).Nazwa + " do " + Znajdz(k.Cel).Nazwa);
    }
    // oddać można tylko PRZYWIEZIONY towar: w turze przylotu, bez sztuk kupionych tu przed chwilą
    // (inaczej kontrakt "10 Żywności do Zenitu" dałoby się spełnić, kupując żywność w Zenicie)
    public static bool MozeDostarczyc(Gracz g, Kontrakt k)
    {
        if (g.Gdzie.Id != k.Karta.Cel || !g.Przylecial) return false;
        int kupione = g.KupioneTeraz.ContainsKey(k.Karta.Towar) ? g.KupioneTeraz[k.Karta.Towar] : 0;
        return g.Ile(k.Karta.Towar) - kupione >= k.Karta.Ile;
    }

    public static void NowaTura(Gracz g)
    {
        g.WzialKontrakt = false;
        g.Przylecial = false;
        g.KupioneTeraz.Clear();
    }
    public static void Dostarcz(Gracz g, Kontrakt k)
    {
        if (!MozeDostarczyc(g, k)) return;
        g.Dodaj(k.Karta.Towar, -k.Karta.Ile);
        g.Kasa += k.Karta.Nagroda;
        ZmienRep(g, k.Karta.Rep);
        g.Kontrakty.Remove(k);
        TaliaKontraktow.Add(k.Karta);       // karta wraca na spód talii
        Zapisz(g.Nazwa + " dostarcza kontrakt: +" + k.Karta.Nagroda + " kr, reputacja +" + k.Karta.Rep);
    }

    // ---------- stocznia ----------
    public static bool MozeUlepszyc(Gracz g, Ulepszenie u)
    {
        return g.Gdzie.Def.Stocznia && !g.Ma(u.Id) && g.Kasa >= u.Cena;
    }
    public static void Ulepsz(Gracz g, Ulepszenie u)
    {
        if (!MozeUlepszyc(g, u)) return;
        g.Kasa -= u.Cena;
        g.Ulepszenia.Add(u.Id);
        if (u.Id == "ladownia") g.Ladownia += 4;
        if (u.Id == "silnik") g.Zasieg += 1;
        Zapisz(g.Nazwa + " kupuje: " + u.Nazwa);
    }

    // ---------- fabryki (rozdz. 13-14 poradnika) ----------
    // Decyzja: zamrozić gotówkę teraz, żeby co cykl dostawać towar za darmo. Hamulce, żeby bogaty nie
    // odjechał reszcie: jedna fabryka na układ (kto pierwszy...), limit na gracza, pełny magazyn stoi
    // (trzeba po towar przylecieć - to kosztuje tury), a wartość fabryki na koniec to tylko połowa ceny.
    public static bool Fabryki = true;                  // false = partia bez fabryk (porównanie w symulacji)

    public static int MagazynMax() { return Dane.Swiat.FabrykaMagazyn > 0 ? Dane.Swiat.FabrykaMagazyn : 6; }
    public static int LimitFabryk() { return Dane.Swiat.FabrykiNaGracza > 0 ? Dane.Swiat.FabrykiNaGracza : 2; }

    public static int IleFabryk(Gracz g)
    {
        int n = 0;
        foreach (Uklad u in Uklady) if (u.Wlasciciel == g) n++;
        return n;
    }

    public static bool MozeZbudowac(Gracz g)
    {
        FabrykaDef f = g.Gdzie.Def.Fabryka;
        return Fabryki && f != null && g.Gdzie.Wlasciciel == null && g.Kasa >= f.Cena &&
               IleFabryk(g) < LimitFabryk() && Cykl < Cykli;           // w ostatnim cyklu nic by nie wyprodukowała
    }

    public static void Zbuduj(Gracz g)
    {
        if (!MozeZbudowac(g)) return;
        Uklad u = g.Gdzie;
        g.Kasa -= u.Def.Fabryka.Cena;
        u.Wlasciciel = g;
        u.Magazyn = 0;
        u.ZbudowanoW = Cykl;
        Zapisz(g.Nazwa + " stawia fabrykę: " + Dane.Towar(u.Def.Fabryka.Towar).Nazwa + " w " + u.Nazwa);
    }

    public static bool MozeOdebrac(Gracz g)
    {
        return g.Gdzie.Wlasciciel == g && g.Gdzie.Magazyn > 0 && g.Wolne() > 0;
    }

    // towar z magazynu do ładowni (ile się zmieści). Liczy się jak KUPIONY tutaj - inaczej fabryka w układzie
    // docelowym kontraktu spełniałaby kontrakt bez lotu (ta sama dziura, co przy zakupach - rozdz. 9)
    public static int Odbierz(Gracz g)
    {
        if (!MozeOdebrac(g)) return 0;
        Uklad u = g.Gdzie;
        string t = u.Def.Fabryka.Towar;
        int n = u.Magazyn < g.Wolne() ? u.Magazyn : g.Wolne();
        u.Magazyn -= n;
        g.Dodaj(t, n);
        g.KupioneTeraz[t] = (g.KupioneTeraz.ContainsKey(t) ? g.KupioneTeraz[t] : 0) + n;
        g.Odebrano += n;
        Zapisz(g.Nazwa + " odbiera z fabryki: " + n + " " + Dane.Towar(t).Nazwa);
        return n;
    }

    // koniec cyklu: każda fabryka dokłada produkcję do magazynu (pełny magazyn = produkcja przepada)
    public static void Produkcja()
    {
        foreach (Uklad u in Uklady)
            if (u.Wlasciciel != null)
            {
                u.Magazyn += u.Def.Fabryka.Produkcja;
                if (u.Magazyn > MagazynMax()) { u.Przepadlo += u.Magazyn - MagazynMax(); u.Magazyn = MagazynMax(); }
            }
    }

    // ---------- faza wieści (początek cyklu) ----------
    public static void Wiesci()
    {
        if (TaliaWiesci.Count == 0) { TaliaWiesci = new List<KartaWiesci>(Dane.Talie.Wiesci); Tasuj(TaliaWiesci); }
        KartaWiesci k = TaliaWiesci[0];
        TaliaWiesci.RemoveAt(0);
        ZastosujWiesci(k);
        Zapisz("Wieści: " + k.Tytul);
        Pokaz(new Okno { Tytul = "Cykl " + Cykl + ": " + k.Tytul, Tekst = k.Tekst, Obraz = k.Obraz, Kolor = 0x2A3550 });
    }

    public static void ZastosujWiesci(KartaWiesci k)
    {
        if (k.Efekt == "cena" || k.Efekt == "cena2")
        {
            ZmienCene(k.Uklad, k.Towar, k.Ile);
            if (k.Efekt == "cena2") ZmienCene(k.Uklad2, k.Towar2 != null ? k.Towar2 : k.Towar, k.Ile2);
        }
        else if (k.Efekt == "zamknij") SzlakMiedzy(Znajdz(k.Uklad), Znajdz(k.Uklad2)).Zamkniety = true;
        else if (k.Efekt == "oblawa") Oblawa = k.Ile;
        else if (k.Efekt == "piraci")
        {
            foreach (Gracz g in Gracze)
                if (g.Gdzie.Id == k.Uklad || g.Gdzie.Id == k.Uklad2)
                    Zapisz(g.Nazwa + ": " + Napad(g));
        }
        else if (k.Efekt == "dotacja")
        {
            foreach (Gracz g in Gracze) if (g.Rep >= 5) g.Kasa += k.Ile;
        }
    }

    static void ZmienCene(string uklad, string towar, int o)
    {
        Rynek r = Znajdz(uklad).Rynek(towar);
        if (r == null) return;
        r.Ustaw(r.Cena + o);
        r.Zmiana = o;
    }

    // ---------- faza rynku (koniec cyklu) ----------
    // dla każdego rynku: 2k6 + popyt z tego cyklu -> zmiana ceny z tabeli; do tego rynek "wraca" do ceny bazowej
    public static int ZmianaZTabeli(int wynik)
    {
        if (wynik <= 4) return -2;
        if (wynik <= 6) return -1;
        if (wynik == 7) return 0;
        if (wynik <= 9) return 1;
        return 2;
    }

    public static void FazaRynku()
    {
        string t = "";
        int duze = 0;
        foreach (Uklad u in Uklady)
            foreach (Rynek r in u.Rynki)
            {
                int rzut = K6() + K6();
                int popyt = r.Licznik / 2;
                int z = ZmianaZTabeli(rzut + popyt);
                int odBazy = r.Baza - r.Cena;
                if (odBazy >= 3) z += 1;
                if (odBazy <= -3) z -= 1;
                int przed = r.Cena;
                r.Ustaw(r.Cena + z);
                r.Zmiana = r.Cena - przed;
                r.Licznik = 0;
                if (r.Zmiana >= 2 || r.Zmiana <= -2)
                {
                    if (duze < 7) t += u.Nazwa + ", " + r.Towar.Nazwa + ": " + przed + " → " + r.Cena + "\n";
                    duze++;
                }
            }
        if (t == "") t = "Spokojnie: ceny drgnęły najwyżej o 1.";
        Zapisz("Rynek: nowe ceny.");
        Pokaz(new Okno { Tytul = "Koniec cyklu " + Cykl + ": rynki", Tekst = "Największe zmiany cen:\n" + t, Obraz = "boom", Kolor = 0x2A3550 });
    }

    // koniec cyklu: terminy kontraktów, burze mijają, nowa kolejność
    public static void KoniecCyklu()
    {
        foreach (Gracz g in Gracze)
        {
            foreach (Kontrakt k in new List<Kontrakt>(g.Kontrakty))
            {
                k.Zostalo--;
                if (k.Zostalo <= 0)
                {
                    g.Kontrakty.Remove(k);
                    ZmienRep(g, -1);
                    TaliaKontraktow.Add(k.Karta);
                    Zapisz(g.Nazwa + ": przepadł kontrakt, reputacja -1");
                }
            }
            g.WzialKontrakt = false;
            // Fundusz Gildii: bankrut nie wypada z gry (w planszówce nudziłby się do końca partii)
            if (g.Kasa < 30 && g.Zajete() == 0)
            {
                g.Kasa += 40;
                ZmienRep(g, -1);
                Zapisz(g.Nazwa + ": pożyczka z Funduszu Gildii +40 kr, reputacja -1");
            }
        }
        Produkcja();
        foreach (Szlak s in Szlaki) s.Zamkniety = false;
        Oblawa = 0;
        Cykl++;
        UstalKolejnosc();
    }

    // ---------- punktacja ----------
    // wartość ładunku liczymy po najniższej cenie w sektorze (ostrożnie), ulepszenia i fabryki za pół ceny,
    // towar w magazynie fabryki jak ładunek
    public static int Majatek(Gracz g)
    {
        int m = g.Kasa + g.Rep * 25;
        foreach (var kv in g.Ladunek) m += NajnizszaCena(kv.Key) * kv.Value;
        foreach (Ulepszenie u in Dane.Talie.Ulepszenia) if (g.Ma(u.Id)) m += u.Cena / 2;
        foreach (Uklad u in Uklady)
            if (u.Wlasciciel == g) m += u.Def.Fabryka.Cena / 2 + u.Magazyn * NajnizszaCena(u.Def.Fabryka.Towar);
        return m;
    }
    public static int NajnizszaCena(string towar)
    {
        int c = 999;
        foreach (Uklad u in Uklady)
        {
            Rynek r = u.Rynek(towar);
            if (r != null && r.CenaSprzedazy() < c) c = r.CenaSprzedazy();
        }
        return c == 999 ? 0 : c;
    }
    public static int NajwyzszaCena(string towar)
    {
        int c = 0;
        foreach (Uklad u in Uklady)
        {
            Rynek r = u.Rynek(towar);
            if (r != null && r.CenaSprzedazy() > c) c = r.CenaSprzedazy();
        }
        return c;
    }
}
