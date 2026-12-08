using System.Globalization;
class P { static void Main() {
  CultureInfo.CurrentCulture = new CultureInfo("pl-PL");
  var l = new List<string> { "żaba", "Zebra", "ćma", "cebula", "łódź", "lis", "Łukasz", "ala", "Ala", "ąkla", "bęben", "10", "2", "a b", "ab", "źrebię", "óśmy", "osa", "Ńx", "nos" };
  l.Sort();
  Console.WriteLine(string.Join(" ", l));
  Console.WriteLine("ą".CompareTo("b") + " " + string.Compare("Ala", "ala") + " " + "Ćma".CompareTo("cma"));
}}
