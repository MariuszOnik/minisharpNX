class P { static int F<T>(T a, int n) => n == 0 ? 0 : F(new T[] { a }, n - 1); static void Main() { F(1, 3); } }
