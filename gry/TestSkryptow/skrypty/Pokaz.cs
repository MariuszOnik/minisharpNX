// Skrypt calej gry: test formatu animacji ze Studia (Zasoby -> sprajt -> Eksportuj do zasoby/critters/).
// Na mapie "sala" stawia szpona smierci, ktory chodzi w miejscu i co 2 s obraca sie o 45 stopni,
// a co 6 s atakuje (StandAttackUnarmedOne) - zdarzenie "dzwiek" z Plik gra zasoby/dzwieki/deathclawattack<N>.wav.
// Zdarzenia przypiete do klatek (krok L / krok P / dzwiek) ida do dziennika (X) i na dol ekranu.
// Obok ludzik z paczki Kenney (zestaw Human_<kier>_<Anim><klatka>.png -> zasoby/Human): biegnie w miejscu i sie obraca.
using IsoMapa;

class Pokaz : GameScript
{
    const string Plik = "zasoby/critters/deathclaw";
    Stwor stwor, ludzik, lazik, astronauta, lazik3d, astronauta3d;
    float obrot, atak, sekunda;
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
        // PLAN-3D punkt 1: zestawy 8-kierunkowe z space-kit (Zasoby -> Kenney/kenney_space-kit/Isometric -> Eksportuj)
        lazik = Kenney("zasoby/Isometric/rover", 8, 10);           // same skosy: kierunek nieparzysty = poprzedni
        astronauta = Kenney("zasoby/Isometric/astronautA", 8, 12);  // pelne 8 kierunkow
        // PLAN-3D punkt 2: te same modele z .glb przez Studio 3D (tools\studio3d.ps1 -> Wypal -> zasoby/3d), z pudelkiem
        lazik3d = Kenney("zasoby/3d/rover", 16, 6);
        astronauta3d = Kenney("zasoby/3d/astronautA", 16, 12);
    }

    Stwor Kenney(string plik, float x, float y)
    {
        AnimZasob z = AnimZasob.Wczytaj(plik);
        if (z == null) { Game.Warn("Pokaz: nie ma " + plik + ".json"); return null; }
        Stwor s = Stwor.Nowy(Game.Map, z, x, y, 1);
        s.Odt.Graj("Obiekt");
        return s;
    }

    public override void Update()
    {
        if (stwor == null || stwor.Map != Game.Map) return;
        stwor.Update();
        obrot += Time.Delta();
        if (obrot >= 2) { obrot = 0; stwor.Kierunek = (stwor.Kierunek + 1) % 8; if (ludzik != null) ludzik.Kierunek = (ludzik.Kierunek + 1) % 8; }
        if (ludzik != null) ludzik.Update();
        sekunda += Time.Delta();
        if (sekunda >= 1)
        {
            sekunda = 0;
            if (lazik != null) lazik.Kierunek = (lazik.Kierunek + 1) % 8;
            if (astronauta != null) astronauta.Kierunek = (astronauta.Kierunek + 1) % 8;
            if (lazik3d != null) lazik3d.Kierunek = (lazik3d.Kierunek + 1) % 8;
            if (astronauta3d != null) astronauta3d.Kierunek = (astronauta3d.Kierunek + 1) % 8;
            if (astronauta != null) Game.Say("Kenney: kierunek " + astronauta.Kierunek, 1);
        }
        atak += Time.Delta();
        if (atak >= 6) { atak = 0; stwor.Odt.Graj("StandAttackUnarmedOne"); }
        else if (stwor.Odt.Koniec) stwor.Odt.Graj("StandWalk");     // po ataku z powrotem chod
    }
}
