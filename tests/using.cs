using System;
using System.IO;

class Res : IDisposable
{
    string name;
    public Res(string name) { this.name = name; Console.WriteLine("open " + name); }
    public void Use() { Console.WriteLine("use " + name); }
    public void Dispose() { Console.WriteLine("dispose " + name); }
}

class Program
{
    static int Early()
    {
        using (var r = new Res("early"))
        {
            r.Use();
            return 5;
        }
    }

    static void Vars()
    {
        using var a = new Res("a");
        using var b = new Res("b");
        b.Use();
        Console.WriteLine("end of Vars");
    }

    static void Main()
    {
        using (var r = new Res("one"))
        {
            r.Use();
        }
        using (Res x = new Res("x"), y = new Res("y"))
        {
            x.Use(); y.Use();
        }
        Console.WriteLine(Early());
        Vars();
        try
        {
            using (var r = new Res("throws"))
            {
                throw new InvalidOperationException("boom");
            }
        }
        catch (InvalidOperationException e)
        {
            Console.WriteLine("caught " + e.Message);
        }
        Res n = null;
        using (n) { Console.WriteLine("null is skipped"); }
        Res kept = new Res("expr");
        using (kept) kept.Use();
        IDisposable d = new Res("iface");
        d.Dispose();
    }
}
