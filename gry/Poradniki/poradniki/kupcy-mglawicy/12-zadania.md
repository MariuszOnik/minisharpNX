# Rozdział 12. Co dalej: zadania

W rozdziale 2 wyrzuciliśmy z gry całe podsystemy. Tu wracają jako zadania, od najłatwiejszego.
Każde zaczynaj od **zasady na papierze** (dopisz akapit do rozdziału 3), potem kod.

## Łatwe

1. **Dźwięki.** Paczka Kenney ma `dieThrow1.ogg` i `cardPlace1.ogg` (`Keny grafiki/kenney_boardgame-pack/Bonus`).
   Rzut kością i odkrycie karty z dźwiękiem (`Audio.Load`, `Audio.Play`). Uwaga: sprawdź, czy silnik czyta
   `.ogg`, czy trzeba przekonwertować na `.wav`.
2. **Ceny na planszy w kolorze.** Żeton ceny zielony, gdy to najtańsze miejsce w sektorze, czerwony –
   gdy najdroższe.
3. **Historia ceny.** Zapamiętuj w `Rynek` listę cen z ostatnich 5 cykli i narysuj mały wykres w panelu.

## Średnie

4. **Kilka miejsc zapisu.** Gra ma jeden zapis (rozdz. 11). Zrób trzy miejsca: `zapis1.json`… i ekran
   wyboru z opisem każdego (cykl, kto ma turę, kasa). Co zrobić, gdy miejsce jest zajęte – zapytać?
5. **Fabryki** (z klasyka): w układzie, który produkuje towar, możesz kupić fabrykę; co cykl dostajesz
   1 sztukę do magazynu w tym układzie. Potrzebny nowy stan (magazyn) i nowa decyzja (czy warto zamrozić
   kasę?).
6. **Licytacja inicjatywy** (z klasyka): na początku cyklu każdy w tajemnicy deklaruje kwotę; najwyższa
   rusza pierwsza. Jak to zrobić na jednym ekranie przy gorącym krześle?

## Trudne

7. **Przechwytywanie.** Statek SI-ryzykanta może zaatakować statek w tym samym układzie. Potrzebna mała
   „bitwa”: siła (z ulepszeń) + k6 kontra siła + k6. Zastanów się, czy to nie zepsuje gry dla
   ostrożnych graczy.
8. **Lepsza SI.** Zamiast patrzeć jeden ruch do przodu, niech SI sprawdza pary (lot teraz + lot w następnej
   turze). To przeszukiwanie drzewa, ale małego: 6 × 6 możliwości.
9. **Gra przez sieć.** Dwa Switche, jeden stan gry. Najprościej: jeden jest „stołem” (trzyma stan),
   drugi wysyła tylko akcje (`Kup lod`, `Lec rubiez`). Zauważ, że nasze zasady już są zapisane jako
   takie akcje.

## Na koniec

Wróć do tabelki z rozdziału 1 i weź **inną** planszówkę. Rozpisz ją na dane, stan, zasady i widok,
zaprojektuj na jedną stronę i zrób prototyp z kółkami zamiast grafik. Jeśli po wieczorze da się w nią
zagrać – umiesz już to, czego uczy ta książka.
