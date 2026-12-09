// Gui bez okna (testy PC, menu tekstowe Switcha): wywołania nic nie robią i oddają podaną wartość
class Program
{
    static void Main()
    {
        Console.WriteLine(Gui.Okno("Mapa"));
        Console.WriteLine(Gui.Okno("Mapa", 10, 10, 300, 200));
        Console.WriteLine(Gui.Pasek("Narzędzia", 240));
        Console.WriteLine(Gui.Przycisk("Zapisz"));
        Console.WriteLine(Gui.Suwak("Skala", 1.5f, 0.25f, 4));
        Console.WriteLine(Gui.Suwak("Ile", 3, 0, 10));
        Console.WriteLine(Gui.Zaznacz("Siatka", true));
        Console.WriteLine(Gui.Tekst("Nazwa", "mapa1"));
        Console.WriteLine(Gui.Lista("Kolor", 2, new string[] { "a", "b", "c" }));
        Console.WriteLine(Gui.ZajmujeDotyk());
        Gui.Napis("x"); Gui.Obok(); Gui.Linia(); Gui.Koniec();
        Console.WriteLine("ok");
    }
}
