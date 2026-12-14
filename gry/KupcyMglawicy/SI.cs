// SI.cs - gracz komputerowy. Nie oszukuje: widzi tylko to, co człowiek widzi na planszy (ceny, szlaki),
// i wywołuje te same funkcje z Zasady.cs. Myśli prosto, "zachłannie": ocenia każdy układ w zasięgu
// liczbą (ile mniej więcej zarobi) i leci tam, gdzie liczba jest największa.
// Styl: 0 = ostrożny (nie przemyca, boi się piratów), 1 = ryzykant (wozi Pył Snów), 2 = kontraktowiec.

static class SI
{
    // jak SI podchodzi do fabryk: 0 nigdy nie buduje, 1 buduje zawsze, gdy może (naiwnie),
    // 2 liczy, czy się opłaci (rachunek). Tryby 0 i 1 są do porównań w Symulacja.cs (rozdz. 14).
    public static int TrybFabryk = 2;

    // średnia cena sprzedaży towaru w sektorze - "czy to dobra cena?"
    public static float Srednia(string towar)
    {
        int s = 0, n = 0;
        foreach (Uklad u in Gra.Uklady)
        {
            Rynek r = u.Rynek(towar);
            if (r != null) { s += r.CenaSprzedazy(); n++; }
        }
        return n == 0 ? 0 : (float)s / n;
    }

    static bool Chce(Gracz g, string towar)
    {
        return towar != "pyl" || g.Styl == 1;
    }

    // najlepsza cena sprzedaży w zasięgu (minus 1 kr za każdy skok - czas to pieniądz)
    public static float NajlepiejSprzedam(Gracz g, string towar, Uklad skad, int zasieg)
    {
        float best = 0;
        foreach (var kv in Gra.Odleglosci(skad))
        {
            if (kv.Value == 0 || kv.Value > zasieg) continue;
            Rynek r = kv.Key.Rynek(towar);
            if (r == null) continue;
            float c = r.CenaSprzedazy() - kv.Value;
            if (towar == "pyl") c -= Gra.Ochrona(g, kv.Key) * (g.Styl == 1 ? 3 : 6);     // strach przed celnikami
            if (c > best) best = c;
        }
        return best;
    }

    // ile zarobię, sprzedając obecny ładunek w układzie u (ponad średnią) + kontrakty do oddania
    static float WartoscSprzedazy(Gracz g, Uklad u)
    {
        float w = 0;
        foreach (var kv in g.Ladunek)
        {
            Rynek r = u.Rynek(kv.Key);
            if (r == null) continue;
            w += (r.CenaSprzedazy() - Srednia(kv.Key) + 2) * kv.Value;
        }
        foreach (Kontrakt k in g.Kontrakty)
            if (k.Karta.Cel == u.Id)
            {
                if (g.Ile(k.Karta.Towar) >= k.Karta.Ile && u != g.Gdzie) w += k.Karta.Nagroda * (g.Styl == 2 ? 1.5f : 1.0f);
                else w += 10;
            }
        // kontrakt bez towaru: ciągnie do układu, gdzie ten towar kupię
        foreach (Kontrakt k in g.Kontrakty)
        {
            int brak = k.Karta.Ile - g.Ile(k.Karta.Towar);
            if (brak > 0 && u.Rynek(k.Karta.Towar) != null && u.Id != k.Karta.Cel)
                w += 25 + 20.0f / k.Zostalo + (Srednia(k.Karta.Towar) - u.Rynek(k.Karta.Towar).CenaKupna()) * brak;
        }
        return w;
    }

    // ile mógłbym zarobić na najlepszym towarze kupionym w u (i sprzedanym dalej)
    static float Okazja(Gracz g, Uklad u, int miejsce, int kasa)
    {
        float best = 0;
        foreach (Rynek r in u.Rynki)
        {
            if (!Chce(g, r.Towar.Id)) continue;
            float zysk = NajlepiejSprzedam(g, r.Towar.Id, u, g.Zasieg) - r.CenaKupna();
            foreach (Kontrakt k in g.Kontrakty)
                if (k.Karta.Towar == r.Towar.Id) zysk += 8 + (g.Styl == 2 ? 6 : 0);
            int ile = Math.Min(miejsce, kasa / Math.Max(1, r.CenaKupna()));
            if (zysk * ile > best) best = zysk * ile;
        }
        return best;
    }

