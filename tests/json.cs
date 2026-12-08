using System;
using System.Collections.Generic;
using System.Text.Json;
using System.Text.Json.Serialization;

enum Kind { Sword, Shield = 5 }

class Base { public int A { get; set; } = 1; public int B => 2; public int field = 3; }
class Derived : Base { public string C { get; set; } = "c"; public virtual int V => 5; }
class Der2 : Derived { public override int V => 6; public int D { get; private set; } = 7; protected int E { get; set; } = 8; }

struct Pt { public int X { get; set; } public int Y { get; set; } public int f; }

class Item
{
    public string Name { get; set; }
    public Kind Kind { get; set; }
    public float W { get; set; }
    public double D { get; set; }
    public char Ch { get; set; }
    public long L { get; set; }
    public byte By { get; set; }
    public List<int> Nums { get; set; }
    public int[] Arr { get; set; }
    public Dictionary<string, int> Map { get; set; }
    public Dictionary<int, string> IMap { get; set; }
    public Dictionary<Kind, int> EMap { get; set; }
    public Item Child { get; set; }
    public object Obj { get; set; }
    public byte[] Bytes { get; set; }
    public List<List<int>> Nested { get; set; }
    public (int, string) Tup { get; set; }
    public Pt P { get; set; }
}

class Attrs
{
    [JsonPropertyName("nazwa")] public string Name { get; set; } = "x";
    [JsonIgnore] public int Secret { get; set; } = 9;
    [JsonInclude] public int pole = 4;
    public string Null { get; set; }
}


// a saved game: the usual case
class Enemy { public string Name { get; set; } public int Hp { get; set; } public float X { get; set; } public float Y { get; set; } }
class GameState
{
    public int Level { get; set; }
    public double Time { get; set; }
    public List<Enemy> Enemies { get; set; } = new List<Enemy>();
    public Dictionary<string, int> Inventory { get; set; } = new Dictionary<string, int>();
    public int[] Unlocked { get; set; }
    public Kind Weapon { get; set; }
    public long Seed { get; set; }
}
class Box<T> { public T Value { get; set; } public List<T> More { get; set; } }
interface IShape { string Name { get; } }
class Circle : IShape { public string Name => "circle"; public float R { get; set; } = 2.5f; }
class Scene { public IShape Shape { get; set; } public object Any { get; set; } }
abstract class Animal { public string Name { get; set; } }
class Fields { public int a; public readonly int b = 2; public string s = "x"; int hidden = 3; public int Get() => hidden; }
class NoCtor { public int V { get; set; } public NoCtor(int v) { V = v; } }
class Settings { public int MaxPlayers { get; set; } = 4; public string PlayerName { get; set; } = "Ola"; public bool SoundOn { get; set; } public double Volume { get; set; } }

