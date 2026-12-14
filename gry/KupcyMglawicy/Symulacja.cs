// Symulacja.cs - setki partii SI kontra SI bez ekranu, w kilka sekund (rozdz. 14 poradnika).
// Działa tylko dlatego, że zasady (Zasady.cs) i decyzje SI (SI.cs) nie wiedzą nic o rysowaniu:
// ta sama tura, którą Program.cs rozkłada na klatki animacji, tu jest zwykłą pętlą.
//
// Uruchomienie: plik seria.txt w folderze gry, np. "200 rachunek" (liczba partii i tryb SI fabryk:
// bez = fabryk nie ma, nigdy, zawsze, rachunek), potem minisharp.exe <folder gry> --frames 1.

class Wynik
{
    public int Partie, Wygrane, Fabryki, Odebrano, Przepadlo;
    public long Majatek;
}

static class Symulacja
{
    public static void Seria(int ile, string tryb)
    {
        Gra.Fabryki = tryb != "bez";
        SI.TrybFabryk = tryb == "nigdy" ? 0 : (tryb == "zawsze" ? 1 : 2);
        Dictionary<string, Wynik> gracze = new Dictionary<string, Wynik>();
        Dictionary<string, Wynik> miejsca = new Dictionary<string, Wynik>();  // fabryka w układzie: ile razy, w którym cyklu
        long sumaZwyciezcy = 0, sumaRoznicy = 0;
        for (int p = 0; p < ile; p++)
        {
            Partia();
            Gracz najlepszy = null, drugi = null;
            foreach (Gracz g in Gra.Gracze)
            {
                if (!gracze.ContainsKey(g.Nazwa)) gracze[g.Nazwa] = new Wynik();
                Wynik w = gracze[g.Nazwa];
                w.Partie++;
                w.Majatek += Gra.Majatek(g);
                w.Fabryki += Gra.IleFabryk(g);
                w.Odebrano += g.Odebrano;
                if (najlepszy == null || Gra.Majatek(g) > Gra.Majatek(najlepszy)) { drugi = najlepszy; najlepszy = g; }
                else if (drugi == null || Gra.Majatek(g) > Gra.Majatek(drugi)) drugi = g;
            }
            gracze[najlepszy.Nazwa].Wygrane++;
            sumaZwyciezcy += Gra.Majatek(najlepszy);
            sumaRoznicy += Gra.Majatek(najlepszy) - Gra.Majatek(drugi);
            foreach (Uklad u in Gra.Uklady)
                if (u.Wlasciciel != null)
                {
                    if (!miejsca.ContainsKey(u.Nazwa)) miejsca[u.Nazwa] = new Wynik();
                    miejsca[u.Nazwa].Partie++;
                    miejsca[u.Nazwa].Majatek += u.ZbudowanoW;
                    miejsca[u.Nazwa].Przepadlo += u.Przepadlo;
                }
        }
        Console.WriteLine("=== " + ile + " partii, fabryki: " + tryb + " ===");
        foreach (var kv in gracze)
        {
            Wynik w = kv.Value;
            Console.WriteLine(kv.Key + ": wygrane " + (100 * w.Wygrane / w.Partie) + "%, majątek śr. " + (w.Majatek / w.Partie) +
                              ", fabryk śr. " + Dziesiate(w.Fabryki, w.Partie) + ", odebrał śr. " + Dziesiate(w.Odebrano, w.Partie) + " szt.");
        }
        Console.WriteLine("zwycięzca śr. " + (sumaZwyciezcy / ile) + " pkt, przewaga nad drugim śr. " + (sumaRoznicy / ile) + " pkt");
        foreach (var kv in miejsca)
            Console.WriteLine("fabryka " + kv.Key + ": w " + (100 * kv.Value.Partie / ile) + "% partii, budowana śr. w cyklu " + Dziesiate((int)kv.Value.Majatek, kv.Value.Partie) +
                              ", przepadło śr. " + Dziesiate(kv.Value.Przepadlo, kv.Value.Partie) + " szt.");
    }

    static string Dziesiate(int a, int b)       // a/b z jednym miejscem po przecinku
    {
        if (b == 0) return "0";
        int d = a * 10 / b;
        return (d / 10) + "," + (d % 10);
    }

    // jedna partia czterech kupców SI - to samo, co robi Program.cs, tylko bez animacji i okien
    public static void Partia()
    {
        Gra.Nowa(0, 4);
        while (Gra.Cykl <= Gra.Cykli)
        {
            Gra.Wiesci();
            for (Gra.Ktory = 0; Gra.Ktory < Gra.Kolejnosc.Count; Gra.Ktory++)
            {
                Gracz g = Gra.Aktywny;
                Gra.NowaTura(g);
                Uklad cel = SI.Dokad(g);
                if (cel != g.Gdzie) foreach (Uklad u in Gra.Droga(g.Gdzie, cel)) Gra.Skok(g, u);
                Gra.Kontrola(g);
                SI.Handluj(g);
            }
            Gra.FazaRynku();
            Gra.KoniecCyklu();
            Gra.Okna.Clear();
        }
    }
}
