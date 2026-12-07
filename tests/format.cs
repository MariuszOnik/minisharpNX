using System.Text;
class P { static void Main() {
  double x = 3.14159; int n = 255; long big = 1234567890123;
  Console.WriteLine($"[{x:F2}] [{n:X2}] [{n:x4}] [{n,6}] [{n,-6}] [{x,8:F3}] [{big:N0}] [{0.256:P1}] [{7:D3}] [{-7:D3}]");
  Console.WriteLine(x.ToString("F1") + " " + n.ToString("X") + " " + 1234.5.ToString("N2") + " " + 0.5.ToString("0.00") + " " + 1234567.ToString("#,##0"));
  Console.WriteLine(string.Format("{0} ma {1} lat, {2:F1} kg {{ok}}", "Ala", 7, 25.55));
  Console.WriteLine(string.Format("{0,-5}|{1,5}|", "ab", "cd") + 12345.678.ToString("E2") + " " + (-0.001).ToString("F2") + " " + 3.ToString("00.0"));
  var sb = new StringBuilder();
  sb.Append("a").Append(1).Append(2.5).Append('c').AppendLine();
  sb.Append('-', 3);
  Console.WriteLine(sb.ToString() + " " + sb.Length);
  string name = "Ola"; Console.WriteLine($"{name,5}|{name,-5}|{(n > 3 ? "duzo" : "malo")}");
}}
