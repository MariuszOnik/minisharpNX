class Narz
{
    public static T Id<T>(T x) { return x; }
    public static int Ile<T>(T[] t) { return t.Length; }
}

class P
{
    static void Main()
    {
        Narz./*?*/
        int n = Narz.Ile<string>(new string[2]);
        string s = Narz.Id("a");
        s.Len/*?*/
    }
}
