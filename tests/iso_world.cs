// Module Iso (modules/iso): IsoWorld / IsoObject over the depth sorting – the order of drawing, moving objects,
// screen <-> iso, and drawing the boxes with Gfx.Quad / Gfx.Triangle (--hash checks the picture).
using Iso;

class Game
{
    static IsoWorld world = new IsoWorld(16, 0.5f, 45, 16);
    static IsoObject walker;

    static void Main()
    {
        world.CameraX = 200;
        world.CameraY = 200;
        for (int x = 0; x < 4; x++)
            for (int y = 0; y < 4; y++)
                world.Add(x, y, 0, 1, 1, 0, false, (x + y) % 2 == 0 ? 0x3A7D44 : 0x2F6B3A).Tag = "floor " + x + "," + y;
        world.Add(1, 1, 0, 1, 2, 2, false, 0xB05030).Tag = "house";
        world.Add(3, 0, 0, 1, 1, 3, false, 0x5060B0).Tag = "tower";
        walker = world.Add(0, 3, 0, 0.5f, 0.5f, 1, true, 0xE0C040);
        walker.Tag = "walker";
        Console.WriteLine("objects: " + world.Count);
        Print();
        walker.MoveTo(2.2f, 0.2f, 0);      // between the house and the tower: in front of the tower
        Print();
        Vector2 s = world.ToScreen(2, 3, 0);
        Vector3 p = world.FromScreen(s.x, s.y);
        Console.WriteLine("screen " + s.x + " " + s.y + " -> iso " + Mathf.Round(p.x) + " " + Mathf.Round(p.y));
        world.Remove(walker);
        Console.WriteLine("after Remove: " + world.Count);
        walker = world.Add(0, 0, 0, 0.5f, 0.5f, 1, true, 0xE0C040);
        walker.Tag = "walker";
    }

    static void Print()
    {
        string order = "";
        foreach (IsoObject o in world.Sort())
        {
            string t = (string)o.Tag;
            if (!t.StartsWith("floor")) order += t + " ";
        }
        Console.WriteLine("order: " + order.Trim());
    }

    static void Draw()
    {
        Gfx.Clear(Color.Black);
        world.DrawAll();
        Gfx.Triangle(10, 10, 60, 10, 35, 50, Color.Red);
        Gfx.Quad(300, 20, 380, 30, 370, 90, 290, 70, Color.Cyan);
    }
}
