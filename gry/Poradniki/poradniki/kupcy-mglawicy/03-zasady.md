# Rozdział 3. Zasady gry Kupcy Mgławicy

To jest pełna instrukcja. Napisaliśmy ją **przed** kodem i każdy akapit ma swoją funkcję w pliku
`Zasady.cs`. Gdy zasady i kod się rozjadą, poprawiasz oba. Te zasady da się też rozegrać na papierze:
wystarczy plansza, kość i kartka.

## Cel gry

Po **10 cyklach** wygrywa gracz z największym **majątkiem**:

> majątek = kredyty + wartość ładunku (po najniższej cenie w sektorze) + połowa ceny ulepszeń
> + 25 × reputacja

## Elementy

- **Plansza**: 7 układów gwiezdnych połączonych 11 szlakami. Każdy układ ma: rynek (2–5 towarów z cenami),
  **ochronę** (0–4, siła policji) i czasem **stocznię** (Zenit, Iglica).
- **Szlaki** mają **ryzyko**: 0 (niebieski), 1 (pomarańczowy, „!”), 2 (czerwony, „!!”).
- **Towary**: Lód, Ruda, Żywność, Chipy i nielegalny **Pył Snów**.
- **Statek** każdego gracza: ładownia 8, zasięg 2 skoki. Start: 150 kr, reputacja 3.
- **Karty Wieści** (14) i **karty Kontraktów** (12, trzy leżą odkryte na Giełdzie).

## Przebieg cyklu

1. **Wieści.** Odkryj kartę Wieści i wykonaj jej efekt (zmiana ceny, burza zamyka szlak, obława,
   piraci, dotacja…).
2. **Tury graczy** w kolejności od **najbiedniejszego** do najbogatszego (remis – kolejność stała).
   Tura składa się z:
   1. **Lotu**: przeleć do układu w zasięgu (po otwartych szlakach) **albo zostań** na miejscu.
      Lecisz najkrótszą drogą; przy remisie – bezpieczniejszą.
      - Na każdym szlaku z ryzykiem *R* rzuć k6: wynik **≤ R** = **napad piratów** – tracisz 1/3 każdego
        towaru (zaokrąglając w górę); z pustą ładownią płacisz 20 kr okupu. **Osłony**: ryzyko −1.
      - Po przylocie, jeśli wieziesz **Pył Snów** do układu z ochroną *O* > 0, rzuć k6:
        wynik **≤ O** = **wpadka**: tracisz cały Pył, płacisz 60 kr grzywny, reputacja −2.
        **Skrytka**: ochrona −2. Karta Obława: ochrona +1 w tym cyklu.
   2. **Handlu** w układzie, w którym jesteś (w dowolnej kolejności, ile chcesz):
      - **kup** sztukę towaru za cenę rynku (potrzebne miejsce w ładowni),
      - **sprzedaj** sztukę za cenę rynku **minus 1** (marża portu),
      - **weź kontrakt** z Giełdy (najwyżej 1 na turę, najwyżej 2 w ręce, wymaga reputacji),
      - **oddaj kontrakt**, jeśli to jego układ docelowy,
      - **kup ulepszenie** (tylko w stoczni, każde raz),
      - **zbuduj fabrykę** albo **odbierz** towar z własnej fabryki (patrz niżej).
3. **Rynek.** Dla każdego rynku: rzut **2k6 + popyt** (popyt = połowa sztuk kupionych minus sprzedanych
   w tym cyklu), zmiana ceny z tabeli:

   | 2k6 + popyt | ≤4 | 5–6 | 7 | 8–9 | ≥10 |
   |---|---|---|---|---|---|
   | zmiana ceny | −2 | −1 | 0 | +1 | +2 |

   Do tego cena wraca do **bazowej**: jeśli jest od niej niższa o 3 lub więcej, +1; wyższa o 3 lub więcej, −1.
   Ceny nie wychodzą poza zakres towaru (np. Lód 4–20).
4. **Koniec cyklu.** Kontraktom ubywa 1 cykl terminu; przeterminowany wraca do talii, reputacja −1.
   Każda fabryka dokłada produkcję do swojego magazynu.
   Szlaki zamknięte przez burzę otwierają się. **Fundusz Gildii**: kto ma mniej niż 30 kr i pustą
   ładownię, dostaje 40 kr i traci 1 reputację.

## Handel i ceny

Każde **2 kupione** sztuki towaru w układzie podnoszą jego cenę o 1, każde **2 sprzedane** obniżają o 1.
Wykupienie całego zapasu taniej rudy zrobi więc z niej rudę coraz droższą – dla ciebie i dla innych.

## Kontrakty

Karta: towar, liczba sztuk, układ docelowy, nagroda (kr + reputacja), termin (cykle), wymagana reputacja.
Kontrakt oddajesz **tylko w turze, w której przyleciałeś do celu**, i **tylko przywiezionym towarem**
(sztuki kupione w tej turze na miejscu się nie liczą).

## Ulepszenia (stocznia)

| Ulepszenie | Cena | Efekt |
|---|---|---|
| Ładownia +4 | 120 | ładownia 12 |
| Silnik skokowy | 160 | zasięg 3 |
| Osłony | 90 | ryzyko szlaków −1 |
| Skrytka | 80 | ochrona przy kontroli −2 |

## Fabryki

| Układ | Towar | Cena budowy | Produkcja na cykl |
|---|---|---|---|
| Kuźnia | Ruda | 130 | 2 |
| Ogród | Żywność | 120 | 2 |
| Lodowiec | Lód | 110 | 2 |
| Iglica | Chipy | 160 | 2 |
| Wrak | Pył Snów | 120 | 1 |

- W układzie może stać **jedna** fabryka – kto pierwszy, ten buduje. Gracz ma najwyżej **2** fabryki.
  W ostatnim cyklu budować nie wolno.
- Na koniec cyklu fabryka dokłada produkcję do **magazynu** (najwyżej 6 sztuk; nadwyżka przepada).
- Właściciel w swoim układzie **odbiera** towar do ładowni (tyle, ile się zmieści). Odebrany towar liczy się
  jak kupiony na miejscu: w tej turze nie odda się nim kontraktu do tego układu.
- Na koniec gry fabryka jest warta **połowę ceny budowy**, a towar w magazynie – jak ładunek.

## Słowniczek do kodu

| Zasada | Funkcja w `Zasady.cs` |
|---|---|
| przygotowanie partii | `Gra.Nowa` |
| kolejność tur | `Gra.UstalKolejnosc` |
| zasięg, najkrótsza droga | `Gra.Odleglosci`, `Gra.Droga`, `Gra.Osiagalne` |
| napad piratów | `Gra.Skok`, `Gra.Napad` |
| kontrola celna | `Gra.Kontrola` |
| kupno, sprzedaż | `Gra.Kup`, `Gra.Sprzedaj`, `Rynek.Kupiono`, `Rynek.Sprzedano` |
| kontrakty | `Gra.WezKontrakt`, `Gra.MozeDostarczyc`, `Gra.Dostarcz` |
| stocznia | `Gra.Ulepsz` |
| fabryki | `Gra.Zbuduj`, `Gra.Odbierz`, `Gra.Produkcja` |
| karta Wieści | `Gra.Wiesci`, `Gra.ZastosujWiesci` |
| faza rynku | `Gra.FazaRynku`, `Gra.ZmianaZTabeli` |
| koniec cyklu, Fundusz | `Gra.KoniecCyklu` |
| punktacja | `Gra.Majatek` |
