// Vector2 and Vector3 from the library (lib/vector.c), like Unity's
using System;

class Ship
{
    public Vector2 pos;
    public Vector2 vel = new Vector2(1, 0.5f);
    public void Move(float dt) { pos += vel * dt; }
}

class Program
{
    static void Main()
    {
        Vector2 a = new Vector2(3, 4);
        Vector2 b = Vector2.one;
        Console.WriteLine(a);
        Console.WriteLine(a.x + " " + a.y + " " + a.magnitude + " " + a.sqrMagnitude);
        Console.WriteLine(a.normalized + " " + a.normalized.magnitude);
        Console.WriteLine((a + b) + " " + (a - b) + " " + (-a) + " " + (a * 2) + " " + (0.5f * a) + " " + (a / 2));
        Console.WriteLine((a * new Vector2(2, 3)) + " " + (a / new Vector2(3, 8)));
        Console.WriteLine((a == new Vector2(3, 4)) + " " + (a != b) + " " + (new Vector2(1, 1) == new Vector2(1.000001f, 1)));
        Console.WriteLine(Vector2.zero + " " + Vector2.up + " " + Vector2.down + " " + Vector2.left + " " + Vector2.right);
        Console.WriteLine(Vector2.Dot(a, b) + " " + Vector2.Distance(a, b) + " " + Vector2.Lerp(Vector2.zero, a, 0.5f) + " " + Vector2.Lerp(Vector2.zero, a, 2));
        Console.WriteLine(Vector2.LerpUnclamped(Vector2.zero, a, 2) + " " + Vector2.MoveTowards(Vector2.zero, a, 1) + " " + Vector2.MoveTowards(Vector2.zero, a, 10));
        Console.WriteLine(Vector2.ClampMagnitude(a, 2.5f) + " " + Vector2.Angle(Vector2.right, Vector2.up) + " " + Vector2.SignedAngle(Vector2.up, Vector2.right));
        Console.WriteLine(Vector2.Min(a, new Vector2(5, 1)) + " " + Vector2.Max(a, new Vector2(5, 1)) + " " + Vector2.Scale(a, b * 2));
        Console.WriteLine(Vector2.Perpendicular(Vector2.up) + " " + new Vector2(-0.004f, -0f) + " " + Vector2.Reflect(new Vector2(1, -1), Vector2.up));
        Console.WriteLine(Vector2.zero.normalized + " " + new Vector2(-0.25f, 1234.567f));

        // a struct: assignment copies, methods change the variable they are called on
        Vector2 c = a;
        c.Normalize();
        c.x = c.x * 10;
        Console.WriteLine(a + " " + c);
        c.Set(7, 8);
        Console.WriteLine(c);

        Vector2[] path = new Vector2[3];
        path[1].Set(2, 2);
        path[2] = path[1] + Vector2.one;
        path[2].y += 5;
        foreach (Vector2 p in path) Console.Write(p + " ");
        Console.WriteLine();

        Ship s = new Ship();
        for (int i = 0; i < 4; i++) s.Move(0.5f);
        Console.WriteLine(s.pos);

        Vector3 u = new Vector3(1, 2, 2);
        Console.WriteLine(u + " " + u.magnitude + " " + u.sqrMagnitude + " " + new Vector3(1, 2) + " " + u.normalized);
        Console.WriteLine((u + Vector3.one) + " " + (u - Vector3.one) + " " + (-u) + " " + (u * 2) + " " + (2 * u) + " " + (u / 2));
        Console.WriteLine(Vector3.Cross(Vector3.right, Vector3.up) + " " + Vector3.Dot(u, Vector3.forward) + " " + Vector3.Distance(u, Vector3.zero));
        Console.WriteLine(Vector3.forward + " " + Vector3.back + " " + Vector3.left + " " + Vector3.down);
        Console.WriteLine(Vector3.Lerp(Vector3.zero, u, 0.5f) + " " + Vector3.MoveTowards(Vector3.zero, u, 1.5f) + " " + Vector3.ClampMagnitude(u, 1));
        Console.WriteLine(Vector3.Angle(Vector3.up, Vector3.forward) + " " + Vector3.Project(u, Vector3.up) + " " + Vector3.Reflect(new Vector3(1, -1, 0), Vector3.up));
        Console.WriteLine(Vector3.Min(u, Vector3.one * 1.5f) + " " + Vector3.Max(u, Vector3.one * 1.5f) + " " + Vector3.Scale(u, new Vector3(2, 3, 4)));
        Vector3 w = u;
        w.Normalize();
        w.Set(w.x, 0, w.z);
        Console.WriteLine((u == new Vector3(1, 2, 2)) + " " + (w != u) + " " + w);
        Console.WriteLine($"pos = {a}, len = {a.magnitude}");
    }
}
