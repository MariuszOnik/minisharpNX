// Miasto ze skryptami: mapa z pliku (biblioteka IsoMapa) i obiekty z własnym zachowaniem (Skrypty.cs).
// Stuknij dom – zmieni wygląd; stuknij auto – przyspieszy. Przeciągnij palcem, żeby przesunąć mapę.
// Pierwsze uruchomienie buduje mapę w kodzie i zapisuje ją do mapa.json; następne ją wczytują (usuń plik, żeby zbudować
// od nowa). Grafika: Kenney (CC0), katalog sprajtów iso.json jak w IsoMiastoGrafika (rozdział 32).
using IsoMapa;
using System.IO;

class Program
{
    static Mapa mapa;
    static float poprzX, poprzY;
    static bool ciagne;

    static void Main()
    {
        if (!File.Exists("mapa.json")) Zbuduj();
        mapa = Mapa.Wczytaj("mapa.json", Skrypty.Nowy);
        Console.WriteLine("obiektów: " + mapa.Obiekty.Count);
    }

    // mała dzielnica: trawa, droga wzdłuż x, domy przy drodze, drzewa, dwa auta
    static void Zbuduj()
    {
        Mapa m = Mapa.Nowa("iso.json");
        const string A = "miasto.png";
        for (int x = 0; x < 10; x++)
            for (int y = 0; y < 6; y++)
            {
                if (y == 2) { m.Dodaj(A, 1, x, y, 0); continue; }               // droga wzdłuż x
                if ((y == 1 || y == 3) && x % 3 == 1)
                {
                    IsoObiekt d = m.Dodaj(A, 7 + x % 14, x, y, 0, "Dom");
                    d.Wlasciwosci["nazwa"] = "dom " + x + "," + y;
                }
                else if (y == 5 && x % 2 == 0) m.Dodaj(A, 4, x, y, 0);         // drzewo
                else m.Dodaj(A, 5, x, y, 0);                                     // trawa
            }
        IsoObiekt a = m.Dodaj(A, 42, 1.5f, 2.25f, 0, "Auto");              // taksówka, pas bliżej
        a.Wlasciwosci["od"] = "0.5"; a.Wlasciwosci["do"] = "9.5";
        IsoObiekt b = m.Dodaj(A, 50, 7.5f, 2.75f, 0, "Auto");              // policja
        b.Wlasciwosci["od"] = "3"; b.Wlasciwosci["do"] = "9.5";
        m.Zapisz("mapa.json");
        Console.WriteLine("zbudowano mapa.json");
    }

    static void Update()
    {
        mapa.Update();
        if (Input.Touching() && !Gui.ZajmujeDotyk())
        {
            float x = Input.TouchX(), y = Input.TouchY();
            if (ciagne) { mapa.Swiat.CameraX += x - poprzX; mapa.Swiat.CameraY += y - poprzY; }
            poprzX = x; poprzY = y; ciagne = true;
        }
        else ciagne = false;
    }

    static void Draw()
    {
        Gfx.Clear(Gfx.Rgb(20, 24, 32));
        mapa.Rysuj();
    }

    static void OnGui()
    {
        if (Gui.Okno("Mapa"))
        {
            Gui.Napis("obiektów: " + mapa.Obiekty.Count);
            Gui.Napis("widać: " + mapa.Widoczne);
            float z = Gui.Suwak("Zoom", mapa.Swiat.Zoom, 0.3f, 2);
            if (z != mapa.Swiat.Zoom) mapa.Zoom(z, Gfx.Width() / 2, Gfx.Height() / 2);
            if (Gui.Przycisk("Zapisz")) { mapa.Zapisz("mapa.json"); Console.WriteLine("zapisano"); }
            Gui.Koniec();
        }
    }
}
