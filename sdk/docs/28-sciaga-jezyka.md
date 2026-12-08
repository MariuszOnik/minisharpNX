# Ściąga: co z C# umie MiniSharp

MiniSharp to podzbiór C#: **program poprawny w C# działa i u nas** – tak samo jak w .NET, z tym samym wynikiem.
Tutaj jest lista tego, co już działa, każda rzecz w jednej linii z przykładem, i lista tego, czego jeszcze nie ma.
Szczegóły i ćwiczenia są w rozdziałach podanych w nawiasach.

## Typy i zmienne

```text
int  long  float  double  bool  char  string  byte  sbyte  short  ushort   (rozdział 2, 22)
String  Int32  Int64  Single  Double  Boolean  Char  Byte   nazwy z .NET (to samo co string, int...)
var x = 5;              typ zgadnięty z wartości
const int Max = 10;     stała
object o = 5;           cokolwiek; z powrotem: (int)o, o is int n        (rozdział 27)
int[] t = { 1, 2 };   int[,] plansza = new int[8, 8];                   (rozdział 7)
(int, string) para = (1, "a");   var (n, s) = para;                     krotki (rozdział 26)
enum Kolor { Red, Green }   [Flags] enum Opcje { A = 1, B = 2 }         (rozdział 14)
struct Punkt { ... }        wartość: przypisanie robi kopię               (rozdział 14)
```

## Napisy i liczby

```text
$"Wynik: {pkt}"   $"{x:F2}"   $"{nazwa,10}"   string.Format("{0:F1}", x)  (rozdział 8)
s.Length  s.Substring(1, 2)  s.IndexOf("a")  s.Replace("a", "b")  s.Split(',')
s.ToUpper()  s.Trim()  s.Contains("x")  s.StartsWith("a")  string.Join(", ", lista)
int.Parse("5")  float.Parse("1.5")  x.ToString("F2")  255.ToString("X2")
new StringBuilder().Append("a").Append(1).ToString()    (using System.Text;)
Math.Sqrt  Math.Abs  Math.Clamp  Mathf.Sin  Mathf.Lerp   Random
"ą"  "A"  "😀"  'ó'   znak zapisany kodem (Unicode)
```

Liczby wypisują się zawsze z kropką (`2.5`), także na polskim Windows – jak w .NET z kulturą niezmienną.
Tak samo jak w .NET: najkrótszy zapis, który wczytuje się z powrotem jako ta sama liczba (`1f / 3` →
`0.33333334`, `0.1 + 0.2` → `0.30000000000000004`), wykładnik dopiero od `1E+17` (`float`: od `1E+09`).

Napisy (`Sort()`, `OrderBy`, `CompareTo`, `string.Compare`) porządkuje się jak w .NET według
`CultureInfo.CurrentCulture` – na start to język systemu (Windows, a na Switchu język konsoli; Switch nie ma
polskiego, więc tam domyślnie `ła` < `lis` jak po angielsku). Polska kolejność (`a` < `az` < `ą`):

```text
using System.Globalization;
CultureInfo.CurrentCulture = new CultureInfo("pl-PL");   // albo CultureInfo.InvariantCulture
```

## Instrukcje

```text
if / else   switch (case, default, case int n when n > 5:)   while  do  for  foreach
break  continue  return   x ?? y   x?.Pole   a ? b : c
x switch { > 10 => "dużo", Boss b => b.Imie, _ => "?" }      wzorce (rozdział 25)
if (o is Gracz g && g.Zycie > 0)   is not null   and / or / not
try { } catch (FileNotFoundException e) when (...) { } finally { }   throw   (rozdział 21)
using (var f = File.OpenRead("a.bin")) { }   using var r = ...;
```

## Klasy, struktury, interfejsy

