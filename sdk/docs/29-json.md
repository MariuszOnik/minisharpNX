# JSON: zapis i odczyt stanu gry

Gra często musi coś zapamiętać na później: poziom gracza, zawartość plecaka, ustawienia dźwięku, najlepsze wyniki.
Najprościej zamienić obiekt na tekst w formacie **JSON** i zapisać go do pliku, a przy następnym uruchomieniu
wczytać tekst i zrobić z niego z powrotem obiekt. W C# robi to klasa `JsonSerializer` – MiniSharp ma ją taką samą
jak .NET (`using System.Text.Json;`), więc wynik jest identyczny bajt w bajt.

## Obiekt na tekst i z powrotem

```cs
using System.Text.Json;

class Gracz
{
    public string Imie { get; set; }
    public int Poziom { get; set; }
    public float X { get; set; }
    public List<string> Plecak { get; set; } = new List<string>();
}

class Program
{
    static void Main()
    {
        var g = new Gracz { Imie = "Ola", Poziom = 3, X = 12.5f };
        g.Plecak.Add("miecz");
        g.Plecak.Add("klucz");

        string json = JsonSerializer.Serialize(g);
        Console.WriteLine(json);

        Gracz wczytany = JsonSerializer.Deserialize<Gracz>(json);
        Console.WriteLine(wczytany.Imie + " ma poziom " + wczytany.Poziom + " i " + wczytany.Plecak.Count + " rzeczy");
    }
}
```

```wynik
{"Imie":"Ola","Poziom":3,"X":12.5,"Plecak":["miecz","klucz"]}
Ola ma poziom 3 i 2 rzeczy
```

`JsonSerializer.Serialize(obiekt)` zamienia obiekt na tekst. Zapisywane są **publiczne właściwości** (`{ get; set; }`),
w kolejności, w jakiej stoją w klasie. Listy stają się tablicami `[...]`, obiekty nawiasami `{...}`.

`JsonSerializer.Deserialize<Gracz>(tekst)` robi odwrotnie: tworzy nowy obiekt `Gracz` i wpisuje do niego wartości
z tekstu. Klasa potrzebuje do tego konstruktora bez parametrów (tak jest, gdy nie napiszesz żadnego).

## Zapis do pliku

Tekst z `Serialize` zapisujesz zwykłym `File.WriteAllText`, a wczytujesz `File.ReadAllText` (zob. rozdział 22):

```text
File.WriteAllText("zapis.json", JsonSerializer.Serialize(stan));
...
if (File.Exists("zapis.json"))
    stan = JsonSerializer.Deserialize<StanGry>(File.ReadAllText("zapis.json"));
```

Plik ląduje obok programu (w projekcie – w jego folderze), na Switchu na karcie SD.

## Ładnie sformatowany zapis

Domyślnie wszystko jest w jednej linii. Opcja `WriteIndented` układa tekst w wiersze z wcięciami – wygodne, gdy
chcesz zajrzeć do pliku albo poprawić go ręcznie. Działają też listy obiektów i słowniki:

```cs
using System.Text.Json;

class Wrog
{
    public string Nazwa { get; set; }
    public int Hp { get; set; }
}

class StanGry
{
    public int Plansza { get; set; }
    public List<Wrog> Wrogowie { get; set; } = new List<Wrog>();
    public Dictionary<string, int> Zloto { get; set; } = new Dictionary<string, int>();
}

class Program
{
    static void Main()
    {
        var stan = new StanGry { Plansza = 2 };
        stan.Wrogowie.Add(new Wrog { Nazwa = "Szczur", Hp = 5 });
        stan.Zloto["Ola"] = 40;

        var opcje = new JsonSerializerOptions { WriteIndented = true };
        Console.WriteLine(JsonSerializer.Serialize(stan, opcje));
    }
}
```

```wynik
{
  "Plansza": 2,
  "Wrogowie": [
    {
      "Nazwa": "Szczur",
      "Hp": 5
    }
  ],
  "Zloto": {
    "Ola": 40
  }
}
```

## Atrybuty: co i pod jaką nazwą

Atrybuty z `System.Text.Json.Serialization` piszesz w nawiasach kwadratowych nad składową:

- `[JsonPropertyName("nazwa")]` – w pliku pod inną nazwą,
- `[JsonIgnore]` – nie zapisuj (hasła, rzeczy liczone na bieżąco),
- `[JsonInclude]` – zapisz także zwykłe pole (domyślnie zapisywane są tylko właściwości).

