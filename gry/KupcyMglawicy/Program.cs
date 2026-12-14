// Kupcy Mgławicy - planszowa gra handlowa w kosmosie (projekt wzorcowy do poradnika
// "Z pudełka na ekran", gry/Poradniki/poradniki/kupcy-mglawicy/).
// Program.cs = "mistrz gry": pilnuje, czyja tura i jaka faza (maszyna stanów), i przekazuje
// decyzje do Zasady.cs. Sterowanie: krzyżak + A (pad), dotyk albo mysz. B = wstecz, + = menu gry.
//
// Przebieg jednego CYKLU (rundy):
//   1. Wieści      - karta wydarzenia dla wszystkich
//   2. Tury graczy - każdy po kolei: Lot (wybór celu, skoki, piraci, kontrola) -> Handel
//   3. Rynek       - ceny zmieniają się (2k6 + popyt)
//   4. Koniec cyklu - terminy kontraktów; po 10 cyklach liczymy majątek
using System.IO;

enum Stan { Menu, Wiesci, Wybor, Lot, Handel, SIMysli, SIPauza, Rynek, Koniec }

class Program
{
    static Stan stan = Stan.Menu;
    static int ludzi = 1;               // gracze przy padzie (gorące krzesło)
    static int rywali = 3;              // kupcy komputerowi
    static float zegar;                 // odliczanie pauz (SI "myśli")
    static List<Uklad> droga = new List<Uklad>();
    static int nakladka = 0;            // 0 brak, 1 giełda kontraktów, 2 stocznia, 3 podręcznik, 4 menu gry
    static float kosciCzas;             // animacja kości w oknie komunikatu
    static Okno pokazywane;
    static Gracz ostatniCzlowiek;       // czyj ładunek pokazuje panel podczas tur SI
    static bool szybko = false;         // przyspieszona SI
    static string komunikat = "";       // krótki napis w menu gry ("Zapisano.")
    static Stan stanPrzedNakladka;      // Wybor albo Handel - dokąd wrócić po zamknięciu nakładki

    const float PanelX = 880;

    static void Main()
    {
        Gfx.FrameRate(60);
        Random.Seed(Time.Millis());
        Dane.Wczytaj();
        Obrazy.Wczytaj();
        Podrecznik.Wczytaj();
        Zapis.UstawieniaWczytaj();
        if (Obrazy.Brakuje.Count > 0) Console.WriteLine("Brak grafik: " + Obrazy.Brakuje.Count + " (np. " + Obrazy.Brakuje[0] + ")");
        if (File.Exists("test_start.txt")) TestStart(File.ReadAllText("test_start.txt").Trim());
        if (File.Exists("seria.txt"))           // symulacja wielu partii bez ekranu (rozdz. 14)
        {
            string[] a = File.ReadAllText("seria.txt").Trim().Split(' ');
            Symulacja.Seria(int.Parse(a[0]), a.Length > 1 ? a[1] : "rachunek");
            App.Quit();
            return;
        }
        if (File.Exists("demo.txt")) { ludzi = 0; rywali = 4; szybko = true; Gra.Echo = true; NowaGra(); }   // samograj do testów
    }

    // zrzuty ekranu i testy: test_start.txt = menu | plansza | handel | gielda | stocznia | kosci | podrecznik | menugry | zapis
    static void TestStart(string co)
    {
        if (co == "menu") return;
        NowaGra();
        Gra.Okna.Clear();
        Gracz g = Gra.Gracze[0];
        Gra.Kolejnosc.Remove(g); Gra.Kolejnosc.Insert(0, g);
        PoczatekTury();
        if (co == "plansza") return;
        g.Dodaj("lod", 3); g.Dodaj("pyl", 2); g.Przylecial = true;
        Gra.WezKontrakt(g, Gra.Gielda[0]);
        g.WzialKontrakt = false;
        stan = Stan.Handel;
        if (co == "gielda") OtworzNakladke(1);
        if (co == "stocznia") OtworzNakladke(2);
        if (co == "podrecznik") { OtworzNakladke(3); Podrecznik.Strona = 7; }
        if (co == "menugry") OtworzNakladke(4);
        if (co == "fabryka" || co == "fabryki")
        {
            Uklad k = Gra.Znajdz("lodowiec"); k.Wlasciciel = Gra.Gracze[2]; k.Magazyn = 4;     // cudza fabryka na planszy
            g.Gdzie = Gra.Znajdz("kuznia"); g.Kasa = 260;
            Uklad o = Gra.Znajdz("ogrod"); o.Wlasciciel = g; o.Magazyn = 6;
            if (co == "fabryka") OtworzNakladke(5);
        }
        if (co == "kosci") Gra.Pokaz(new Okno { Tytul = "Piraci!", Tekst = "Szlak Rubież – Wrak: ryzyko 2 (atak na 1–2). Piraci zabrali: 1 Lód.", Obraz = "piraci", Kosci = new List<int> { 2 }, Kolor = 0x5A2020 });
        if (co == "zapis")          // test zapisu: zapisz, zepsuj stan, wczytaj, porównaj
        {
            Gra.Znajdz("ogrod").Wlasciciel = g; Gra.Znajdz("ogrod").Magazyn = 5;
            int kasa = g.Kasa, lod = g.Ile("lod");
            Zapis.Zapisz("Handel", ludzi, rywali);
            g.Kasa = 1; g.Dodaj("lod", -lod);
            Wczytaj();
            Gracz w = Gra.Gracze[0];
            Console.WriteLine("test zapisu: fabryka Ogród: " + (Gra.Znajdz("ogrod").Wlasciciel == null ? "brak" : Gra.Znajdz("ogrod").Wlasciciel.Nazwa + " " + Gra.Znajdz("ogrod").Magazyn));
            Console.WriteLine("test zapisu: kasa " + kasa + " -> " + w.Kasa + ", lód " + lod + " -> " + w.Ile("lod") + ", stan " + stan +
                              ", kontrakty " + w.Kontrakty.Count + ", gracze " + Gra.Gracze.Count);
        }
    }

