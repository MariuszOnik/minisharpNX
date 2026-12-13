// Krzeslo: pierwsze uzycie daje klucz do wlazu (zmienna gry "klucz" + zdarzenie "klucz"); opis zmienia sie ze stanem
using IsoMapa;

class Krzeslo : MapObject
{
    int ile;

    public override void OnUse()
    {
        if (Game.Get(Zm.Klucz) != "tak")
        {
            Game.Set(Zm.Klucz, "tak");
            Game.Say("Pod krzeslem lezy klucz! Bierzesz go.");
            Events.Emit(Zd.Klucz, this);
            return;
        }
        ile++;
        Game.Say("Siadasz na chwile");
    }

    public override string Description() { return ile == 0 ? "Krzeslo" : "Krzeslo (siedziales " + ile + " x)"; }
    public override string CursorIcon() { return "use"; }
}
