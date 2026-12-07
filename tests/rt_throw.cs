// an exception nobody catches: the error names its class and message, at the line of the 'throw'
class BossDefeated : Exception { public BossDefeated(string m) : base(m) { } }
class P { static void Main() {
    Console.WriteLine("before");
    throw new BossDefeated("the dragon fell");
} }
