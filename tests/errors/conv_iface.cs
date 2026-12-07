interface I { }
struct V { public int x; public static implicit operator I(V a) => null; }
class Program { static void Main() { } }
