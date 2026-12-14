# Rozdział 4. Dane: pudełko w plikach JSON

Pierwsza pokusa początkującego: zapisać planetę w kodzie.

```csharp
// tak NIE robimy
if (planeta == "Kuźnia") cenaRudy = 8;
```

Po tygodniu masz takich `if`-ów sto i każda zmiana liczby wymaga szukania w kodzie. Planszówka podpowiada
lepsze rozwiązanie: **plansza jest wydrukowana**, a zasady jej nie znają, tylko ją *czytają*. U nas
„wydrukiem” są pliki JSON w folderze `dane/`.

## `dane/swiat.json` – plansza

```json
{ "Id": "kuznia", "Nazwa": "Kuźnia", "Opis": "Planeta hut i kopalń. Tania ruda, głodni górnicy.",
  "Gx": 2, "Gy": 2, "Kolor": 14251556, "Ochrona": 2, "Stocznia": false,
  "Rynki": [ { "Towar": "ruda", "Cena": 8 }, { "Towar": "zywnosc", "Cena": 16 },
             { "Towar": "lod", "Cena": 13 } ] }
```

i szlak:

```json
{ "A": "rubiez", "B": "wrak", "Ryzyko": 2 }
```

Zauważ, że szlak nie zawiera planet, tylko ich **identyfikatory** (`"rubiez"`). Identyfikator to krótki,
niezmienny napis bez polskich znaków. Nazwę („Rubież”) możesz zmienić w każdej chwili, identyfikatora nie.

## `dane/karty.json` – talie

Karta Wieści opisuje efekt *słowami-kluczami*, które rozumie kod:

```json
{ "Tytul": "Strajk górników", "Tekst": "Kuźnia stoi. Ruda w Kuźni drożeje o 5.",
  "Obraz": "strajk", "Efekt": "cena", "Uklad": "kuznia", "Towar": "ruda", "Ile": 5 }
```

Siedem rodzajów efektu (`cena`, `cena2`, `zamknij`, `oblawa`, `piraci`, `dotacja`, `nic`) wystarcza na
14 różnych kart. Nową kartę tego samego rodzaju dopisujesz w JSON-ie, bez kompilowania. Nowy *rodzaj*
efektu to jedna gałąź `if` w `Gra.ZastosujWiesci`.

## Klasy definicji (`Dane.cs`)

Każdy obiekt JSON ma swoją klasę z **właściwościami** (`{ get; set; }`), bo tak działa
`JsonSerializer`:

```csharp
class UkladDef
{
    public string Id { get; set; }
    public string Nazwa { get; set; }
    public float Gx { get; set; }           // pozycja na siatce planszy
    public float Gy { get; set; }
    public int Ochrona { get; set; }
    public List<RynekDef> Rynki { get; set; }
    // ...
}
```

Wczytanie całej planszy to jedna linijka:

```csharp
Swiat = JsonSerializer.Deserialize<SwiatDef>(File.ReadAllText("dane/swiat.json"));
```

## Definicja kontra stan

W kodzie są **dwie** klasy na układ: `UkladDef` (z JSON-a) i `Uklad` (w `Model.cs`). Dlaczego?

- `UkladDef` to wydruk: **nie zmienia się nigdy**. Można go wczytać raz i dzielić między partiami.
- `Uklad` to stan na stole: aktualne ceny, lista sąsiadów zbudowana ze szlaków, numer porządkowy.

Tak samo `RynekDef.Cena` to cena *startowa* (i bazowa), a `Rynek.Cena` – cena *teraz*. Nowa partia
(`Gra.Nowa`) buduje świeży stan z niezmienionych definicji. Gdybyśmy zmieniali ceny w `RynekDef`,
druga partia zaczęłaby się od cen z końca pierwszej – klasyczny błąd.

Ta sama zasada działa dla kart: `Dane.Talie.Wiesci` to pudełko z kartami, a `Gra.TaliaWiesci` to
**potasowana kopia**, z której dobieramy:

```csharp
TaliaWiesci = new List<KartaWiesci>(Dane.Talie.Wiesci);
Tasuj(TaliaWiesci);
```

## Spróbuj sam

1. Dodaj ósmy układ: wpis w `Uklady` (wybierz `Gx`, `Gy` z pustego miejsca siatki 0–10) i dwa szlaki.
   Gra wczyta go bez zmian w kodzie (brakującą planetę narysuje jako kolorowe koło – rozdział 10).
2. Dopisz kartę Wieści „Embargo na Pył” typu `cena`, która obniża cenę Pyłu w Zenicie o 15.
