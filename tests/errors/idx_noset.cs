class G { public int this[int i] => i; }
class P { static void Main() {
 var g = new G();
 g[0] = 5;
} }
