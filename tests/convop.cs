// conversion operators: public static implicit / explicit operator T(S x)
using System;
using System.Collections.Generic;

struct Meter
{
    public float v;
    public Meter(float v) { this.v = v; }
    public static implicit operator Meter(float v) => new Meter(v);
    public static explicit operator float(Meter m) => m.v;
    public static Meter operator +(Meter a, Meter b) => new Meter(a.v + b.v);
    public override string ToString() => v + " m";
}

struct Celsius
{
    public float deg;
    public Celsius(float d) { deg = d; }
    public static implicit operator Fahrenheit(Celsius c) => new Fahrenheit(c.deg * 9 / 5 + 32);
    public override string ToString() => deg + " C";
}

struct Fahrenheit
{
    public float deg;
    public Fahrenheit(float d) { deg = d; }
    public static explicit operator Celsius(Fahrenheit f) => new Celsius((f.deg - 32) * 5 / 9);
    public override string ToString() => deg + " F";
}

class Name
{
    public string text;
    public Name(string t) { text = t; }
    public static implicit operator string(Name n) => n == null ? "(none)" : "<" + n.text + ">";
    public static implicit operator Name(string s) => new Name(s);
}

class Id
{
    public int value;
    public static explicit operator Id(int v) { Id i = new Id(); i.value = v; return i; }
    public static implicit operator int(Id i) => i.value;
}

class Program
{
    static void Show(Meter m) { Console.WriteLine("Show: " + m); }
    static void Greet(string s) { Console.WriteLine("Hello " + s); }
    static Meter Half(float x) => x / 2;
    static int Twice(int x) => x * 2;

    static void Main()
    {
        Meter a = 2.5f;                 // implicit float -> Meter
        Meter b = 3;                    // int -> float (standard) -> Meter
        Console.WriteLine(a + b);
        Show(1.25f);                    // as an argument
        Console.WriteLine(Half(7));     // as a return value
        float f = (float)a;             // explicit
        int n = (int)a;                 // explicit to float, then float -> int
        Console.WriteLine(f + " " + n);
        double d = (double)b;           // explicit to float, then float -> double (standard)
        Console.WriteLine(d);
        Meter[] ms = { 1f, 2f, 4.5f };  // array initializer
        Meter sum = 0f;
        foreach (Meter m in ms) sum = sum + m;
        Console.WriteLine(sum);
        sum += 10f;                     // compound assignment
        Console.WriteLine(sum);

        Celsius c = new Celsius(100);
        Fahrenheit fh = c;              // implicit, declared in Celsius
        Console.WriteLine(c + " = " + fh);
        Celsius back = (Celsius)fh;     // explicit, declared in Fahrenheit
        Console.WriteLine(back);

        Name who = "Ala";               // string -> class
        string s = who;                 // class -> string
        Console.WriteLine(s);
        Greet(new Name("Ola"));
        Name none = null;
        string sn = none;               // the operator gets null
        Console.WriteLine(sn);

        Id id = (Id)42;
        int raw = id;
        Console.WriteLine(raw + 1);
        Console.WriteLine(Twice(id));
        long big = id;                  // int -> long after the operator
        Console.WriteLine(big);

        var list = new List<Meter>();
        list.Add(5f);
        Console.WriteLine(list[0]);
    }
}
