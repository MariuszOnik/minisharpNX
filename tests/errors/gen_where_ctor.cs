class B { public B(int x) { } } class P { static T Nowy<T>() where T : new() => new T(); static void Main() { Nowy<B>(); } }
