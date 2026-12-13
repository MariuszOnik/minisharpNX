# Poradnik: edytor map i skrypty obiektów

Ten rozdział prowadzi krok po kroku od pustej mapy do działającej gry, w której obiekty mają własne zachowanie:
drzwi otwierane dźwignią, strefy, które coś włączają, automat, który oddaje colę, i właz zamknięty na klucz.
Rozdział 34 opisuje bibliotekę `IsoMapa` od strony samego kodu. Tu jest całość: edytor, skrypty i to, jak je łączyć.

> Wszystkie przykłady pochodzą z projektu TestSkryptow. Możesz go otworzyć w Studio, uruchomić i podejrzeć gotowy kod.

## 1. Jak to jest poukładane

Gra z mapą to **projekt**, czyli folder z kilkoma rzeczami:

- `Program.cs` – główny program gry: wczytuje mapę, rusza postacią, rysuje napisy. Edytor map tego pliku nie rusza.
- `mapy/<nazwa>/mapa.json` – mapa: co stoi gdzie, jaki ma skrypt i jakie właściwości.
- `mapy/<nazwa>/iso.json` i obrazki `arkusz_*.png` – kafle użyte na tej mapie (edytor robi je sam przy zapisie).
- `skrypty/*.cs` – skrypty obiektów, po jednej klasie w pliku. Tworzysz je z edytora map.
- `zdarzenia.json`, `zmienne.json` i `skrypty/Nazwy.cs` – nazwy zdarzeń i zmiennych gry (przykład 10 w części 8a).
- `Skrypty.cs` – lista skryptów (nazwa → klasa). **Pisze go edytor przy każdym „Graj”**, nie zmieniaj go ręcznie.
- `start.json` – gdzie zaczyna gracz. Też pisze go edytor.

Na mapie leżą **obiekty**: kafle podłogi, ściany, meble i strefy. Zwykły kafel tylko się rysuje i blokuje drogę.
Obiekt ze **skryptem** to już obiekt klasy, którą napiszesz, i może robić, co zechcesz.

## 2. Edytor map – pierwsze kroki

Edytor otwierasz w Studio: **Menu → Edytor mapy**. Po lewej jest widok mapy, po prawej panel, a pod widokiem paleta kafli.

- **Mapa: nazwa ▼** – lista map projektu. Tu jest też **+ Nowa mapa**.
- **Przesuwanie widoku** – przeciągnij palcem albo myszą. Bez zaznaczenia krzyżak też przesuwa widok.
- **Zoom** – przyciski **−** i **+** w panelu albo kółko myszy.
- **Widok: Sprajty / Pudla / Oba** – obrazki, same pudełka obiektów albo jedno i drugie. Pudełka pomagają zrozumieć,
  co gdzie stoi i co z czym koliduje.
- **Zapisz** – gwiazdka przy „Zapisz *” znaczy, że są niezapisane zmiany. Stara wersja zostaje w `mapa.json.bak`.
- **Cofnij** – cofa ostatni ruch, postawienie albo usunięcie.

### Stawianie kafli

1. Wybierz **Kategorię** pod widokiem, na przykład ściany albo meble.
2. Stuknij kafel w palecie. Jest teraz **w ręce**: widzisz go półprzezroczystego na mapie.
3. Przesuń go krzyżakiem albo stuknij miejsce na mapie.
4. **Postaw**. Kafel w ręce zostaje, więc możesz stawiać dalej. **Anuluj (odloz)** odkłada go.

- **Prostokat od tu** zaznacza róg. Przesuń kafel i **Postaw prostokat** wypełnia cały prostokąt, na przykład podłogę.
- **Grawitacja: tak** – postawiony kafel opada na to, co jest pod nim, więc nic nie wisi w powietrzu.
- **Z −** i **Z +** – w dół i w górę, na przykład półka na ścianie.

### Zaznaczanie i przesuwanie

Stuknij obiekt na mapie, a zaznaczy się na pomarańczowo. Panel pokaże jego nazwę, położenie `X Y Z` i pudełko.

- Krzyżak przesuwa zaznaczony obiekt o **Krok**: „Sprajt” to jego własny rozmiar, a liczba to stały krok.
- **Przesuw: z blokada** zatrzymuje obiekt przy sąsiedzie. **Przesuw: swobodny** przenosi go przez inne, a jeśli
  po odznaczeniu z czymś koliduje, wraca na miejsce.
- **Odznacz**, **Usun**.

### Przydatne przełączniki

- **Przekroj: tak** chowa to, co jest wysoko nad miejscem pracy (sufity, dachy), żeby było widać wnętrza.
- **Niewidz.** pokazuje niewidzialne kafle FT (Invisible Tile), które w grze tylko blokują drogę.
- **Chodzenie: postac N** pokazuje, gdzie postać danej wielkości może stanąć (kolorowe obszary) i gdzie nie (czerwone).
- **Start gracza: ustaw / zmien** – stuknij miejsce, w którym gra ma postawić gracza. To jest flaga START.
- **▶ Graj** zapisuje mapę (najpierw zapyta) i uruchamia grę na tej mapie. **Stop** wraca do edytora.

