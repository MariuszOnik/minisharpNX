// GrajMapa - plik z edytora map (pisany przy kazdym "Graj": nazwa skryptu z mapy -> jego klasa)
using IsoMapa;

static class Skrypty
{
    public static IsoObiekt Nowy(string nazwa)
    {
        switch (nazwa)
        {
            case "Drzwi": return new Drzwi();
        }
        return null;
    }
}
