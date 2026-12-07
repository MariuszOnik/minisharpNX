struct V
{
    public int x;
    public static V operator +(V a, V b) => a;
}
class Program
{
    static void Main()
    {
        V v = new V();
        V w = V.op_Addition(v, v);
    }
}
