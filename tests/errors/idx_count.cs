class G { public int this[int i] => i; }
class P { static void Main() {
 var g = new G();
 int x = g[0, 1];
} }
