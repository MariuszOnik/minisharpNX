// Module Iso: walking (modules/iso/navi.c) – the boxes with FT-like names, a character of 3 x 3 cells: a barrier with a
// gap just wide enough, a platform reached only by a ladder, a block nobody can climb (another region).
using Iso;

class Game
{
    static IsoWorld w = new IsoWorld(16, 0.5f, 45, 16);

    static void Show(string what, Vector3 a, Vector3 b)
    {
        List<Vector3> p = w.FindPath(a, b);
        string s = what + ": " + p.Count + " pts";
        float maxY = -1, maxZ = -1;
        foreach (Vector3 v in p)
        {
            s += " (" + Mathf.Round(v.x) + "," + Mathf.Round(v.y) + "," + Mathf.Round(v.z) + ")";
            if (v.y > maxY) maxY = v.y;
            if (v.z > maxZ) maxZ = v.z;
        }
        Console.WriteLine(s);
        if (p.Count > 0) Console.WriteLine("  max y " + Mathf.Round(maxY) + ", max z " + Mathf.Round(maxZ));
    }

    static void Main()
    {
        w.NaviAdd(0, 0, 0, 20, 16, 1, "T_Floor_Ground_F_1_NE");                     // the ground: top at 1
        w.NaviAdd(6, 0, 1, 1, 13, 4, "T_Object_Crates_O1_1_NE");                    // a barrier, the gap is y 13..15
        w.NaviAdd(10, 6, 1, 4, 4, 8, "T_Roof_Hut_A_1_NE");                          // a platform: top at 9
        for (int z = 1; z < 9; z++)                                                // its ladder (in front, -Y side)
            w.NaviAdd(11, 5, z, 2, 1, 1, "Generic tiles/Ladders/Generic_Object_Metal_Ladder Small Average_O1_1_NW");
        w.NaviAdd(15, 12, 1, 3, 3, 12, "T_Roof_Tower_A_1_NE");                      // a tower: top at 13, no way up
        w.NaviAdd(2, 9, 1, 1, 1, 1, "Invisible Tile");                              // left out
        Console.WriteLine("regions: " + w.NaviBuild(3));

        Show("around", new Vector3(0, 0, 1), new Vector3(10, 0, 1));
        Show("ladder", new Vector3(8, 0, 1), new Vector3(11, 7, 9));
        Show("tower", new Vector3(0, 0, 1), new Vector3(15, 12, 13));
        Console.WriteLine("region ground " + w.NaviRegion(new Vector3(0, 0, 1)) + ", platform " + w.NaviRegion(new Vector3(11, 7, 9)) +
                          ", tower " + w.NaviRegion(new Vector3(15, 12, 13)));

        // a bigger character does not fit through the gap any more
        Console.WriteLine("regions for 4: " + w.NaviBuild(4));
        Show("around 4", new Vector3(0, 0, 1), new Vector3(10, 0, 1));

        w.NaviClear();
        Console.WriteLine("after clear: " + w.NaviBuild(3) + " " + w.FindPath(new Vector3(0, 0, 1), new Vector3(10, 0, 1)).Count);
    }
}
