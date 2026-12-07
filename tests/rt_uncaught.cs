// a runtime error that no catch takes (the catch is for another type) reads as before exceptions existed
class P { static void Main() {
    int[] t = new int[3];
    try {
        t[3] = 1;
    } catch (NullReferenceException) { Console.WriteLine("never"); }
} }