    static void NowaGra()
    {
        Gra.Nowa(ludzi, rywali);
        ostatniCzlowiek = null;
        foreach (Gracz g in Gra.Gracze) if (!g.SI && ostatniCzlowiek == null) ostatniCzlowiek = g;
        nakladka = 0;
        stan = Stan.Wiesci;
        Gra.Wiesci();
    }

    static void Wczytaj()
    {
        ZapisGry z = Zapis.Wczytaj();
        if (z == null) return;
        ludzi = z.Ludzi; rywali = z.Rywali;
        ostatniCzlowiek = Gra.Aktywny.SI ? null : Gra.Aktywny;
        Plansza.LotGracz = null;
        nakladka = 0;
        stan = z.Stan == "Handel" ? Stan.Handel : Stan.Wybor;
        Ui.Fokus = "";
    }

    // =====================================================================================
    // UPDATE: logika i przyciski
    // =====================================================================================
    static void Update()
    {
        float dt = Time.Delta();
        Ui.Poczatek();

        if (stan == Stan.Menu) { Menu(); return; }
        if (stan == Stan.Koniec) { KoniecGry(); return; }

        // okno komunikatu przykrywa wszystko: dopóki jest, gra stoi
        if (Gra.Okna.Count > 0)
        {
            if (pokazywane != Gra.Okna[0]) { pokazywane = Gra.Okna[0]; kosciCzas = 0; }
            kosciCzas += dt;
            if (ludzi == 0 && kosciCzas > 0.3f) { Gra.Okna.RemoveAt(0); return; }   // samograj nie czeka
            PanelPrzyciski(false);
            OknoPrzyciski();
            return;
        }
        pokazywane = null;

        // + (Start) w turze człowieka = menu gry
        bool turaCzlowieka = (stan == Stan.Wybor || stan == Stan.Handel) && !Gra.Aktywny.SI;
        if (turaCzlowieka && nakladka == 0 && Input.Pressed(Btn.Start)) OtworzNakladke(4);

        switch (stan)
        {
            case Stan.Wiesci:                       // karta wieści zamknięta -> pierwsza tura
                PoczatekTury();
                break;
            case Stan.Wybor:
            case Stan.Handel:
                if (nakladka == 0) PanelPrzyciski(true);
                else { PanelPrzyciski(false); NakladkaPrzyciski(); }
                break;
            case Stan.Lot:
                Plansza.LotT += dt * (szybko ? 4.0f : 1.6f);
                if (Plansza.LotT >= 1) PoSkoku();
                PanelPrzyciski(false);
                break;
            case Stan.SIMysli:
                zegar -= dt;
                if (zegar <= 0) RuchSI();
                PanelPrzyciski(false);
                break;
            case Stan.SIPauza:
                zegar -= dt;
                if (zegar <= 0) KoniecTury();
                PanelPrzyciski(false);
                break;
            case Stan.Rynek:                        // okno rynku zamknięte -> nowy cykl
                Gra.KoniecCyklu();
                if (Gra.Cykl > Gra.Cykli)
                {
                    stan = Stan.Koniec;
                    Gra.Zapisz("Koniec gry!");
                    foreach (Gracz g in Gra.Gracze) Gra.Zapisz(g.Nazwa + ": majątek " + Gra.Majatek(g) + " (kasa " + g.Kasa + ", rep " + g.Rep + ")");
                }
                else { stan = Stan.Wiesci; Gra.Wiesci(); }
                break;
        }
    }

    // ---------- przebieg tury ----------
    static void PoczatekTury()
    {
        Gracz g = Gra.Aktywny;
        Gra.NowaTura(g);
        nakladka = 0;
        if (g.SI)
        {
            stan = Stan.SIMysli;
            zegar = szybko ? 0.05f : 0.6f;
            return;
        }
        ostatniCzlowiek = g;
        stan = Stan.Wybor;
        Ui.Fokus = "";
        if (ludzi > 1) Gra.Pokaz(new Okno { Tytul = "Tura: " + g.Nazwa, Tekst = "Przekaż pada. " + g.Nazwa + " wybiera cel lotu.", Kolor = 0x203048 });
    }

    static void Lec(Uklad cel)
    {
        Gracz g = Gra.Aktywny;
        droga = Gra.Droga(g.Gdzie, cel);
        if (droga.Count == 0) { PoLocie(); return; }
        Gra.Zapisz(g.Nazwa + " leci do: " + cel.Nazwa);
        stan = Stan.Lot;
        Plansza.LotGracz = g; Plansza.LotZ = g.Gdzie; Plansza.LotDo = droga[0]; Plansza.LotT = 0;
    }

    static void PoSkoku()
    {
        Gracz g = Gra.Aktywny;
        Gra.Skok(g, droga[0]);                  // może pokazać okno "Piraci!" - gra poczeka
        droga.RemoveAt(0);
        if (droga.Count > 0) { Plansza.LotZ = g.Gdzie; Plansza.LotDo = droga[0]; Plansza.LotT = 0; return; }
        Plansza.LotGracz = null;
        PoLocie();
    }

