// exceptions across nested runs of the VM (Sort, ToString, ForEach, delegates, coroutines) and finally on every way out
using System;
using System.Collections;
using System.Collections.Generic;
class Bad { public override string ToString() { throw new InvalidOperationException("no text"); } }
class Program
{
    static IEnumerator Co() { Console.WriteLine("co start"); throw new Exception("from coroutine"); }
    static void Main()
    {
        List<int> l = new List<int> { 3, 1, 2 };
        try { l.Sort((a, b) => { if (a == 2 || b == 2) throw new Exception("in sort"); return a - b; }); }
        catch (Exception e) { Console.WriteLine("sort: " + e.Message); }
        try { Console.WriteLine("x" + new Bad()); }
        catch (InvalidOperationException e) { Console.WriteLine("tostring: " + e.Message); }
        try { l.ForEach(v => { int z = 10 / (v - 1); }); }
        catch (DivideByZeroException e) { Console.WriteLine("foreach: " + e.Message); }
        Func<int, int> f = v => v / 0;
        try { f(3); } catch (Exception e) { Console.WriteLine("delegate: " + e.Message); }
        try { StartCoroutine(Co()); } catch (Exception e) { Console.WriteLine("coroutine: " + e.Message); }
        try { foreach (int v in l) l.Add(1); } catch (InvalidOperationException e) { Console.WriteLine("changed"); }
        try { try { throw new Exception("1"); } catch (Exception e) { throw new ArgumentException("2", e); } }
        catch (Exception e) { Console.WriteLine(e.Message + " inner " + e.InnerException.Message); }
        try { int[] a = new int[-1]; } catch (OverflowException e) { Console.WriteLine("overflow"); }
        int n = 0;
        while (true) { try { n++; if (n > 3) break; } finally { Console.WriteLine("w " + n); } }
        Console.WriteLine(Safe(() => 5) + " " + Safe(() => 1 / n * 0 + int.Parse("q")));
    }
    static int Safe(Func<int> g) { try { return g(); } catch (FormatException) { return -1; } finally { Console.WriteLine("safe fin"); } }
}
