# Dźwięk i muzyka

Gra bez dźwięku jest jak film bez fonii. Klasa `Audio` gra efekty (strzał, skok, moneta), muzykę w tle i proste tony,
które robi sama – bez żadnego pliku.

## Efekty z plików

```cs
class Gra
{
    static int skok, moneta;

    static void Main()
    {
        skok = Audio.Load("skok.wav");
        moneta = Audio.Load("moneta.ogg");
    }

    static void Update()
    {
        if (Input.Pressed(Btn.A)) Audio.Play(skok);
        if (Input.Pressed(Btn.B)) Audio.Play(moneta, 0.5f);          // ciszej
    }
}
```

- `Audio.Load("plik")` wczytuje plik **raz**, w `Main`, i oddaje jego numer – tak jak `Gfx.LoadImage`. Plik leży
  w folderze programu (albo projektu). Działają **WAV** i **OGG**; ten sam plik wczytany drugi raz daje ten sam numer.
- `Audio.Play(d)` gra od początku. Ten sam dźwięk może grać kilka razy naraz (np. seria strzałów).
- `Audio.Play(d, głośność, wysokość)` – głośność 1 = normalnie, wysokość 1 = normalnie, 2 = oktawę wyżej i dwa razy
  szybciej. Mała losowość brzmi naturalniej: `Audio.Play(krok, 1, 0.9f + Random.Float() * 0.2f)`.
- `Audio.PlayLoop(d)` gra w kółko (silnik, deszcz), `Audio.Stop(d)` zatrzymuje wszystkie kopie tego dźwięku,
  `Audio.StopAll()` – wszystkie efekty.
- `Audio.Playing(d)` mówi, czy dźwięk jeszcze gra, `Audio.Length(d)` – ile trwa w sekundach.

Naraz gra do 31 efektów; gdy wszystkie są zajęte, najstarszy ustępuje nowemu.

## Muzyka

```text
static void Main()
{
    Audio.Music(Audio.Load("muzyka.ogg"), 0.6f);
}
```

Muzyka gra w pętli na osobnym kanale: `Audio.StopAll()` jej nie wyłącza, robi to `Audio.StopMusic()`. Nowa muzyka
zastępuje starą, ta sama – gra dalej (zmienia się tylko głośność). Muzykę trzymaj w **OGG**: minuta WAV to ok. 10 MB,
minuta OGG – ok. 1 MB. Program wczytuje cały plik do pamięci, więc długie utwory chwilę się ładują.

`Audio.Volume(0.5f)` zmienia głośność wszystkiego naraz (np. suwak w menu gry).

## Tony bez plików

```text
Audio.Tone(440, 0.2f);                          // la, 0,2 sekundy
Audio.Tone(880, 0.1f, 0.5f);                    // wyżej i ciszej
Audio.Tone(120, 0.3f, 1, Wave.Noise);           // szum: wybuch, uderzenie
```

Kształt fali zmienia barwę: `Wave.Square` (kwadrat, jak stare konsole – domyślny), `Wave.Sine` (miękki sinus),
`Wave.Triangle`, `Wave.Saw` (ostra piła), `Wave.Noise` (szum). Kilka tonów jeden po drugim (np. co kilka klatek
w `Update`) to już melodia albo efekt „podniesienia monety”. Gotowe pianinko z melodią: przykład `Dzwieki`.

## Gdzie szukać dźwięków

Darmowe efekty i muzykę (licencja CC0 – wolno wszystko) mają m.in. kenney.nl (paczki „Audio”) i opengameart.org.
Własne efekty zrobisz w darmowym jsfxr (w przeglądarce) albo nagrasz i przytniesz w Audacity (Eksport → OGG).

> **Dla zaawansowanych:** wszystko miesza sama biblioteka (48 000 próbek na sekundę, stereo), więc dźwięk brzmi tak
> samo na Switchu i na PC. Pliki o innej częstotliwości są przeliczane w locie, plik mono gra na obu kanałach.
