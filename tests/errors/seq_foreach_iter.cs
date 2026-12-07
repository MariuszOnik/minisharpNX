using System.Collections.Generic; class P { static IEnumerable<int> F() { yield return 1; } static void Main() { foreach (int x in F().GetEnumerator()) { } } }