## 3. Pierwszy skrypt

Zaznacz obiekt, na przykład terminal, i w panelu stuknij **Skrypt: brak ▼**. Rozwinie się lista:

- **(brak)** – zwykły kafel.
- **Drzwi (gotowy)** – gotowy skrypt drzwi: otwierają się i zamykają.
- Twoje skrypty z folderu `skrypty/`.
- **+ Nowy skrypt** – wpisz nazwę, na przykład `Terminal`. Edytor utworzy `skrypty/Terminal.cs` z szablonem.

Na mapie obiekt ze skryptem ma czerwoną ramkę i podpis z nazwą skryptu. **Edytuj kod** otwiera jego plik w edytorze kodu.

Szablon wygląda mniej więcej tak:

```
using IsoMapa;

class Terminal : MapObject
{
    public override void OnUse()
    {
        Game.Say("Terminal: uzyto");
    }
}
```

`class Terminal : MapObject` znaczy, że terminal jest obiektem mapy, ale z własnym zachowaniem. Nadpisujesz tylko
te metody, których potrzebujesz. Resztę robi silnik.

> Jeden skrypt możesz dać wielu obiektom. Każdy z nich to osobny obiekt tej klasy z własnymi polami: dziesięć lamp
> ze skryptem Lampka miga niezależnie.

## 4. Kiedy silnik woła Twoje metody

- `Start()` – raz, zanim obiekt pierwszy raz się zaktualizuje. Tu ustawiasz stan początkowy i zapisujesz się na zdarzenia.
- `Update()` – co klatkę, 60 razy na sekundę. Tylko do rzeczy, które naprawdę dzieją się w czasie: miganie, ruch, odliczanie.
- `OnUse()` – gracz kliknął obiekt, **podszedł do niego** i go użył (albo nacisnął A przy obiekcie).
- `OnTouch()` – stuknięcie w obiekt, bez podchodzenia.
- `OnNear()` / `OnFar()` – gracz podszedł bliżej niż `Range` pól (domyślnie 6) albo się oddalił. Raz przy przekroczeniu
  progu, nie co klatkę.
- `OnEnter()` / `OnExit()` – gracz wszedł w pudełko obiektu albo z niego wyszedł. Głównie dla stref (rozdział 7).
- `OnHoverIn()` / `OnHoverOut()` – kursor najechał na obiekt albo z niego zjechał. Na przykład do podświetlenia.
- `Draw()` – własne rysowanie. Domyślnie rysuje sprajt (`DrawSprite()`), a po nim możesz dorysować coś swojego.
- `Description()` – napis pod kursorem. Domyślnie bierze właściwość `opis` (rozdział 5).
- `CursorIcon()` – ikona pod kursorem. Domyślnie bierze właściwość `kursor`.

Przykład: krzesło, którego opis zmienia się ze stanem:

```
class Krzeslo : MapObject
{
    int ile;

    public override void OnUse()
    {
        ile++;
        Game.Say("Siadasz na chwile");
    }

    public override string Description() { return ile == 0 ? "Krzeslo" : "Krzeslo (siedziales " + ile + " x)"; }
    public override string CursorIcon() { return "use"; }
}
```

## 5. Właściwości – teksty z edytora dla skryptu

Zaznacz obiekt i przewiń panel do **Wlasciwosci (Prop)**. To pary klucz–wartość zapisane w mapie, które skrypt czyta
przez `Prop("klucz")`. Dzięki nim jeden skrypt obsłuży wiele różnych obiektów: kod jest ten sam, a każdy obiekt ma inne dane.

Gotowe klucze mają swoje przyciski:

- **+ nazwa** – nazwa obiektu, po której inne skrypty go znajdą (rozdział 9). Edytor sam proponuje wolną nazwę,
  na przykład `drzwi_1`. Jeśli ta sama nazwa jest u dwóch obiektów, panel pokaże to na czerwono.
- **+ opis** – napis pod kursorem w grze.
- **+ kursor** – ikona pod kursorem. Wybierasz z przycisków: `use` (zębatka), `look` (oko), `talk` (dymek),
  `door` (drzwi), `locked` (kłódka), `go` (strzałka).
- **+ cel** – nazwa innego obiektu, na przykład drzwi, które ma otwierać dźwignia. Panel podpowiada listę nazw z tej
  mapy, a nieistniejącą nazwę pokaże na czerwono.
- **+ inna wlasciwosc** – dowolny własny klucz, na przykład `mapa` = `piwnica` albo `puszek` = `3`.

Stuknij właściwość, żeby zmienić wartość (na konsoli otworzy się klawiatura). **x** usuwa właściwość.

W skrypcie:

```
string dokad = Prop("mapa");                // "" gdy nie ma
string ile = Prop("puszek", "3");           // z wartością domyślną
int n = int.Parse(Prop("puszek", "3"));
```