    // ---------- decyzja: dokąd lecieć ----------
    public static Uklad Dokad(Gracz g)
    {
        Uklad best = g.Gdzie;
        float bestW = Okazja(g, g.Gdzie, g.Ladownia, g.Kasa) * 0.4f - 15;    // zostać = zwykle słabo
        int wartosc = 0;
        foreach (var kv in g.Ladunek) wartosc += (int)Srednia(kv.Key) * kv.Value;
        foreach (Uklad u in Gra.Osiagalne(g))
        {
            float w = WartoscSprzedazy(g, u);
            int poSprzedazy = g.Ladownia - Ladunek(g, u);
            w += Okazja(g, u, poSprzedazy, g.Kasa) * 0.6f;
            // ryzyko drogi: szansa napadu * 1/3 ładunku
            List<Uklad> d = Gra.Droga(g.Gdzie, u);
            Uklad a = g.Gdzie;
            foreach (Uklad b in d)
            {
                int r = Gra.RyzykoSzlaku(g, Gra.SzlakMiedzy(a, b));
                w -= r / 6.0f * (wartosc / 3 + 20) * (g.Styl == 0 ? 2.0f : (g.Styl == 1 ? 0.5f : 1.0f));
                a = b;
            }
            int pyl = g.Ile("pyl");
            if (pyl > 0) w -= Gra.Ochrona(g, u) / 6.0f * (pyl * 30 + 110) * (g.Styl == 1 ? 0.6f : 1.0f);
            w += Magazyn(g, u, poSprzedazy);
            if (TrybFabryk > 0 && u.Wlasciciel == null && u.Def.Fabryka != null) w += OplacaSie(g, u) * 0.3f;
            w += Random.Range(0, 6);                    // odrobina przypadku, żeby SI nie była przewidywalna
            if (w > bestW) { bestW = w; best = u; }
        }
        return best;
    }

    // towar czekający w MOJEJ fabryce w u: tyle, ile się zmieści, za pół średniej ceny (trzeba go jeszcze sprzedać);
    // pełny magazyn ciągnie mocniej, bo produkcja stoi
    static float Magazyn(Gracz g, Uklad u, int miejsce)
    {
        if (u.Wlasciciel != g || u.Magazyn == 0) return 0;
        int n = Math.Min(u.Magazyn, miejsce);
        float w = n * Srednia(u.Def.Fabryka.Towar) * 0.8f;
        if (u.Magazyn >= Gra.MagazynMax() - u.Def.Fabryka.Produkcja) w += 30;     // za cykl produkcja stanie
        return w;
    }

    // RACHUNEK: ile fabryka w u da mi do końca gry ponad swoją cenę.
    // Produkcja * pozostałe cykle, ale odbiorę tylko część (nie siedzę tam co turę), towar sprzedam po
    // średniej cenie, a na koniec fabryka liczy się za pół ceny. Wynik < 0 = nie opłaca się.
    public static float OplacaSie(Gracz g, Uklad u)
    {
        FabrykaDef f = u.Def.Fabryka;
        if (f == null || !Chce(g, f.Towar)) return -999;
        int cykle = Gra.Cykli - Gra.Cykl;                       // ile razy jeszcze zadziała Produkcja()
        float sztuk = f.Produkcja * cykle * 0.6f;
        return sztuk * Srednia(f.Towar) + f.Cena / 2 - f.Cena;
    }

    // ile ładunku zostanie po sprzedaży w u (to, czego u nie kupuje)
    static int Ladunek(Gracz g, Uklad u)
    {
        int n = 0;
        foreach (var kv in g.Ladunek) if (u.Rynek(kv.Key) == null) n += kv.Value;
        return n;
    }

