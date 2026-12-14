# Z pudełka na ekran
### Jak przenieść grę planszową na komputer i konsolę – na przykładzie gry *Kupcy Mgławicy*

Ta książka jest dla Ciebie, jeśli znasz już składnię C# (klasy, listy, pętle, `if`), napisałeś parę
małych programów i chcesz zrobić **prawdziwą grę**: taką, w którą da się zagrać od menu do ekranu zwycięzcy.

Nie zaczynamy od pustej kartki. Zaczynamy od **pudełka z grą planszową** – tak, jak robią to zawodowcy,
kiedy przenoszą planszówkę na komputer. Pudełko jest ograniczeniem (wszystko trzeba policzyć na kartce,
przesunąć ręką, rzucić kością), a komputer jest uwolnieniem (liczy za nas, pilnuje zasad, gra za
przeciwników). Cała sztuka polega na tym, żeby wiedzieć, **co z pudełka przepisać, co uprościć, a co
wyrzucić**.

Przykładem jest gra **Kupcy Mgławicy** – kosmiczna gra handlowa zaprojektowana od zera na potrzeby tej
książki. Inspiracją był klasyczny gatunek planszowych gier o handlu w kosmosie (ich wzorcowym przedstawicielem
jest *Star Trader* z 1982 roku, w Polsce wydany jako *Gwiezdny Kupiec*). Od klasyka pożyczamy tylko
**pomysły na mechaniki** – rynek, który reaguje na handel, reputację, przemyt. Plansza, karty, zasady,
nazwy i grafiki są nasze. Dlaczego to ważne, opowiada rozdział 1.

Gra działa w silniku **MiniSharpNX** (język podobny do C#), uruchamiasz ją w **Studiu PC**, a gotową paczkę
wysyłasz na **Nintendo Switch**.

| | |
|---|---|
| Kod gry | `gry/KupcyMglawicy/` (w repozytorium MiniSharpNX) |
| Narzędzia do grafik | `gwiezdny kupiec/narzedzia/` |
| Ta książka | `gry/Poradniki/poradniki/kupcy-mglawicy/` (czytnik: gra Poradniki) |

![Plansza gry](obrazy/handel.jpg)

## Spis treści

1. [Okiem programisty: co jest w pudełku](01-pudelko.md) – rozkładamy planszówkę na dane, stan, zasady i widok
2. [Projekt: upraszczamy i wymyślamy od nowa](02-projekt.md) – z 8 faz robimy 3, z kalkulatora – jedną tabelkę
3. [Zasady gry Kupcy Mgławicy](03-zasady.md) – instrukcja (można w nią zagrać nawet na papierze)
4. [Dane: pudełko w plikach JSON](04-dane.md) – plansza i karty jako dane, nie kod
5. [Zasady w kodzie](05-zasady-w-kodzie.md) – model partii, handel, szlaki i przeszukiwanie grafu
6. [Mistrz gry: pętla i maszyna stanów](06-maszyna-stanow.md) – kto teraz gra i na co czekamy
7. [Plansza w rzucie izometrycznym](07-izometria.md) – jedna para wzorów i kolejność rysowania
8. [Interfejs na pad, dotyk i mysz](08-interfejs.md) – przyciski, fokus, nawigacja krzyżakiem
9. [Przeciwnik komputerowy](09-si.md) – prosta SI, która gra uczciwie i znajduje dziury w zasadach
10. [Grafika: lokalne AI, darmowe paczki i skrypty](10-grafika.md) – Flux, Kenney, Python
11. [Ze Studia na konsolę](11-switch.md) – testy, zrzuty ekranu, eksport na Switcha
12. [Co dalej: zadania](12-zadania.md) – rozbudowa gry krok po kroku

**Część druga: głębsze zasady**

13. [Projektowanie trudniejszych zasad](13-projektowanie-zasad.md) – decyzje, przepływy pieniądza, hamulce; fabryki na papierze
14. [Fabryki w kodzie i 1000 partii w kilka sekund](14-fabryki.md) – od danych do SI, balans symulacją
15. [SI, która myśli dalej, i prompty do grafik](15-si-i-prompty.md) – planowanie, Monte Carlo, jak pisać prompty

## Jak czytać

Czytaj po kolei, z otwartym kodem obok. Każdy rozdział kończy się krótką sekcją **„Spróbuj sam”** –
to nie są zadania na ocenę, tylko najszybszy sposób, żeby kod stał się Twój.

Kod jest pisany po polsku (nazwy klas i zmiennych), bo czytasz go po polsku. API silnika (`Gfx`, `Input`,
`Random`) jest po angielsku – tak jak w Unity czy MonoGame.
