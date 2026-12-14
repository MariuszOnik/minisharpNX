# Rozdział 13. Projektowanie trudniejszych zasad

W rozdziale 2 uprościliśmy klasyka: z ośmiu faz zrobiliśmy trzy. Teraz pójdziemy w drugą stronę:
**jak dokładać zasady, żeby gra stała się głębsza, a nie tylko bardziej skomplikowana?** Na przykładzie
fabryk, jednej z mechanik, które w oryginale były, a u nas – jeszcze nie.

Dwa słowa, które warto rozróżniać:

- **złożoność** – ile trzeba wiedzieć i pamiętać, żeby grać (zasady, liczby, wyjątki),
- **głębia** – ile ciekawych decyzji gra stawia przed graczem.

Dobra zasada dodaje dużo głębi za mało złożoności. Zła – odwrotnie.

## Test pierwszy: jaką decyzję dodaje zasada?

Zanim cokolwiek napiszesz, odpowiedz jednym zdaniem: **nad czym gracz będzie się teraz zastanawiał,
nad czym wcześniej się nie zastanawiał?** Jeśli nie umiesz – zasada dodaje tylko liczenie.

Mechaniki klasyka i decyzje, które za nimi stoją:

| Mechanika | Nowa decyzja |
|---|---|
| Licytacja inicjatywy | ile zapłacić teraz, żeby ruszyć pierwszy i zgarnąć okazję przed innymi |
| Fabryki | czy zamrozić gotówkę dziś, żeby co cykl dostawać towar |
| Kredyt w banku | czy wziąć dźwignię: szybszy wzrost, ale ryzyko bankructwa |
| Walka i przechwytywanie | czy zaszkodzić rywalowi, płacąc za to ryzykiem i reputacją |
| Agenci, informacja | ile warto zapłacić za wiedzę, której inni nie mają |

Zwróć uwagę: każda z nich to **wymiana** – coś oddajesz teraz, coś (może) dostaniesz później. Decyzja bez
wymiany („kup fabrykę, która nic nie kosztuje”) to żadna decyzja.

Przykład złej zasady: „towar psuje się o 1 sztukę co 3 cykle”. Gracz nic nowego nie postanawia –
po prostu sprzedaje wcześniej, a gra wymaga od niego pilnowania jeszcze jednego licznika.

## Test drugi: skąd bierze się pieniądz i gdzie znika

Gospodarkę gry rysuje się jako **źródła** (pieniądz wchodzi do gry) i **odpływy** (pieniądz z niej wychodzi).
U nas:

| Źródła | Odpływy |
|---|---|
| różnica cen przy handlu | marża portu (sprzedaż o 1 kr taniej) |
| nagrody za kontrakty | ulepszenia w stoczni |
| dotacja z karty Wieści | grzywny celników, okup dla piratów |
| Fundusz Gildii | towar zabrany przez piratów |

Za dużo źródeł – wszyscy są bogaci, liczby rosną, decyzje przestają mieć znaczenie. Za dużo odpływów –
gracze stoją w miejscu i gra się dłuży.

Fabryka to **nowe źródło**: towar powstaje z niczego. Dlatego od razu musi przyjść z kosztem (cena budowy)
i z ograniczeniami. Jakimi – mówi test trzeci.

## Test trzeci: sprzężenia zwrotne

**Sprzężenie dodatnie**: kto prowadzi, ten zyskuje szybciej. Bogaty kupuje więcej ulepszeń, więc zarabia
jeszcze więcej. Przyspiesza grę, ale za mocne rozstrzyga partię w połowie, a reszta graczy tylko patrzy.

**Sprzężenie ujemne** (hamulec): kto prowadzi, temu jest trudniej, a kto przegrywa, dostaje pomoc. U nas:

- kolejność tur od najbiedniejszego (biedny pierwszy wybiera okazje),
- Fundusz Gildii (bankrut nie wypada z gry),
- rynek: wykupiony towar drożeje – dla tego, kto go wykupuje.

Fabryki to podręcznikowe sprzężenie dodatnie: pieniądz → fabryka → towar → pieniądz → druga fabryka.
Każdy hamulec, który im dajemy, odpowiada na pytanie „co by się stało bez niego?”:

| Hamulec | Bez niego... |
|---|---|
| jedna fabryka na układ | najbogatszy stawia fabryki wszędzie, reszta nie ma gdzie |
| najwyżej 2 na gracza | jw., tylko wolniej |
| magazyn najwyżej 6, pełny stoi | fabryka to pasywny dochód, nie trzeba po nic latać |
| na koniec gry pół ceny | fabryka w ostatnich cyklach to darmowe punkty |
| zakaz budowy w ostatnim cyklu | jw. |
| odebrany towar = kupiony na miejscu | fabryka w układzie kontraktu spełnia go bez lotu |

