# Rozdział 6. Mistrz gry: pętla i maszyna stanów

W planszówce ktoś przy stole pilnuje porządku: „teraz Wieści”, „teraz twoja tura”, „poczekaj, aż rzucę”.
W naszym programie to robi `Program.cs`.

## Pętla gry

Silnik MiniSharpNX (jak Unity czy MonoGame) woła trzy funkcje:

```csharp
static void Main()   { ... }   // raz, na starcie: wczytaj dane i grafiki
static void Update() { ... }   // co klatkę (60 razy na sekundę): logika i przyciski
static void Draw()   { ... }   // co klatkę, po Update: rysowanie
```

Gra planszowa jest **turowa**, a pętla – **ciągła**. Program nie może „zatrzymać się i poczekać, aż gracz
kliknie” – musi co klatkę sprawdzić, w jakim jest momencie, i zareagować. Ten „moment” to **stan**.

## Maszyna stanów

```csharp
enum Stan { Menu, Wiesci, Wybor, Lot, Handel, SIMysli, SIPauza, Rynek, Koniec }
```

| Stan | Co się dzieje | Jak się wychodzi |
|---|---|---|
| `Menu` | ekran tytułowy | „Nowa gra” → `Wiesci` |
| `Wiesci` | karta wieści na ekranie | po zamknięciu okna → tura pierwszego gracza |
| `Wybor` | człowiek wybiera cel lotu | klik na planetę → `Lot`; „Zostań” → `Handel` |
| `Lot` | statek leci, skok po skoku | koniec drogi → `Handel` (albo SI handluje) |
| `Handel` | człowiek kupuje i sprzedaje | „Koniec tury” → następny gracz |
| `SIMysli` | pauza 0,6 s, „SI myśli” | SI wybrała cel → `Lot` |
| `SIPauza` | pauza po handlu SI | → następny gracz |
| `Rynek` | raport z rynku | → `Wiesci` następnego cyklu albo `Koniec` |

Cały `Update` to w zasadzie jeden `switch (stan)`. Przejścia są w małych funkcjach o mówiących nazwach:
`PoczatekTury`, `Lec`, `PoSkoku`, `PoLocie`, `KoniecTury`. Przeczytaj je po kolei – to jest przebieg
cyklu z rozdziału 3, zapisany w C#.

## Kolejka okien: „poczekaj, aż przeczytam”

Wiele rzeczy wymaga, żeby gracz coś zobaczył: karta wieści, napad piratów, wynik kontroli. Moglibyśmy
dodać stan na każdą z nich, ale szybko zrobiłoby się ich trzydzieści. Zamiast tego zasady wkładają
komunikat do **kolejki**:

```csharp
Gra.Pokaz(new Okno { Tytul = "Piraci!", Tekst = t, Obraz = "piraci", Kosci = new List<int> { k } });
```

a `Update` ma na początku prostą regułę:

```csharp
if (Gra.Okna.Count > 0)      // dopóki jest okno, gra stoi
{
    ...                      // tylko przycisk OK
    return;
}
```

To bardzo mocny trik. Statek leci przez dwa niebezpieczne szlaki? `PoSkoku` wywołuje `Gra.Skok`, ta
wkłada okno „Piraci!”, a gra *sama* wstrzymuje lot do czasu, aż gracz kliknie OK. Lot nie wie nic
o oknach, okna nie wiedzą nic o lotach.

![Okno z kośćmi](obrazy/kosci.jpg)

## Animacja to tylko widok

Lot statku to liczba `Plansza.LotT` rosnąca od 0 do 1:

```csharp
Plansza.LotT += dt * 1.6f;          // dt = czas klatki w sekundach
if (Plansza.LotT >= 1) PoSkoku();   // doleciał: teraz zasady
```

Rysowanie tylko odczytuje `LotT` i liczy pozycję statku między dwoma układami (z łukiem w górę:
`- 30 * Mathf.Sin(LotT * Mathf.PI)`). Kości w oknie: przez pierwsze 0,8 s pokazujemy losowe oczka, potem
prawdziwy wynik, a przycisk OK budzi się dopiero wtedy.

## Gorące krzesło

Przy 2–4 graczach na jednym Switchu `PoczatekTury` pokazuje okno „Tura: Gracz 2 – przekaż pada”.
Gramy jawnie (wszyscy widzą ładownie), więc to jedyne, czego potrzeba. Gdyby gra miała ukryte
informacje (karty w ręce), tu właśnie zasłanialibyśmy ekran.

## Spróbuj sam

Dodaj stan `Pauza` (przycisk + na padzie): gra stoi, na ekranie napis „Pauza”. Do którego stanu wrócić
po pauzie? (Podpowiedź: zapamiętaj poprzedni stan w zmiennej.)
