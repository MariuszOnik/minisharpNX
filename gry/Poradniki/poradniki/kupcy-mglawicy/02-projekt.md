# Rozdział 2. Projekt: upraszczamy i wymyślamy od nowa

Zanim napiszesz linijkę kodu, zapisz projekt na jednej stronie. Projektant planszówek nazywa to
„kartą pomysłu”. Nasza wygląda tak:

> **Kupcy Mgławicy.** 1–4 graczy (reszta to SI). Każdy ma jeden statek handlowy w sektorze 7 układów
> gwiezdnych. Kupujesz tanio tam, gdzie towar powstaje, i sprzedajesz drogo tam, gdzie go brakuje.
> Każda transakcja zmienia cenę, więc rynek „pamięta”, co zrobili gracze. Szlaki na obrzeżach są
> krótkie, ale grasują tam piraci. Pył Snów przynosi fortunę, dopóki nie złapie cię celnik.
> Po 10 cyklach wygrywa najbogatszy. Partia: 20–30 minut.

Jedna strona wystarczy, żeby każda kolejna decyzja miała punkt odniesienia: *czy to pomaga graczowi
kupować tanio, sprzedawać drogo i ryzykować z głową?*

## Lista decyzji: co bierzemy, co zmieniamy, co wyrzucamy

| W klasyku | U nas | Dlaczego |
|---|---|---|
| 8 faz w rundzie | 3: Wieści → tury graczy → Rynek | gracz z padem chce *grać*, nie przechodzić przez fazy |
| tajna licytacja inicjatywy | **biedniejszy rusza pierwszy** | brak ukrytej informacji na jednym ekranie; do tego wyrównuje szanse |
| tajne oferty kupna/sprzedaży + kalkulator P/P | **ceny jawne, każda para sztuk przesuwa cenę o 1** | prawie ta sama emocja („wykupiłem rynek!”), zero kartek |
| rzut 2K na każdy z 18 rynków co rundę | **też jest**, ale liczy go komputer i pokazuje tylko największe zmiany | to, co nudne na papierze, na komputerze jest darmowe |
| hiperskok z rzutem na powodzenie | **szlaki z ryzykiem piratów** (k6 ≤ ryzyko) | jedno ryzyko zamiast dwóch; widać je na planszy kolorem |
| przemyt, kontrola, czarny rynek | **Pył Snów + kontrola celna** (k6 ≤ ochrona) | najciekawsza decyzja klasyka – zostaje, w prostszej formie |
| reputacja 0–40 z premiami | **reputacja 0–10**: dostęp do kontraktów + 25 pkt za punkt na koniec | jedna liczba, dwa jasne skutki |
| okazje, agenci, sabotaż, bitwy, kredyty, fabryki, magazyny, kadłuby i moduły | **kontrakty + 4 ulepszenia statku** | wybieramy jedną rzecz do „planowania” i jedną do „rozwoju” |
| gra do spełnienia warunków zwycięstwa | **10 cykli, potem liczymy majątek** | znany czas partii; dobre dla konsoli |

Zauważ wzór: **wyrzucamy całe podsystemy**, a nie kawałki każdego z nich. Lepsze są dwie mechaniki
zrobione dobrze niż dziesięć zrobionych w połowie. Wyrzucone rzeczy nie przepadają – lądują
w rozdziale 12 jako zadania.

## Nowe pomysły, których nie było w pudełku

Przeniesienie na komputer to też okazja, żeby dodać rzeczy, których na stole nie da się zrobić:

- **Rynek liczony w tle.** Każda transakcja od razu przesuwa cenę – na stole wymagałoby to żmudnego
  przesuwania żetonów po każdej sztuce.
- **Przeciwnicy SI z charakterem.** Ostrożna Vera, przemytnik Kapitan Brzęk i kontraktowa Mirka. Dzięki
  nim w grę planszową da się grać samemu (oryginał nie miał trybu solo).
- **Animowane kości.** Wynik jest znany od razu, ale gracz widzi, jak kość się toczy. To nie oszustwo,
  to *teatr*: daje sekundę na emocje.
- **Fundusz Gildii.** Bankrut dostaje 40 kr pożyczki. Na stole gracz, który zbankrutował, po prostu się
  nudzi do końca partii. Ten przepis wyszedł dopiero z testów SI (rozdział 9).

## Liczby, liczby, liczby

Gra handlowa stoi na liczbach. Skąd je wziąć? Nie zgaduj w ciemno – ustal **relacje**:

- towar tani u producenta ≈ połowa ceny u odbiorcy (Ruda: Kuźnia 8, Iglica 18),
- pełny statek (8 sztuk) na dobrej trasie zarabia ~60–80 kr, czyli połowę kapitału startowego (150 kr),
- kontrakt daje ~1,5–2× tyle, co zwykły handel, ale wiąże ładownię i ma termin,
- Pył Snów: kupujesz za ~26, sprzedajesz w stolicy za ~55, ale w stolicy łapią na 1–4 z k6 (67%).
  Bez skrytki to zły interes, ze skrytką – dobry. **To jest decyzja**, a nie oczywistość.

Potem i tak wszystko sprawdzisz w testach (samograj z rozdziału 9 rozegra 100 partii w kilka minut).

## Spróbuj sam

Dopisz do tabeli decyzji jedną mechanikę z klasyka, którą chciałbyś przywrócić (np. fabryki).
Napisz jedno zdanie: co gracz będzie dzięki niej *decydował*? Jeśli nie umiesz napisać tego zdania,
mechanika jest tylko księgowością.
