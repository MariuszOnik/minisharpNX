// The frame of tests/gfx_anchor.cs drawn without Gfx.Anchor (top left corners counted by hand): the same hash.
class Game
{
    static int sheet;

    static void Main() { sheet = Gfx.LoadImage("assets/sheet.png"); }

    static void Draw()
    {
        Gfx.Clear(Color.Gray);
        Gfx.Image(sheet, 100 - 32, 100 - 32, 4);
        Gfx.Image(sheet, 200 - 32, 100 - 32, -4);
        Gfx.ImagePart(sheet, 8, 0, 8, 8, 300 - 20, 100 - 40, 5);
        Gfx.Image(sheet, 100 - 16, 180 - 8, 2);
        Gfx.Image(sheet, 10, 10);
    }
}