    // ---------- decyzja: co zrobić w porcie ----------
    // zwraca krótki opis do dziennika
    public static string Handluj(Gracz g)
    {
        string opis = "";
        bool ostatni = Gra.Cykl >= Gra.Cykli;

        foreach (Kontrakt k in new List<Kontrakt>(g.Kontrakty))
            if (Gra.MozeDostarczyc(g, k)) { Gra.Dostarcz(g, k); opis += "kontrakt ✓ "; }


        // sprzedaż: gdy cena przyzwoita (albo koniec gry), ale nie to, co wiozę na kontrakt
        foreach (string id in new List<string>(g.Ladunek.Keys))
        {
            Rynek r = g.Gdzie.Rynek(id);
            if (r == null) continue;
            int naKontrakt = 0;
            foreach (Kontrakt k in g.Kontrakty) if (k.Karta.Towar == id) naKontrakt += k.Karta.Ile;
            int n = 0;
            while (g.Ile(id) > naKontrakt && (ostatni || r.CenaSprzedazy() >= Srednia(id) - 1 || id == "pyl"))
            {
                Gra.Sprzedaj(g, id); n++;
            }
            if (n > 0) opis += "sprzedaje " + n + " " + r.Towar.Nazwa + ", ";
        }

        // fabryka: odbiór PO sprzedaży - dopiero teraz w ładowni jest miejsce (symulacja: przy odbiorze
        // przed sprzedażą przepadała prawie połowa produkcji)
        int odebral = Gra.Odbierz(g);
        if (odebral > 0) opis += "odbiera " + odebral + " z fabryki, ";

        // kontrakt z giełdy
        foreach (KartaKontraktu k in new List<KartaKontraktu>(Gra.Gielda))
        {
            if (!Gra.MozeWziac(g, k) || ostatni) continue;
            if (g.Styl != 2 && g.Kontrakty.Count >= 1) continue;
            if (k.Ile > g.Wolne() + g.Zajete() - 0) continue;
            float koszt = 999;
            foreach (Uklad u in Gra.Uklady) { Rynek r = u.Rynek(k.Towar); if (r != null && r.CenaKupna() < koszt) koszt = r.CenaKupna(); }
            float zysk = k.Nagroda - koszt * k.Ile - Srednia(k.Towar);
            if (zysk > (g.Styl == 2 ? 10 : 50) && k.Ile <= g.Ladownia && Gra.Cykl + k.Termin <= Gra.Cykli + 1)
            {
                Gra.WezKontrakt(g, k);
                opis += "bierze kontrakt, ";
                break;
            }
        }

        // stocznia
        if (g.Gdzie.Def.Stocznia && !ostatni)
        {
            string[] kolej = g.Styl == 1 ? new string[] { "skrytka", "ladownia", "silnik", "oslony" }
                                         : new string[] { "ladownia", "silnik", "oslony" };
            foreach (string id in kolej)
                foreach (Ulepszenie u in Dane.Talie.Ulepszenia)
                    if (u.Id == id && !g.Ma(id) && g.Kasa >= u.Cena + 120)
                    {
                        Gra.Ulepsz(g, u);
                        opis += "kupuje " + u.Nazwa + ", ";
                    }
        }

        // fabryka
        if (Gra.MozeZbudowac(g) && Chce(g, g.Gdzie.Def.Fabryka.Towar))
        {
            bool buduj = TrybFabryk == 1;
            if (TrybFabryk == 2)
            {
                float prog = g.Styl == 1 ? 10 : (g.Styl == 2 ? 50 : 30);     // ryzykant buduje chętniej
                buduj = OplacaSie(g, g.Gdzie) > prog && g.Kasa >= g.Gdzie.Def.Fabryka.Cena + 50;   // zostaw na handel
            }
            if (buduj) { Gra.Zbuduj(g); opis += "stawia fabrykę, "; }
        }

        // zakupy: najlepszy towar z zyskiem; kupuje, dopóki zysk na sztuce >= 2
        if (!ostatni)
        {
            Rynek best = null; float bestZ = 2.5f;
            foreach (Rynek r in g.Gdzie.Rynki)
            {
                if (!Chce(g, r.Towar.Id)) continue;
                float z = NajlepiejSprzedam(g, r.Towar.Id, g.Gdzie, g.Zasieg) - r.CenaKupna();
                foreach (Kontrakt k in g.Kontrakty) if (k.Karta.Towar == r.Towar.Id && g.Ile(r.Towar.Id) < k.Karta.Ile) z += 15;
                if (z > bestZ) { bestZ = z; best = r; }
            }
            if (best != null)
            {
                int n = 0;
                float cel = NajlepiejSprzedam(g, best.Towar.Id, g.Gdzie, g.Zasieg);
                bool kontrakt = false;
                foreach (Kontrakt k in g.Kontrakty) if (k.Karta.Towar == best.Towar.Id) kontrakt = true;
                int limit = best.Towar.Nielegalny ? g.Kasa / 2 : g.Kasa;    // na Pył najwyżej połowa kasy
                int start = g.Kasa;
                while (Gra.MozeKupic(g, best.Towar.Id) && g.Kasa - best.CenaKupna() >= 15 &&
                       start - g.Kasa + best.CenaKupna() <= limit &&
                       (kontrakt || cel - best.CenaKupna() >= 2))
                {
                    Gra.Kup(g, best.Towar.Id); n++;
                }
                if (n > 0) opis += "kupuje " + n + " " + best.Towar.Nazwa + ", ";
            }
        }
        return opis == "" ? "czeka na lepsze ceny" : Tekst.BezKonca(opis, ", ");
    }
}
