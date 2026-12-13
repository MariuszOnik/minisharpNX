// Dzwignia: otwiera i zamyka JEDNE konkretne drzwi. Ktore - mowi mapa, nie kod: w edytorze dzwignia ma
// wlasciwosc "cel" = nazwa drzwi, a drzwi wlasciwosc "nazwa". Ta sama klasa obsluzy kazda pare dzwignia - drzwi.
using IsoMapa;

class Dzwignia : MapObject
{
    public override void OnUse()
    {
        Drzwi d = Map.Find(Prop("cel")) as Drzwi;
        if (d == null) return;                  // Find juz ostrzegl na ekranie
        if (d.Otwarte) d.Zamknij(); else d.Otworz();
        Game.Say(d.Otwarte ? "Klik: drzwi otwarte" : "Klik: drzwi zamkniete");
    }

    public override string Description()
    {
        Drzwi d = Map.Find(Prop("cel")) as Drzwi;
        return d == null ? "Dzwignia (do niczego?)" : "Dzwignia: " + (d.Otwarte ? "zamknij " : "otworz ") + d.Name;
    }
    public override string CursorIcon() { return "use"; }
}
