# Rozdział 14. Fabryki w kodzie i 1000 partii w kilka sekund

W rozdziale 13 fabryki powstały na papierze. Teraz przeprowadzimy je przez listę kontrolną: dane, model,
zasady, symulacja, SI, interfejs, zapis. Najciekawsza część to symulacja: pokaże dwa błędy, których
nie widać ani na papierze, ani w jednej rozegranej partii.

## Dane

Liczby trafiają do `dane/swiat.json`, przy układach, w których można budować:

```json
{ "Id": "kuznia", "Nazwa": "Kuźnia", ...
  "Stocznia": false,
  "Fabryka": { "Towar": "ruda", "Cena": 130, "Produkcja": 2 },
  "Rynki": [ ... ] }
```

Dwie liczby wspólne dla wszystkich fabryk leżą na początku pliku: `"FabrykaMagazyn": 6` i
`"FabrykiNaGracza": 2`. W `Dane.cs` dochodzi klasa `FabrykaDef` i właściwość `UkladDef.Fabryka`.
Układ bez fabryki po prostu nie ma tego pola – JSON zostawi wtedy `null`.

Dlaczego dane, a nie stałe w kodzie? Bo za chwilę będziemy je zmieniać i sprawdzać efekt. Zmiana JSON-a
nie wymaga kompilacji, a w diffie widać od razu, co się zmieniło w balansie.

## Model

Stan fabryki to trzy pola w `Uklad` (`Model.cs`):

```csharp
public Gracz Wlasciciel;    // null = wolne miejsce albo brak fabryki
public int Magazyn;         // ile sztuk czeka na odbiór
public int ZbudowanoW;      // w którym cyklu (statystyki symulacji)
```

Nie robimy osobnej klasy `Fabryka`. W układzie może stać najwyżej jedna, więc fabryka **jest** cechą
układu. Mniej klas to mniej odwołań do pilnowania, np. przy zapisie gry.

## Zasady

W `Zasady.cs` mechanika to znany już wzór, czyli pary `MozeX` / `X`:

```csharp
public static bool MozeZbudowac(Gracz g)
{
    FabrykaDef f = g.Gdzie.Def.Fabryka;
    return Fabryki && f != null && g.Gdzie.Wlasciciel == null && g.Kasa >= f.Cena &&
           IleFabryk(g) < LimitFabryk() && Cykl < Cykli;
}
```

Każdy warunek to jeden hamulec z tabeli w rozdziale 13. `Produkcja()` wołamy w `KoniecCyklu`, a w
`Majatek` doliczamy połowę ceny fabryki i towar z magazynu.

Najważniejsza linijka jest w `Odbierz`:

```csharp
g.KupioneTeraz[t] = (g.KupioneTeraz.ContainsKey(t) ? g.KupioneTeraz[t] : 0) + n;
```

Towar odebrany z magazynu liczymy jak kupiony na miejscu. Bez tego fabryka w Ogrodzie spełniałaby kontrakt
„Żywność do Ogrodu” bez żadnego lotu. To ta sama dziura, którą samograj znalazł w rozdziale 9.
Lekcja: **każda nowa droga zdobycia towaru przechodzi przez te same zabezpieczenia co stare**.

## Symulacja: 1000 partii bez ekranu

W rozdziale 9 samograj grał jedną partię przez `Program.cs`, z animacją lotów. To za wolno na balans:
potrzebujemy setek partii, bo jedna niczego nie dowodzi (kości!). Plik `Symulacja.cs` gra tę samą turę
zwykłą pętlą:

```csharp
public static void Partia()
{
    Gra.Nowa(0, 4);
    while (Gra.Cykl <= Gra.Cykli)
    {
        Gra.Wiesci();
        for (Gra.Ktory = 0; Gra.Ktory < Gra.Kolejnosc.Count; Gra.Ktory++)
        {
            Gracz g = Gra.Aktywny;
            Gra.NowaTura(g);
            Uklad cel = SI.Dokad(g);
            if (cel != g.Gdzie) foreach (Uklad u in Gra.Droga(g.Gdzie, cel)) Gra.Skok(g, u);
            Gra.Kontrola(g);
            SI.Handluj(g);
        }
        Gra.FazaRynku();
        Gra.KoniecCyklu();
        Gra.Okna.Clear();       // okna komunikatów nikt tu nie czyta
    }
}
```

To działa wyłącznie dlatego, że od rozdziału 5 trzymamy się jednej zasady: **`Zasady.cs` i `SI.cs` nie
rysują**. `Program.cs` rozkłada turę na klatki i animacje, symulacja – nie. Zasady są te same.

Uruchomienie: plik `seria.txt` w folderze gry, np. `1000 rachunek`, potem
`minisharp.exe gry/KupcyMglawicy --frames 1`. Tysiąc partii trwa ok. **7 sekund** (7 ms na partię).
Wynik to zwykły tekst na konsoli:

