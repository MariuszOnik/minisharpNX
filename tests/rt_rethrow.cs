// 'throw;' keeps the line where the exception was first thrown; a finally runs on the way out
class P {
    static void Load(int n) {
        if (n > 2) throw new ArgumentOutOfRangeException("n", "too many");
    }
    static void Main() {
        try { Load(5); }
        catch (ArgumentException e) { Console.WriteLine("logging: " + e.Message); throw; }
        finally { Console.WriteLine("finally"); }
    }
}