    static void PoLocie()
    {
        Gracz g = Gra.Aktywny;
        Gra.Kontrola(g);
        if (g.SI)
        {
            Gra.Zapisz(g.Nazwa + " (" + g.Gdzie.Nazwa + "): " + SI.Handluj(g));
            stan = Stan.SIPauza;
            zegar = szybko ? 0.05f : 0.9f;
        }
        else { stan = Stan.Handel; Ui.Fokus = ""; }
    }

    static void RuchSI()
    {
        Gracz g = Gra.Aktywny;
        Uklad cel = SI.Dokad(g);
        if (cel == g.Gdzie) { Gra.Zapisz(g.Nazwa + " zostaje w: " + cel.Nazwa); PoLocie(); }
        else Lec(cel);
    }

    static void KoniecTury()
    {
        nakladka = 0;
        Gra.Ktory++;
        if (Gra.Ktory >= Gra.Kolejnosc.Count)
        {
            Gra.FazaRynku();
            stan = Stan.Rynek;
        }
        else PoczatekTury();
    }

    // =====================================================================================
    // PANEL BOCZNY: przyciski (Update) i rysunek (Draw) w dwóch funkcjach o tym samym układzie
    // Wszystkie rozmiary tekstu z klasy R (Ui.cs) - na ekranie konsoli nic mniejszego niż R.Maly.
    // =====================================================================================
    static Gracz PanelGracz()
    {
        Gracz g = Gra.Aktywny;
        if (g.SI && ostatniCzlowiek != null) return ostatniCzlowiek;
        return g;
    }

    const float GraczeY = 48, GraczH = 34;
    const float PortY = 192;
    const float RynekY = 230, RzadH = 50;
    const float LadowniaY = 486, KontraktyY = 520;
    const float DolY = 612;

    static void PanelPrzyciski(bool aktywny)
    {
        Gracz g = Gra.Aktywny;
        bool moje = aktywny && !g.SI;
        if (stan == Stan.Wybor)
        {
            // cele lotu: przyciski na planszy (planety) i lista w panelu - pad przechodzi po obu
            List<Uklad> cele = Gra.Osiagalne(g);
            foreach (Uklad u in cele)
                if (Ui.Obszar("uklad_" + u.Id, Plansza.X(u) - 60, Plansza.Y(u) - 100, 120, 140, moje)) { Lec(u); return; }
            float y = 268;
            foreach (Uklad u in cele)
            {
                int skoki = Gra.Droga(g.Gdzie, u).Count;
                if (Ui.Klik("lec_" + u.Id, PanelX + 14, y, 372, 44, u.Nazwa + (skoki == 1 ? "  (1 skok)" : "  (" + skoki + " skoki)"), moje)) { Lec(u); return; }
                y += 50;
            }
            if (Ui.Klik("zostan", PanelX + 14, y + 6, 372, 44, "Zostań: " + g.Gdzie.Nazwa, moje, 0x2B4A3A)) { PoLocie(); return; }
            if (Ui.Klik("menugry", PanelX + 14, 662, 150, 46, "Menu (+)", moje, 0x2A3550)) OtworzNakladke(4);
            return;
        }
        if (stan != Stan.Handel) return;
        Gracz p = PanelGracz();
        float ry = RynekY;
        foreach (Rynek r in p.Gdzie.Rynki)
        {
            string id = r.Towar.Id;
            if (Ui.Klik("kup_" + id, PanelX + 226, ry + 4, 70, RzadH - 8, "Kup", moje && Gra.MozeKupic(p, id), 0x2B4A3A)) Gra.Kup(p, id);
            if (Ui.Klik("sprz_" + id, PanelX + 300, ry + 4, 94, RzadH - 8, "Sprzedaj", moje && Gra.MozeSprzedac(p, id), 0x4A2B2B)) Gra.Sprzedaj(p, id);
            ry += RzadH;
        }
        float ky = KontraktyY + 24;
        foreach (Kontrakt k in new List<Kontrakt>(p.Kontrakty))
        {
            if (Ui.Klik("oddaj_" + p.Kontrakty.IndexOf(k), PanelX + 300, ky, 94, 36, "Oddaj", moje && Gra.MozeDostarczyc(p, k), 0x2B4A3A)) Gra.Dostarcz(p, k);
            ky += 40;
        }
        if (Ui.Klik("gielda", PanelX + 14, DolY, 124, 44, "Kontrakty", moje, 0x2A3550)) OtworzNakladke(1);
        if (Ui.Klik("stocznia", PanelX + 138 + 6, DolY, 118, 44, "Stocznia", moje && p.Gdzie.Def.Stocznia, 0x2A3550)) OtworzNakladke(2);
        if (Ui.Klik("fabryka", PanelX + 268, DolY, 118, 44, "Fabryka", moje && Gra.Fabryki && p.Gdzie.Def.Fabryka != null, 0x2A3550)) OtworzNakladke(5);
        if (Ui.Klik("menugry", PanelX + 14, 662, 150, 46, "Menu (+)", moje, 0x2A3550)) OtworzNakladke(4);
        if (Ui.Klik("koniec", PanelX + 170, 662, 216, 46, "Koniec tury", moje, 0x6A4A12)) KoniecTury();
    }