```
=== 1000 partii, fabryki: rachunek ===
Kapitan Brzęk: wygrane 24%, majątek śr. 433, fabryk śr. 0,7, odebrał śr. 5,3 szt.
...
fabryka Ogród: w 90% partii, budowana śr. w cyklu 2,2, przepadło śr. 4,1 szt.
```

Drugie słowo w `seria.txt` to tryb: `bez` (gra bez fabryk), `nigdy`, `zawsze`, `rachunek`. Tryb ustawia
`SI.TrybFabryk` – za chwilę zobaczysz, po co.

## Eksperyment 1: czy fabryki w ogóle coś zmieniają?

Ten sam kod, trzy ustawienia, po 1000 partii (czterech kupców SI):

| | bez fabryk | SI buduje zawsze | SI liczy (rachunek) |
|---|---|---|---|
| Kapitan Brzęk (ryzykant) | 17% wygranych | 22% | 21% |
| Mirka Kontrakt | 31% | 28% | 26% |
| Vera Ostrożna | 25% | 25% | 27% |
| Nova Szybka | 24% | 23% | 24% |
| majątek zwycięzcy | 668 | 693 | 688 |

Co z tego wynika:

- Fabryki **wyrównały szanse**. Bez nich Mirka wygrywała prawie co trzecią partię, a Brzęk co szóstą.
  Fabryki pomogły najsłabszemu stylowi – to dobry znak dla mechaniki.
- „Buduj zawsze” nie jest dużo gorsze od „licz”. Gdyby było lepsze, rachunek SI byłby do wyrzucenia.
- Wyniki skaczą o 1–2 punkty procentowe między seriami. Przy 1000 partii to szum: różnicy 25% i 27%
  nie traktuj poważnie, różnicę 17% i 22% – już tak. Mniej partii daje większy szum: przy 100 partiach
  różnica 5 punktów może być przypadkiem.

## Eksperyment 2: gdzie znika towar?

Statystyka „odebrał śr.” wyglądała podejrzanie: przy rachunku SI odbierała ok. **4 sztuki** z fabryki,
która produkuje do 16. Na papierze zgadywaliśmy 60%, a wyszło ok. 30%.

Pierwszy pomysł: SI za słabo ciągnie do pełnego magazynu. Podnieśliśmy wagę w `SI.Magazyn` z 0,5 na 0,8
i dodaliśmy premię za prawie pełny magazyn. Wynik: **prawie bez zmian**.

Zamiast dalej zgadywać, dodaliśmy pomiar: licznik `Uklad.Przepadlo` – ile produkcji zmarnował pełny
magazyn. Wyszło 4–6 sztuk na fabrykę. Czyli SI przylatywała, ale **nie zabierała** towaru. Dlaczego?

Odpowiedź była w kolejności kroków w `SI.Handluj`: najpierw odbiór z magazynu, potem sprzedaż. Statek
przylatuje z pełną ładownią, więc odbiór mieści 0–2 sztuki, a reszta zostaje i przepada. Poprawka to
przeniesienie jednej linijki – odbiór **po** sprzedaży:

| | odbiór przed sprzedażą | odbiór po sprzedaży |
|---|---|---|
| odebrane (Vera) | 3,9 szt. | 5,6 szt. |
| przepadło (Kuźnia) | 5,8 szt. | 3,3 szt. |
| przepadło (Ogród) | 5,6 szt. | 4,1 szt. |

Dwie lekcje:

1. **Mierz, zanim poprawisz.** Pierwsza poprawka była strzałem i nic nie dała. Licznik wskazał przyczynę
   w kilka minut.
2. Człowiek tego błędu by nie zrobił – zawsze najpierw sprzeda, potem zabierze. SI robi dokładnie to,
   co jej każesz, w tej kolejności, w jakiej napisałeś. Kolejność decyzji to też decyzja.

## Eksperyment 3: Iglica, której nikt nie chce

Fabryka chipów w Iglicy przy cenie 200 kr: budowana w **0%** partii. Hipoteza: za droga. Zmiana w JSON-ie na
160 kr – i budowana w **2%** partii. Cena nie była główną przyczyną.

Możliwe wyjaśnienie: Iglica ma też **stocznię**, a w `SI.Handluj` blok stoczni stoi przed blokiem fabryki.
SI z pieniędzmi wydaje je na ulepszenia, zanim pomyśli o fabryce. To na razie hipoteza – sprawdzenie jej
jest pierwszym ćwiczeniem tego rozdziału. Zostawiamy 160 kr, bo rachunek z rozdziału 13 i tak mówił,
że 200 to za dużo.