Ostatni hamulec to w ogóle nie balans, tylko **dziura w zasadach**. Tę samą znaleźliśmy w rozdziale 9
przy kupowaniu. Każda nowa droga zdobycia towaru trzeba sprawdzić pod tym kątem.

Zauważ też hamulec „za darmo”: kolejność od najbiedniejszego. Fabryki na początku zamrażają gotówkę,
więc budujący spada w kolejce – inni wybierają przed nim.

## Test czwarty: budżet złożoności

Na planszy każda zasada kosztuje **ręce i pamięć**: żetony magazynu, przesuwanie, liczenie, pilnowanie, kto
co ma. Dlatego klasyk ze wszystkimi mechanikami był ciężki.

Na komputerze liczenie jest darmowe – produkcję, magazyny i punktację robi `Gra.Produkcja()`. Złożoność
przenosi się gdzie indziej: **na ekran i do głowy gracza**. Fabryki kosztują nas:

- jeden przycisk w panelu („Fabryka”),
- jedną nakładkę (budowa, odbiór, lista twoich fabryk),
- jeden znacznik na planszy (klocek z liczbą),
- jedną stronę podręcznika.

To rozsądna cena. Licytacja inicjatywy przy gorącym krześle byłaby droższa: każdy gracz musi w tajemnicy
wpisać kwotę, więc potrzebny jest osobny ekran „odwróć się, kolejny gracz” – dlatego zostawiamy ją na
ćwiczenie.

Wniosek: **wersja komputerowa może mieć bogatszą matematykę niż pudełko, ale nie więcej decyzji na raz**.

## Fabryki na papierze

Zanim powstanie linijka kodu – kartka i rachunek. Fabryka rudy w Kuźni:

- koszt: 130 kr, produkcja: 2 sztuki na cykl,
- ruda kosztuje w Kuźni ok. 8 kr, sprzedaje się gdzie indziej po ok. 15 kr,
- zbudowana w cyklu 2 wyprodukuje do końca gry 2 × 8 = 16 sztuk.

Ale nie odbierzesz wszystkiego – nie siedzisz w Kuźni co turę, a pełny magazyn stoi. Zgadujemy: **60%**,
czyli ok. 10 sztuk × 15 kr = 150 kr, plus 65 kr wartości fabryki na koniec. Razem 215 kr za 130 kr.

Ta sama fabryka zbudowana w cyklu 6: 4 cykle produkcji × 2 × 60% ≈ 5 sztuk = 75 kr + 65 = 140 kr za 130 kr.
Prawie na zero.

Właśnie o to chodziło: **wcześnie – się opłaca, późno – nie**, a pośrodku decyduje sytuacja. Do tego
wczesna budowa ma ukryty koszt: 130 kr, które nie pracują w handlu w najważniejszych pierwszych cyklach.

Te 60% to zgadywanie. Na papierze nie da się go sprawdzić – trzeba zagrać kilkaset partii. Na planszy to
miesiące testów; w kodzie – kilka sekund (rozdział 14).

## Lista kontrolna nowej mechaniki

Każda mechanika przechodzi przez te same miejsca w kodzie. Dobra kolejność:

1. **Dane** – liczby do JSON-a (`dane/swiat.json`), żeby balans nie wymagał kompilacji.
2. **Model** – nowy stan (`Uklad.Wlasciciel`, `Uklad.Magazyn`).
3. **Zasady** – pary `MozeX` / `X` i miejsce w przebiegu cyklu (`Produkcja()` w `KoniecCyklu`).
4. **Symulacja** – czy mechanika w ogóle działa i czego nie psuje.
5. **SI** – jak komputer ma o niej myśleć.
6. **Interfejs** – przycisk, nakładka, znacznik na planszy.
7. **Zapis gry** – nowy stan musi przetrwać zapis i wczytanie.
8. **Podręcznik i zasady** – `dane/podrecznik.json`, rozdział 3.

Interfejs celowo jest dopiero szósty. Gdyby symulacja pokazała, że mechanika jest zepsuta, rysowanie
nakładki byłoby stratą czasu.

## Spróbuj sam

1. Zaprojektuj na papierze **licytację inicjatywy** czterema testami: jaka decyzja, jakie źródło lub odpływ,
   jakie sprzężenie, jaki hamulec. Podpowiedź: gdzie trafiają pieniądze z licytacji – do banku (odpływ)
   czy do najbiedniejszego gracza (hamulec)?
2. Zrób to samo dla **kredytu**. Co się dzieje z graczem, który na koniec gry nie spłacił długu?
3. Policz fabrykę chipów w Iglicy (160 kr, 2 sztuki, chipy kupione za ok. 17, sprzedane za ok. 28).
   Od którego cyklu przestaje się opłacać?
