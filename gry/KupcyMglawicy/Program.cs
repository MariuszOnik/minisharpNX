// Kupcy Mgławicy - planszowa gra handlowa w kosmosie (projekt wzorcowy do książki "gwiezdny kupiec/ksiazka/").
// Program.cs = "mistrz gry": pilnuje, czyja tura i jaka faza (maszyna stanów), i przekazuje
// decyzje do Zasady.cs. Sterowanie: krzyżak + A (pad), dotyk albo mysz. B = wstecz.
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
    static int ludzi = 1;
    static float zegar;                 // odliczanie pauz (SI "myśli")
    static List<Uklad> droga = new List<Uklad>();
    static int nakladka = 0;            // 0 brak, 1 giełda kontraktów, 2 stocznia, 3 zasady
    static float kosciCzas;             // animacja kości w oknie komunikatu
    static Okno pokazywane;
    static Gracz ostatniCzlowiek;       // czyj ładunek pokazuje panel podczas tur SI
    static bool szybko = false;         // przyspieszona SI

    const float PanelX = 880;

    static void Main()
    {
        Gfx.FrameRate(60);
        Random.Seed(Time.Millis());
        Dane.Wczytaj();
        Obrazy.Wczytaj();
        Podrecznik.Wczytaj();
        if (Obrazy.Brakuje.Count > 0) Console.WriteLine("Brak grafik: " + Obrazy.Brakuje.Count + " (np. " + Obrazy.Brakuje[0] + ")");
        if (File.Exists("test_start.txt")) TestStart(File.ReadAllText("test_start.txt").Trim());
        if (File.Exists("demo.txt")) { ludzi = 0; szybko = true; Gra.Echo = true; NowaGra(); }   // samograj do testów
    }

    // zrzuty ekranu do książki i testów: test_start.txt = plansza | handel | gielda | stocznia | kosci | podrecznik
    static void TestStart(string co)
    {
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
        if (co == "gielda") nakladka = 1;
        if (co == "stocznia") nakladka = 2;
        if (co == "podrecznik") { nakladka = 3; Podrecznik.Strona = 5; }
        if (co == "kosci") Gra.Pokaz(new Okno { Tytul = "Piraci!", Tekst = "Szlak Rubież – Wrak: ryzyko 2 (atak na 1–2). Piraci zabrali: 1 Lód.", Obraz = "piraci", Kosci = new List<int> { 2 }, Kolor = 0x5A2020 });
    }

    static void NowaGra()
    {
        Gra.Nowa(ludzi);
        ostatniCzlowiek = null;
        foreach (Gracz g in Gra.Gracze) if (!g.SI && ostatniCzlowiek == null) ostatniCzlowiek = g;
        nakladka = 0;
        stan = Stan.Wiesci;
        Gra.Wiesci();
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

        switch (stan)
        {
            case Stan.Wiesci:                       // karta wieści zamknięta -> pierwsza tura
                PoczatekTury();
                break;
            case Stan.Wybor:
                PanelPrzyciski(true);
                break;
            case Stan.Lot:
                Plansza.LotT += dt * (szybko ? 4.0f : 1.6f);
                if (Plansza.LotT >= 1) PoSkoku();
                PanelPrzyciski(false);
                break;
            case Stan.Handel:
                if (nakladka == 0) PanelPrzyciski(true);
                else { PanelPrzyciski(false); NakladkaPrzyciski(); }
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
    // =====================================================================================
    static Gracz PanelGracz()
    {
        Gracz g = Gra.Aktywny;
        if (g.SI && ostatniCzlowiek != null) return ostatniCzlowiek;
        return g;
    }

    const float RynekY = 232, RzadH = 46;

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
            float y = 248;
            foreach (Uklad u in cele)
            {
                int skoki = Gra.Droga(g.Gdzie, u).Count;
                if (Ui.Klik("lec_" + u.Id, PanelX + 20, y, 360, 40, "Leć: " + u.Nazwa + " (" + skoki + (skoki == 1 ? " skok)" : " skoki)"), moje)) { Lec(u); return; }
                y += 46;
            }
            if (Ui.Klik("zostan", PanelX + 20, y + 8, 360, 40, "Zostań w: " + g.Gdzie.Nazwa, moje, 0x2B4A3A)) { PoLocie(); return; }
            if (Ui.Klik("zasady", PanelX + 20, 668, 170, 36, "Podręcznik", moje, 0x2A3550)) { nakladka = 3; stan = Stan.Handel; powrotDoWyboru = true; }
            return;
        }
        if (stan != Stan.Handel) return;
        Gracz p = PanelGracz();
        // rynek: Kup / Sprzedaj przy każdym towarze
        float ry = RynekY;
        foreach (Rynek r in p.Gdzie.Rynki)
        {
            string id = r.Towar.Id;
            if (Ui.Klik("kup_" + id, PanelX + 250, ry + 4, 62, 36, "Kup", moje && Gra.MozeKupic(p, id), 0x2B4A3A)) Gra.Kup(p, id);
            if (Ui.Klik("sprz_" + id, PanelX + 318, ry + 4, 66, 36, "Sprzedaj", moje && Gra.MozeSprzedac(p, id), 0x4A2B2B)) Gra.Sprzedaj(p, id);
            ry += RzadH;
        }
        // kontrakty w ręce: Oddaj
        float ky = 510;
        foreach (Kontrakt k in new List<Kontrakt>(p.Kontrakty))
        {
            if (Ui.Klik("oddaj_" + p.Kontrakty.IndexOf(k), PanelX + 300, ky, 84, 30, "Oddaj", moje && Gra.MozeDostarczyc(p, k), 0x2B4A3A)) Gra.Dostarcz(p, k);
            ky += 36;
        }
        if (Ui.Klik("gielda", PanelX + 16, 590, 180, 36, "Giełda kontraktów", moje, 0x2A3550)) { nakladka = 1; Ui.Fokus = ""; }
        if (Ui.Klik("stocznia", PanelX + 204, 590, 180, 36, "Stocznia", moje && p.Gdzie.Def.Stocznia, 0x2A3550)) { nakladka = 2; Ui.Fokus = ""; }
        if (Ui.Klik("zasady", PanelX + 16, 668, 120, 36, "Podręcznik", moje, 0x2A3550)) { nakladka = 3; Ui.Fokus = ""; }
        if (Ui.Klik("koniec", PanelX + 144, 632, 240, 72, "Koniec tury", moje, 0x6A4A12)) KoniecTury();
    }

    static bool powrotDoWyboru = false;

    static void PanelRysuj()
    {
        Gfx.Alpha(0.88f);
        Gfx.Rect(PanelX, 0, 400, 720, 0x0E1428);
        Gfx.Alpha(1);
        Gfx.Line(PanelX, 0, PanelX, 720, 0x3A4A78, 2);
        string faza = stan == Stan.Wybor ? "lot" : (stan == Stan.Lot ? "w drodze" : (stan == Stan.Handel ? "handel" : "..."));
        Tekst.Cien("CYKL " + Gra.Cykl + " / " + Gra.Cykli, PanelX + 16, 10, 0xFFE27A, 22);
        Tekst.Cien("tura: " + Gra.Aktywny.Nazwa + " · " + faza, PanelX + 160, 15, 0xC8D0E8, 15);
        // gracze w kolejności tego cyklu
        float y = 44;
        foreach (Gracz g in Gra.Kolejnosc)
        {
            bool akt = g == Gra.Aktywny;
            if (akt) { Gfx.Alpha(0.25f); Gfx.Rect(PanelX + 8, y - 2, 384, 28, g.Kolor); Gfx.Alpha(1); }
            Gfx.Circle(PanelX + 22, y + 12, 8, g.Kolor);
            Gfx.Text(g.Nazwa, PanelX + 36, y + 3, 0xFFFFFF, 15);
            Gfx.Text(g.Kasa + " kr", PanelX + 172, y + 3, 0xFFE27A, 15);
            Gfx.Text("rep " + g.Rep, PanelX + 240, y + 3, 0x9FE8A8, 15);
            Gfx.Text(g.Gdzie.Nazwa, PanelX + 296, y + 3, 0xB8C4E0, 15);
            y += 30;
        }
        Gracz p = PanelGracz();
        Uklad u = p.Gdzie;
        Gfx.Line(PanelX + 10, 168, PanelX + 390, 168, 0x3A4A78, 1);
        if (stan == Stan.Wybor)
        {
            Tekst.Cien("Dokąd lecisz?", PanelX + 16, 178, 0xFFFFFF, 20);
            Gfx.Text("Zasięg: " + p.Zasieg + " skoki. Szlaki: niebieski bezpieczny,", PanelX + 16, 206, 0xB8C4E0, 13);
            Gfx.Text("pomarańczowy i czerwony = piraci. Z Pyłem uważaj na policję.", PanelX + 16, 222, 0xB8C4E0, 13);
            return;
        }
        Tekst.Cien(u.Nazwa, PanelX + 16, 176, 0xFFFFFF, 20);
        Gfx.Text(u.Def.Opis, PanelX + 16, 202, 0xB8C4E0, 13);
        // rynek
        float ry = RynekY;
        foreach (Rynek r in u.Rynki)
        {
            Gfx.Alpha(0.5f); Gfx.Rect(PanelX + 10, ry, 380, RzadH - 4, 0x182040); Gfx.Alpha(1);
            Obrazy.Towar(r.Towar.Id, PanelX + 32, ry + 21, 34);
            Gfx.Text(r.Towar.Nazwa + (r.Towar.Nielegalny ? " (!)" : ""), PanelX + 56, ry + 3, r.Towar.Nielegalny ? 0xFF9AE8 : 0xFFFFFF, 15);
            Gfx.Text("kup " + r.CenaKupna() + "  sprzedaj " + r.CenaSprzedazy(), PanelX + 56, ry + 22, 0xFFE27A, 13);
            int masz = p.Ile(r.Towar.Id);
            if (masz > 0) Gfx.Text("masz " + masz, PanelX + 186, ry + 3, 0x9FE8A8, 13);
            if (r.Zmiana != 0) Gfx.Text(r.Zmiana > 0 ? "▲" + r.Zmiana : "▼" + (-r.Zmiana), PanelX + 196, ry + 22, r.Zmiana > 0 ? 0x7CFF8A : 0xFF8A7C, 13);
            ry += RzadH;
        }
        // ładownia
        float ly = 470;
        Gfx.Text("Ładownia " + p.Zajete() + "/" + p.Ladownia, PanelX + 16, ly - 2, 0xFFFFFF, 15);
        float lx = PanelX + 140;
        foreach (var kv in p.Ladunek)
        {
            Obrazy.Towar(kv.Key, lx + 10, ly + 8, 22);
            Gfx.Text("x" + kv.Value, lx + 22, ly - 1, 0xFFFFFF, 14);
            lx += 50;
        }
        // kontrakty
        float ky = 510;
        Gfx.Text("Kontrakty:", PanelX + 16, ky - 18 + 4, 0xC8D0E8, 13);
        if (p.Kontrakty.Count == 0) Gfx.Text("brak (weź z Giełdy)", PanelX + 100, ky - 14, 0x8090B0, 13);
        foreach (Kontrakt k in p.Kontrakty)
        {
            Obrazy.Towar(k.Karta.Towar, PanelX + 28, ky + 15, 22);
            Gfx.Text(k.Karta.Ile + " → " + Gra.Znajdz(k.Karta.Cel).Nazwa + ", " + k.Karta.Nagroda + " kr", PanelX + 44, ky + 1, 0xFFFFFF, 14);
            Gfx.Text("zostało cykli: " + k.Zostalo, PanelX + 44, ky + 17, k.Zostalo <= 1 ? 0xFF8A7C : 0x9AA4C0, 12);
            ky += 36;
        }
    }

    // =====================================================================================
    // NAKŁADKI: giełda kontraktów, stocznia, zasady
    // =====================================================================================
    const float NX = 40, NY = 70, NW = 800, NH = 580;

    static void NakladkaPrzyciski()
    {
        Ui.Warstwa = 1;
        Gracz g = Gra.Aktywny;
        if (nakladka == 3)
        {
            if (Podrecznik.Przyciski(NX, NY, NW, NH)) ZamknijNakladke();
            return;
        }
        bool zamknij = Ui.Klik("zamknij", NX + NW - 170, NY + NH - 56, 150, 40, "Zamknij (B)", true) || Ui.Wstecz();
        if (nakladka == 1)
        {
            for (int i = 0; i < Gra.Gielda.Count; i++)
            {
                KartaKontraktu k = Gra.Gielda[i];
                if (Ui.Klik("wez_" + i, NX + 30 + i * 250, NY + 420, 230, 40, "Weź kontrakt", Gra.MozeWziac(g, k), 0x2B4A3A))
                { Gra.WezKontrakt(g, k); zamknij = true; }
            }
        }
        else if (nakladka == 2)
        {
            float y = NY + 80;
            foreach (Ulepszenie u in Dane.Talie.Ulepszenia)
            {
                string napis = g.Ma(u.Id) ? "Masz" : "Kup za " + u.Cena + " kr";
                if (Ui.Klik("ulep_" + u.Id, NX + NW - 250, y + 8, 220, 40, napis, Gra.MozeUlepszyc(g, u), 0x2B4A3A)) Gra.Ulepsz(g, u);
                y += 100;
            }
        }
        if (zamknij) ZamknijNakladke();
    }

    static void ZamknijNakladke()
    {
        nakladka = 0; Ui.Fokus = "";
        if (powrotDoWyboru) { stan = Stan.Wybor; powrotDoWyboru = false; }
    }

    static void NakladkaRysuj()
    {
        Gfx.Alpha(0.6f); Gfx.Rect(0, 0, PanelX, 720, 0x000000); Gfx.Alpha(1);
        Gfx.Rect(NX, NY, NW, NH, 0x141B33);
        Gfx.RectLine(NX, NY, NW, NH, 0x6B7AA0, 2);
        Gracz g = Gra.Aktywny;
        if (nakladka == 1)
        {
            Tekst.Cien("Giełda kontraktów", NX + 24, NY + 18, 0xFFE27A, 26);
            Gfx.Text("Najwyżej 2 kontrakty naraz, 1 na turę. Nie zdążysz w terminie: reputacja -1.", NX + 24, NY + 54, 0xB8C4E0, 14);
            for (int i = 0; i < Gra.Gielda.Count; i++) KartaKontraktuRysuj(Gra.Gielda[i], NX + 30 + i * 250, NY + 84, g);
        }
        else if (nakladka == 2)
        {
            Tekst.Cien("Stocznia: " + g.Gdzie.Nazwa, NX + 24, NY + 18, 0xFFE27A, 26);
            Gfx.Text("Masz " + g.Kasa + " kr. Każde ulepszenie można kupić raz.", NX + 24, NY + 54, 0xB8C4E0, 14);
            float y = NY + 80;
            foreach (Ulepszenie u in Dane.Talie.Ulepszenia)
            {
                Gfx.Rect(NX + 20, y, NW - 40, 88, 0x1C2546);
                Tekst.Cien(u.Nazwa, NX + 40, y + 14, 0xFFFFFF, 20);
                Gfx.Text(u.Opis, NX + 40, y + 46, 0xB8C4E0, 15);
                y += 100;
            }
        }
        else if (nakladka == 3) Podrecznik.Rysuj(NX, NY, NW, NH);
    }

    static void KartaKontraktuRysuj(KartaKontraktu k, float x, float y, Gracz g)
    {
        Gfx.Rect(x, y, 230, 324, 0xEDE3C8);
        Gfx.RectLine(x, y, 230, 324, 0x8A6A2A, 3);
        Obrazy.WPole("karta_kontrakt", x + 8, y + 8, 214, 120);
        Gfx.Text("KONTRAKT", x + 12, y + 136, 0x5A3A0A, 18);
        Obrazy.Towar(k.Towar, x + 30, y + 186, 40);
        Gfx.Text(k.Ile + " x " + Dane.Towar(k.Towar).Nazwa, x + 58, y + 168, 0x202020, 18);
        Gfx.Text("do: " + Gra.Znajdz(k.Cel).Nazwa, x + 58, y + 190, 0x202020, 16);
        Gfx.Text("Nagroda: " + k.Nagroda + " kr", x + 12, y + 226, 0x205020, 17);
        Gfx.Text("Reputacja: +" + k.Rep, x + 12, y + 250, 0x205020, 15);
        Gfx.Text("Termin: " + k.Termin + " cykle", x + 12, y + 272, 0x5A3A0A, 15);
        Gfx.Text("Wymaga reputacji " + k.MinRep, x + 12, y + 294, g.Rep >= k.MinRep ? 0x5A3A0A : 0xB02020, 14);
    }

    // =====================================================================================
    // OKNO KOMUNIKATU (karta wieści, kości)
    // =====================================================================================
    const float OX = 240, OY = 90, OW = 560, OH = 540;
    const float KosciAnim = 0.8f;

    static void OknoPrzyciski()
    {
        Ui.Warstwa = 2;
        bool gotowe = pokazywane.Kosci == null || kosciCzas >= KosciAnim;
        if (Ui.Klik("ok", OX + OW / 2 - 80, OY + OH - 58, 160, 42, "OK (A)", gotowe, 0x2B4A3A) || (gotowe && Ui.Wstecz()))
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
            Obrazy.WPole("karta_" + o.Obraz, OX + 20, y, OW - 40, 250);
            y += 262;
        }
        Tekst.Srodek(o.Tytul, OX + OW / 2, y, 0xFFE27A, 24);
        y += 38;
        foreach (string l in Tekst.Zawin(o.Tekst, OW - 50, 17)) { Gfx.Text(l, OX + 25, y, 0xFFFFFF, 17); y += 23; }
        if (o.Kosci != null)
        {
            float kx = OX + OW / 2 - o.Kosci.Count * 40;
            for (int i = 0; i < o.Kosci.Count; i++)
            {
                int oczka = kosciCzas < KosciAnim ? 1 + (int)(Time.Millis() / 70 + i * 3) % 6 : o.Kosci[i];
                float skok = kosciCzas < KosciAnim ? -Mathf.Abs(Mathf.Sin(kosciCzas * 12)) * 16 : 0;
                Kosc(kx + i * 80 + 40, OY + OH - 110 + skok, oczka);
            }
        }
    }

    static void Kosc(float x, float y, int oczka)
    {
        if (Obrazy.Srodek("kosc_" + oczka, x, y, 0.8f)) return;
        Gfx.Rect(x - 26, y - 26, 52, 52, 0xF4F4F4);
        Gfx.Text("" + oczka, x - 8, y - 16, 0x101010, 28);
    }

    // =====================================================================================
    // MENU I KONIEC
    // =====================================================================================
    static bool menuPodrecznik = false;

    static void Menu()
    {
        if (menuPodrecznik)
        {
            Ui.Warstwa = 1;
            if (Podrecznik.Przyciski(NX + 200, NY, NW, NH)) { menuPodrecznik = false; Ui.Fokus = "podrecznik"; }
            return;
        }
        if (Ui.Klik("mniej", 370, 470, 50, 44, "<", ludzi > 1)) ludzi--;
        if (Ui.Klik("wiecej", 860, 470, 50, 44, ">", ludzi < 4)) ludzi++;
        if (Ui.Klik("start", 490, 530, 300, 56, "Nowa gra", true, 0x6A4A12)) NowaGra();
        if (Ui.Klik("podrecznik", 490, 650, 300, 40, "Podręcznik (zasady)", true)) { menuPodrecznik = true; Podrecznik.Strona = 0; Ui.Fokus = ""; }
        if (Ui.Klik("szybko", 490, 600, 300, 40, szybko ? "Tempo SI: szybkie" : "Tempo SI: spokojne", true)) szybko = !szybko;
        if (Ui.Fokus == "") Ui.Fokus = "start";
    }

    static void MenuRysuj()
    {
        if (!Obrazy.WPole("tytul", 0, 0, 1280, 720)) Plansza.Tlo();
        Gfx.Alpha(0.55f); Gfx.Rect(0, 0, 1280, 720, 0x050814); Gfx.Alpha(1);
        Tekst.Srodek("KUPCY MGŁAWICY", 640, 150, 0xFFE27A, 64);
        Tekst.Srodek("planszowa gra handlowa w kosmosie", 640, 236, 0xE0E6F6, 24);
        Tekst.Srodek("Kupuj tanio, sprzedawaj drogo, omijaj piratów i celników.", 640, 300, 0xB8C4E0, 18);
        Tekst.Srodek("Po " + Gra.Cykli + " cyklach wygrywa najbogatszy kupiec.", 640, 326, 0xB8C4E0, 18);
        string kto = ludzi == 1 ? "1 gracz + 3 kupców SI (solo)" : ludzi + " graczy" + (ludzi < 4 ? " + " + (4 - ludzi) + " SI" : "") + " (gorące krzesło)";
        Tekst.Srodek(kto, 640, 480, 0xFFFFFF, 20);
        Tekst.Srodek("krzyżak + A / dotyk / mysz", 640, 700, 0x8090B0, 14);
    }

    static List<Gracz> ranking;

    static void KoniecGry()
    {
        if (ranking == null)
        {
            ranking = new List<Gracz>(Gra.Gracze);
            ranking.Sort((a, b) => Gra.Majatek(b) - Gra.Majatek(a));
        }
        if (Ui.Klik("menu", 490, 600, 300, 56, "Nowa partia", true, 0x6A4A12)) { ranking = null; stan = Stan.Menu; }
        Ui.Fokus = "menu";
    }

    static void KoniecRysuj()
    {
        if (ranking == null) return;
        Gfx.Alpha(0.75f); Gfx.Rect(0, 0, 1280, 720, 0x050814); Gfx.Alpha(1);
        Tekst.Srodek("Koniec handlu!", 640, 90, 0xFFE27A, 48);
        Tekst.Srodek("Wygrywa: " + ranking[0].Nazwa, 640, 160, 0xFFFFFF, 30);
        float y = 240;
        int miejsce = 1;
        foreach (Gracz g in ranking)
        {
            Gfx.Circle(400, y + 14, 10, g.Kolor);
            Gfx.Text(miejsce + ". " + g.Nazwa, 420, y, 0xFFFFFF, 22);
            Gfx.Text(Gra.Majatek(g) + " pkt", 700, y, 0xFFE27A, 22);
            Gfx.Text("(kasa " + g.Kasa + ", rep " + g.Rep + ")", 820, y + 4, 0x9AA4C0, 16);
            y += 52;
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
            if (menuPodrecznik) { Gfx.Alpha(0.6f); Gfx.Rect(0, 0, 1280, 720, 0x000000); Gfx.Alpha(1); Podrecznik.Rysuj(NX + 200, NY, NW, NH); Ui.Rysuj(1); }
            return;
        }
        Plansza.Tlo();
        List<Uklad> cele = (stan == Stan.Wybor && !Gra.Aktywny.SI) ? Gra.Osiagalne(Gra.Aktywny) : null;
        Plansza.Rysuj(cele);
        Dziennik();
        PanelRysuj();
        Ui.Rysuj(0);
        if (nakladka > 0) { NakladkaRysuj(); Ui.Rysuj(1); }
        if (stan == Stan.Koniec) { KoniecRysuj(); Ui.Rysuj(0); }
        if (pokazywane != null) { OknoRysuj(pokazywane); Ui.Rysuj(2); }
    }

    static void Dziennik()
    {
        int n = Gra.Dziennik.Count, od = n > 6 ? n - 6 : 0;
        float y = 720 - 22 * (n - od) - 10;
        Gfx.Alpha(0.6f); Gfx.Rect(0, y - 6, 560, 720 - y + 6, 0x050814); Gfx.Alpha(1);
        for (int i = od; i < n; i++)
        {
            Gfx.Text(Gra.Dziennik[i], 10, y, i == n - 1 ? 0xFFFFFF : 0x9AA4C0, 14);
            y += 22;
        }
    }
}
