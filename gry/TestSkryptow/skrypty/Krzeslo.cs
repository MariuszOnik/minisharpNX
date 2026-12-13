// Krzeslo: wlasny opis, ktory sie zmienia (ile razy na nim siedziano)
using IsoMapa;

class Krzeslo : MapObject
{
    int ile;

    public override void OnUse()
    {
        ile++;
        Game.Say("Siadasz na chwile");
    }

    public override string Description() { return ile == 0 ? "Krzeslo" : "Krzeslo (siedziales " + ile + " x)"; }
}
