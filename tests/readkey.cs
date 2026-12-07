class P { static void Main() {
  Console.CursorVisible = false;
  Console.WriteLine("Naciśnij klawisz:");
  ConsoleKeyInfo k = Console.ReadKey(true);
  Console.WriteLine(k.Key + " " + k.KeyChar + " " + Console.CursorVisible);
  var k2 = Console.ReadKey();
  if (k2.Key == ConsoleKey.Enter) Console.WriteLine("Enter");
  var k3 = Console.ReadKey();
  Console.WriteLine(k3.Key == ConsoleKey.D7 ? "siedem" : "?");
}}