    static void PanelRysuj()
    {
        Gfx.Alpha(0.9f);
        Gfx.Rect(PanelX, 0, 400, 720, 0x0E1428);
        Gfx.Alpha(1);
        Gfx.Line(PanelX, 0, PanelX, 720, 0x3A4A78, 2);
        string faza = stan == Stan.Wybor ? "lot" : (stan == Stan.Lot ? "w drodze" : (stan == Stan.Handel ? "handel" : "czeka"));
        Tekst.Cien("CYKL " + Gra.Cykl + "/" + Gra.Cykli, PanelX + 14, 10, 0xFFE27A, R.Duzy);
        Tekst.Cien(faza, PanelX + 386 - Gfx.TextWidth(faza, R.Maly), 15, 0xC8D0E8, R.Maly);
        // gracze w kolejności tego cyklu (gdzie są - widać na planszy)
        float y = GraczeY;
        foreach (Gracz g in Gra.Kolejnosc)
        {
            if (g == Gra.Aktywny) { Gfx.Alpha(0.28f); Gfx.Rect(PanelX + 6, y - 3, 388, GraczH - 2, g.Kolor); Gfx.Alpha(1); }
            Gfx.Circle(PanelX + 20, y + 13, 9, g.Kolor);
            Gfx.Text(Skrot(g.Nazwa, 15), PanelX + 36, y + 2, 0xFFFFFF, R.Tekst);
            Gfx.Text(g.Kasa + " kr", PanelX + 214, y + 2, 0xFFE27A, R.Tekst);
            Gfx.Text("rep " + g.Rep, PanelX + 314, y + 4, 0x9FE8A8, R.Maly);
            y += GraczH;
        }
        Gfx.Line(PanelX + 10, PortY - 8, PanelX + 390, PortY - 8, 0x3A4A78, 1);
        Gracz p = PanelGracz();
        Uklad u = p.Gdzie;
        if (stan == Stan.Wybor)
        {
            Tekst.Cien("Dokąd lecisz?", PanelX + 14, PortY, 0xFFFFFF, R.Duzy);
            Gfx.Text("Zasięg: " + p.Zasieg + " skoki. Wybierz planetę", PanelX + 14, PortY + 32, 0xB8C4E0, R.Maly);
            Gfx.Text("na planszy albo z listy.", PanelX + 14, PortY + 52, 0xB8C4E0, R.Maly);
            return;
        }
        Tekst.Cien(u.Nazwa, PanelX + 14, PortY, 0xFFFFFF, R.Duzy);
        string och = u.Def.Ochrona > 0 ? "ochrona " + u.Def.Ochrona : "bez policji";
        Gfx.Text(och, PanelX + 386 - Gfx.TextWidth(och, R.Maly), PortY + 6, 0xB8C4E0, R.Maly);
        // rynek
        float ry = RynekY;
        foreach (Rynek r in u.Rynki)
        {
            Gfx.Alpha(0.5f); Gfx.Rect(PanelX + 6, ry, 388, RzadH - 2, 0x182040); Gfx.Alpha(1);
            Obrazy.Towar(r.Towar.Id, PanelX + 28, ry + RzadH / 2, 38);
            int masz = p.Ile(r.Towar.Id);
            Gfx.Text(r.Towar.Nazwa, PanelX + 52, ry + 2, r.Towar.Nielegalny ? 0xFF9AE8 : 0xFFFFFF, R.Tekst);
            if (masz > 0) Gfx.Text("×" + masz, PanelX + 60 + Gfx.TextWidth(r.Towar.Nazwa, R.Tekst), ry + 4, 0x9FE8A8, R.Maly);
            string ceny = r.CenaKupna() + " / " + r.CenaSprzedazy();
            Gfx.Text(ceny, PanelX + 52, ry + 25, 0xFFE27A, R.Maly);
            if (r.Zmiana != 0) Gfx.Text(r.Zmiana > 0 ? "▲" + r.Zmiana : "▼" + (-r.Zmiana), PanelX + 60 + Gfx.TextWidth(ceny, R.Maly), ry + 25, r.Zmiana > 0 ? 0x7CFF8A : 0xFF8A7C, R.Maly);
            ry += RzadH;
        }
        // ładownia
        Gfx.Text("Ładownia " + p.Zajete() + "/" + p.Ladownia, PanelX + 14, LadowniaY, 0xFFFFFF, R.Tekst);
        float lx = PanelX + 196;
        foreach (var kv in p.Ladunek)
        {
            Obrazy.Towar(kv.Key, lx + 12, LadowniaY + 12, 26);
            Gfx.Text("" + kv.Value, lx + 28, LadowniaY + 2, 0xFFFFFF, R.Maly);
            lx += 48;
        }
        // kontrakty
        Gfx.Text(p.Kontrakty.Count == 0 ? "Kontrakty: brak" : "Kontrakty:", PanelX + 14, KontraktyY, 0xC8D0E8, R.Maly);
        float ky = KontraktyY + 24;
        foreach (Kontrakt k in p.Kontrakty)
        {
            Obrazy.Towar(k.Karta.Towar, PanelX + 26, ky + 18, 26);
            Gfx.Text(k.Karta.Ile + " → " + Gra.Znajdz(k.Karta.Cel).Nazwa, PanelX + 46, ky, 0xFFFFFF, R.Maly);
            Gfx.Text(k.Karta.Nagroda + " kr, cykle: " + k.Zostalo, PanelX + 46, ky + 19, k.Zostalo <= 1 ? 0xFF8A7C : 0x9AA4C0, R.Maly);
            ky += 40;
        }
    }

    static string Skrot(string s, int n) { return s.Length <= n ? s : s.Substring(0, n - 1) + "."; }

    // =====================================================================================
    // NAKŁADKI: giełda kontraktów, stocznia, podręcznik, menu gry
    // =====================================================================================
    const float NX = 30, NY = 40, NW = 820, NH = 640;

