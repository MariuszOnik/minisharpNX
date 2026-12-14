// Zasob: pojedynczy obrazek wyeksportowany w Studiu (Menu -> Zasoby -> Eksportuj), np. kursor.
// Ten sam format neutralny co animacje (Animacja.cs): <nazwa>.json + <nazwa>.png, jedna ramka, jej punkt (PX, PY)
// = np. czubek kursora. Gra nie czyta formatow FT. Wlasna grafika z tymi samymi nazwami podmienia FT bez zmian w kodzie.
class Zasob
{
    AnimZasob z;

    static Dictionary<string, Zasob> wczytane = new Dictionary<string, Zasob>();

    // sciezka bez rozszerzenia, np. "zasoby/cursor/use"; null = nie ma takiego pliku (raz sprawdzone, potem pamietane)
    public static Zasob Wez(string sciezka)
    {
        if (wczytane.ContainsKey(sciezka)) return wczytane[sciezka];
        Zasob w = null;
        AnimZasob a = AnimZasob.Wczytaj(sciezka);
        if (a != null && a.Plik.Ramki != null && a.Plik.Ramki.Count > 0) { w = new Zasob(); w.z = a; }
        wczytane[sciezka] = w;
        return w;
    }

    // rysuje tak, zeby punkt byl w (x, y)
    public void Rysuj(float x, float y, float skala = 1) { z.Rysuj(0, x, y, skala); }
}
