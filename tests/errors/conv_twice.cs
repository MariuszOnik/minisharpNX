struct V { public int x; public static implicit operator int(V a) => a.x; public static explicit operator int(V a) => a.x; }
class Program { static void Main() { } }
