struct V
{
    public int x;
    public static bool operator ==(V a, V b) => a.x == b.x;
}
class Program { static void Main() { } }
