// try / catch / finally, throw, exceptions from runtime errors and from built-in functions (lib/exception.c)
using System;
using System.Collections.Generic;
class MyError : Exception
{
    public int code;
    public MyError(string m, int c) : base(m) { code = c; }
}
class Program
{
    static int Div(int a, int b) { return a / b; }
    static int F(int x)
    {
        try { if (x > 0) return x * 10; throw new MyError("neg", x); }
        finally { Console.WriteLine("F finally " + x); }
    }
    static void Deep(int n) { if (n == 0) throw new InvalidOperationException("deep"); Deep(n - 1); }
    static void Main()
    {
        try { Console.WriteLine("a"); throw new Exception("boom"); }
        catch (Exception e) { Console.WriteLine("caught " + e.Message); }
        finally { Console.WriteLine("fin"); }
        try { int[] t = new int[2]; t[5] = 1; }
        catch (IndexOutOfRangeException e) { Console.WriteLine(e); }
        try { Div(1, 0); } catch (ArithmeticException e) { Console.WriteLine(e); }
        string s = null;
        try { Console.WriteLine(s.Length); } catch (NullReferenceException e) { Console.WriteLine("NRE " + e.Message); }
        try { int.Parse("abc"); } catch (FormatException e) { Console.WriteLine(e.Message); }
        var d = new Dictionary<string, int>();
        try { int v = d["x"]; } catch (KeyNotFoundException) { Console.WriteLine("no key"); }
        Console.WriteLine(F(3));
        try { F(-2); } catch (MyError e) when (e.code < 0) { Console.WriteLine("my " + e.code); }
        try { Deep(5); } catch (Exception e) { Console.WriteLine(e.Message); }
        for (int i = 0; i < 3; i++)
        {
            try { if (i == 1) continue; if (i == 2) break; Console.WriteLine("i " + i); }
            finally { Console.WriteLine("loop fin " + i); }
        }
        try
        {
            try { throw new ArgumentException("inner"); }
            catch (ArgumentException e) { Console.WriteLine("rethrow"); throw; }
            finally { Console.WriteLine("inner fin"); }
        }
        catch (Exception e) { Console.WriteLine("outer " + e.Message); }
        try { throw new ArgumentNullException("name"); } catch (ArgumentException e) { Console.WriteLine(e.Message + " | " + e.ParamName); }
        Exception x = new Exception();
        Console.WriteLine(x.Message);
        try { int q = 1; } catch { Console.WriteLine("never"); }
        Console.WriteLine("end");
    }
}
