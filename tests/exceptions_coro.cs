// a coroutine that threw an exception (caught around StartCoroutine) is over: the next frames do not resume it
using System;
using System.Collections;
class P
{
    static int frame;
    static IEnumerator Co() { Console.WriteLine("co step 1"); if (frame == 0) throw new Exception("co broke"); yield return null; Console.WriteLine("co step 2"); }
    static void Main()
    {
        try { StartCoroutine(Co()); } catch (Exception e) { Console.WriteLine("caught " + e.Message); }
    }
    static void Update()
    {
        frame++;
        if (frame > 3) App.Quit();
    }
}