> Właściwości to zawsze tekst. Liczbę zamieniasz sama: `int.Parse(...)`, `float.Parse(...)`.

## 6. Obiekt od środka – co masz w skrypcie

Położenie i wielkość:

- `X`, `Y`, `Z` – miejsce obiektu na mapie, w polach. Możesz je zmieniać wprost (`Z += 10`), a obiekt naprawdę się przesunie.
- `Position` – to samo jako `Vector3`: `Vector3 p = Position;` albo `Position = new Vector3(10, 4, 0);`.
- `MoveTo(x, y, z)`, `MoveBy(dx, dy, dz)` – przesunięcie.
- `Size` – wymiary pudełka (x, y, z), `Center` – środek podstawy.
- `DistanceTo(innyObiekt)` – ile pól dzieli dwa pudełka (0 = stykają się). Działa też z punktem: `DistanceTo(new Vector3(5, 5, 0))`.

Wygląd i zachowanie:

- `IsVisible` – czy obiekt się rysuje. `IsVisible = false` chowa go, ale skrypt dalej działa.
- `IsShown` – czy jest widoczny w tej chwili (może go zasłaniać dach).
- `IsWalkable` – `true`: przez obiekt da się przejść, na przykład otwarte drzwi. Po zmianie wołaj `Game.RecalcPaths()`.
- `SetSprite(komorka)` – inny obrazek z tego samego arkusza (na przykład wersja otwarta i zamknięta).
- `Range` – odległość dla `OnNear` / `OnFar`.

Informacje:

- `Name` – właściwość `nazwa`. `Script` – nazwa skryptu.
- `IsStatic` – zwykły kafel bez skryptu. `IsZone` – strefa.
- `Map` – mapa, na której stoi obiekt. `Sprite` – jego sprajt z katalogu, `Body` – pudełko w świecie.

Przykład: obiekt podskakuje, gdy gracz jest blisko.

```
class Podskok : MapObject
{
    float t;

    public override void Update()
    {
        if (DistanceTo(Game.Player) < 4) t += Time.Delta() * 6; else t = 0;
        Z = 1 + Mathf.Abs(Mathf.Sin(t)) * 3;
    }
}
```

## 7. Strefy – niewidzialne wyzwalacze

Strefa to puste pudełko bez obrazka. W grze jej nie widać, nie blokuje drogi i kursor jej nie łapie. Służy do
wykrywania, że gracz gdzieś wszedł: drzwi do następnej mapy, pułapka, napis „uważaj”, zmiana muzyki.

1. Odznacz wszystko i w panelu stuknij **+ Nowa strefa**. Na środku widoku pojawi się fioletowe pudełko 6 × 6 × 4.
2. Przesuń je krzyżakiem. Strefa przechodzi przez ściany i nic jej nie blokuje.
3. Zmień rozmiar przyciskami **−** i **+** przy **Szer. X**, **Dl. Y**, **Wys. Z**. Krok bierze się z ustawienia
   **Krok**: przy „Sprajt” to 6 pól w poziomie i 1 w pionie.
4. Daj jej skrypt, na przykład nowy `Wyjscie`.

```
class Wyjscie : MapObject
{
    public override void OnEnter() { Game.ChangeMap(Prop("mapa")); }
}
```

W panelu właściwości dodaj tej strefie `mapa` = `piwnica`. Gdy gracz w nią wejdzie, gra przejdzie na mapę z folderu
`mapy/piwnica` i postawi go na znaczniku START tamtej mapy.

> Strefa jest wysoka na 4 pola, żeby gracz idący po podłodze na pewno był „w środku”. Jeśli strefa leży na piętrze,
> ustaw jej Z na wysokości podłogi tego piętra.

## 7a. Kilka map – właz do piwnicy i drabina z powrotem

Gra może mieć wiele map. Każda to osobny folder w `mapy/`: w TestSkryptow są `mapy/sala` i `mapy/piwnica`.
Przejście robi jedno zdanie w skrypcie: `Game.ChangeMap("piwnica")`.

### Krok 1: nowa mapa

W edytorze map stuknij **Mapa: sala ▼ → + Nowa mapa**, wpisz `piwnica`, postaw podłogę i ściany, a potem
**Start gracza: ustaw** w miejscu, w którym gracz ma się pojawić po zejściu. **Zapisz**.

### Krok 2: skrypt przejścia – jeden na całą grę

Zamiast pisać osobny skrypt dla każdych drzwi i schodów, zrób jeden, który bierze cel z właściwości:

```
class Wyjscie : MapObject
{
    public override void OnUse() { Idz(); }
    public override void OnEnter() { Idz(); }      // gdy to strefa: wystarczy w nią wejść

    void Idz()
    {
        string mapa = Prop("mapa");
        if (mapa == "") { Game.Warn("Wyjscie bez wlasciwosci \"mapa\""); return; }
        if (Prop("x") == "") Game.ChangeMap(mapa);
        else Game.ChangeMap(mapa, float.Parse(Prop("x")), float.Parse(Prop("y")), float.Parse(Prop("z", "1")));
    }
}
```

