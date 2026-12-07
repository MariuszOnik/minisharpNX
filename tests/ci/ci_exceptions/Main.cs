class GameError : Exception
{
    public int level;
    public GameError(string m) : base(m) { }
}
class P
{
    static void Main()
    {
        try { }
        catch (FormatException e) { e./*?*/ }
        catch (GameError g) { g./*?*/ }
        ArgumentException a = new ArgumentException("x", "y");
        a.Par/*?*/
    }
}
