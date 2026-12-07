class Stos<T>
{
    T[] items = new T[4];
    public int Count;
    public void Push(T x) { items[Count++] = x; }
    public T Pop() { return items[--Count]; }
}

class P
{
    static void Main()
    {
        Stos<int> s = new Stos<int>();
        s./*?*/
        var t = new Stos<string>();
        t.Pu/*?*/
    }
}