    static void OtworzNakladke(int n)
    {
        if (nakladka == 0) stanPrzedNakladka = stan;
        nakladka = n;
        komunikat = "";
        Ui.Fokus = "";
    }

    static void ZamknijNakladke()
    {
        nakladka = 0; Ui.Fokus = "";
        stan = stanPrzedNakladka;
    }

    static void NakladkaPrzyciski()
    {
        Ui.Warstwa = 1;
        Gracz g = Gra.Aktywny;
        if (nakladka == 3)
        {
            if (Podrecznik.Przyciski()) { nakladka = 4; Ui.Fokus = "mg_pod"; }     // zamknięty podręcznik wraca do menu gry
            return;
        }
        if (nakladka == 4) { MenuGry(); return; }
        if (nakladka == 5)
        {
            if (Ui.Klik("zbuduj", NX + 24, NY + 330, 300, 50, "Zbuduj: " + g.Gdzie.Def.Fabryka.Cena + " kr", Gra.MozeZbudowac(g), 0x2B4A3A)) Gra.Zbuduj(g);
            int ile = Math.Min(g.Gdzie.Magazyn, g.Wolne());
            if (Ui.Klik("odbierz", NX + 340, NY + 330, 300, 50, "Odbierz " + ile + " szt.", Gra.MozeOdebrac(g), 0x2B4A3A)) Gra.Odbierz(g);
            if (Ui.Klik("zamknij", NX + NW - 190, NY + NH - 62, 170, 46, "Zamknij (B)") || Ui.Wstecz()) ZamknijNakladke();
            return;
        }
        bool zamknij = Ui.Klik("zamknij", NX + NW - 190, NY + NH - 62, 170, 46, "Zamknij (B)", true) || Ui.Wstecz();
        if (nakladka == 1)
        {
            for (int i = 0; i < Gra.Gielda.Count; i++)
            {
                KartaKontraktu k = Gra.Gielda[i];
                if (Ui.Klik("wez_" + i, NX + 24 + i * 262, NY + 470, 248, 46, "Weź kontrakt", Gra.MozeWziac(g, k), 0x2B4A3A))
                { Gra.WezKontrakt(g, k); zamknij = true; }
            }
        }
        else if (nakladka == 2)
        {
            float y = NY + 96;
            foreach (Ulepszenie u in Dane.Talie.Ulepszenia)
            {
                string napis = g.Ma(u.Id) ? "Masz" : "Kup: " + u.Cena + " kr";
                if (Ui.Klik("ulep_" + u.Id, NX + NW - 250, y + 20, 220, 46, napis, Gra.MozeUlepszyc(g, u), 0x2B4A3A)) Gra.Ulepsz(g, u);
                y += 112;
            }
        }
        if (zamknij) ZamknijNakladke();
    }

    // menu gry (+): wróć, zapisz, podręcznik, wyjście
    static void MenuGry()
    {
        float x = 640 - 200, y = 200;
        if (Ui.Klik("mg_wroc", x, y, 400, 52, "Wróć do gry", true, 0x2B4A3A) || Ui.Wstecz() || Input.Pressed(Btn.Start)) { ZamknijNakladke(); return; }
        if (Ui.Klik("mg_zapisz", x, y + 64, 400, 52, "Zapisz grę")) { Zapis.Zapisz(stanPrzedNakladka.ToString(), ludzi, rywali); komunikat = "Zapisano (" + Zapis.Opis() + ")."; }
        if (Ui.Klik("mg_pod", x, y + 128, 400, 52, "Podręcznik")) { nakladka = 3; Ui.Fokus = ""; }
        if (Ui.Klik("mg_litery", x, y + 192, 400, 52, "Litery: " + R.Nazwa() + "  (A zmienia)")) ZmienLitery();
        if (Ui.Klik("mg_zapwyj", x, y + 256, 400, 52, "Zapisz i wyjdź do menu")) { Zapis.Zapisz(stanPrzedNakladka.ToString(), ludzi, rywali); DoMenu(); return; }
        if (Ui.Klik("mg_wyj", x, y + 320, 400, 52, "Wyjdź do menu bez zapisu", true, 0x4A2B2B)) { DoMenu(); return; }
        if (Ui.Fokus == "") Ui.Fokus = "mg_wroc";
    }

    // trzy poziomy po kolei; od razu widać efekt, wybór zostaje na następne uruchomienie
    static void ZmienLitery()
    {
        R.Ustaw((R.Poziom + 1) % 3);
        Zapis.UstawieniaZapisz();
    }

    static void DoMenu()
    {
        nakladka = 0;
        stan = Stan.Menu;
        Plansza.LotGracz = null;
        Ui.Fokus = "";
    }

