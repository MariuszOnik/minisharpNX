using System; class P { static R Daj<R>(Func<int, R> f) => f(1); static void Main() { Daj(x => Console.WriteLine(x)); } }
