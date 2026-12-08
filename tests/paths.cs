// Path (text only) and Directory listing / Copy / Move; the test cleans up after itself
using System.IO;
using System.Linq;

class Program
{
    static void Show(string s) => Console.WriteLine(s == null ? "null" : "[" + s + "]");

    static void Main()
    {
        Show(Path.Combine("saves", "slot1.dat"));
        Show(Path.Combine("saves/", "slot1.dat"));
        Show(Path.Combine("a", "b", "c.txt"));
        Show(Path.Combine("a", "", "b", "c"));
        Show(Path.Combine("a", "/root/x"));
        Show(Path.Combine(new string[] { "x", "y", "z" }));
        Show(Path.Join("a", "/b"));
        Show(Path.Join("a", null, "c"));
        try { Path.Combine("a", null); }
        catch (ArgumentNullException e) { Console.WriteLine(e.Message); }

        Show(Path.GetFileName("dane/mapy/las.map"));
        Show(Path.GetFileName("dane\\las.map"));
        Show(Path.GetFileName("dane/"));
        Show(Path.GetFileNameWithoutExtension("dane/las.tar.gz"));
        Show(Path.GetExtension("dane/las.tar.gz"));
        Show(Path.GetExtension("dane.d/plik"));
        Show(Path.GetExtension("plik."));
        Show(Path.GetExtension(null));
        Show(Path.GetDirectoryName("dane/mapy/las.map"));
        Show(Path.GetDirectoryName("las.map"));
        Show(Path.GetDirectoryName("/las.map"));
        Show(Path.GetDirectoryName("/"));
        Show(Path.GetDirectoryName("sdmc:/minisharpnx/x.cs"));
        Show(Path.GetDirectoryName("a//b"));
        Show(Path.ChangeExtension("las.map", ".bak"));
        Show(Path.ChangeExtension("las.map", "png"));
        Show(Path.ChangeExtension("las.map", null));
        Show(Path.ChangeExtension("las", ""));
        Console.WriteLine(Path.HasExtension("a.txt") + " " + Path.HasExtension("a.") + " " + Path.HasExtension("a"));
        Console.WriteLine(Path.IsPathRooted("/x") + " " + Path.IsPathRooted("sdmc:/x") + " " + Path.IsPathRooted("x/y"));
        Console.WriteLine(Path.DirectorySeparatorChar + " " + Path.AltDirectorySeparatorChar);

        string root = "paths_tmp";
        Directory.CreateDirectory(Path.Combine(root, "mapy", "stare"));
        Directory.CreateDirectory(Path.Combine(root, "obrazki"));
        File.WriteAllText(Path.Combine(root, "b.txt"), "b");
        File.WriteAllText(Path.Combine(root, "a.TXT"), "a");
        File.WriteAllText(Path.Combine(root, "c.dat"), "c");
        File.WriteAllText(Path.Combine(root, "mapy", "las.map"), "las");
        File.WriteAllText(Path.Combine(root, "mapy", "stare", "gory.map"), "gory");

        Console.WriteLine(string.Join(" ", Directory.GetFiles(root)));
        Console.WriteLine(string.Join(" ", Directory.GetFiles(root, "*.txt")));
        Console.WriteLine(string.Join(" ", Directory.GetFiles(root + "/", "?.dat")));
        Console.WriteLine(string.Join(" ", Directory.GetDirectories(root)));
        Console.WriteLine(string.Join(" ", Directory.GetFiles(root, "*.map", SearchOption.AllDirectories)));
        Console.WriteLine(string.Join(" ", Directory.GetDirectories(root, "*", SearchOption.AllDirectories)));
        Console.WriteLine(Directory.EnumerateFiles(root, "*.*").Count());
        foreach (string f in Directory.GetFiles(root, "*.map", SearchOption.AllDirectories))
            Console.WriteLine(Path.GetFileNameWithoutExtension(f) + ": " + File.ReadAllText(f));

        File.Copy(Path.Combine(root, "b.txt"), Path.Combine(root, "b2.txt"));
        Console.WriteLine(File.ReadAllText(Path.Combine(root, "b2.txt")));
        try { File.Copy(Path.Combine(root, "c.dat"), Path.Combine(root, "b2.txt")); }
        catch (IOException e) { Console.WriteLine(e.Message); }
        File.Copy(Path.Combine(root, "c.dat"), Path.Combine(root, "b2.txt"), true);
        Console.WriteLine(File.ReadAllText(Path.Combine(root, "b2.txt")));
        File.Move(Path.Combine(root, "b2.txt"), Path.Combine(root, "obrazki", "c2.dat"));
        Console.WriteLine(File.Exists(Path.Combine(root, "b2.txt")) + " " + File.ReadAllText("paths_tmp/obrazki/c2.dat"));
        try { File.Copy("paths_tmp/nie_ma.txt", "paths_tmp/x.txt"); }
        catch (FileNotFoundException e) { Console.WriteLine(e.Message); }
        Directory.Move("paths_tmp/obrazki", "paths_tmp/grafika");
        Console.WriteLine(string.Join(" ", Directory.GetDirectories(root)));
        try { Directory.GetFiles("paths_nie_ma"); }
        catch (DirectoryNotFoundException e) { Console.WriteLine(e.Message); }

        Directory.Delete(root, true);
        Console.WriteLine(Directory.Exists(root));
    }
}
