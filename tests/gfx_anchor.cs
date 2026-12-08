// Gfx.Anchor: the point of a picture that x, y give, for Image and ImagePart, with scale and mirror; it stays for the
// next pictures. The same frame as tests/gfx_anchor_plain.cs drawn with top left corners: the same hash (opcje.txt).
class Game
{
    static int sheet;

    static void Main() { sheet = Gfx.LoadImage("assets/sheet.png"); }

    static void Draw()
    {
        Gfx.Clear(Color.Gray);
        Gfx.Anchor(0.5f, 1);                            // the middle of the bottom
        Gfx.Image(sheet, 100, 100, 4);                  // 16 x 8 picture * 4 = 64 x 32
        Gfx.Image(sheet, 200, 100, -4);                 // mirrored: the same place
        Gfx.ImagePart(sheet, 8, 0, 8, 8, 300, 100, 5);  // 40 x 40
        Gfx.Anchor(0.5f, 0.5f);
        Gfx.Image(sheet, 100, 180, 2);                  // 32 x 16
        Gfx.Anchor(0, 0);
        Gfx.Image(sheet, 10, 10);
    }
}