### Krok 3: drabina w piwnicy

Postaw w piwnicy drabinę, daj jej skrypt `Wyjscie` i właściwości:

- `mapa` = `sala` – dokąd prowadzi.
- `x` = `39`, `y` = `27`, `z` = `1` – gdzie stanie gracz: tuż obok włazu, a nie na starcie sali.
  Bez `x`, `y` i `z` gracz stanie na znaczniku START tamtej mapy.
- `opis` = `Drabina: wyjscie do sali`, `kursor` = `go`.

Współrzędne odczytasz w edytorze: zaznacz obiekt obok miejsca, w którym ma stanąć gracz, i spójrz na `X Y Z` w panelu.

### Krok 4: właz w sali

Właz z części 10 (klucz spod krzesła) po otwarciu prowadzi na mapę z właściwości `mapa`:

```
public override void OnUse()
{
    if (otwarty) { Game.ChangeMap(Prop("mapa", "piwnica")); return; }
    if (!MamKlucz) { Game.Say("Zamkniete. Potrzebny klucz."); return; }
    otwarty = true;
    Sound.Play("trapdooropen", 0.8f);
}
```

W sali właz ma właściwość `mapa` = `piwnica`.

Zagraj: klucz spod krzesła → otwórz właz → użyj go jeszcze raz → jesteś w piwnicy. Drabina wraca do sali, obok włazu.

> Mapa, którą opuścisz, zostaje w pamięci. Po powrocie właz jest dalej otwarty, a obiekty są tam, gdzie je zostawiłeś.
> Zmienne z `Game.Set` i skrypty całej gry (`GameScript`) są wspólne dla wszystkich map, a licznik w rogu liczy dalej.

> Komputer w piwnicy ma ten sam skrypt `Lampka` co w sali. Słucha alarmu, ale tylko wtedy, gdy jego mapa jest wczytana.
> Mapa wczytuje się dopiero przy pierwszym wejściu, więc alarm włączony wcześniej go nie obudzi.

Kiedy przejście ma działać samo, bez klikania, na przykład przy wyjściu z miasta, zrób **strefę** (część 7) ze skryptem
`Wyjscie`. Wtedy działa `OnEnter`: gracz wchodzi w strefę i od razu jest na nowej mapie.

## 8. Zdarzenia – obiekty, które się nie znają

Czasem coś, co dzieje się w jednym obiekcie, powinno obchodzić inne: ktoś włączył alarm, więc lampy migają, licznik
liczy, a zadanie się odhacza. Terminal nie musi znać lamp. **Ogłasza zdarzenie**, a kto chce, ten słucha.

```
// terminal ogłasza
class Alarm : MapObject
{
    public override void OnUse()
    {
        Game.Say("Alarm!");
        Events.Emit("alarm", this);
    }
}

// lampa słucha
class Lampka : MapObject
{
    float miga;

    public override void Start() { On("alarm", d => miga = 3); }

    public override void Update()
    {
        if (miga > 0) miga -= Time.Delta();
        IsVisible = miga <= 0 || (int)(miga * 6) % 2 == 0;
    }
}
```

- `Events.Emit("nazwa", dane)` – ogłasza zdarzenie. Dane to cokolwiek, najczęściej `this` (kto ogłasza).
- `On("nazwa", d => ...)` w skrypcie obiektu – słuchaj, dopóki ten obiekt jest na mapie. Gdy obiekt zniknie, przestaje słuchać sam.
- `Events.On(...)` – słuchanie niezależne od obiektu, na przykład w skrypcie całej gry. Zwraca numer do `Events.Off(numer)`.

Silnik sam ogłasza kilka zdarzeń. Ich nazwy są w `Ev`, a dane to obiekt, którego dotyczą:

- `Ev.Use` – gracz czegoś użył.
- `Ev.Touch` – stuknięcie w obiekt.
- `Ev.Enter`, `Ev.Exit` – gracz wszedł w pudełko obiektu (strefę) albo z niego wyszedł.
- `Ev.MapChanged` – gracz jest na nowej mapie (dane to mapa).

```
Events.On(Ev.Use, d => { MapObject o = d as MapObject; Game.Say("uzyto: " + o.Script); });
```

Dwie zasady, które oszczędzą Ci kłopotów:

- **Ogłaszaj zmianę, a nie stan.** Zdarzenie wysyłasz raz, gdy coś się stało („kupiono colę”), a nie co klatkę
  w `Update` („gracz jest blisko”).
- **Nie słuchaj samego siebie.** Jeśli coś dotyczy tylko tego obiektu, wywołaj po prostu jego metodę. Zdarzenia są dla innych.