```text
class Gracz : Postac, IRuchomy { ... }      dziedziczenie i interfejsy   (rozdział 10, 11)
public / private / protected / internal   static   abstract   virtual / override   sealed
public int Zycie { get; private set; } = 100;   public int X => x * 2;   właściwości
public int this[int i] { get ... set ... }                                indekser
Gracz(string imie) : base(imie) { }   this.Pole   base.Metoda()
new Gracz { Imie = "Ala", Zycie = 3 }       inicjalizator obiektu
new HashSet<int> { 1, 2 }                   inicjalizator kolekcji: każda klasa z metodą Add
struct Metry : IComparable<Metry>           struktura z interfejsami; w zmiennej interfejsu – kopia
public static Wektor operator +(Wektor a, Wektor b)        własne operatory   (rozdział 14)
public static implicit operator float(Metry m)            konwersje implicit / explicit
public override string ToString()   Equals(object)   GetHashCode()   (rozdział 27)
public event Action Trafiony;   Trafiony += () => ...;   Trafiony?.Invoke();
Distance Distance { get; }  i  Distance.Zero      składowa nazwana jak jej typ („Color Color”)
namespace Gra.Mapy { }   using Gra.Mapy;   using M = Gra.Mapy;            (rozdział 15)
```

## Metody

```text
void Ruch(int dx, int dy = 0)               parametry domyślne
Ruch(dy: 1, dx: 2)   Okno("Gra", wys: 720)    argumenty po nazwie (kolejność obliczania jak napisano)
void Zamien(ref int a, ref int b)   bool Sprobuj(string s, out int n)   out var n
int Suma(params int[] liczby)   static int Kwadrat(int x) => x * x;
static T Max<T>(T a, T b) where T : IComparable<T>        generyki (rozdział 23)
class Stos<T> { ... }   where T : class / struct / new() / IFoo   default(T)
Func<int, bool> f = x => x > 0;   Action a = () => { ... };   Predicate<T>  Comparison<T>   (rozdział 13)
static int Dlugosc(this string s)          metody rozszerzające
IEnumerable<int> Liczby() { yield return 1; }     iteratory i korutyny
nameof(x)
```

## Kolekcje i LINQ

```text
List<T>: Add Insert Remove RemoveAt Contains IndexOf Sort() Sort((a, b) => ...) Find FindAll ForEach
Dictionary<K, V>: d[k]  Add  ContainsKey  TryGetValue  Remove  Keys  Values  foreach (var p in d)
HashSet<T>: Add  Contains  Remove  UnionWith  IntersectWith  ExceptWith  IsSubsetOf  Overlaps
Queue<T>: Enqueue  Dequeue  Peek  TryDequeue  Count     Stack<T>: Push  Pop  Peek  TryPop  (foreach od góry)
IList<T>  ICollection<T>  IReadOnlyList<T>  IReadOnlyCollection<T>   (działają jak List<T>)
using System.Linq;  Where Select SelectMany OrderBy OrderByDescending First FirstOrDefault Any All
                    Count Sum Min Max MinBy MaxBy Distinct Contains ToList ToArray   (rozdział 24)
```

`Sort()` bez argumentów sortuje liczby, napisy, enumy i własne typy z metodą `CompareTo` (`IComparable<T>`).

## Pliki i foldery

```text
File.ReadAllText / WriteAllText / ReadAllLines / ReadAllBytes / Exists / Delete / Copy / Move
Directory.CreateDirectory / Exists / GetFiles("dir", "*.png") / GetDirectories / Delete(dir, true)
Path.Combine  GetFileName  GetExtension  GetDirectoryName  ChangeExtension
FileStream  BinaryReader / BinaryWriter  StreamReader / StreamWriter  MemoryStream  GZipStream
Png.Save("obraz.png", pikseleRgba, szer, wys)                               (rozdział 22)
```

## JSON (zapis stanu gry, rozdział 29)