    static void NakladkaRysuj()
    {
        Gfx.Alpha(0.65f); Gfx.Rect(0, 0, 1280, 720, 0x000000); Gfx.Alpha(1);
        Gracz g = Gra.Aktywny;
        if (nakladka == 3) { Podrecznik.Rysuj(); return; }
        if (nakladka == 4)
        {
            Gfx.Rect(400, 110, 480, 494, 0x141B33);
            Gfx.RectLine(400, 110, 480, 494, 0x6B7AA0, 2);
            Tekst.Srodek("Menu gry", 640, 130, 0xFFE27A, R.Tytul);
            if (komunikat != "") Tekst.Srodek(komunikat, 640, 574, 0x9FE8A8, R.Maly);
            return;
        }
        Gfx.Rect(NX, NY, NW, NH, 0x141B33);
        Gfx.RectLine(NX, NY, NW, NH, 0x6B7AA0, 2);
        if (nakladka == 5) { FabrykaRysuj(g); return; }
        if (nakladka == 1)
        {
            Tekst.Cien("Giełda kontraktów", NX + 24, NY + 18, 0xFFE27A, R.Tytul);
            Gfx.Text("Najwyżej 2 kontrakty naraz, 1 na turę.", NX + 24, NY + 62, 0xB8C4E0, R.Maly);
            Gfx.Text("Spóźnienie: kontrakt przepada, reputacja -1.", NX + 24, NY + 84, 0xB8C4E0, R.Maly);
            for (int i = 0; i < Gra.Gielda.Count; i++) KartaKontraktuRysuj(Gra.Gielda[i], NX + 24 + i * 262, NY + 116, g);
        }
        else if (nakladka == 2)
        {
            Tekst.Cien("Stocznia: " + g.Gdzie.Nazwa, NX + 24, NY + 18, 0xFFE27A, R.Tytul);
            Gfx.Text("Masz " + g.Kasa + " kr. Każde ulepszenie kupujesz raz.", NX + 24, NY + 62, 0xB8C4E0, R.Maly);
            float y = NY + 96;
            foreach (Ulepszenie u in Dane.Talie.Ulepszenia)
            {
                Gfx.Rect(NX + 16, y, NW - 32, 102, 0x1C2546);
                Tekst.Cien(u.Nazwa, NX + 34, y + 14, 0xFFFFFF, R.Duzy);
                Gfx.Text(u.Opis, NX + 34, y + 54, 0xB8C4E0, R.Maly);
                y += 112;
            }
        }
    }

    // nakładka fabryki: co produkuje, czyja, ile czeka; niżej - wszystkie twoje fabryki
    static void FabrykaRysuj(Gracz g)
    {
        Uklad u = g.Gdzie;
        FabrykaDef f = u.Def.Fabryka;
        TowarDef t = Dane.Towar(f.Towar);
        Tekst.Cien("Fabryka: " + u.Nazwa, NX + 24, NY + 18, 0xFFE27A, R.Tytul);
        Obrazy.Towar(f.Towar, NX + 60, NY + 110, 64);
        Gfx.Text(t.Nazwa + ": " + f.Produkcja + " szt. na cykl", NX + 110, NY + 80, 0xFFFFFF, R.Duzy);
        Gfx.Text("Budowa " + f.Cena + " kr. Na koniec gry liczy się za " + (f.Cena / 2) + " kr.", NX + 110, NY + 116, 0xB8C4E0, R.Maly);
        Gfx.Text("Magazyn mieści " + Gra.MagazynMax() + " szt. - pełny stoi. Masz " + Gra.IleFabryk(g) + "/" + Gra.LimitFabryk() + " fabryk.", NX + 110, NY + 142, 0xB8C4E0, R.Maly);
        string stan = u.Wlasciciel == null ? "Wolne miejsce - kto pierwszy, ten buduje."
                    : (u.Wlasciciel == g ? "Twoja fabryka. W magazynie: " + u.Magazyn + " szt."
                                         : "Należy do: " + u.Wlasciciel.Nazwa + " (magazyn " + u.Magazyn + ")");
        Gfx.Text(stan, NX + 24, NY + 196, u.Wlasciciel == g ? 0x9FE8A8 : 0xFFFFFF, R.Tekst);
        // podpowiedź rachunku - ta sama, którą liczy SI (rozdz. 14)
        if (u.Wlasciciel == null)
        {
            int cykle = Gra.Cykli - Gra.Cykl;
            Gfx.Text("Do końca gry: " + cykle + " cykli produkcji = do " + (f.Produkcja * cykle) + " szt. po ok. " + (int)SI.Srednia(f.Towar) + " kr.",
                     NX + 24, NY + 236, 0xB8C4E0, R.Maly);
            Gfx.Text("Odbierzesz tyle, ile razy tu przylecisz.", NX + 24, NY + 262, 0xB8C4E0, R.Maly);
        }
        float y = NY + 410;
        Gfx.Text("Twoje fabryki:", NX + 24, y, 0xC8D0E8, R.Tekst);
        y += 34;
        bool zadna = true;
        foreach (Uklad w in Gra.Uklady)
            if (w.Wlasciciel == g)
            {
                zadna = false;
                Obrazy.Towar(w.Def.Fabryka.Towar, NX + 40, y + 12, 26);
                Gfx.Text(w.Nazwa + ": " + w.Magazyn + "/" + Gra.MagazynMax() + " szt. w magazynie", NX + 62, y, w.Magazyn >= Gra.MagazynMax() ? 0xFF8A7C : 0xFFFFFF, R.Maly);
                y += 30;
            }
        if (zadna) Gfx.Text("jeszcze żadnej", NX + 40, y, 0x8090B0, R.Maly);
    }

    static void KartaKontraktuRysuj(KartaKontraktu k, float x, float y, Gracz g)
    {
        float w = 248, h = 340;
        Gfx.Rect(x, y, w, h, 0xEDE3C8);
        Gfx.RectLine(x, y, w, h, 0x8A6A2A, 3);
        Obrazy.WPole("karta_kontrakt", x + 8, y + 8, w - 16, 116);
        Obrazy.Towar(k.Towar, x + 34, y + 160, 46);
        Gfx.Text(k.Ile + " × " + Dane.Towar(k.Towar).Nazwa, x + 66, y + 136, 0x202020, R.Tekst);
        Gfx.Text("do: " + Gra.Znajdz(k.Cel).Nazwa, x + 66, y + 162, 0x202020, R.Tekst);
        Gfx.Text(k.Nagroda + " kr", x + 14, y + 204, 0x205020, R.Duzy);
        Gfx.Text("reputacja +" + k.Rep, x + 14, y + 238, 0x205020, R.Maly);
        Gfx.Text("termin: " + k.Termin + " cykle", x + 14, y + 264, 0x5A3A0A, R.Maly);
        Gfx.Text("wymaga rep. " + k.MinRep, x + 14, y + 290, g.Rep >= k.MinRep ? 0x5A3A0A : 0xB02020, R.Maly);
    }

