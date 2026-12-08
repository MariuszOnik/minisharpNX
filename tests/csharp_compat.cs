// What real C# libraries use: a struct implementing interfaces, IList<T> / IReadOnlyList<T>, a member named like
// its type ("Color Color"), attributes that change nothing here, HashSet<T>
using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Diagnostics;

[assembly: InternalsVisibleTo("Tests")]

interface IShape { float Area(); }

[Serializable]
[DebuggerDisplay("{Meters}")]
public struct Meters : IComparable<Meters>, IEquatable<Meters>, IShape
{
    public static Meters Zero => new Meters(0);
    public const float PerFoot = 0.3048f;
    public Meters(float v) { Value = v; }
    public float Value { get; }
    public float Area() => Value * Value;
    public int CompareTo(Meters other) => Value.CompareTo(other.Value);
    public bool Equals(Meters other) => Value == other.Value;
    public override bool Equals(object obj) => obj is Meters m && Equals(m);
    public override int GetHashCode() => Value.GetHashCode();
    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    public static Meters FromFeet(float f) => new Meters(f * PerFoot);
    public override string ToString() => $"{Value:F2}m";
}

class Road
{
    private readonly List<Meters> parts = new List<Meters>();
    public Road(Meters first) { Meters = first; parts.Add(first); }
    public Meters Meters { get; set; }                        // a property named like its type
    public IList<Meters> Parts => parts;
    public IReadOnlyList<Meters> ReadOnlyParts => parts;
    [Obsolete("use Add")]
    public void Extend(float feet) => Add(feet);
    public void Add(float feet)
    {
        Meters = new Meters(Meters.Value + Meters.FromFeet(feet).Value);   // Meters.FromFeet: the type's static method
        if (Meters.CompareTo(Meters.Zero) > 0) parts.Add(Meters);          // Meters.Zero: the type's static property
        Console.WriteLine($"{Meters} ({Meters.PerFoot})");                 // Meters.PerFoot: the type's constant
    }
}

class Program
{
    static T Smallest<T>(IEnumerable<T> xs) where T : IComparable<T>
    {
        T best = default;
        bool first = true;
        foreach (T x in xs) if (first || x.CompareTo(best) < 0) { best = x; first = false; }
        return best;
    }

    static void Main()
    {
        var a = new Meters(3);
        var b = new Meters(1.5f);
        IComparable<Meters> cmp = a;                          // boxing: a copy
        IShape shape = b;
        Console.WriteLine(cmp.CompareTo(b) + " " + shape.Area() + " " + a.Equals(new Meters(3)));
        var list = new List<Meters> { a, b, new Meters(2) };
        Console.WriteLine(Smallest(list) + " " + list.Max() + " " + string.Join(",", list.OrderBy(m => m)));
        IShape[] shapes = { a, b };
        Console.WriteLine(shapes.Sum(s => s.Area()));

        var road = new Road(new Meters(10));
        road.Add(10);
        road.Extend(-10);
        Console.WriteLine(road.Parts.Count + " " + road.ReadOnlyParts[1] + " " + road.Parts.Contains(new Meters(10)));

        var set = new HashSet<string> { "las", "góry" };
        Console.WriteLine(set.Add("las") + " " + set.Add("morze") + " " + set.Count + " " + set.Contains("góry"));
        set.Remove("las");
        Console.WriteLine(string.Join(",", set));
        var nums = new HashSet<int>(new[] { 1, 2, 3, 4 });
        nums.IntersectWith(new[] { 2, 4, 6 });
        Console.WriteLine(string.Join(",", nums) + " " + nums.IsSubsetOf(new[] { 1, 2, 4 }) + " " + nums.Overlaps(new List<int> { 9, 4 }));
        nums.UnionWith(new[] { 7, 2 });
        nums.ExceptWith(new[] { 4 });
        Console.WriteLine(string.Join(",", nums) + " " + nums.RemoveWhere(n => n > 5) + " " + nums.SetEquals(new[] { 2 }));
        var seen = new HashSet<Meters>();
        foreach (var m in new[] { a, b, new Meters(3) }) if (!seen.Add(m)) Console.WriteLine("już było: " + m);
        Console.WriteLine(seen.Count + " " + seen.Where(m => m.Value > 2).Count());

        // .NET type names and CompareTo of small types (the difference, as in .NET)
        String s2 = "x"; Int32 i32 = 5; System.Double d = 1.5; Boolean ok = true;
        Console.WriteLine(s2 + i32 + d + ok + " " + ((byte)200).CompareTo((byte)100) + " " + 'c'.CompareTo('a') + " " + ((short)-5).CompareTo((short)5) + " " + 7.CompareTo(2));
        // escapes: \u, \x, \U, a surrogate pair, in a char too; float and double written as in .NET
        Console.WriteLine("A\x42\x0043 żółw \U0001F600 😀 " + 'ą' + '\x41' + " " + (1f / 3) + " " + 1e15 + " " + 1e17 + " " + 123456789f);
    }
}
