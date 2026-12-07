using System; class K { } class P { static T Max<T>(T a, T b) where T : IComparable<T> => a.CompareTo(b) > 0 ? a : b; static void Main() { Max(new K(), new K()); } }