class Program
{
    static void Main()
    {
        Console.WriteLine(JsonSerializer.Serialize(new Der2()));
        Base b = new Der2();
        Console.WriteLine(JsonSerializer.Serialize(b));
        Console.WriteLine(JsonSerializer.Serialize((object)b));
        Console.WriteLine(JsonSerializer.Serialize(new Pt { X = 1, Y = 2 }));
        var it = new Item {
            Name = "Miecz \"ą\" <b> & 'x' + ` \\ \n\t\u0001 é 😀 /", Kind = Kind.Shield, W = 0.1f, D = 0.1, Ch = 'z', L = 1L << 40, By = 200,
            Nums = new List<int> { 1, 2 }, Arr = new int[0], Map = new Dictionary<string, int> { { "a", 1 }, { "b", 2 } },
            IMap = new Dictionary<int, string> { { 3, "t" } }, EMap = new Dictionary<Kind, int> { { Kind.Sword, 1 } },
            Child = new Item { Name = "c" }, Obj = 5, Bytes = new byte[] { 1, 2, 3, 250 }, Nested = new List<List<int>> { new List<int> { 1 }, new List<int>() },
            Tup = (1, "a"), P = new Pt { X = 3 }
        };
        Console.WriteLine(JsonSerializer.Serialize(it));
        Console.WriteLine(JsonSerializer.Serialize(it, new JsonSerializerOptions { WriteIndented = true }));
        Console.WriteLine(JsonSerializer.Serialize(new Attrs()));
        Console.WriteLine(JsonSerializer.Serialize(new Attrs(), new JsonSerializerOptions { PropertyNamingPolicy = JsonNamingPolicy.CamelCase, DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull }));
        Console.WriteLine(JsonSerializer.Serialize(new Pt(), new JsonSerializerOptions { IncludeFields = true }));
        var o = new JsonSerializerOptions(); o.Converters.Add(new JsonStringEnumConverter());
        Console.WriteLine(JsonSerializer.Serialize(new Item { Kind = Kind.Sword }, o));
        Console.WriteLine(JsonSerializer.Serialize(new List<Kind> { Kind.Sword, (Kind)7 }, o));
        double[] ds = { 1.0, 1.5, 1e20, 1e-7, 123456789.123, -0.0, 3.14159265358979 };
        Console.WriteLine(JsonSerializer.Serialize(ds));
        float[] fs = { 1.0f, 0.3f, 1e20f, 3.14159f, 16777217f };
        Console.WriteLine(JsonSerializer.Serialize(fs));
        Console.WriteLine(JsonSerializer.Serialize("tekst"));
        Console.WriteLine(JsonSerializer.Serialize(42));
        Console.WriteLine(JsonSerializer.Serialize<object>(null));
        Console.WriteLine(JsonSerializer.Serialize(new int[,] { { 1 } }.Length));
        Console.WriteLine(JsonSerializer.Serialize(new Dictionary<string, List<int>>(), new JsonSerializerOptions { WriteIndented = true }));
        Console.WriteLine(JsonSerializer.Serialize(new List<int> { 1 }, new JsonSerializerOptions { WriteIndented = true }));
        Console.WriteLine(JsonSerializer.Serialize(new Dictionary<string, Kind> { { "Ab", Kind.Sword } }, new JsonSerializerOptions { PropertyNamingPolicy = JsonNamingPolicy.CamelCase }));
        Console.WriteLine(JsonSerializer.Serialize(new Dictionary<string, int> { { "Ab", 1 } }, new JsonSerializerOptions { DictionaryKeyPolicy = JsonNamingPolicy.CamelCase }));

        Item d = JsonSerializer.Deserialize<Item>("{\"Name\":\"a\\u0105\\n\",\"Kind\":5,\"W\":1.25,\"Nums\":[1,2,3],\"Map\":{\"x\":1},\"Child\":{\"Name\":\"k\"},\"Unknown\":[1,{\"a\":null}],\"Bytes\":\"AQID\",\"Nested\":[[1,2],[]],\"Arr\":[4,5],\"P\":{\"X\":7},\"IMap\":{\"5\":\"p\"},\"EMap\":{\"Shield\":3}}");
        Console.WriteLine(d.Name + " " + d.Kind + " " + d.W + " " + d.Nums.Count + " " + d.Map["x"] + " " + d.Child.Name + " " + d.Bytes.Length + " " + d.Nested[0][1] + " " + d.Arr[1] + " " + d.P.X + " " + d.IMap[5] + " " + d.EMap[Kind.Shield]);
        var ci = JsonSerializer.Deserialize<Item>("{\"name\":\"a\"}", new JsonSerializerOptions { PropertyNameCaseInsensitive = true });
        Console.WriteLine(ci.Name);
        var cs = JsonSerializer.Deserialize<Item>("{\"name\":\"a\"}");
        Console.WriteLine(cs.Name == null);
        Console.WriteLine(JsonSerializer.Deserialize<List<double>>(" [1, 2.5e3, -0.5] ")[1]);
        Console.WriteLine(JsonSerializer.Deserialize<int>("7"));
        Console.WriteLine(JsonSerializer.Deserialize<string>("null") == null);
        Console.WriteLine(JsonSerializer.Deserialize<Der2>("{\"D\":99,\"A\":5,\"V\":3}").D);
        Console.WriteLine(JsonSerializer.Deserialize<Kind>("\"Shield\"", o));
        string[] bad = { "", "{", "[1,]", "{\"Name\":1}", "{\"W\":\"x\"}", "[1] x", "{'a':1}", "{\"Kind\":\"Sword\"}", "{\"By\":300}", "nul" };
        foreach (string s in bad)
        {
            try { JsonSerializer.Deserialize<Item>(s); Console.WriteLine("ok " + s); }
            catch (JsonException e) { Console.WriteLine("JsonException: " + e.Message); }
            catch (NotSupportedException e) { Console.WriteLine("NotSupportedException: " + e.Message); } catch (ArgumentException e) { Console.WriteLine("ArgumentException: " + e.Message); }
        }
        var cyc = new Item(); cyc.Child = cyc;
        try { JsonSerializer.Serialize(cyc); } catch (JsonException e) { Console.WriteLine("cycle: " + e.Message.StartsWith("A possible object cycle was detected.")); }
        try { JsonSerializer.Serialize(double.NaN); } catch (NotSupportedException e) { Console.WriteLine("NotSupportedException: " + e.Message); } catch (ArgumentException e) { Console.WriteLine("ArgumentException: " + e.Message); }

        // saving and loading a game
        var gs = new GameState { Level = 3, Time = 125.75, Unlocked = new[] { 1, 2, 5 }, Weapon = Kind.Shield, Seed = 1234567890123L };
        gs.Enemies.Add(new Enemy { Name = "Ork", Hp = 12, X = 1.5f, Y = -2f });
        gs.Enemies.Add(new Enemy { Name = "Nietoperz", Hp = 3, X = 0.1f, Y = 7.25f });
        gs.Inventory["miecz"] = 1; gs.Inventory["złoto"] = 250;
        string save = JsonSerializer.Serialize(gs, new JsonSerializerOptions { WriteIndented = true });
        Console.WriteLine(save);
        GameState loaded = JsonSerializer.Deserialize<GameState>(save);
        Console.WriteLine(loaded.Level + " " + loaded.Time + " " + loaded.Enemies.Count + " " + loaded.Enemies[1].Name + " " + loaded.Enemies[1].X + " " + loaded.Inventory["złoto"] + " " + loaded.Unlocked[2] + " " + loaded.Weapon + " " + loaded.Seed);
        Console.WriteLine(JsonSerializer.Serialize(loaded) == JsonSerializer.Serialize(gs));
        // generic class, interface-typed property (its own properties only), object property
        Console.WriteLine(JsonSerializer.Serialize(new Box<int> { Value = 5, More = new List<int> { 6 } }));
        Console.WriteLine(JsonSerializer.Serialize(new Box<Enemy> { Value = new Enemy { Name = "x" } }));
        Console.WriteLine(JsonSerializer.Serialize(new Scene { Shape = new Circle(), Any = new Circle() }));
        Box<string> bs = JsonSerializer.Deserialize<Box<string>>("{\"Value\":\"v\",\"More\":[\"a\",null]}");
        Console.WriteLine(bs.Value + " " + bs.More.Count + " " + (bs.More[1] == null));
        // fields
        Console.WriteLine(JsonSerializer.Serialize(new Fields()));
        var fo = new JsonSerializerOptions { IncludeFields = true };
        Console.WriteLine(JsonSerializer.Serialize(new Fields { a = 1 }, fo));
        Fields fr = JsonSerializer.Deserialize<Fields>("{\"a\":7,\"b\":9,\"s\":\"y\",\"hidden\":8}", fo);
        Console.WriteLine(fr.a + " " + fr.b + " " + fr.s + " " + fr.Get());
        // naming policies
        var camel = new JsonSerializerOptions { PropertyNamingPolicy = JsonNamingPolicy.CamelCase };
        string cj = JsonSerializer.Serialize(new Settings(), camel);
        Console.WriteLine(cj);
        Console.WriteLine(JsonSerializer.Deserialize<Settings>("{\"maxPlayers\":8}", camel).MaxPlayers);
        Console.WriteLine(JsonSerializer.Deserialize<Settings>("{\"maxPlayers\":8}").MaxPlayers);
        Console.WriteLine(JsonSerializer.Serialize(new Settings(), new JsonSerializerOptions { PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower }));
        Console.WriteLine(JsonSerializer.Serialize(new Settings(), new JsonSerializerOptions { PropertyNamingPolicy = JsonNamingPolicy.KebabCaseUpper }));
        Console.WriteLine(JsonSerializer.Serialize(new Settings(), new JsonSerializerOptions { DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingDefault }));
        // a settings file written by hand: comments and a comma at the end
        string cfg = "{\n  // gracze\n  \"MaxPlayers\": 2, /* imię */ \"PlayerName\": \"Ala\",\n  \"Volume\": 0.75,\n}";
        try { JsonSerializer.Deserialize<Settings>(cfg); } catch (JsonException e) { Console.WriteLine("JsonException: " + e.Message); }
        var lenient = new JsonSerializerOptions { ReadCommentHandling = JsonCommentHandling.Skip, AllowTrailingCommas = true };
        Settings st = JsonSerializer.Deserialize<Settings>(cfg, lenient);
        Console.WriteLine(st.MaxPlayers + " " + st.PlayerName + " " + st.Volume);
        // structs, enums as text, nested collections, numbers
        Pt pt = JsonSerializer.Deserialize<Pt>("{\"X\":-4,\"Y\":9}");
        Console.WriteLine(pt.X + " " + pt.Y);
        List<Kind> kinds = JsonSerializer.Deserialize<List<Kind>>("[\"sword\",\"Shield\",5]", o);
        Console.WriteLine(kinds[0] + " " + kinds[1] + " " + kinds[2]);
        var dl = JsonSerializer.Deserialize<Dictionary<string, List<int>>>("{\"a\":[1,2],\"b\":[]}");
        Console.WriteLine(dl["a"][1] + " " + dl["b"].Count);
        Console.WriteLine(JsonSerializer.Deserialize<double>("0.1") + " " + JsonSerializer.Deserialize<long>("-9223372036854775808") + " " + JsonSerializer.Deserialize<float>("3.4e38"));
        Console.WriteLine(JsonSerializer.Serialize(JsonSerializer.Deserialize<double[]>("[1e300, 5e-324, 0.1]")));
        Console.WriteLine(JsonSerializer.Deserialize<string>("\"\\u0041\\t\\\"\\/\""));
        Console.WriteLine(JsonSerializer.Deserialize<char>("\"ż\""));
        Console.WriteLine(JsonSerializer.Deserialize<bool>(" true "));
        string[] bad2 = { "{\"Hp\":1.5}", "{\"Hp\":01}", "{\"Hp\":1,}", "{\"Hp\" 1}", "{\"Hp\":1 \"X\":2}", "{\"Name\":\"a\nb\"}", "{\"Name\":\"\\q\"}", "[", "{\"Hp\":-}", "{\"Hp\":tru}" };
        foreach (string s in bad2)
        {
            try { JsonSerializer.Deserialize<Enemy>(s); Console.WriteLine("ok " + s); }
            catch (JsonException e) { Console.WriteLine("JsonException: " + e.Message); }
        }
        try { JsonSerializer.Deserialize<Animal>("{}"); } catch (NotSupportedException) { Console.WriteLine("NotSupportedException: abstract"); }
        try { JsonSerializer.Deserialize<int[,]>("[[1]]"); } catch (NotSupportedException) { Console.WriteLine("NotSupportedException: int[,]"); }
        try { JsonSerializer.Serialize(new int[2, 2]); } catch (NotSupportedException) { Console.WriteLine("NotSupportedException: int[,]"); }
    }
}
