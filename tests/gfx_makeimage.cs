// Gfx.MakeImage (a picture from RGBA bytes made by the program) and Gfx.FreeImage (its number comes back, so 256
// pictures are not the limit of a program that makes them again and again); drawn with Image / ImagePart (--hash)
class Game
{
    static int img;

    static void Main()
    {
        byte[] px = new byte[4 * 2 * 4];                 // 4 x 2: red, green, blue, transparent; under it white
        int[] c = { 0xFF0000, 0x00FF00, 0x0000FF, 0, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF };
        for (int i = 0; i < 8; i++)
        {
            px[i * 4] = (byte)(c[i] >> 16); px[i * 4 + 1] = (byte)(c[i] >> 8); px[i * 4 + 2] = (byte)c[i];
            px[i * 4 + 3] = (byte)(i == 3 ? 0 : 255);
        }
        int last = 0;
        for (int i = 0; i < 600; i++) { last = Gfx.MakeImage(px, 4, 2); Gfx.FreeImage(last); }
        Console.WriteLine("after 600: " + last);
        int file = Gfx.LoadImage("assets/sheet.png");
        img = Gfx.MakeImage(px, 4, 2);
        Console.WriteLine(file + " " + img + " " + Gfx.ImageWidth(img) + "x" + Gfx.ImageHeight(img));
        Gfx.FreeImage(file);
        Console.WriteLine(Gfx.LoadImage("assets/sheet.png"));   // the freed number again
    }

    static void Draw()
    {
        Gfx.Clear(Color.Gray);
        Gfx.Image(img, 10, 10, 8);
        Gfx.ImagePart(img, 1, 0, 2, 2, 100, 10, 10);
    }
}
