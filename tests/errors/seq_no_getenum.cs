using System.Collections.Generic; class Z : IEnumerable<int> { } class P { static void Main() { foreach (int x in new Z()) { } } }
