// Dane.cs - "pudełko z grą": to, co w planszówce jest wydrukowane na planszy, żetonach i kartach.
// Te klasy tylko OPISUJĄ grę (wczytujemy je z plików JSON w dane/). Nie zmieniają się w trakcie partii.
// Stan partii (ceny teraz, ładunek gracza teraz) jest w Model.cs.
using System.IO;
using System.Text.Json;

// ---------- dane/swiat.json ----------
class TowarDef
{
    public string Id { get; set; }
    public string Nazwa { get; set; }
    public int Min { get; set; }            // cena nie spada poniżej...
    public int Max { get; set; }            // ...i nie rośnie powyżej
    public bool Nielegalny { get; set; }
    public int Kolor { get; set; }
}

class RynekDef
{
    public string Towar { get; set; }
    public int Cena { get; set; }           // cena na początku gry = "cena bazowa", do której rynek wraca
}

// fabryka (rozdz. 13-14 poradnika): w tym układzie można ją postawić; produkuje towar co cykl
class FabrykaDef
{
    public string Towar { get; set; }
    public int Cena { get; set; }           // koszt budowy
    public int Produkcja { get; set; }      // sztuk na cykl
}

class UkladDef
{
    public string Id { get; set; }
    public string Nazwa { get; set; }
    public string Opis { get; set; }
    public float Gx { get; set; }           // pozycja na siatce planszy (rzut izometryczny liczy z niej ekran)
    public float Gy { get; set; }
    public int Kolor { get; set; }
    public int Ochrona { get; set; }        // 0 = brak policji, 4 = stolica
    public bool Stocznia { get; set; }
    public FabrykaDef Fabryka { get; set; } // null = nie ma miejsca na fabrykę
    public List<RynekDef> Rynki { get; set; }
}

class SzlakDef
{
    public string A { get; set; }
    public string B { get; set; }
    public int Ryzyko { get; set; }         // 0 = bezpieczny, 2 = piraci atakują na 1-2 z k6
}

class SwiatDef
{
    public List<TowarDef> Towary { get; set; }
    public List<UkladDef> Uklady { get; set; }
    public List<SzlakDef> Szlaki { get; set; }
    public int FabrykaMagazyn { get; set; }     // ile sztuk czeka w magazynie fabryki, zanim produkcja stanie
    public int FabrykiNaGracza { get; set; }    // limit fabryk jednego gracza
}

// ---------- dane/karty.json ----------
class KartaWiesci
{
    public string Tytul { get; set; }
    public string Tekst { get; set; }
    public string Obraz { get; set; }
    public string Efekt { get; set; }       // cena, cena2, zamknij, oblawa, piraci, dotacja, nic
    public string Uklad { get; set; }
    public string Towar { get; set; }
    public int Ile { get; set; }
    public string Uklad2 { get; set; }
    public string Towar2 { get; set; }
    public int Ile2 { get; set; }
}

class KartaKontraktu
{
    public string Towar { get; set; }
    public int Ile { get; set; }
    public string Cel { get; set; }
    public int Nagroda { get; set; }
    public int Rep { get; set; }
    public int MinRep { get; set; }
    public int Termin { get; set; }         // ile cykli na dostawę
}

class Ulepszenie
{
    public string Id { get; set; }
    public string Nazwa { get; set; }
    public int Cena { get; set; }
    public string Opis { get; set; }
}

class TalieDef
{
    public List<KartaWiesci> Wiesci { get; set; }
    public List<KartaKontraktu> Kontrakty { get; set; }
    public List<Ulepszenie> Ulepszenia { get; set; }
}

static class Dane
{
    public static SwiatDef Swiat;
    public static TalieDef Talie;

    public static void Wczytaj()
    {
        Swiat = JsonSerializer.Deserialize<SwiatDef>(File.ReadAllText("dane/swiat.json"));
        Talie = JsonSerializer.Deserialize<TalieDef>(File.ReadAllText("dane/karty.json"));
    }

    public static TowarDef Towar(string id)
    {
        foreach (TowarDef t in Swiat.Towary) if (t.Id == id) return t;
        return null;
    }
}
