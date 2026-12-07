// Png.Encode / Png.Save: signature, IHDR, chunks, the pixel data unpacked with ZLibStream and unfiltered, errors
using System.IO;
using System.IO.Compression;
using System.Text;

class Program
{
    static int BE(byte[] d, int i) => d[i] << 24 | d[i + 1] << 16 | d[i + 2] << 8 | d[i + 3];

    static int Paeth(int a, int b, int c)
    {
        int p = a + b - c, pa = Math.Abs(p - a), pb = Math.Abs(p - b), pc = Math.Abs(p - c);
        return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
    }

    static void Main()
    {
        int w = 7, h = 5;
        byte[] px = new byte[w * h * 4];
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                int i = (y * w + x) * 4;
                px[i] = (byte)(x * 30); px[i + 1] = (byte)(y * 50); px[i + 2] = (byte)(x * y * 7); px[i + 3] = (byte)(x == 0 ? 0 : 255 - y * 20);
            }
        byte[] png = Png.Encode(px, w, h);
        Console.WriteLine(png[0] + " " + Encoding.ASCII.GetString(png, 1, 3) + " " + png[4] + " " + png[5] + " " + png[6] + " " + png[7]);

        // chunks: length, type, data, CRC
        var idat = new MemoryStream();
        int at = 8;
        string types = "";
        while (at < png.Length)
        {
            int n = BE(png, at);
            string type = Encoding.ASCII.GetString(png, at + 4, 4);
            types += type + " ";
            if (type == "IHDR")
                Console.WriteLine("IHDR " + BE(png, at + 8) + "x" + BE(png, at + 12) + " bits " + png[at + 16] + " color " + png[at + 17]);
            if (type == "IDAT") idat.Write(png, at + 8, n);
            at += 12 + n;
        }
        Console.WriteLine(types);

        // unpack and undo the filters: must give the same pixels
        var raw = new MemoryStream();
        using (var z = new ZLibStream(new MemoryStream(idat.ToArray()), CompressionMode.Decompress)) z.CopyTo(raw);
        byte[] f = raw.ToArray();
        Console.WriteLine("raw " + f.Length + " = " + (w * 4 + 1) * h);
        byte[] back = new byte[w * h * 4];
        int stride = w * 4;
        for (int y = 0; y < h; y++)
        {
            int filter = f[y * (stride + 1)];
            for (int x = 0; x < stride; x++)
            {
                int l = x >= 4 ? back[y * stride + x - 4] : 0;
                int u = y > 0 ? back[(y - 1) * stride + x] : 0;
                int ul = x >= 4 && y > 0 ? back[(y - 1) * stride + x - 4] : 0;
                int pred = filter == 0 ? 0 : filter == 1 ? l : filter == 2 ? u : filter == 3 ? (l + u) / 2 : Paeth(l, u, ul);
                back[y * stride + x] = (byte)(f[y * (stride + 1) + 1 + x] + pred);
            }
        }
        bool same = true;
        for (int i = 0; i < px.Length; i++) if (px[i] != back[i]) same = false;
        Console.WriteLine("pixels back: " + same);

        // Save = Encode to a file
        Png.Save("png_test.png", px, w, h);
        byte[] file = File.ReadAllBytes("png_test.png");
        Console.WriteLine("file " + (file.Length == png.Length));
        File.Delete("png_test.png");

        try { Png.Encode(null, 1, 1); } catch (ArgumentNullException e) { Console.WriteLine(e.Message); }
        try { Png.Encode(new byte[4], 0, 1); } catch (ArgumentOutOfRangeException e) { Console.WriteLine(e.Message); }
        try { Png.Encode(new byte[10], 2, 2); } catch (ArgumentException e) { Console.WriteLine(e.Message); }
    }
}
