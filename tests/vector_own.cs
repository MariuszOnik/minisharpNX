// a program that declares its own Vector2 uses it; the library's Vector3 is still there
using System;

struct Vector2
{
    public int x, y;
    public Vector2(int x, int y) { this.x = x; this.y = y; }
    public override string ToString() => "<" + x + "|" + y + ">";
}

class Program
{
    static void Main()
    {
        Vector2 a = new Vector2(1, 2);
        Console.WriteLine(a + " " + Vector3.up);
    }
}
