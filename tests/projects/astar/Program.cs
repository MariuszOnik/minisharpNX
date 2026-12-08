// Sprawdzian: biblioteka A* roy-t/AStar (MIT, https://github.com/roy-t/AStar, commit 3d57efa) bez zmian w kodzie.
using System;
using Roy_T.AStar.Graphs;
using Roy_T.AStar.Grids;
using Roy_T.AStar.Paths;
using Roy_T.AStar.Primitives;

class Program
{
    static void Main()
    {
        var pathFinder = new PathFinder();

        // 1. graf: A -> B -> C
        var nodeA = new Node(new Position(0, 0));
        var nodeB = new Node(new Position(10, 0));
        var nodeC = new Node(new Position(20, 0));
        nodeA.Connect(nodeB, Velocity.FromMetersPerSecond(1));
        nodeB.Connect(nodeC, Velocity.FromMetersPerSecond(1));
        var path = pathFinder.FindPath(nodeA, nodeC, Velocity.FromMetersPerSecond(1));
        Console.WriteLine($"graf: {path.Type}, krawędzie {path.Edges.Count}, {path.Distance}, {path.Duration}");

        // 2. start = cel
        var single = pathFinder.FindPath(nodeA, nodeA, Velocity.FromMetersPerSecond(1));
        Console.WriteLine($"start=cel: {single.Type} {single.Edges.Count} {single.Distance == Distance.FromMeters(0)}");

        // 3. siatka 10x6 ze ścianą, ruch w 4 kierunkach
        var grid = Grid.CreateGridWithLateralConnections(new GridSize(10, 6),
            new Size(Distance.FromMeters(1), Distance.FromMeters(1)), Velocity.FromMetersPerSecond(2));
        for (int y = 0; y < 5; y++) grid.DisconnectNode(new GridPosition(4, y));
        var gpath = pathFinder.FindPath(new GridPosition(0, 0), new GridPosition(9, 0), grid);
        Console.WriteLine($"siatka: {gpath.Type}, krawędzie {gpath.Edges.Count}, {gpath.Distance}, {gpath.Duration}");
        Draw(grid, gpath);

        // 4. ukosy i test z ich zgłoszenia nr 50 (21x21)
        var big = Grid.CreateGridWithLateralAndDiagonalConnections(new GridSize(21, 21),
            new Size(Distance.FromMeters(1), Distance.FromMeters(1)), Velocity.FromMetersPerSecond(1.0f));
        for (int x = 7; x <= 14; x++) big.DisconnectNode(new GridPosition(x, 3));
        for (int y = 4; y <= 12; y++) big.DisconnectNode(new GridPosition(14, y));
        var pa = pathFinder.FindPath(new GridPosition(0, 20), new GridPosition(16, 2), big);
        var pb = pathFinder.FindPath(new GridPosition(16, 2), new GridPosition(0, 20), big);
        Console.WriteLine($"issue50: {pa.Edges.Count < 32} {pb.Edges.Count < 32} ({pa.Edges.Count}, {pb.Edges.Count}) {pa.Distance}");

        // 5. cel odcięty: ścieżka niepełna do najbliższego punktu
        var closed = Grid.CreateGridWithLateralConnections(new GridSize(5, 5),
            new Size(Distance.FromMeters(1), Distance.FromMeters(1)), Velocity.FromMetersPerSecond(1));
        for (int y = 0; y < 5; y++) closed.DisconnectNode(new GridPosition(2, y));
        var part = pathFinder.FindPath(new GridPosition(0, 2), new GridPosition(4, 2), closed);
        Console.WriteLine($"odcięty: {part.Type}, krawędzie {part.Edges.Count}");
        if (part.Edges.Count > 0) Console.WriteLine("koniec przy " + part.Edges[part.Edges.Count - 1].End.Position);
    }

    static void Draw(Grid grid, Path path)
    {
        var onPath = new System.Collections.Generic.HashSet<Position>();
        foreach (var e in path.Edges) { onPath.Add(e.Start.Position); onPath.Add(e.End.Position); }
        for (int y = 0; y < grid.Rows; y++)
        {
            string line = "";
            for (int x = 0; x < grid.Columns; x++)
            {
                var n = grid.GetNode(new GridPosition(x, y));
                if (onPath.Contains(n.Position)) line += "*";
                else if (n.Outgoing.Count == 0) line += "#";
                else line += ".";
            }
            Console.WriteLine(line);
        }
    }
}