> Literówka w nazwie zdarzenia nie przejdzie po cichu: gdy ogłaszasz zdarzenie, którego nikt nie słucha, gra raz pokaże
> na czerwono „nikt nie słucha zdarzenia "alram" (literówka?)”. Błąd w kodzie słuchacza też trafia na czerwono,
> a pozostali słuchacze i tak dostaną zdarzenie.

## 8a. Własne zdarzenia – dużo przykładów

Własne zdarzenie nie wymaga żadnej deklaracji. Wymyślasz nazwę, ogłaszasz ją przez `Events.Emit` w jednym miejscu
i słuchasz przez `On` / `Events.On` w innym. Nazwy pisz małymi literami, najlepiej jako coś, co się już stało:
`"alarm"`, `"cola"`, `"drzwi_otwarte"`, `"gracz_ranny"`.

### Przykład 1: zdarzenie bez danych

Drzwi ogłaszają, że się otworzyły. Kogo to obchodzi, ten zareaguje.

```
class DrzwiSkarbca : MapObject
{
    bool otwarte;

    public override void OnUse()
    {
        if (otwarte) return;
        otwarte = true;
        IsVisible = false;
        Events.Emit("skarbiec_otwarty");
    }
}

class Straznik : MapObject
{
    public override void Start() { On("skarbiec_otwarty", d => Game.Say("Straznik: Hej! Kto tam?!")); }
}
```

### Przykład 2: kto ogłosił – dane to obiekt

Najczęściej jako dane wysyłasz `this`. Słuchacz zamienia je z powrotem na obiekt przez `as`.

```
// beczka ogłasza, że ją rozbito
class Beczka : MapObject
{
    public override void OnUse()
    {
        IsVisible = false;
        Events.Emit("rozbito", this);
    }
}

// skrypt całej gry: gdzie to się stało
class Halas : GameScript
{
    public override void Start()
    {
        Events.On("rozbito", d =>
        {
            MapObject o = d as MapObject;
            Game.Say("Halas przy " + (o.Name == "" ? o.Script : o.Name));
        });
    }
}
```

### Przykład 3: dane to tekst albo liczba

```
// przełącznik ogłasza, które światło zgasić (nazwa grupy z właściwości)
class Wylacznik : MapObject
{
    public override void OnUse() { Events.Emit("swiatlo_off", Prop("grupa")); }
}

// lampa słucha i reaguje tylko na swoją grupę
class Lampa : MapObject
{
    public override void Start()
    {
        On("swiatlo_off", d =>
        {
            if ((string)d == Prop("grupa")) IsVisible = false;
        });
    }
}
```

W edytorze dajesz wyłącznikowi i trzem lampom tę samą właściwość `grupa` = `piwnica`. Jeden wyłącznik gasi tylko lampy
z piwnicy, a inny wyłącznik z `grupa` = `hala` tylko te z hali. Kod jest jeden.

### Przykład 4: więcej danych naraz – własna klasa

Gdy jedna wartość to za mało, zrób małą klasę na dane.

```
class Kupno
{
    public string Co;
    public int Cena;
}

class Sklepik : MapObject
{
    public override void OnUse()
    {
        var k = new Kupno();
        k.Co = Prop("towar", "chleb");
        k.Cena = int.Parse(Prop("cena", "5"));
        Events.Emit("kupiono", k);
    }
}

class Portfel : GameScript
{
    int kapsle = 20;

    public override void Start()
    {
        Events.On("kupiono", d =>
        {
            Kupno k = d as Kupno;
            kapsle -= k.Cena;
            Game.Say("Kupiles: " + k.Co + ", zostalo kapsli: " + kapsle);
        });
    }
}
```

### Przykład 5: łańcuch – zdarzenie rodzi zdarzenie

Zadanie „kup 3 cole” słucha zdarzenia `cola`, a gdy licznik dojdzie do 3, samo ogłasza `zadanie_wykonane`.
Automat nic nie wie o zadaniu, a zadanie nic nie wie o nagrodzie.

```
class ZadanieCola : GameScript
{
    int ile;
    bool zrobione;

    public override void Start()
    {
        Events.On("cola", d =>
        {
            if (zrobione) return;
            ile++;
            Game.Say("Zadanie: cola " + ile + " / 3");
            if (ile == 3) { zrobione = true; Events.Emit("zadanie_wykonane", "cola"); }
        });
    }
}

class Nagrody : GameScript
{
    public override void Start()
    {
        Events.On("zadanie_wykonane", d =>
        {
            Game.Set("nagroda_" + (string)d, "tak");
            Game.Say("Zadanie wykonane! Dostajesz nagrode.");
        });
    }
}
```

### Przykład 6: słuchaj tylko raz

`Events.On` zwraca numer słuchacza. Słuchacz może sam się wypisać po pierwszym razie.

```
class Powitanie : GameScript
{
    int nr;

    public override void Start()
    {
        nr = Events.On(Ev.Enter, d =>
        {
            Game.Say("Witaj w bazie!");
            Events.Off(nr);                 // następne wejścia już bez powitania
        });
    }
}
```

### Przykład 7: zdarzenia silnika z filtrem

