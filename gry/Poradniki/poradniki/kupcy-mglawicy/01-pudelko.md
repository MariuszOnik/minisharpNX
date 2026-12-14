# Rozdział 1. Okiem programisty: co jest w pudełku

Otwórz pudełko dowolnej planszówki i wysyp wszystko na stół. Zobaczysz kilka rodzajów rzeczy:

| W pudełku | Przykład z gier handlowych | Czym to jest dla programisty |
|---|---|---|
| Plansza | układy gwiezdne, linie skoków, tory cen | **dane stałe** (mapa) + **miejsca na stan** (tory) |
| Żetony | towary, gotówka, statki, reputacja | **stan** – liczby, które zmieniają się w trakcie gry |
| Karty | wydarzenia, okazje, kontrakty | **dane** (treść karty) + **stan** (kolejność w talii, kto co ma) |
| Kości | 1K, 2K | **losowość** – `Random` |
| Instrukcja | fazy, tabele, wyjątki | **zasady** – funkcje, które zmieniają stan |
| Dziennik gracza | ołówek i kartka | **stan ukryty** – tego, co gracz zapisuje w tajemnicy |
| Gracze | ludzie przy stole | **wejście** (pad, dotyk) albo **SI** |

To jest najważniejsza tabelka w tej książce. Każda planszówka rozpada się na te same cztery warstwy:

1. **Dane** – to, co wydrukowano i co się nie zmienia: nazwy planet, kto z kim ma połączenie, treść kart.
2. **Stan** – to, co leży na stole *teraz*: gdzie jest mój statek, ile mam pieniędzy, jaka jest cena rudy.
3. **Zasady** – co wolno zrobić i co się wtedy dzieje ze stanem.
4. **Widok** – jak to wszystko wygląda (plansza, żetony, kolorowe karty).

W planszówce te warstwy są sklejone: cena rudy *jest* żetonem leżącym na torze. Na komputerze
rozdzielamy je i to rozdzielenie jest całą tajemnicą porządnego kodu gry. Zasady nie wiedzą, jak
wygląda plansza. Plansza nie wie, ile kosztuje ruda, dopóki nie zapyta stanu.

## Przykład: klasyczna gra o kosmicznym handlu

W folderze z materiałami leży instrukcja i plansza starej, kultowej gry o kosmicznym handlu (polska,
niekomercyjna edycja fanowska). Ma 8 faz w każdej rundzie, sześć układów gwiezdnych ułożonych w pierścień,
ponad 60 kategorii żetonów, tabele bitew, sabotażu, kredytów, agentów, kadłubów i modułów. Gra się w nią
wieczór, z kalkulatorem i dziennikiem w ręku.

Spójrzmy na nią okiem programisty:

- **Kalkulator podaży i popytu** – pasek od −18 do +18 z drugim rzędem liczb (modyfikator ceny).
  To po prostu *funkcja*: wejście = rzut 2K + modyfikator, wyjście = o ile zmienia się cena i ile sztuk
  można kupić. Na papierze trzeba przesuwać żeton i czytać tabelkę. W kodzie to jedna funkcja.
- **Tory gotówki** – sześć torów, na każdym trzy żetony (setki, dziesiątki, jedności). Na komputerze:
  `int Kasa`. Cała ta część planszy znika.
- **Dziennik gracza** – kartka, na której zapisujesz w tajemnicy oferty kupna. Na komputerze… też trzeba
  coś wymyślić, bo przy jednym ekranie nie ma tajemnicy. To typowy problem przenoszenia: **ukryta
  informacja** przy grze kilku osób na jednym ekranie.
- **Tabele** (kontrola, bitwa, sabotaż) – czyste funkcje: rzut + modyfikatory → wynik.
- **Fazy** – kolejność, w jakiej coś się dzieje. W kodzie: **maszyna stanów** (rozdział 6).

Widać od razu, że duża część pudełka to *księgowość*, którą ludzie wykonują, bo nie ma kto zrobić tego
za nich. Komputer zrobi ją za darmo. Ale uwaga: w planszówce księgowość jest też **czasem do myślenia**
i **przyjemnością dotykania**. Jeśli wszystko policzymy błyskawicznie i ukryjemy, gracz przestanie
rozumieć, co się dzieje. Dlatego w naszej grze kości wciąż się toczą na ekranie (choć wynik znamy wcześniej),
a ceny wiszą na planszy jak żetony.

## Inspiracja to nie kopia

Moglibyśmy przepisać klasyka jeden do jednego: te same planety, te same tabele, zeskanowane żetony.
Nie robimy tego z dwóch powodów:

1. **Prawny.** Mechaniki gier (zasady jako pomysł) nie są chronione prawem autorskim, ale **konkretna
   forma** – teksty instrukcji, grafiki planszy i żetonów, nazwy, układ – tak. Kopia cudzej gry, nawet
   z nową nazwą, to nie Twoja gra.
2. **Projektowy.** Gra z 1982 roku była zaprojektowana dla stołu, kalkulatora i ołówka. Na Switchu,
   z padem w rękach, część jej zasad jest po prostu niewygodna. Najlepsze adaptacje planszówek
   przeprojektowują grę pod nowe medium.

Dlatego klasyk jest dla nas **referencją**: patrzymy, *co* czyni go ciekawym (rynek reaguje na handel,
przemyt kusi i grozi, reputacja otwiera drzwi), a potem **projektujemy własną grę**, która daje podobne
emocje innymi środkami. Tak powstali *Kupcy Mgławicy*: 7 własnych układów, 4 towary + kontrabanda,
14 kart wieści, 12 kontraktów i własne zasady.

## Spróbuj sam

Weź dowolną planszówkę z domu (Monopoly, Chińczyk, Osadnicy) i wypisz w czterech kolumnach:
dane / stan / zasady / widok. Która część planszy znika na komputerze, bo była tylko „licznikiem”?
