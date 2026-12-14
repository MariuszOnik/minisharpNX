# Rozdział 5. Zasady w kodzie

Plik `Zasady.cs` to instrukcja z rozdziału 3 przepisana na funkcje. Dwie reguły trzymania porządku:

1. **Zasady nie rysują i nie czytają przycisków.** Dostają gracza i zmieniają stan. Dzięki temu te same
   funkcje wywołuje człowiek (przez przycisk „Kup”) i SI (rozdział 9).
2. **Każda akcja ma parę: `MozeX` i `X`.** `MozeKupic` mówi, czy wolno (przycisk będzie wyszarzony, jeśli
   nie), `Kup` robi i na wszelki wypadek sprawdza jeszcze raz.

```csharp
public static bool MozeKupic(Gracz g, string towar)
{
    Rynek r = g.Gdzie.Rynek(towar);
    return r != null && g.Kasa >= r.CenaKupna() && g.Wolne() > 0;
}
public static void Kup(Gracz g, string towar)
{
    if (!MozeKupic(g, towar)) return;
    Rynek r = g.Gdzie.Rynek(towar);
    g.Kasa -= r.CenaKupna();
    g.Dodaj(towar, 1);
    r.Kupiono();                  // każde 2 kupione sztuki: cena +1
}
```

## Żetony jako liczby

Ładunek statku w planszówce to stosik żetonów pod statkiem. W kodzie – słownik *towar → liczba sztuk*:

```csharp
public Dictionary<string, int> Ladunek = new Dictionary<string, int>();
public int Ile(string towar) { return Ladunek.ContainsKey(towar) ? Ladunek[towar] : 0; }
```

Gdy liczba spada do zera, usuwamy klucz (`Dodaj`), żeby pętla `foreach` po ładunku nie pokazywała
pustych pozycji.

## Rynek, który pamięta

```csharp
public void Kupiono()
{
    Licznik++;
    if (Licznik % 2 == 0) Ustaw(Cena + 1);
}
```

`Licznik` to netto kupione sztuki w cyklu. Służy dwa razy: od razu podnosi cenę (co drugą sztukę) i na koniec
cyklu wchodzi do rzutu jako **popyt** (`Licznik / 2`). `Ustaw` pilnuje zakresu `Min`–`Max` towaru – jedno
miejsce zamiast sprawdzania przy każdej zmianie.

## Szlaki to graf

Układy i szlaki tworzą **graf**: wierzchołki to układy, krawędzie to szlaki. Pytanie „dokąd doleci statek
o zasięgu 2?” to klasyczne **przeszukiwanie wszerz (BFS)**:

```csharp
public static Dictionary<Uklad, int> Odleglosci(Uklad skad)
{
    Dictionary<Uklad, int> odl = new Dictionary<Uklad, int>();
    Queue<Uklad> kolejka = new Queue<Uklad>();
    odl[skad] = 0;
    kolejka.Enqueue(skad);
    while (kolejka.Count > 0)
    {
        Uklad u = kolejka.Dequeue();
        foreach (Uklad v in u.Sasiedzi)
        {
            if (odl.ContainsKey(v)) continue;              // już odwiedzony
            if (SzlakMiedzy(u, v).Zamkniety) continue;     // burza jonowa
            odl[v] = odl[u] + 1;
            kolejka.Enqueue(v);
        }
    }
    return odl;
}
```

Kolejka gwarantuje, że najpierw odwiedzamy wszystko w odległości 1, potem 2 itd. – więc pierwsza
znaleziona odległość jest najkrótsza.

**Droga** (lista układów po kolei) wychodzi z tego samego BFS-a, tylko puszczonego **od celu**: stojąc
w układzie startowym, wybieramy sąsiada, który jest o 1 bliżej celu. Gdy jest kilku takich – tego
z mniejszym ryzykiem szlaku. Ta jedna linijka (`if (s.Ryzyko < bestR)`) to cała „inteligencja” wyboru trasy.

## Kości: wynik najpierw, teatr potem

```csharp
public static int K6() { return Random.Range(1, 7); }   // 1..6 (górna granica nie wchodzi)
```

Zasady losują wynik **od razu** i od razu zmieniają stan (piraci zabrali towar). Na ekran trafia tylko
`Okno` z wyrzuconymi oczkami – a animację toczenia się kości robi widok (rozdział 6). To ważne:
**logika nigdy nie czeka na animację.** Gdyby czekała, każdy test zasad trwałby tyle, co animacje,
a SI nie mogłaby „pomyśleć”, co by było gdyby.

## Spróbuj sam

1. Zmień `Napad`, żeby piraci zabierali tylko najdroższy towar, ale połowę. Która wersja jest
   ciekawsza w grze?
2. Dodaj do `Droga` regułę „przy remisie wybierz szlak, którego nie zamknęła burza w zeszłym cyklu”.
   Czego potrzebujesz w stanie gry, żeby to zrobić?