Zdarzenia silnika słyszysz dla wszystkich obiektów, więc w słuchaczu sprawdzasz, o który chodzi.

```
class Statystyki : GameScript
{
    int drzwi, strefy;

    public override void Start()
    {
        Events.On(Ev.Use, d => { if (d is Drzwi) drzwi++; });
        Events.On(Ev.Enter, d => { if ((d as MapObject).IsZone) strefy++; });
        Events.On(Ev.MapChanged, d => Game.Say("Nowa mapa. Drzwi: " + drzwi + ", stref: " + strefy));
    }
}
```

### Przykład 8: zdarzenie z czasu – ogłaszaj zmianę, nie stan

Zegar dnia liczy czas w `Update`, ale zdarzenie wysyła tylko wtedy, gdy zmienia się pora dnia, a nie co klatkę.

```
class ZegarDnia : GameScript
{
    float czas;                     // sekundy od początku dnia
    bool noc;

    public override void Update()
    {
        czas += Time.Delta();
        if (czas > 240) czas = 0;  // doba = 4 minuty
        bool teraz = czas > 180;
        if (teraz != noc)
        {
            noc = teraz;
            Events.Emit(noc ? "noc" : "dzien");
        }
    }
}

class Latarnia : MapObject
{
    public override void Start()
    {
        IsVisible = false;
        On("noc", d => IsVisible = true);
        On("dzien", d => IsVisible = false);
    }
}
```

### Przykład 9: strefa ogłasza, a nie robi

Strefa nie musi wiedzieć, co ma się stać. Ogłasza tylko, że ktoś wszedł, a reakcję piszesz gdzie indziej
i możesz ją zmienić bez ruszania strefy. Nazwę zdarzenia bierze z właściwości, więc ten sam skrypt pasuje do wielu stref.

```
class Wyzwalacz : MapObject
{
    public override void OnEnter() { Events.Emit(Prop("zdarzenie", "wyzwalacz"), this); }
}

class Pulapka : GameScript
{
    public override void Start()
    {
        Events.On("pulapka_korytarz", d => Game.Say("Klik... Z sufitu sypie sie gruz!"));
        Events.On("muzyka_sala", d => Sound.Play("sala", 0.5f));
    }
}
```

W edytorze: dwie strefy ze skryptem `Wyzwalacz`, jedna z `zdarzenie` = `pulapka_korytarz`, druga z `zdarzenie` = `muzyka_sala`.

### Przykład 10: nazwy zdarzeń i zmiennych z edytora (Zd. i Zm.)

Gdy zdarzeń jest dużo, łatwo o literówkę: `"alram"` zamiast `"alarm"`. Dlatego edytor map trzyma listę nazw całego
projektu w jednym miejscu i robi z niej stałe dla kodu.

1. W edytorze map odznacz wszystko i stuknij **Zdarzenia i zmienne ▼**.
2. **+ zdarzenie** → nazwa `alarm`, opis „terminal włączył alarm”. **+ zmienna** → nazwa `klucz`, opis „tak = gracz ma klucz”.
3. Edytor zapisuje listy w plikach projektu `zdarzenia.json` i `zmienne.json` i od razu pisze z nich `skrypty/Nazwy.cs`:

```
static class Zd
{
    public const string Alarm = "alarm";        // terminal włączył alarm
}
static class Zm
{
    public const string Klucz = "klucz";        // tak = gracz ma klucz
}
```

4. W skryptach piszesz stałe zamiast tekstu. Edytor kodu podpowie je po `Zd.` i `Zm.`, a literówka nie skompiluje się
   i od razu ją zobaczysz:

```
Events.Emit(Zd.Alarm, this);
On(Zd.Alarm, d => miga = 3);
Game.Set(Zm.Klucz, "tak");
if (Game.Get(Zm.Klucz) == "tak") Game.Say("Masz klucz");
```

Nazwa `strefa_koniec` staje się w kodzie `Zd.StrefaKoniec`: podkreślenia znikają, a każde słowo zaczyna się wielką literą.

> Listy przydają się też w panelu właściwości. Właściwość, której klucz zawiera słowo **zdarzenie** albo **zmienna**
> (na przykład `zdarzenie`, `zdarzenie_wyjscia`, `zmienna`), dostaje podpowiedzi z listy. Nazwę spoza listy panel pokaże
> na żółto z przyciskiem **+ dodaj do listy**. Przykład 9 (Wyzwalacz) z właściwością `zdarzenie` działa tak od razu.

> `Nazwy.cs` pisze edytor: przy zmianie listy i przy każdym **▶ Graj**. Nie poprawiaj go ręcznie. Listy zmieniasz
> w edytorze albo w plikach json.

> Kolejność: najpierw ktoś musi słuchać, potem można ogłaszać. Słuchaczy zapisuj w `Start()`. Ogłaszaj w `OnUse`,
> `OnEnter` albo w `Update`, ale tylko przy zmianie.

## 9. Odwołania – ten jeden konkretny obiekt

