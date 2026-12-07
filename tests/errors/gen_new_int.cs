class Box<T> { public T Make() { return new T(); } } class P { static void Main() { Box<int> b = new Box<int>(); } }
