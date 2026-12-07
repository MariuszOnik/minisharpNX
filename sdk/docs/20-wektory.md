# Wektory: Vector2 i Vector3

W grach co chwilę liczysz coś „na dwóch osiach naraz”: pozycję gracza, prędkość pocisku, kierunek do wroga.
Zamiast pary zmiennych `x` i `y` możesz użyć gotowego typu **Vector2** (a w trzech wymiarach **Vector3**).
Działa tak jak w Unity, więc to, czego nauczysz się tutaj, przyda się też tam.

## Pierwszy wektor

```cs
class Program
{
    static void Main()
    {
        Vector2 pozycja = new Vector2(3, 4);
        Console.WriteLine(pozycja);
        Console.WriteLine(pozycja.x);
        Console.WriteLine(pozycja.magnitude);

        pozycja.y = 10;
        Console.WriteLine(pozycja);
    }
}
```

```wynik
(3.00, 4.00)
3
5
(3.00, 10.00)
```

- `new Vector2(3, 4)` tworzy wektor o współrzędnych `x = 3`, `y = 4`.
- Wypisany wektor pokazuje obie liczby z dwoma miejscami po przecinku, tak jak w Unity.
- `magnitude` to długość wektora, czyli odległość punktu od (0, 0). Tu wychodzi 5, bo 3·3 + 4·4 = 25.

Vector2 to **struct** (zob. rozdział 14): przypisanie robi kopię, więc zmiana kopii nie rusza oryginału.

## Rachunki na wektorach

Wektory można dodawać, odejmować, mnożyć i dzielić przez liczbę, tak samo jak zwykłe liczby:

```cs
class Program
{
    static void Main()
    {
        Vector2 gracz = new Vector2(1, 1);
        Vector2 predkosc = new Vector2(2, 0.5f);

        for (int klatka = 1; klatka <= 3; klatka++)
        {
            gracz += predkosc;
            Console.WriteLine($"klatka {klatka}: {gracz}");
        }

        Console.WriteLine(predkosc * 2);
        Console.WriteLine(-predkosc);
        Console.WriteLine(gracz - new Vector2(7, 2.5f));
    }
}
```

```wynik
klatka 1: (3.00, 1.50)
klatka 2: (5.00, 2.00)
klatka 3: (7.00, 2.50)
(4.00, 1.00)
(-2.00, -0.50)
(0.00, 0.00)
```

- `gracz += predkosc` przesuwa gracza o wektor prędkości: dodaje `x` do `x` i `y` do `y`.
- `predkosc * 2` mnoży obie współrzędne przez 2; `-predkosc` odwraca kierunek.
- `==` i `!=` porównują wektory z małą tolerancją, bo rachunki na ułamkach rzadko wychodzą idealnie równe.

## Gotowe kierunki

Najczęstsze wektory mają swoje nazwy: `Vector2.zero` (0, 0), `Vector2.one` (1, 1), `Vector2.up` (0, 1),
`Vector2.down`, `Vector2.left` i `Vector2.right`. Uwaga: w Unity oś `y` rośnie w górę, a na ekranie (`Gfx`, rozdział 16)
– w dół, więc „w górę ekranu” to zwykle `Vector2.down`.

## Kierunek i odległość

Bardzo częste zadanie: wróg ma iść w stronę gracza ze stałą prędkością.

```cs
class Program
{
    static void Main()
    {
        Vector2 wrog = new Vector2(0, 0);
        Vector2 gracz = new Vector2(6, 8);

        Console.WriteLine(Vector2.Distance(wrog, gracz));

        Vector2 kierunek = (gracz - wrog).normalized;
        Console.WriteLine(kierunek);

        wrog += kierunek * 2;
        Console.WriteLine(wrog);

        Console.WriteLine(Vector2.MoveTowards(wrog, gracz, 100));
        Console.WriteLine(Vector2.Lerp(wrog, gracz, 0.5f));
    }
}
```

```wynik
10
(0.60, 0.80)
(1.20, 1.60)
(6.00, 8.00)
(3.60, 4.80)
```

- `Vector2.Distance(a, b)` to odległość między dwoma punktami.
- `normalized` daje wektor o tym samym kierunku, ale długości 1. Pomnożony przez prędkość mówi, o ile się
  przesunąć w jednej klatce.
- `Vector2.MoveTowards(skad, dokad, krok)` przesuwa o co najwyżej `krok`, ale nigdy za cel.
- `Vector2.Lerp(a, b, t)` to punkt „w ułamku `t` drogi” z `a` do `b` (0 = `a`, 1 = `b`, 0.5 = połowa).

Inne przydatne: `Vector2.Dot(a, b)` (iloczyn skalarny), `Vector2.Angle(a, b)` (kąt w stopniach),
`Vector2.ClampMagnitude(v, max)` (przycina długość), `v.sqrMagnitude` (kwadrat długości – szybszy do porównań),
`v.Normalize()` (zmienia sam wektor na długość 1) i `v.Set(x, y)`.

## Vector3

`Vector3` ma trzecią współrzędną `z` i działa tak samo. Dochodzą `Vector3.forward` (0, 0, 1), `Vector3.back`
i `Vector3.Cross(a, b)` – iloczyn wektorowy, czyli wektor prostopadły do obu.

```cs
class Program
{
    static void Main()
    {
        Vector3 a = new Vector3(1, 2, 2);
        Console.WriteLine(a);
        Console.WriteLine(a.magnitude);
        Console.WriteLine(Vector3.Cross(Vector3.right, Vector3.up));
        Console.WriteLine(new Vector3(5, 6));
    }
}
```

```wynik
(1.00, 2.00, 2.00)
3
(0.00, 0.00, 1.00)
(5.00, 6.00, 0.00)
```

`new Vector3(5, 6)` bez trzeciej liczby ustawia `z = 0`.

> **Dla zaawansowanych:** Vector2 i Vector3 są napisane w MiniSharpie jako zwykłe `struct` z przeciążonymi
> operatorami. Jeśli w programie zadeklarujesz własną strukturę `Vector2`, użyta będzie Twoja. Na razie brakuje
> indeksów `v[0]` i automatycznej zamiany Vector2 ↔ Vector3, które są w Unity.
