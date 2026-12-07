// File and Directory: paths are relative to the program's folder; the test cleans up after itself
using System.IO;

class Program
{
    static void Main()
    {
        string bin = "files_tmp.bin";
        byte[] data = { 0, 1, 2, 254, 255 };
        File.WriteAllBytes(bin, data);
        Console.WriteLine(File.Exists(bin));
        byte[] back = File.ReadAllBytes(bin);
        Console.WriteLine($"{back.Length}: {back[0]} {back[3]} {back[4]}");

        string txt = "files_tmp.txt";
        File.WriteAllText(txt, "zażółć\nline 2\r\nline 3\n");
        Console.Write(File.ReadAllText(txt).Length);
        Console.WriteLine();
        string[] lines = File.ReadAllLines(txt);
        Console.WriteLine(lines.Length + " [" + lines[0] + "] [" + lines[1] + "] [" + lines[2] + "]");
        File.AppendAllText(txt, "more");
        Console.WriteLine(File.ReadAllLines(txt)[3]);
        File.WriteAllLines(txt, new string[] { "a", "b" });
        Console.WriteLine(File.ReadAllText(txt).Replace("\n", "|"));
        Console.WriteLine(File.ReadAllBytes(txt).Length);

        File.Delete(bin);
        File.Delete(txt);
        File.Delete(txt);               // not there: nothing happens
        Console.WriteLine(File.Exists(bin) + " " + File.Exists(txt));

        try { File.ReadAllBytes("no_such_file.bin"); }
        catch (FileNotFoundException e) { Console.WriteLine(e.Message); }
        try { File.ReadAllText("no_such_dir/x.txt"); }
        catch (DirectoryNotFoundException e) { Console.WriteLine(e.Message); }
        try { File.WriteAllText("no_such_dir/x.txt", "x"); }
        catch (IOException e) { Console.WriteLine((e is DirectoryNotFoundException) + " " + e.Message); }
        try { File.ReadAllBytes(null); }
        catch (ArgumentNullException e) { Console.WriteLine(e.Message); }
        Console.WriteLine(File.Exists(null));

        Directory.CreateDirectory("files_tmp_dir/sub");
        File.WriteAllText("files_tmp_dir/sub/save.txt", "42");
        Console.WriteLine(int.Parse(File.ReadAllText("files_tmp_dir/sub/save.txt")) + 1);
        Console.WriteLine(Directory.Exists("files_tmp_dir/sub"));
        try { Directory.Delete("files_tmp_dir"); }
        catch (IOException e) { Console.WriteLine(e.Message); }
        File.Delete("files_tmp_dir/sub/save.txt");
        Directory.Delete("files_tmp_dir/sub");
        Directory.Delete("files_tmp_dir");
        Console.WriteLine(Directory.Exists("files_tmp_dir"));
    }
}
