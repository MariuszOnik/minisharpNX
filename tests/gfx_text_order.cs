// Gfx.Text(tekst, x, y, kolor[, rozmiar]) - druga kolejnosc argumentow (jak Gfx.Image: co, potem gdzie).
// Skrot obrazu w expected/ jest z tego samego programu napisanego stara kolejnoscia Gfx.Text(x, y, tekst, kolor[, rozmiar]).
class Game
{
    static void Main()
    {
        Console.WriteLine("Gfx.Text: tekst na poczatku");
    }

    static void Draw()
    {
        Gfx.Screen(Screen.Top);
        Gfx.Clear(Color.Black);
        Gfx.Text("Hej", 5, 20, Color.Green);
        Gfx.Text("Duzy napis", 5, 60, Color.White, 30);
        Gfx.Screen(Screen.Bottom);
        Gfx.Clear(Color.DarkBlue);
        Gfx.Text(Gfx.Width() + "x" + Gfx.Height(), 10, 10, Color.Yellow);
    }
}
