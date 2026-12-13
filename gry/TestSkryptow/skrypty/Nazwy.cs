// Plik pisze edytor map z zdarzenia.json i zmienne.json (panel "Zdarzenia i zmienne"); nie zmieniaj go recznie.
//   Events.Emit(Zd.Alarm, this);   On(Zd.Alarm, d => ...);   Game.Set(Zm.Klucz, "tak");   Game.Get(Zm.Klucz)

// nazwy zdarzen (Events.Emit / On)
static class Zd
{
    public const string Alarm = "alarm";    // terminal wlaczyl alarm (slucha Lampka, Licznik)
    public const string Strefa = "strefa";    // gracz wszedl w strefe
    public const string StrefaKoniec = "strefa_koniec";    // gracz wyszedl ze strefy
    public const string Klucz = "klucz";    // gracz znalazl klucz pod krzeslem
}

// nazwy zmiennych gry (Game.Set / Game.Get)
static class Zm
{
    public const string Klucz = "klucz";    // "tak" = gracz ma klucz do wlazu
}
