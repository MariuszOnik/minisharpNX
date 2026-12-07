class B { }
class D : B { public static implicit operator B(D d) => null; }
class Program { static void Main() { } }
