// Queue<T> and Stack<T> (System.Collections.Generic), checked against .NET.
class Program
{
    static void Main()
    {
        var q = new Queue<int>();
        for (int i = 1; i <= 10; i++) q.Enqueue(i * i);
        Console.WriteLine(q.Count + " " + q.Peek() + " " + q.Dequeue() + " " + q.Dequeue());
        q.Enqueue(100);
        Console.WriteLine(string.Join(",", q) + " | " + q.Contains(49) + " " + q.Contains(4));
        Console.WriteLine(string.Join(",", q.ToArray()) + " sum=" + q.Sum());
        while (q.TryDequeue(out int x)) if (x > 60) Console.Write(x + " ");
        Console.WriteLine("empty=" + (q.Count == 0) + " " + q.TryPeek(out int y) + " " + y);
        try { q.Dequeue(); } catch (InvalidOperationException e) { Console.WriteLine(e.Message); }

        var names = new Queue<string>(new[] { "Ala", "Ola", "Ela" });
        names.Enqueue("Iza");
        foreach (var n in names) Console.Write(n + " ");
        Console.WriteLine(names.Dequeue());

        var s = new Stack<string>();
        s.Push("a"); s.Push("b"); s.Push("c");
        Console.WriteLine(s.Count + " " + s.Peek() + " " + string.Join("", s) + " " + string.Join("", s.ToArray()));
        Console.WriteLine(s.Pop() + s.Pop() + " left " + s.Count + " " + s.Contains("a"));
        s.Clear();
        Console.WriteLine(s.TryPop(out string t) + " " + (t == null));
        try { s.Peek(); } catch (InvalidOperationException e) { Console.WriteLine(e.Message); }

        // a bracket checker - the classic use of a stack
        foreach (var text in new[] { "(a[b]{c})", "(]", "((" })
        {
            var st = new Stack<char>(); bool ok = true;
            foreach (char ch in text)
            {
                if ("([{".IndexOf(ch) >= 0) st.Push(ch);
                else if (")]}".IndexOf(ch) >= 0)
                {
                    if (st.Count == 0 || "([{".IndexOf(st.Pop()) != ")]}".IndexOf(ch)) { ok = false; break; }
                }
            }
            Console.WriteLine(text + " " + (ok && st.Count == 0));
        }
        // BFS on a small grid with Queue<(int, int)>
        string[] map = { "S.#", ".##", "..E" };
        var dist = new Dictionary<(int, int), int>();
        var bq = new Queue<(int, int)>();
        bq.Enqueue((0, 0)); dist[(0, 0)] = 0;
        while (bq.Count > 0)
        {
            var (r, c) = bq.Dequeue();
            foreach (var (dr, dc) in new[] { (1, 0), (-1, 0), (0, 1), (0, -1) })
            {
                int nr = r + dr, nc = c + dc;
                if (nr < 0 || nc < 0 || nr > 2 || nc > 2 || map[nr][nc] == '#' || dist.ContainsKey((nr, nc))) continue;
                dist[(nr, nc)] = dist[(r, c)] + 1;
                bq.Enqueue((nr, nc));
            }
        }
        Console.WriteLine("E at distance " + dist[(2, 2)]);
        var big = new Stack<int>(Enumerable.Range(1, 5));
        Console.WriteLine(string.Join(" ", big) + " " + new Queue<int>(big).Peek());
    }
}
