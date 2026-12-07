// MemoryStream, FileStream, BinaryReader / BinaryWriter, StreamReader / StreamWriter, Encoding, Array.Copy, using
using System.IO;
using System.Text;

class Program
{
    static void Main()
    {
        // BinaryWriter -> MemoryStream -> BinaryReader
        var ms = new MemoryStream();
        using (var w = new BinaryWriter(ms))
        {
            w.Write((byte)7);
            w.Write((short)-2);
            w.Write((ushort)65000);
            w.Write(123456789);
            w.Write(-1);
            w.Write(1.5f);
            w.Write(true);
            w.Write('ż');
            w.Write("Zażółć");
            w.Write(new byte[] { 1, 2, 3 });
            Console.WriteLine("written " + ms.Length);
            byte[] all = ms.ToArray();
            Console.WriteLine(all[0] + " " + all[1] + " " + all[2] + " " + all.Length);

            ms.Position = 0;
            var r = new BinaryReader(ms);
            Console.WriteLine(r.ReadByte());
            Console.WriteLine(r.ReadInt16());
            Console.WriteLine(r.ReadUInt16());
            Console.WriteLine(r.ReadInt32());
            Console.WriteLine(r.ReadInt32());
            Console.WriteLine(r.ReadSingle());
            Console.WriteLine(r.ReadBoolean());
            Console.WriteLine(r.ReadChar());
            Console.WriteLine(r.ReadString());
            byte[] tail = r.ReadBytes(10);
            Console.WriteLine(tail.Length + " " + tail[2]);
            try { r.ReadInt32(); }
            catch (EndOfStreamException e) { Console.WriteLine(e.Message); }
        }
        try { Console.WriteLine(ms.Length); }
        catch (ObjectDisposedException e) { Console.WriteLine(e.Message); }

        // a header like the ones in game files: a signature, then numbers
        byte[] file = new byte[16];
        byte[] sig = Encoding.ASCII.GetBytes("<spr>\0");
        Array.Copy(sig, file, sig.Length);
        file[6] = 3; file[8] = 0x10; file[9] = 0x27;
        var br = new BinaryReader(new MemoryStream(file));
        string s = Encoding.ASCII.GetString(br.ReadBytes(5));
        Console.WriteLine(s + " " + br.ReadByte() + " " + br.ReadInt16() + " " + br.ReadInt32());
        br.BaseStream.Seek(-4, SeekOrigin.End);
        Console.WriteLine(br.BaseStream.Position + " " + br.ReadInt32());
        br.BaseStream.Seek(2, SeekOrigin.Begin);
        br.BaseStream.Seek(1, SeekOrigin.Current);
        Console.WriteLine((char)br.PeekChar() + " " + (char)br.ReadByte());

        // a MemoryStream over an array is not expandable
        var fixedMs = new MemoryStream(new byte[2]);
        fixedMs.WriteByte(1); fixedMs.WriteByte(2);
        try { fixedMs.WriteByte(3); }
        catch (NotSupportedException e) { Console.WriteLine(e.Message); }

        // FileStream and File.Open...
        string path = "streams_tmp.bin";
        using (FileStream fs = File.Create(path))
        {
            var bw = new BinaryWriter(fs);
            for (int i = 0; i < 5; i++) bw.Write(i * 1000);
            Console.WriteLine(fs.Name + " " + fs.Length);
        }
        Console.WriteLine(File.ReadAllBytes(path).Length);
        using (var fs = File.OpenRead(path))
        {
            var rd = new BinaryReader(fs);
            int sum = 0;
            while (fs.Position < fs.Length) sum += rd.ReadInt32();
            Console.WriteLine(sum);
            try { fs.WriteByte(1); }
            catch (NotSupportedException e) { Console.WriteLine(e.Message); }
        }
        using (var fs = new FileStream(path, FileMode.Append))
        {
            fs.WriteByte(255);
        }
        byte[] back = File.ReadAllBytes(path);
        Console.WriteLine(back.Length + " " + back[20]);
        try { new FileStream(path, FileMode.CreateNew); }
        catch (IOException e) { Console.WriteLine(e.Message); }
        File.Delete(path);
        try { File.OpenRead(path); }
        catch (FileNotFoundException e) { Console.WriteLine(e.Message); }

        // text
        string txt = "streams_tmp.txt";
        using (var sw = new StreamWriter(txt))
        {
            sw.WriteLine("pierwsza");
            sw.Write(42);
            sw.WriteLine();
            sw.Write("ostatnia");
        }
        using (var sr = new StreamReader(txt))
        {
            string line;
            while ((line = sr.ReadLine()) != null) Console.WriteLine("[" + line + "]");
            Console.WriteLine(sr.EndOfStream);
        }
        using (StreamWriter sw = File.AppendText(txt)) sw.Write("!");
        Console.WriteLine(File.OpenText(txt).ReadToEnd().Length);
        File.Delete(txt);

        // Encoding and Array.Copy
        byte[] utf = Encoding.UTF8.GetBytes("łódź");
        Console.WriteLine(utf.Length + " " + Encoding.UTF8.GetString(utf) + " " + Encoding.ASCII.GetString(utf).Length);
        int[] a = { 1, 2, 3, 4, 5 };
        int[] b = new int[5];
        Array.Copy(a, 1, b, 0, 3);
        Console.WriteLine(b[0] + " " + b[2] + " " + b[3]);
        try { Array.Copy(a, b, 6); }
        catch (ArgumentException e) { Console.WriteLine(e.Message); }

        // CopyTo
        var src = new MemoryStream(new byte[] { 9, 8, 7 });
        var dst = new MemoryStream();
        src.CopyTo(dst);
        Console.WriteLine(dst.Length + " " + dst.ToArray()[2]);
    }
}