Drugi wynik do przemyślenia: Ogród jest budowany w **90%** partii, prawie zawsze w cyklu 2. Najtańsza
fabryka (120 kr) obok najtańszej żywności to oczywisty ruch. Czy to źle? Oczywisty ruch to brak decyzji,
ale wyścig o Ogród (kto pierwszy, ten buduje) sam jest decyzją. Tu kończy się statystyka, a zaczyna
projektowanie – zdecyduj sam, a potem sprawdź symulacją.

## SI: rachunek zamiast przeczucia

Zachłanna SI z rozdziału 9 ocenia tylko jedną turę naprzód. Fabryka zwraca się po kilku cyklach, więc
taka SI nigdy by jej nie zbudowała. Dlatego SI dostała funkcję, która patrzy do końca gry:

```csharp
public static float OplacaSie(Gracz g, Uklad u)
{
    FabrykaDef f = u.Def.Fabryka;
    if (f == null || !Chce(g, f.Towar)) return -999;
    int cykle = Gra.Cykli - Gra.Cykl;
    float sztuk = f.Produkcja * cykle * 0.6f;              // odbiorę ok. 60% (zgadujemy!)
    return sztuk * Srednia(f.Towar) + f.Cena / 2 - f.Cena;
}
```

To dokładnie rachunek z kartki z rozdziału 13, przepisany na kod. SI buduje, gdy wynik przekracza próg
zależny od charakteru (ryzykant 10, ostrożna 30, kontraktowiec 50) i zostaje jej 50 kr na handel.

Te 0,6 to zgadywanie – a symulacja mówi, że naprawdę wychodzi bliżej 0,3–0,4. Poprawienie tej liczby
to ćwiczenie: zmierz, wpisz, zmierz znowu.

Dwie inne zmiany w SI:

- **przyciąganie do magazynu** (`SI.Magazyn`): w `Dokad` układ z moją fabryką jest wart tyle, ile towaru
  stamtąd zabiorę, plus premia, gdy magazyn zaraz się zapełni,
- **przyciąganie do wolnej fabryki**: `OplacaSie * 0,3` – SI czasem leci postawić fabrykę, a nie tylko
  buduje „przy okazji”.

## Interfejs

Dopiero teraz, gdy mechanika działa:

- przycisk **Fabryka** w panelu (aktywny tylko w układzie z miejscem na fabrykę),
- nakładka: co produkuje, czyja, ile w magazynie, przyciski **Zbuduj** i **Odbierz**, lista twoich fabryk,
- **ta sama podpowiedź rachunku, którą liczy SI**: „Do końca gry: 9 cykli produkcji = do 18 szt. po ok.
  12 kr”. SI nie ma przewagi informacyjnej nad graczem – zasada uczciwości z rozdziału 9,
- znacznik na planszy: klocek w kolorze właściciela z liczbą sztuk w magazynie (czerwona – pełny).

Znacznik najpierw stał na polu, pod planetą. Na zrzucie ekranu okazało się, że **statki go zasłaniają**.
Dlatego `Plansza.Rysuj` rysuje fabryki **po** statkach – kolejność rysowania z rozdziału 7 działa też
w drugą stronę: to, co ma być zawsze widoczne, rysuje się na końcu.

## Zapis gry

`ZapisGry` dostaje listę `Fabryki` (układ, numer właściciela, magazyn) i `Wersja = 2`. Stary zapis nie
ma tej listy – JSON zostawi `null`, a `Wczytaj` sprawdza to i po prostu nie odtwarza fabryk. Dzięki temu
partia zapisana przed aktualizacją dalej się wczytuje. To dobry nawyk: **nowa wersja gry czyta stare
zapisy**.

## Spróbuj sam

1. **Iglica.** Sprawdź hipotezę: przenieś w `SI.Handluj` blok fabryki przed blok stoczni i puść 1000 partii.
   Czy Iglica zaczęła być budowana? Czy ktoś na tym zyskał, czy stracił?
2. **Zmierz 0,6.** Policz w symulacji, jaki procent produkcji właściciel faktycznie odbiera (masz
   `Odebrano` i `Przepadlo`). Wpisz wynik w `OplacaSie` i porównaj wygrane.
3. **Magazyn 4 zamiast 6.** Zmień `FabrykaMagazyn` w JSON-ie. Co się dzieje z liczbą przepadłych sztuk
   i z wygranymi poszczególnych charakterów?
4. **Strajk.** Dodaj kartę Wieści z nowym efektem `strajk`: fabryka w danym układzie nie produkuje w tym
   cyklu. Potrzebne pole w `Uklad`, jedna gałąź w `ZastosujWiesci` i warunek w `Produkcja`.
5. **Ogród.** Spraw, żeby fabryka w Ogrodzie nie była oczywistym ruchem (cena? produkcja 1? niższa cena
   żywności?). Sprawdź symulacją, czy budowa rozłożyła się na więcej układów.
