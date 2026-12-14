// Model.cs - stan partii: to, co w planszówce leży na stole i zmienia się w trakcie gry
// (żetony cen na torach, żetony towarów pod statkiem, gotówka gracza, karty kontraktów w ręce).

class Rynek
{
    public TowarDef Towar;
    public int Cena;
    public int Baza;            // cena z początku gry
    public int Licznik;         // ile sztuk netto kupiono (+) / sprzedano (-) w tym cyklu
    public int Zmiana;          // o ile zmieniła się cena w ostatniej fazie rynku (do strzałek na planszy)

    public int CenaKupna() { return Cena; }
    public int CenaSprzedazy() { return Cena > Towar.Min ? Cena - 1 : Cena; }   // port zarabia 1 kr na różnicy

    // każde 2 kupione sztuki podnoszą cenę o 1, każde 2 sprzedane obniżają o 1
    public void Kupiono()
    {
        Licznik++;
        if (Licznik % 2 == 0) Ustaw(Cena + 1);
    }
    public void Sprzedano()
    {
        Licznik--;
        if (Licznik % 2 == 0) Ustaw(Cena - 1);
    }
    public void Ustaw(int c)
    {
        if (c < Towar.Min) c = Towar.Min;
        if (c > Towar.Max) c = Towar.Max;
        Cena = c;
    }
}

class Uklad
{
    public UkladDef Def;
    public List<Rynek> Rynki = new List<Rynek>();
    public List<Uklad> Sasiedzi = new List<Uklad>();
    public int Indeks;
    public Gracz Wlasciciel;    // fabryka: kto ją postawił (null = wolne miejsce albo brak fabryki)
    public int Magazyn;         // fabryka: ile sztuk czeka na odbiór
    public int ZbudowanoW;      // fabryka: w którym cyklu (statystyki symulacji)
    public int Przepadlo;       // fabryka: produkcja zmarnowana przez pełny magazyn (statystyki symulacji)

    public string Id { get { return Def.Id; } }
    public string Nazwa { get { return Def.Nazwa; } }

    public Rynek Rynek(string towar)
    {
        foreach (Rynek r in Rynki) if (r.Towar.Id == towar) return r;
        return null;
    }
}

class Szlak
{
    public Uklad A, B;
    public int Ryzyko;
    public bool Zamkniety;      // burza jonowa
    public Uklad Drugi(Uklad u) { return u == A ? B : A; }
}

class Kontrakt
{
    public KartaKontraktu Karta;
    public int Zostalo;         // cykli do końca terminu
}

class Gracz
{
    public string Nazwa;
    public int Kolor;
    public bool SI;             // true = gra komputer
    public int Styl;            // SI: 0 ostrożny, 1 ryzykant (przemyca), 2 kontraktowiec
    public int Statek;          // który obrazek statku
    public int Kasa = 150;
    public int Rep = 3;         // reputacja 0..10
    public Uklad Gdzie;
    public Dictionary<string, int> Ladunek = new Dictionary<string, int>();
    public int Ladownia = 8;
    public int Zasieg = 2;
    public List<string> Ulepszenia = new List<string>();
    public List<Kontrakt> Kontrakty = new List<Kontrakt>();
    public bool WzialKontrakt;  // w tej turze (najwyżej 1 na turę)
    public bool Przylecial;     // w tej turze przyleciał z innego układu (warunek oddania kontraktu)
    public Dictionary<string, int> KupioneTeraz = new Dictionary<string, int>();   // kupione w tej turze
    public int Odebrano;        // ile sztuk odebrał ze swoich fabryk (statystyki symulacji)

    public int Ile(string towar) { return Ladunek.ContainsKey(towar) ? Ladunek[towar] : 0; }
    public void Dodaj(string towar, int n)
    {
        Ladunek[towar] = Ile(towar) + n;
        if (Ladunek[towar] <= 0) Ladunek.Remove(towar);
    }
    public int Zajete()
    {
        int s = 0;
        foreach (var kv in Ladunek) s += kv.Value;
        return s;
    }
    public int Wolne() { return Ladownia - Zajete(); }
    public bool Ma(string ulepszenie) { return Ulepszenia.Contains(ulepszenie); }
}
