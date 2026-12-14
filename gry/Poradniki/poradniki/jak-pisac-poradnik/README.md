# Jak napisać poradnik
### Format plików, który czyta Poradniki (i dział Help w Studiu)

Poradnik to **folder** w `poradniki/`. Nazwa folderu to tylko identyfikator (bez spacji i polskich znaków);
tytuł, który widać w bibliotece, czytnik bierze z pierwszego nagłówka `#` w pliku `README.md`.

| Plik | Co zawiera |
|---|---|
| `README.md` | strona tytułowa: tytuł, podtytuł `###`, wstęp i spis treści |
| `01-cos.md`, `02-cos.md`… | rozdziały, każdy zaczyna się nagłówkiem `#` |
| `obrazy/` | obrazki JPG albo PNG |

## Spis treści

Spis to zwykłe odnośniki w `README.md`, np. `1. [Dane w JSON](04-dane.md) – opis`. Czytnik bierze je
w tej kolejności. Odnośnik do pliku, którego nie ma, pokazuje w spisie jako **BRAK pliku** – nic nie
znika po cichu. Gdy `README.md` nie ma żadnych odnośników, rozdziałami są wszystkie pliki `.md` po kolei.

## Co umie czytnik

- nagłówki `#`, `##`, `###`
- akapity (kolejne linie łączą się w jeden akapit, pusta linia zaczyna nowy)
- **pogrubienie** `**tak**`, *kursywa* `*tak*`, `kod` w odwrotnych apostrofach, [odnośniki](README.md)
- listy `- punkt` i `1. punkt`, z wcięciem o 3 spacje dla podpunktów
- bloki kodu między liniami z trzema odwrotnymi apostrofami; komentarz `//` robi się szary
- tabele `| a | b |` z linią `|---|---|` pod nagłówkiem
- obrazki w osobnej linii: `![podpis](obrazy/plik.jpg)` – brakujący plik widać jako **BRAK obrazka**
- cytaty `> tekst` i pozioma linia `---`

> Czytnik nie jest pełnym Markdownem. Czego nie zna, pokazuje jako zwykły tekst – lepiej zobaczyć
> gwiazdkę niż zgubić zdanie.

## Pisz pod ekran konsoli

Tekst ma domyślnie 22 px, a czytelnik zmienia go przyciskami ZL / ZR (16–34 px). Czytnik sam dzieli rozdział
na strony, więc nie musisz liczyć linii. Ale:

- krótkie akapity czyta się na telewizorze lepiej niż ściany tekstu,
- linie kodu do ok. 90 znaków – dłuższe są cięte po znakach,
- obrazek ma 1280×720 albo mniej; czytnik go zmniejsza, nigdy nie powiększa.

## Sterowanie w czytniku

| Pad | Dotyk / mysz | Co robi |
|---|---|---|
| R, →, ↓, A | prawa część ekranu | następna strona (na końcu: następny rozdział) |
| L, ←, ↑ | lewa część ekranu | poprzednia strona |
| ZR / ZL | A+ / A− na pasku | większe / mniejsze litery |
| B | Spis na pasku | spis treści, potem biblioteka |