    // =====================================================================================
    // OKNO KOMUNIKATU (karta wieści, kości)
    // =====================================================================================
    const float OX = 300, OY = 60, OW = 680, OH = 600;
    const float KosciAnim = 0.8f;

    static void OknoPrzyciski()
    {
        Ui.Warstwa = 2;
        bool gotowe = pokazywane.Kosci == null || kosciCzas >= KosciAnim;
        if (Ui.Klik("ok", OX + OW / 2 - 90, OY + OH - 64, 180, 48, "OK (A)", gotowe, 0x2B4A3A) || (gotowe && Ui.Wstecz()))
        {
            Gra.Okna.RemoveAt(0);
            Ui.Fokus = "";
        }
        if (gotowe) Ui.Fokus = "ok";
    }

    static void OknoRysuj(Okno o)
    {
        Gfx.Alpha(0.55f); Gfx.Rect(0, 0, 1280, 720, 0x000000); Gfx.Alpha(1);
        Gfx.Rect(OX, OY, OW, OH, o.Kolor);
        Gfx.RectLine(OX, OY, OW, OH, 0xFFE27A, 3);
        float y = OY + 16;
        if (o.Obraz != null && Obrazy.Obraz("karta_" + o.Obraz) >= 0)
        {
            Obrazy.WPole("karta_" + o.Obraz, OX + 20, y, OW - 40, 240);
            y += 252;
        }
        Tekst.Srodek(o.Tytul, OX + OW / 2, y, 0xFFE27A, R.Tytul);
        y += 46;
        foreach (string l in Tekst.Zawin(o.Tekst, OW - 50, R.Tekst)) { Gfx.Text(l, OX + 25, y, 0xFFFFFF, R.Tekst); y += 28; }
        if (o.Kosci != null)
        {
            float kx = OX + OW / 2 - o.Kosci.Count * 40;
            for (int i = 0; i < o.Kosci.Count; i++)
            {
                int oczka = kosciCzas < KosciAnim ? 1 + (int)(Time.Millis() / 70 + i * 3) % 6 : o.Kosci[i];
                float skok = kosciCzas < KosciAnim ? -Mathf.Abs(Mathf.Sin(kosciCzas * 12)) * 16 : 0;
                Kosc(kx + i * 80 + 40, OY + OH - 118 + skok, oczka);
            }
        }
    }

    static void Kosc(float x, float y, int oczka)
    {
        if (Obrazy.Srodek("kosc_" + oczka, x, y, 0.9f)) return;
        Gfx.Rect(x - 26, y - 26, 52, 52, 0xF4F4F4);
        Gfx.Text("" + oczka, x - 8, y - 16, 0x101010, 28);
    }

    // =====================================================================================
    // MENU GŁÓWNE I KONIEC
    // =====================================================================================
    const float MX = 440, MW = 400, MH = 52, MOdstep = 62;

    static void Menu()
    {
        if (nakladka == 3)
        {
            Ui.Warstwa = 1;
            if (Podrecznik.Przyciski()) { nakladka = 0; Ui.Fokus = "podrecznik"; }
            return;
        }
        float y = 270;
        bool zapis = Zapis.Jest();
        if (Ui.Klik("kontynuuj", MX, y, MW, MH, "Kontynuuj zapisaną grę", zapis, 0x2B4A3A)) { Wczytaj(); return; }
        y += MOdstep;
        // gracze przy padzie i rywale SI; razem 2..4 miejsca przy stole
        if (Ui.Klik("ludzi_m", MX - 70, y, 60, MH, "<", ludzi > 1)) { ludzi--; if (ludzi == 1 && rywali == 0) rywali = 1; }
        if (Ui.Klik("ludzi_p", MX + MW + 10, y, 60, MH, ">", ludzi + rywali < 4 || rywali > 0 && ludzi < 4)) { ludzi++; if (ludzi + rywali > 4) rywali--; }
        y += MOdstep;
        if (Ui.Klik("rywali_m", MX - 70, y, 60, MH, "<", rywali > (ludzi == 1 ? 1 : 0))) rywali--;
        if (Ui.Klik("rywali_p", MX + MW + 10, y, 60, MH, ">", ludzi + rywali < 4)) rywali++;
        y += MOdstep;
        if (Ui.Klik("start", MX, y, MW, MH + 6, "Nowa gra", true, 0x6A4A12)) { NowaGra(); return; }
        y += MOdstep + 6;
        if (Ui.Klik("podrecznik", MX, y, MW / 2 - 4, MH, "Podręcznik")) { stanPrzedNakladka = Stan.Menu; nakladka = 3; Podrecznik.Strona = 0; Ui.Fokus = ""; return; }
        if (Ui.Klik("szybko", MX + MW / 2 + 4, y, MW / 2 - 4, MH, szybko ? "SI: szybko" : "SI: spokojnie")) szybko = !szybko;
        y += MOdstep;
        if (Ui.Klik("litery", MX, y, MW / 2 - 4, MH, "Litery: " + R.Nazwa())) ZmienLitery();
        if (Ui.Klik("wyjdz", MX + MW / 2 + 4, y, MW / 2 - 4, MH, "Wyjdź z gry", true, 0x4A2B2B)) App.Quit();
        if (Ui.Fokus == "") Ui.Fokus = zapis ? "kontynuuj" : "start";
    }

