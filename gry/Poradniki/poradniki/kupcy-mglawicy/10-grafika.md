# Rozdział 10. Grafika: lokalne AI, darmowe paczki i skrypty

Gra ma trzy źródła grafik, każde do czego innego:

| Co | Skąd | Dlaczego tak |
|---|---|---|
| planety, tło, ilustracje kart, ikony towarów, obraz tytułowy | **Flux schnell** w lokalnym ComfyUI | unikalne, „malarskie”, pasują do kart |
| statki (rzut izometryczny), kości | **Kenney** (licencja CC0) | spójne, gotowe rzuty, wolno używać bez ograniczeń |
| plansza (romby, szlaki, siatka), panel, przyciski | **rysowane w kodzie** (`Gfx.Quad`, `Gfx.Line`) | skaluje się, animuje i zmienia kolor za darmo |

## Najpierw prototyp z zastępstwami

Grafiki powstawały **równolegle** z kodem, a gra działała od pierwszej minuty. Sztuczka jest w `Obrazy.cs`:

```csharp
static void Laduj(string klucz, string plik)
{
    if (File.Exists(plik)) mapa[klucz] = Gfx.LoadImage(plik);
    else Brakuje.Add(plik);
}
```

a każde rysowanie ma plan B:

```csharp
if (!Obrazy.Srodek("planeta_" + u.Id, x, y - unos, 0.85f)) Gfx.Circle(x, y - unos, 42, u.Def.Kolor);
```

Bez ikony towaru gra rysuje kolorowe kółko z literą („R” dla Rudy). Brak grafiki nie blokuje pracy.

## Generowanie: Flux przez API ComfyUI

ComfyUI ma proste API HTTP: wysyłasz graf węzłów jako JSON (`POST /prompt`), czekasz (`GET /history/<id>`),
pobierasz obraz (`GET /view`). Skrypt `narzedzia/generuj_flux.py` czyta listę obrazów:

```json
{"nazwa":"planeta_kuznia","prompt":"a single small alien planet with orange rocky surface and glowing lava cracks, centered, fully visible sphere, isolated on pure black background, digital painting, board game art","w":512,"h":512,"seed":7}
```

Dobre podpowiedzi (prompty) do zasobów gry mają stały schemat:

- **jeden obiekt, wyśrodkowany** (`a single ..., centered`),
- **na czarnym tle** (`isolated on pure black background`) – łatwo go potem wyciąć,
- **wspólny styl** dla całej serii (`digital painting, board game art`),
- **`no text`** w ilustracjach – modele lubią wstawiać bełkot zamiast napisów,
- stały `seed` – ten sam prompt da ten sam obraz, możesz wrócić do wersji, która ci się podobała.

Na karcie RTX 3050 (6 GB) jeden obraz to ok. 70–90 s (Flux schnell, 4 kroki, model w GGUF).
22 obrazy liczą się w tle, a ty w tym czasie piszesz kod.

## Obróbka: Python i Pillow

`narzedzia/przygotuj_grafiki.py` zamienia surowe obrazy w zasoby gry:

- **Planety**: wycięcie z czarnego tła maską **koła**. Prosta przezroczystość „z jasności” zjadłaby
  ciemną, nocną stronę planety. Ale uwaga: Zenit ma pierścień, a Iglica anteny – koło dopasowane do
  wszystkiego, co jasne, wyszło za duże i złapało czarne tło. Rozwiązanie: kulę znajdujemy po
  **otwarciu morfologicznym** (`MinFilter`, potem `MaxFilter` – cienkie pierścienie i anteny znikają),
  a przezroczystość to *suma* koła kuli i jasnych detali. Ten błąd zauważył pierwszy tester gry,
  a nie autor – pokazuj grę ludziom wcześnie.
- **Ikony i rozbity księżyc**: przezroczystość z jasności (`(v - 14) * 6`) z lekkim rozmyciem krawędzi.
- **Ilustracje kart, tło**: przycięcie do docelowych proporcji, zapis w JPG (kilka razy mniejszy plik).
- **Statki Kenney**: przycięcie pustych marginesów (`getbbox`) i zmniejszenie do 120 px szerokości.

Zasada: **gra nie skaluje wielkich obrazów co klatkę**. Każdy obraz ma od razu taki rozmiar, w jakim
jest rysowany. Na Switchu to oszczędza pamięć i czas ładowania.

## Licencje

- Kenney: CC0 – wolno wszystko, podziękowanie mile widziane.
- Obrazy z Flux schnell (licencja Apache 2.0): używasz ich swobodnie we własnej grze.
- Materiały z innych gier (skany planszy, żetonów) – **nie**. Nawet jeśli masz pudełko na półce.

## Spróbuj sam

Wygeneruj ósmą planetę do układu z zadania w rozdziale 4: dopisz wpis do `lista_grafik.json`,
uruchom generator i skrypt przygotowania. Gra podmieni kółko na planetę bez zmiany kodu.
