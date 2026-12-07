struct V { public int x; public static explicit operator int(V a) => a.x; }
class Program { static void Main() { V v = new V(); int n = v; } }