    static void MenuRysuj()
    {
        if (!Obrazy.WPole("tytul", 0, 0, 1280, 720)) Plansza.Tlo();
        Gfx.Alpha(0.6f); Gfx.Rect(0, 0, 1280, 720, 0x050814); Gfx.Alpha(1);
        Tekst.Srodek("KUPCY MGŁAWICY", 640, 70, 0xFFE27A, 64);
        Tekst.Srodek("planszowa gra handlowa w kosmosie", 640, 150, 0xE0E6F6, R.Duzy);
        string tryb = ludzi == 1 ? "Solo: Ty kontra " + rywali + (rywali == 1 ? " kupca SI" : " kupców SI")
                                 : "Gorące krzesło: " + ludzi + " graczy" + (rywali > 0 ? " + " + rywali + " SI" : "");
        Tekst.Srodek(tryb, 640, 200, 0x9FE8A8, R.Duzy);
        if (Zapis.Jest()) Tekst.Srodek("zapis: " + Zapis.Opis(), 640, 236, 0xB8C4E0, R.Maly);
        float y = 270 + MOdstep;
        Gfx.Rect(MX, y, MW, MH, 0x1C2546);
        Tekst.Srodek("Gracze przy padzie: " + ludzi, 640, y + 14, 0xFFFFFF, R.Tekst);
        y += MOdstep;
        Gfx.Rect(MX, y, MW, MH, 0x1C2546);
        Tekst.Srodek("Rywale komputerowi: " + rywali, 640, y + 14, 0xFFFFFF, R.Tekst);
    }

    static List<Gracz> ranking;

    static void KoniecGry()
    {
        if (ranking == null)
        {
            ranking = new List<Gracz>(Gra.Gracze);
            ranking.Sort((a, b) => Gra.Majatek(b) - Gra.Majatek(a));
        }
        if (Ui.Klik("menu", 490, 610, 300, 56, "Do menu", true, 0x6A4A12)) { ranking = null; stan = Stan.Menu; }
        Ui.Fokus = "menu";
    }

    static void KoniecRysuj()
    {
        if (ranking == null) return;
        Gfx.Alpha(0.8f); Gfx.Rect(0, 0, 1280, 720, 0x050814); Gfx.Alpha(1);
        Tekst.Srodek("Koniec handlu!", 640, 80, 0xFFE27A, 52);
        Tekst.Srodek("Wygrywa: " + ranking[0].Nazwa, 640, 158, 0xFFFFFF, R.Tytul);
        float y = 240;
        int miejsce = 1;
        foreach (Gracz g in ranking)
        {
            Gfx.Circle(330, y + 16, 12, g.Kolor);
            Gfx.Text(miejsce + ". " + g.Nazwa, 352, y, 0xFFFFFF, R.Duzy);
            Gfx.Text(Gra.Majatek(g) + " pkt", 680, y, 0xFFE27A, R.Duzy);
            Gfx.Text("kasa " + g.Kasa + ", rep " + g.Rep, 820, y + 4, 0x9AA4C0, R.Maly);
            y += 56;
            miejsce++;
        }
    }

    // =====================================================================================
    // DRAW: kolejność warstw = kolejność rysowania (co później, to wyżej)
    // =====================================================================================
    static void Draw()
    {
        if (stan == Stan.Menu)
        {
            MenuRysuj(); Ui.Rysuj(0);
            if (nakladka == 3) { Gfx.Alpha(0.65f); Gfx.Rect(0, 0, 1280, 720, 0x000000); Gfx.Alpha(1); Podrecznik.Rysuj(); Ui.Rysuj(1); }
            return;
        }
        Plansza.Tlo();
        List<Uklad> cele = (stan == Stan.Wybor && !Gra.Aktywny.SI && nakladka == 0) ? Gra.Osiagalne(Gra.Aktywny) : null;
        Plansza.Rysuj(cele);
        Dziennik();
        PanelRysuj();
        Ui.Rysuj(0);
        if (nakladka > 0) { NakladkaRysuj(); Ui.Rysuj(1); }
        if (stan == Stan.Koniec) { KoniecRysuj(); Ui.Rysuj(0); }
        if (pokazywane != null) { OknoRysuj(pokazywane); Ui.Rysuj(2); }
    }

    // dziennik: lewy dolny róg, ostatnie wpisy zawinięte do wąskiej kolumny (nie zasłania planszy)
    static void Dziennik()
    {
        List<string> linie = new List<string>();
        int od = Gra.Dziennik.Count > 4 ? Gra.Dziennik.Count - 4 : 0;
        for (int i = od; i < Gra.Dziennik.Count; i++)
            foreach (string l in Tekst.Zawin(Gra.Dziennik[i], 270, R.Maly)) linie.Add(l);
        while (linie.Count > 6) linie.RemoveAt(0);
        float y = 720 - linie.Count * 22 - 8;
        Gfx.Alpha(0.65f); Gfx.Rect(0, y - 6, 290, 720 - y + 6, 0x050814); Gfx.Alpha(1);
        for (int i = 0; i < linie.Count; i++)
        {
            Gfx.Text(linie[i], 8, y, i >= linie.Count - 2 ? 0xFFFFFF : 0x9AA4C0, R.Maly);
            y += 22;
        }
    }
}
