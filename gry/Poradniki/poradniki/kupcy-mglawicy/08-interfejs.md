# Rozdział 8. Interfejs na pad, dotyk i mysz

Na Switchu gracz trzyma pad (albo dotyka ekranu), na PC – mysz. Gra planszowa to głównie **wybieranie**:
planeta, towar, karta, „koniec tury”. Potrzebujemy przycisków, które działają tak samo w każdym przypadku.

## Tryb natychmiastowy

Zamiast tworzyć obiekty przycisków i pamiętać o ich usuwaniu, co klatkę **ogłaszamy**, jakie przyciski
są na ekranie:

```csharp
if (Ui.Klik("kup_" + id, x, y, 62, 36, "Kup", Gra.MozeKupic(p, id))) Gra.Kup(p, id);
```

`Ui.Klik` dopisuje przycisk do listy tej klatki i zwraca `true`, jeśli właśnie go kliknięto. Gdy towar
zniknie z rynku, w następnej klatce po prostu nie ogłosimy przycisku – i go nie ma. Ostatni parametr
(`aktywny`) to wynik funkcji `MozeX` z zasad: nie wolno = przycisk wyszarzony.

`Draw` rysuje potem listę (`Ui.Rysuj`). Tak samo działa Dear ImGui, którego używa Studio.

## Fokus i krzyżak

Pad nie ma kursora, ma **fokus**: jeden przycisk jest podświetlony (żółta ramka), A go klika.
Krzyżak przenosi fokus na **najbliższy przycisk w danym kierunku**:

```csharp
float wprzod = px * dx + py * dy;                          // jak daleko w tę stronę
float bok = Mathf.Abs(px * dy) + Mathf.Abs(py * dx);       // jak bardzo w bok
if (wprzod <= 4) continue;                                 // nie w tę stronę
float d = wprzod + bok * 2;                                // w bok liczy się podwójnie
```

Dzięki temu nie trzeba nigdzie zapisywać „pod Kup jest Sprzedaj” – układ przycisków na ekranie *sam*
wyznacza nawigację. Planety na planszy też są przyciskami (`Ui.Obszar` – bez rysowania, bo rysuje je
`Plansza`), więc krzyżakiem przechodzisz z listy celów w panelu prosto na planetę.

Mysz po ruchu przejmuje fokus (przycisk pod kursorem), dotyk klika od razu. Trzy urządzenia, jeden kod.

## Warstwy

Gdy otwarta jest Giełda kontraktów albo okno z kośćmi, przyciski pod spodem nie mogą reagować.
Każdy przycisk ma `Warstwa` (0 – panel, 1 – nakładka, 2 – okno), a przyciski z niższych warstw ogłaszamy
jako nieaktywne. Fokus sam „spada” na najwyższą warstwę.

## Panel to zdjęcie stanu

Panel boczny nie ma własnych danych. Co klatkę odczytuje stan: kto gra, ile ma kasy, ceny w porcie,
ładownia, kontrakty. Nie ma więc ryzyka, że panel pokaże stare liczby – częsty błąd, gdy ktoś
„aktualizuje napis” ręcznie po każdej zmianie.

## Menu: kto siedzi przy stole

Planszówka zaczyna się od pytania „ile nas jest?”. W grze komputerowej dochodzi drugie: „ilu przeciwników
dołożyć?”. Menu ma dwa liczniki ze strzałkami `<` `>`: **gracze przy padzie** (1–4, grają na zmianę jednym
padem – „gorące krzesło”) i **rywale komputerowi** (0–3). Razem przy stole siedzi 2–4 kupców, więc przyciski,
które złamałyby tę zasadę, są wyszarzone. Napis nad listą mówi wprost, w co zagrasz:
*„Solo: Ty kontra 3 kupców SI”*. Liczba graczy to nie szczegół techniczny, tylko **pierwsza decyzja gracza** –
dlatego jest duża i na środku, a nie schowana w opcjach.

![Menu](obrazy/menu.jpg)

## Podręcznik w grze

Instrukcja planszówki leży w pudełku. Na konsoli nikt nie szuka PDF-a, więc instrukcja jest **w grze**:
przycisk „Podręcznik” w menu i w panelu otwiera 15 stron przewijanych L / R. Treść leży w
`dane/podrecznik.json` (tytuł, tekst, opcjonalny obrazek), a `Podrecznik.cs` tylko ją rysuje i zawija
linie. Pisząc ją, opisujemy zasady **językiem interfejsu**: nie „przesuń żeton ceny o pole”, tylko
„żeton ceny pod planetą zmieni kolor na zielony”. Instrukcja z pudełka mówi, co robią ręce gracza;
podręcznik w grze mówi, gdzie patrzeć i co nacisnąć.

![Podręcznik](obrazy/podrecznik.jpg)

![Giełda kontraktów](obrazy/gielda.jpg)

## Spróbuj sam

Dodaj obsługę przycisków L/R: L = sprzedaj 1 sztukę towaru pod fokusem, R = kup 1 sztukę. Gdzie
najlepiej wstawić ten kod, żeby nie zepsuć warstw?
