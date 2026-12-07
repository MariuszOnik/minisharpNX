// throw as an expression: after ??, in ?:, in => bodies of methods, properties and lambdas
using System;
class Shape
{
    public virtual float Area() => throw new NotImplementedException();
}
class Program
{
    static string Name(string s) => s ?? throw new ArgumentNullException("s");
    static int Pos(int x) => x > 0 ? x : throw new ArgumentOutOfRangeException("x", "must be positive");
    static void Main()
    {
        Console.WriteLine(Name("ok") + " " + Pos(4));
        try { Name(null); } catch (ArgumentNullException e) { Console.WriteLine(e.Message); }
        try { Pos(-1); } catch (ArgumentException e) { Console.WriteLine(e.Message); }
        try { new Shape().Area(); } catch (NotImplementedException e) { Console.WriteLine(e.Message); }
        Action a = () => throw new Exception("lambda");
        try { a(); } catch (Exception e) { Console.WriteLine(e); }
    }
}
