// Plik pisze edytor map przy kazdym "Graj" (nazwa skryptu z mapy -> jego klasa); nie zmieniaj go recznie
using IsoMapa;

static class Skrypty
{
    public static MapObject Nowy(string nazwa)
    {
        switch (nazwa)
        {
            case "Drzwi": return new Drzwi();
            case "Test": return new Test();
        }
        return null;
    }

    // skrypty calej gry (": GameScript"): gra tworzy je na starcie
    public static List<GameScript> Globalne()
    {
        var l = new List<GameScript>();
        return l;
    }
}