```cs
using System.Text.Json;
using System.Text.Json.Serialization;

class Ustawienia
{
    [JsonPropertyName("glosnosc")]
    public int Glosnosc { get; set; } = 80;

    [JsonIgnore]
    public string Haslo { get; set; } = "tajne";

    [JsonInclude]
    public bool pelnyEkran = true;

    public int Jasnosc { get; set; } = 50;
}

class Program
{
    static void Main()
    {
        Console.WriteLine(JsonSerializer.Serialize(new Ustawienia()));
    }
}
```

```wynik
{"glosnosc":80,"Jasnosc":50,"pelnyEkran":true}
```

Pola z `[JsonInclude]` trafiają na koniec, po właściwościach – tak samo robi .NET.

> **Dla zaawansowanych:** atrybut `[Serializable]` znany ze starszego C# przechodzi, ale nic nie zmienia – tak samo
jak w .NET, gdzie `JsonSerializer` go nie czyta (był potrzebny tylko dawnemu `BinaryFormatter`). O tym, co trafia do
pliku, decydują atrybuty `Json...` z tego rozdziału i opcje.

## Opcje: nazwy, enumy, puste wartości

Obiekt `JsonSerializerOptions` zmienia sposób zapisu. Te same opcje podaj przy odczycie:

- `PropertyNamingPolicy = JsonNamingPolicy.CamelCase` – nazwy z małej litery (`imie`), są też `SnakeCaseLower`
  (`moja_nazwa`) i `KebabCaseLower` (`moja-nazwa`),
- `DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull` – pomija puste (`null`) wartości,
- `Converters.Add(new JsonStringEnumConverter())` – enumy jako nazwy (`"Mag"`) zamiast liczb,
- `PropertyNameCaseInsensitive = true` – przy odczycie wielkość liter w nazwach nie ma znaczenia,
- `IncludeFields = true` – zapisuj wszystkie publiczne pola, nie tylko właściwości,
- `AllowTrailingCommas`, `ReadCommentHandling = JsonCommentHandling.Skip` – łagodniejszy odczyt plików pisanych ręcznie.

```cs
using System.Text.Json;
using System.Text.Json.Serialization;

enum Klasa { Wojownik, Mag, Lucznik }

class Postac
{
    public string Imie { get; set; }
    public Klasa Klasa { get; set; }
    public string Opis { get; set; }
}

class Program
{
    static void Main()
    {
        var opcje = new JsonSerializerOptions
        {
            PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
            DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull
        };
        opcje.Converters.Add(new JsonStringEnumConverter());

        var p = new Postac { Imie = "Ela", Klasa = Klasa.Mag };
        string json = JsonSerializer.Serialize(p, opcje);
        Console.WriteLine(json);

        Postac z = JsonSerializer.Deserialize<Postac>("{\"imie\":\"Iza\",\"klasa\":\"Lucznik\"}", opcje);
        Console.WriteLine(z.Imie + " " + z.Klasa);
    }
}
```

```wynik
{"imie":"Ela","klasa":"Mag"}
Iza Lucznik
```

## Zepsuty plik

Plik zapisu mógł zostać zmieniony ręcznie albo uszkodzony. Wtedy `Deserialize` rzuca `JsonException` z opisem, co
i gdzie jest nie tak – złap go, żeby gra mogła wystartować od nowa zamiast się zatrzymać (zob. rozdział 21):

```cs
using System.Text.Json;

class Wynik
{
    public string Gracz { get; set; }
    public int Punkty { get; set; }
}

class Program
{
    static void Main()
    {
        string zepsuty = "{\"Gracz\":\"Ola\",\"Punkty\":\"sto\"}";
        try
        {
            Wynik w = JsonSerializer.Deserialize<Wynik>(zepsuty);
            Console.WriteLine(w.Punkty);
        }
        catch (JsonException e)
        {
            Console.WriteLine("Zly plik zapisu: " + e.Message);
        }
    }
}
```

```wynik
Zly plik zapisu: The JSON value could not be converted to System.Int32. Path: $.Punkty | LineNumber: 0 | BytePositionInLine: 29.
```

`Path: $.Punkty` mówi, która wartość jest zła, a `BytePositionInLine` – w którym miejscu linii.

## Czego jeszcze nie ma

```text
odczyt przez konstruktor z parametrami     (klasa potrzebuje konstruktora bez parametrów)
HashSet jako tablica w JSON-ie
Deserialize<object>                        (w .NET daje JsonElement)
```
