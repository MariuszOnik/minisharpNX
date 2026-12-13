// Skrypt Test: obiekt mapy z takim skryptem to obiekt tej klasy.
// Gra.Napisz("tekst") - napis na ekranie; Gra.Gracz - postac gracza; Widoczny, X, Y, Z - ten obiekt.
// Niepotrzebne metody mozesz usunac. Sa tez: Start(), Update() (co klatke), PoOdejsciu(), PoWyjsciu().
using IsoMapa;

class Test : IsoObiekt
{

	bool isVisible  = true; 
    // gracz stuknal obiekt, podszedl i uzyl go (albo A)
    public override void PoUzyciu()
    {
        Gra.Napisz("Test: uzyto");
        //
        Widoczny = !isVisible;
    }

    // gracz podszedl na 6 pol (Zasieg)
    public override void PoPodejsciu()
    {
    }

    // gracz wszedl na ten obiekt (strefa: kafel "Invisible Tile" z tym skryptem)
    public override void PoWejsciu()
    {
    }
}