Zdarzenie jest „do wszystkich, kogo to obchodzi”. Czasem trzeba czegoś innego: **ta** dźwignia otwiera **te** drzwi,
a strażnik sprawdza, **czy** sejf jest otwarty. Wtedy obiekt szuka drugiego po nazwie.

1. Zaznacz drzwi i dodaj im **+ nazwa**, na przykład `drzwi_wschod`.
2. Zaznacz dźwignię, daj jej skrypt `Dzwignia` i **+ cel**. Z podpowiedzi wybierz `drzwi_wschod`.

```
class Dzwignia : MapObject
{
    public override void OnUse()
    {
        Drzwi d = Map.Find(Prop("cel")) as Drzwi;
        if (d == null) return;                  // Find już ostrzegł na ekranie
        if (d.Otwarte) d.Zamknij(); else d.Otworz();
    }
}
```

- `Map.Find("nazwa")` – obiekt o tej nazwie. Gdy go nie ma albo nazwa się powtarza, gra ostrzeże na czerwono.
- `as Drzwi` – „to mają być drzwi”. Jeśli cel jest czymś innym, dostaniesz `null` zamiast błędu.
- `Map.FindAll("Drzwi")` – lista wszystkich obiektów z tym skryptem, na przykład żeby zamknąć wszystkie drzwi naraz.

> Kod dźwigni nie zawiera słowa „drzwi_wschod”. Połączenie jest zapisane w mapie, więc ta sama klasa obsłuży każdą parę
> dźwignia–drzwi, a zmienisz je w edytorze bez ruszania kodu.

Kiedy co wybrać:

- **Zdarzenie**, gdy nie wiesz, kto zareaguje, albo może ich być wielu.
- **Odwołanie (Find)**, gdy chodzi o jeden konkretny obiekt albo potrzebujesz od niego odpowiedzi.

## 10. Gra – to, czego skrypty używają do rozmowy z grą

Klasę `Game` ma projekt gry (w TestSkryptow plik `Game.cs`, w grze z „Graj” poza projektem plik `Gra.cs`). Najważniejsze:

- `Game.Say("tekst")` – napis na dole ekranu na 3 sekundy. `Game.Say("tekst", 5)` – na 5 sekund.
- `Game.Warn("tekst")` – czerwone ostrzeżenie (na błędy w mapie, a nie dla gracza).
- `Game.Player` – postać gracza. To też obiekt mapy, więc działa `Game.Player.Position` i `DistanceTo(Game.Player)`.
- `Game.Set("klucz", "tak")` i `Game.Get("klucz")` – wspólna pamięć wszystkich skryptów, na przykład zebrane przedmioty
  albo stan zadań. `Game.Get("klucz", "nie")` zwraca „nie”, gdy nic nie zapisano.
- `Game.ChangeMap("piwnica")` – przejście na inną mapę. `Game.ChangeMap("piwnica", x, y, z)` stawia gracza w podanym miejscu.
  Mapa, którą opuścisz, zostaje w pamięci: po powrocie obiekty są takie, jak je zostawiłeś.
- `Game.RecalcPaths()` – przelicz drogi po zmianie tego, co blokuje przejście (`IsWalkable`).
- `Sound.Play("nazwa", 0.8f)` – dźwięk z plików gry z głośnością 0..1.

Przykład: klucz i właz. Krzesło daje klucz, a właz sprawdza, czy go masz.

```
class Krzeslo : MapObject
{
    public override void OnUse()
    {
        if (Game.Get("klucz") == "tak") { Game.Say("Siadasz na chwile"); return; }
        Game.Set("klucz", "tak");
        Game.Say("Pod krzeslem lezy klucz!");
    }
}

class Wlaz : MapObject
{
    bool otwarty;
    bool MamKlucz => Game.Get("klucz") == "tak";

    public override void OnUse()
    {
        if (otwarty) { Game.ChangeMap("piwnica"); return; }
        if (!MamKlucz) { Game.Say("Zamkniete. Potrzebny klucz."); return; }
        otwarty = true;
        Sound.Play("trapdooropen", 0.8f);
    }

    public override string Description() { return otwarty ? "Wlaz: zejdz" : MamKlucz ? "Wlaz: otworz kluczem" : "Wlaz (zamkniety)"; }
    public override string CursorIcon() { return otwarty ? "go" : MamKlucz ? "door" : "locked"; }
}
```

> Kto decyduje? Zawsze sam obiekt. Właz w `OnUse` sprawdza klucz i wybiera, co się stanie. Kursor tylko pokazuje to,
> co właz mówi o sobie w `Description()` i `CursorIcon()`.

## 11. Skrypt całej gry

Niektóre rzeczy nie należą do żadnego obiektu: licznik punktów, zegar dnia, zadania. Do tego jest skrypt całej gry,
czyli klasa pochodna `GameScript`. Gra tworzy go sama na starcie i żyje on na każdej mapie.

