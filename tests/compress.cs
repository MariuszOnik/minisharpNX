// GZipStream, ZLibStream, DeflateStream: data made by Python's zlib/gzip, round trips, levels, errors
using System.IO;
using System.IO.Compression;
using System.Text;

class Program
{
    static byte[] Pack(byte[] data, int fmt, CompressionLevel level)
    {
        var ms = new MemoryStream();
        Stream z;
        if (fmt == 0) z = new DeflateStream(ms, level, true);
        else if (fmt == 1) z = new ZLibStream(ms, level, true);
        else z = new GZipStream(ms, level, true);
        using (z) z.Write(data, 0, data.Length);
        return ms.ToArray();
    }

    static byte[] Unpack(byte[] packed, int fmt)
    {
        var src = new MemoryStream(packed);
        Stream z;
        if (fmt == 0) z = new DeflateStream(src, CompressionMode.Decompress);
        else if (fmt == 1) z = new ZLibStream(src, CompressionMode.Decompress);
        else z = new GZipStream(src, CompressionMode.Decompress);
        var dst = new MemoryStream();
        using (z) z.CopyTo(dst);
        return dst.ToArray();
    }

    static bool Same(byte[] a, byte[] b)
    {
        if (a.Length != b.Length) return false;
        for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false;
        return true;
    }

    static void Main()
    {
        // zlib made by Python (level 9: header 78 DA)
        byte[] zl = { 120, 218, 115, 204, 73, 84, 200, 77, 84, 200, 206, 47, 73, 212, 83, 112, 28, 8, 14, 0, 134, 131, 40, 251 };
        using (var z = new ZLibStream(new MemoryStream(zl), CompressionMode.Decompress))
        using (var r = new StreamReader(z))
        {
            string s = r.ReadToEnd();
            Console.WriteLine(s.Length + " [" + s.Substring(0, 13) + "]");
        }

        // gzip with a file name in the header, Polish letters
        byte[] gz = { 31, 139, 8, 8, 0, 0, 0, 0, 2, 255, 97, 46, 116, 120, 116, 0, 139, 74, 60, 186, 231, 240, 230, 163, 77, 71,
                      218, 21, 210, 143, 204, 60, 58, 59, 231, 72, 171, 66, 86, 226, 209, 93, 71, 91, 184, 0, 18, 56, 10, 5, 27, 0, 0, 0 };
        Console.Write(Encoding.UTF8.GetString(Unpack(gz, 2)));

        // raw deflate, read with BinaryReader
        byte[] raw = { 99, 96, 100, 98, 102, 97, 101, 99, 231, 224, 228, 226, 230, 225, 229, 227, 23, 16, 20, 18, 102, 32, 82, 12, 0 };
        using (var br = new BinaryReader(new DeflateStream(new MemoryStream(raw), CompressionMode.Decompress)))
        {
            Console.WriteLine(br.ReadByte() + " " + br.ReadInt32() + " " + br.ReadBytes(100).Length);
        }

        // round trips: all formats and levels, empty, repetitive and incompressible data
        byte[] text = Encoding.UTF8.GetBytes("To be, or not to be, that is the question. ");
        var big = new MemoryStream();
        for (int i = 0; i < 300; i++) big.Write(text, 0, text.Length);
        byte[] rep = big.ToArray();
        byte[] noise = new byte[5000];
        int seed = 12345;
        for (int i = 0; i < noise.Length; i++) { seed = seed * 1103515245 + 12345; noise[i] = (byte)(seed >> 16); }
        byte[][] inputs = { new byte[0], new byte[] { 42 }, rep, noise };
        CompressionLevel[] levels = { CompressionLevel.Optimal, CompressionLevel.Fastest, CompressionLevel.NoCompression, CompressionLevel.SmallestSize };
        int ok = 0, all = 0;
        foreach (var data in inputs)
            for (int fmt = 0; fmt < 3; fmt++)
                foreach (var lv in levels)
                {
                    all++;
                    if (Same(Unpack(Pack(data, fmt, lv), fmt), data)) ok++;
                }
        Console.WriteLine("round trips " + ok + "/" + all);

        byte[] small = Pack(rep, 2, CompressionLevel.Optimal);
        Console.WriteLine(rep.Length + " -> smaller than 400: " + (small.Length < 400));
        Console.WriteLine("gzip header " + small[0] + " " + small[1] + " " + small[2]);
        byte[] zs = Pack(rep, 1, CompressionLevel.Optimal);
        Console.WriteLine("zlib header " + zs[0] + " " + zs[1]);
        Console.WriteLine("stored " + Pack(rep, 0, CompressionLevel.NoCompression).Length);

        // GZipStream into a file and back with leaveOpen = false
        using (var f = File.Create("compress_test.gz"))
        using (var g = new GZipStream(f, CompressionMode.Compress))
        using (var w = new StreamWriter(g))
            w.WriteLine("w pliku");
        using (var g = new GZipStream(File.OpenRead("compress_test.gz"), CompressionMode.Decompress))
        using (var r = new StreamReader(g))
            Console.WriteLine(r.ReadLine());
        File.Delete("compress_test.gz");

        // what the stream can do
        var d = new GZipStream(new MemoryStream(gz), CompressionMode.Decompress);
        Console.WriteLine(d.CanRead + " " + d.CanWrite + " " + d.CanSeek + " " + (d.BaseStream is MemoryStream));
        try { int n = d.Length; } catch (NotSupportedException e) { Console.WriteLine("Length: " + e.Message); }
        try { d.Write(new byte[1], 0, 1); } catch (NotSupportedException e) { Console.WriteLine("Write: " + e.Message); }
        d.Dispose();
        Console.WriteLine(d.CanRead);
        try { d.ReadByte(); } catch (ObjectDisposedException e) { Console.WriteLine("ReadByte: " + e.Message); }

        // leaveOpen: the base stream stays usable
        var baseMs = new MemoryStream();
        using (var c = new ZLibStream(baseMs, CompressionMode.Compress, true)) c.WriteByte(7);
        Console.WriteLine("leaveOpen " + baseMs.Length + " " + baseMs.CanRead);
        var baseMs2 = new MemoryStream();
        using (var c = new ZLibStream(baseMs2, CompressionMode.Compress)) c.WriteByte(7);
        Console.WriteLine("closed " + baseMs2.CanRead);

        // bad data
        try { Unpack(zl, 2); } catch (InvalidDataException e) { Console.WriteLine("gzip: " + e.Message); }
        try { Unpack(new byte[] { 1, 2, 3, 4 }, 1); } catch (InvalidDataException e) { Console.WriteLine("zlib: " + e.Message); }
        try { Unpack(new byte[] { 255, 255, 255 }, 0); } catch (IOException e) { Console.WriteLine("not IOException"); }
        catch (SystemException e) { Console.WriteLine(e is InvalidDataException); }
        try { new GZipStream(null, CompressionMode.Decompress); } catch (ArgumentNullException e) { Console.WriteLine(e.Message); }
    }
}
