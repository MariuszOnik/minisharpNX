// Skrypt calej gry: test formatu animacji ze Studia (Zasoby -> sprajt -> Eksportuj do zasoby/critters/).
// Na mapie "sala" stawia szpona smierci, ktory chodzi w miejscu i co 2 s obraca sie o 45 stopni,
// a co 6 s atakuje (StandAttackUnarmedOne) - zdarzenie "dzwiek" z Plik gra zasoby/dzwieki/deathclawattack<N>.wav.
// Zdarzenia przypiete do klatek (krok L / krok P / dzwiek) ida do dziennika (X) i na dol ekranu.
// Obok ludzik z paczki Kenney (zestaw Human_<kier>_<Anim><klatka>.png -> zasoby/Human): biegnie w miejscu i sie obraca.
using IsoMapa;

class Pokaz : GameScript
{
    const string Plik = "zasoby/critters/deathclaw";
    Stwor stwor, ludzik;
    float obrot, atak;
    int kroki;

    public override void Start()
    {
        AnimZasob z = AnimZasob.Wczytaj(Plik);
        if (z == null) { Game.Warn("Pokaz: nie ma " + Plik + ".json (Studio: Zasoby -> critters/deathclaw.spr -> Eksportuj)"); return; }
        stwor = Stwor.Nowy(Game.Map, z, 12, 20, 1);
        stwor.Odt.NaZdarzenie = e =>
        {
            kroki++;
            string n = e.Nazwa + (e.Plik != null && e.Plik != "" ? ": " + e.Plik : "");
            Game.Dziennik.Add("anim: " + n);
            if (Game.Dziennik.Count > 10) Game.Dziennik.RemoveAt(0);
            Game.Say("Szpon: " + n + "  (zdarzen: " + kroki + ")", 1);
        };
        if (!stwor.Odt.Graj("StandWalk")) Game.Warn("Pokaz: brak animacji StandWalk");
        AnimZasob k = AnimZasob.Wczytaj("zasoby/Human/Human");
        if (k != null)
        {
            ludzik = Stwor.Nowy(Game.Map, k, 10, 8, 1);
            ludzik.Odt.Skala = 0.3f;
            ludzik.Odt.Graj("Run");
        }
    }

    public override void Update()
    {
        if (stwor == null || stwor.Map != Game.Map) return;
        stwor.Update();
        obrot += Time.Delta();
        if (obrot >= 2) { obrot = 0; stwor.Kierunek = (stwor.Kierunek + 1) % 8; if (ludzik != null) ludzik.Kierunek = (ludzik.Kierunek + 1) % 8; }
        if (ludzik != null) ludzik.Update();
        atak += Time.Delta();
        if (atak >= 6) { atak = 0; stwor.Odt.Graj("StandAttackUnarmedOne"); }
        else if (stwor.Odt.Koniec) stwor.Odt.Graj("StandWalk");     // po ataku z powrotem chod
    }
}
