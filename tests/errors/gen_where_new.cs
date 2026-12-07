abstract class A { }
class F<T> where T : new() { }
class P { static void Main() {
 F<A> f = null; } }