```text
using System.Text.Json;   using System.Text.Json.Serialization;
string json = JsonSerializer.Serialize(stan);                    // {"Poziom":3,"Wrogowie":[...]}
string ladny = JsonSerializer.Serialize(stan, new JsonSerializerOptions { WriteIndented = true });
StanGry s = JsonSerializer.Deserialize<StanGry>(json);           // błąd w tekście: JsonException
[JsonIgnore]  [JsonInclude]  [JsonPropertyName("nazwa")]          przed właściwością albo polem
opcje: PropertyNamingPolicy = JsonNamingPolicy.CamelCase, IncludeFields, PropertyNameCaseInsensitive,
       DefaultIgnoreCondition, AllowTrailingCommas, ReadCommentHandling = JsonCommentHandling.Skip,
       Converters.Add(new JsonStringEnumConverter())   (enumy jako nazwy zamiast liczb)
```

Jak w .NET: zapisują się **publiczne** właściwości (pola tylko z `IncludeFields` albo `[JsonInclude]`), także te
bez `set`; odczyt ustawia tylko te z publicznym `set`. Listy, tablice, słowniki, struktury, enumy (jako liczby),
`byte[]` (jako base64) i klasy generyczne działają; wynik jest identyczny z .NET co do znaku (polskie litery jako
`ą`, jak domyślnie w .NET). Klasa do odczytu potrzebuje konstruktora bez parametrów.

## Atrybuty

Działają: `[Flags]` przed enumem, `[JsonIgnore]`, `[JsonInclude]`, `[JsonPropertyName]`, a w grach `[Order(n)]`, `[In]`, `[Out]`. Atrybuty, które w MiniSharpie niczego
nie zmieniają, są czytane i pomijane, więc kod z bibliotek C# się kompiluje: `[Serializable]`, `[Obsolete]`,
`[MethodImpl]`, `[DebuggerDisplay]`, `[assembly: InternalsVisibleTo(...)]` i podobne. Atrybut, który zmieniłby
działanie programu (np. `[Conditional("DEBUG")]`), daje błąd – lepiej błąd niż cicho inny wynik.

## Czego jeszcze nie ma

```text
Console.WriteLine(value: 5)   (argumenty po nazwie do funkcji wbudowanych i delegatów)
int? (typy z ?)          PriorityQueue  SortedSet  LinkedList
DateTime  TimeSpan       GetType()  typeof  refleksja z programu
async / await  Task      wątki  lock
from x in ... select     (składnia zapytań LINQ)   ThenBy  GroupBy  Join  Zip
record   dynamic   unsafe  Span  stackalloc   goto   checked
tablica jako IList<T>    System.Text.StringBuilder pisany pełną nazwą (działa z using System.Text;)
public new int X         (modyfikator new: ukrycie składowej klasy bazowej)
JSON: odczyt przez konstruktor z parametrami, HashSet jako tablica, Deserialize<object> (w .NET JsonElement)
```

## Czym MiniSharp różni się od C#

```text
System, kolekcje i LINQ działają bez "using"   (C# wymaga using System; ... – albo ImplicitUsings)
składowa bez słowa public/private jest publiczna  (w C# prywatna)
float x = 0.5; działa                            (C# chce 0.5f)
nowa linia to zawsze "\n", liczby zawsze z kropką  (.NET na Windows: "\r\n", kropka/przecinek wg systemu)
Path pisze "/"                                   (.NET na Windows "\")
"using System.IO;" itp. przechodzi zawsze          (brakująca klasa = błąd z nazwą przestrzeni)
sortowanie: tylko polski ma własne reguły        (hiszpańskie ñ, szwedzkie å, czeskie č jak w kulturze niezmiennej)
komunikaty błędów VM są dokładniejsze, bez stosu wywołań w e.ToString()
```

Program poprawny w C# działa tak samo; różnice dotyczą tylko tego, co MiniSharp przepuszcza łagodniej, i ustawień
systemu.

Gdy program z C# się nie kompiluje, komunikat zwykle mówi, czego brakuje – i to jest dobry kandydat do dopisania
w kolejnej wersji MiniSharpa.
