// Skrypty obiektów mapy: klasy pochodne IsoObiekt. Mapa ma w każdym obiekcie nazwę skryptu ("Dom", "Auto"),
// a Skrypty.Nowy zamienia nazwę na obiekt (edytor map kiedyś będzie dopisywał tu nowe klasy sam).
using IsoMapa;

class Skrypty
{
    public static IsoObiekt Nowy(string nazwa)
    {
        switch (nazwa)
        {
            case "Dom": return new Dom();
            case "Auto": return new Auto();
            default: return null;           // nieznany skrypt: zwykły obiekt
        }
    }
}

// Dom: stuknięcie zmienia wygląd na następny z 14 parterów (komórki 7..20 arkusza)
class Dom : IsoObiekt
{
    public override void Dotkniety()
    {
        int k = Sprajt.Komorka + 1;
        if (k > 20) k = 7;
        ZmienSprajt(k);
        Console.WriteLine(Wlasciwosc("nazwa", "dom") + ": wygląd " + k);
    }
}

// Auto: jeździ wzdłuż osi x tam i z powrotem; "od" i "do" z właściwości mapy, obrócone sprajtem kierunku
class Auto : IsoObiekt
{
    float od, doX, v = 0.03f;
    int typ;

    public override void Start()
    {
        od = float.Parse(Wlasciwosc("od", "0"));
        doX = float.Parse(Wlasciwosc("do", "8"));
        typ = (Sprajt.Komorka - 42) / 4;        // komórki 42..53: taksówka, karetka, policja po 4 kierunki
    }

    public override void Update()
    {
        if (X + v > doX || X + v < od)
        {
            v = -v;
            ZmienSprajt(42 + typ * 4 + (v > 0 ? 0 : 2));    // kierunek 0 = +x, 2 = -x
        }
        PrzesunO(v, 0, 0);
    }

    public override void Dotkniety() { v *= 2; if (Math.Abs(v) > 0.2f) v = v > 0 ? 0.03f : -0.03f; }
}
