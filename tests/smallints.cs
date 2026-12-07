// sbyte, short, ushort: ints with a smaller range; casts and compound assignment wrap as in C#
class Program
{
    static void W(short s) { Console.WriteLine("short " + s); }
    static void W(int i) { Console.WriteLine("int " + i); }
    static void Main()
    {
        short s = -5;
        ushort u = 65535;
        sbyte sb = -128;
        Console.WriteLine($"{s} {u} {sb}");
        s = (short)40000; Console.WriteLine(s);
        u++; Console.WriteLine(u);
        sb--; Console.WriteLine(sb);
        s += 30000; Console.WriteLine(s);
        byte b = 200; short t = b; ushort v = b; Console.WriteLine(t + v);
        char ch = 'Z'; ushort cu = ch; Console.WriteLine(cu);
        int i = s * 2; Console.WriteLine(i);
        Console.WriteLine((sbyte)200);
        Console.WriteLine((ushort)-1);
        Console.WriteLine((short)-1.7f);
        Console.WriteLine(short.MaxValue + " " + ushort.MaxValue + " " + sbyte.MinValue);
        Console.WriteLine(short.Parse("-300"));
        W(s); W(5); W((short)5);
        short[] arr = new short[3]; arr[0] = -2; arr[1] += 32767; arr[1]++;
        Console.WriteLine(arr[0] + " " + arr[1]);
        float f = s; Console.WriteLine(f);
    }
}