```
class Licznik : GameScript
{
    int uzycia;

    public override void Start() { Events.On(Ev.Use, d => uzycia++); }

    public override void Draw()
    {
        Gfx.Text(Gfx.Width() - 200, 60, "Uzycia: " + uzycia, Color.White, 22);
    }
}
```

`GameScript` ma `Start()`, `Update()`, `Draw()` (na wierzchu mapy) i `OnMapChanged()`. Utworzysz go tak jak każdy
skrypt w `skrypty/`. Edytor sam pozna, że to skrypt całej gry, i nie pokaże go na liście skryptów obiektów.

## 12. Kursor w grze

Na PC kursorem jest mysz. Na konsoli prawa gałka przesuwa krzyżyk, a stuknięcie w obiekt na chwilę też pokazuje jego opis.
Pod kursorem gra pokazuje ikonę i opis obiektu ze skryptem. Wygląd kursora należy do gry (w TestSkryptow plik `Kursor.cs`),
a obiekt mówi tylko, co pokazać:

- **co** – obiekt: `Description()` i `CursorIcon()`, albo właściwości `opis` i `kursor` z edytora,
- **jak** – kursor gry: jakie ikony, czy z napisem, gdzie.

Zmiana stylu całej gry (inne ikony, sam napis) to zmiana tylko w kursorze. Żadnego obiektu nie trzeba ruszać.

## 13. Przykład od zera: automat z colą

1. Postaw automat (kafel z kategorii obiektów) i zaznacz go.
2. **Skrypt ▼ → + Nowy skrypt** → `Automat`.
3. Właściwości: **+ kursor** → `use`, **+ inna wlasciwosc** → `puszek` = `3`.
4. **Edytuj kod** i wpisz:

```
using IsoMapa;

class Automat : MapObject
{
    int puszek;

    public override void Start() { puszek = int.Parse(Prop("puszek", "3")); }

    public override void OnUse()
    {
        if (puszek == 0) { Game.Say("Automat pusty"); return; }
        puszek--;
        Game.Say("Bierzesz cole (zostalo " + puszek + ")");
        Events.Emit("cola", this);
    }

    public override string Description() { return puszek > 0 ? "Automat z cola (" + puszek + ")" : "Automat (pusty)"; }
}
```

5. W skrypcie całej gry dopisz słuchanie: `Events.On("cola", d => cole++);`. Bez słuchacza gra ostrzeże o „cola”, i dobrze.
6. **▶ Graj**, kliknij automat cztery razy.

## 14. Najczęstsze kłopoty

- **„field 'x' is already in base class 'MapObject'”** – Twoje pole ma nazwę, którą ma już `MapObject` (na przykład
  `Range`, `Name`, `Map`). Zmień nazwę swojego pola.
- **Metoda się nie wywołuje** – brakuje `public override` albo jest literówka w nazwie: `OnUse`, a nie `OnUsed`.
- **„nieznany skrypt X”** w konsoli – mapa ma skrypt, którego klasy nie ma. Kliknij „Graj” w edytorze (przepisze
  `Skrypty.cs`) albo sprawdź nazwę klasy w pliku.
- **„nikt nie słucha zdarzenia”** – literówka w nazwie zdarzenia albo słuchacz jeszcze nie powstał.
- **„Find: nie ma obiektu o nazwie”** – sprawdź w edytorze właściwość `nazwa` celu i `cel` obiektu.
- **Drzwi otwarte, a postać nie przechodzi** – po `IsWalkable = true` wywołaj `Game.RecalcPaths()`.
- **Gra zwalnia** – w `Update` nie szukaj co klatkę (`Map.Find`, pętle po wszystkich obiektach). Znajdź raz w `Start()`
  i zapamiętaj w polu.
- **Strefa nie działa** – sprawdź, czy ma skrypt i czy jej pudełko sięga podłogi, po której chodzi gracz (Z).

## 15. Ściąga

```
class Nazwa : MapObject
    Start() Update() Draw()
    OnUse() OnTouch() OnNear() OnFar() OnEnter() OnExit() OnHoverIn() OnHoverOut()
    Description() CursorIcon()
    X Y Z  Position  MoveTo() MoveBy()  Size Center  DistanceTo()
    IsVisible IsShown IsWalkable IsStatic IsZone  Range
    Name Script Map Sprite Body  Prop("klucz")  SetSprite(k)  DrawSprite()
    On("zdarzenie", d => ...)

Events.Emit("x", dane)   Events.On("x", d => ...)   Events.Off(nr)   Zd.Nazwa  Zm.Nazwa (lista w edytorze)
Ev.Use Ev.Touch Ev.Enter Ev.Exit Ev.MapChanged
Map.Find("nazwa")   Map.FindAll("Skrypt")
Game.Say  Game.Warn  Game.Player  Game.Set/Get  Game.ChangeMap("mapa"[, x, y, z])  Game.RecalcPaths  Sound.Play
class Nazwa : GameScript   Start() Update() Draw() OnMapChanged()
```
