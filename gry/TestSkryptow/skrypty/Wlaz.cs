// Wlaz: zamkniety na klucz. Sam decyduje, co sie dzieje po uzyciu (OnUse), i sam mowi kursorowi,
// co pokazac (Description = napis, CursorIcon = ikona). Klucz to zmienna gry "klucz" (daje ja Krzeslo).
// Otwarty wlaz prowadzi na mape z wlasciwosci "mapa" (piwnica); z piwnicy wraca drabina (skrypt Wyjscie).
using IsoMapa;

class Wlaz : MapObject
{
    bool otwarty;
    bool podKursorem;

    bool MamKlucz => Game.Get(Zm.Klucz) == "tak";

    public override void OnUse()
    {
        if (otwarty) { Game.ChangeMap(Prop("mapa", "piwnica")); return; }     // dokad: wlasciwosc "mapa" z edytora
        if (!MamKlucz) { Game.Say("Zamkniete. Potrzebny klucz."); return; }
        otwarty = true;
        Sound.Play("trapdooropen", 0.8f);
        Game.Say("Otwierasz wlaz kluczem");
    }

    public override string Description()
    {
        if (otwarty) return "Wlaz (otwarty): zejdz";
        return MamKlucz ? "Wlaz: masz klucz, otworz" : "Wlaz (zamkniety na klucz)";
    }

    public override string CursorIcon() { return otwarty ? "go" : MamKlucz ? "door" : "locked"; }

    // tylko ten obiekt: zolta obwodka na podlodze, gdy jest pod kursorem
    public override void OnHoverIn() { podKursorem = true; }
    public override void OnHoverOut() { podKursorem = false; }

    public override void Draw()
    {
        DrawSprite();
        if (!podKursorem || Sprite == null) return;
        IsoWorld w = Map.Swiat;
        Vector2 a = w.ToScreen(X, Y, Z), b = w.ToScreen(X + Sprite.SX, Y, Z);
        Vector2 c = w.ToScreen(X + Sprite.SX, Y + Sprite.SY, Z), d = w.ToScreen(X, Y + Sprite.SY, Z);
        Gfx.Line(a.x, a.y, b.x, b.y, Color.Yellow, 2); Gfx.Line(b.x, b.y, c.x, c.y, Color.Yellow, 2);
        Gfx.Line(c.x, c.y, d.x, d.y, Color.Yellow, 2); Gfx.Line(d.x, d.y, a.x, a.y, Color.Yellow, 2);
    }
}
