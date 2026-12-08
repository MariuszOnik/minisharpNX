using System.Globalization;

// Kolejność napisów zależy od CultureInfo.CurrentCulture, jak w .NET: niezmienna / angielska / niemiecka
// sortują ł razem z l (ła < lis), polska ma ą ć ę ł ń ó ś ź ż jako osobne litery; æ = ae, ß = ss.
class P
{
    static void Main()
    {
        string[] src = { "żaba", "Zebra", "ćma", "cebula", "łódź", "lis", "Łukasz", "ala", "Ala", "ąkla", "bęben", "10", "2",
                         "a b", "ab", "źrebię", "óśmy", "osa", "Ńx", "nos", "az", "ąb", "lz", "ła", "café", "cafe", "Cafe",
                         "résumé", "resume", "naïve", "über", "uber", "Ü", "a-b", "a_b", "a.b", "!x", "ß", "ss", "st",
                         "øre", "oz", "pz", "æ", "ae", "af" };
        Console.WriteLine("start: '" + CultureInfo.CurrentCulture.Name + "'");
        foreach (var c in new[] { "", "en-US", "pl-PL", "de-DE" })
        {
            CultureInfo.CurrentCulture = new CultureInfo(c);
            var l = new List<string>(src);
            l.Sort();
            Console.WriteLine("[" + CultureInfo.CurrentCulture.Name + "] " + string.Join(" ", l));
            Console.WriteLine("  " + "ą".CompareTo("b") + " " + string.Compare("Ala", "ala") + " " + "Ćma".CompareTo("cma") + " "
                              + "a".CompareTo("B") + " " + "é".CompareTo("f") + " " + "ąb".CompareTo("az"));
            Console.WriteLine("  " + string.Join(" ", src.OrderBy(s => s).Take(8)));
        }
        CultureInfo.CurrentCulture = CultureInfo.InvariantCulture;
        Console.WriteLine("koniec: '" + CultureInfo.CurrentCulture.Name + "'");
    }
}
