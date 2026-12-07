// byte: 0..255, arithmetic gives int, (byte) keeps the low 8 bits; byte[] is compact (one byte per element)
class Pixel
{
    public byte r, g, b;
    public Pixel(byte r, byte g, byte b) { this.r = r; this.g = g; this.b = b; }
    public int Gray() { return (r + g + b) / 3; }
}

struct Header
{
    public byte version;
    public byte[] data;
}

class Program
{
    static byte last;

    static byte Half(byte x) { return (byte)(x / 2); }
    static void Show(byte b) { Console.WriteLine("byte " + b); }
    static void Show(string s) { Console.WriteLine("string " + s); }

    static int Checksum(byte[] data)
    {
        int sum = 0;
        for (int i = 0; i < data.Length; i++) sum = (sum + data[i]) & 0xFFFF;
        return sum;
    }

    static void Main()
    {
        byte a = 200;
        byte b = (byte)300;
        int s = a + b;
        Console.WriteLine($"{a} {b} {s}");
        a += 100;                       // wraps: 300 -> 44
        Console.WriteLine(a);
        byte c = 255; c++;
        Console.WriteLine(c);
        c--;
        Console.WriteLine(c);
        Console.WriteLine(Half(201));
        Show(7);
        Show("7");
        Console.WriteLine((byte)-1);
        Console.WriteLine((byte)3.9f);
        Console.WriteLine((byte)'A');
        Console.WriteLine((char)(byte)66);
        Console.WriteLine(byte.MaxValue + byte.MinValue);
        byte m = byte.MaxValue;
        Console.WriteLine(m >> 4 | 1);
        float f = m;
        Console.WriteLine(f / 2);
        Console.WriteLine(last);
        last = 9;
        Console.WriteLine(last * 2);

        byte[] buf = new byte[4];
        buf[0] = 65;
        buf[1] = (byte)-1;
        buf[2] = a;
        Console.WriteLine($"{buf.Length} {buf[0]} {buf[1]} {buf[2]} {buf[3]}");
        buf[3] += 250;
        buf[3] += 10;
        Console.WriteLine(buf[3]);
        buf[0]++;
        Console.WriteLine((char)buf[0]);

        byte[] init = { 1, 2, 250 };
        int sum = 0;
        foreach (byte x in init) sum += x;
        Console.WriteLine(sum);
        Console.WriteLine(Checksum(new byte[] { 255, 255, 255 }));

        byte[] big = new byte[100000];
        for (int i = 0; i < big.Length; i++) big[i] = (byte)i;
        Console.WriteLine(Checksum(big));

        var list = new List<byte>();
        list.AddRange(init);
        list.Add(7);
        Console.WriteLine(list.Count + " " + list[2] + " " + list[3]);

        Pixel p = new Pixel(10, 20, 255);
        Console.WriteLine(p.Gray());
        Header h = new Header();
        h.version = 3;
        h.data = init;
        Console.WriteLine(h.version + h.data[2]);

        Console.WriteLine(byte.Parse("42") + 1);
        try { byte.Parse("300"); } catch (OverflowException e) { Console.WriteLine(e.Message); }
        try { byte.Parse("x"); } catch (FormatException e) { Console.WriteLine(e.Message); }
        try { buf[4] = 1; } catch (IndexOutOfRangeException e) { Console.WriteLine(e.Message); }

        switch (init[1])
        {
            case 2: Console.WriteLine("two"); break;
            default: Console.WriteLine("other"); break;
        }
    }
}
