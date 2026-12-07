// operator overloading: public static T operator +(T a, T b) in structs and classes
struct V2
{
    public float x, y;
    public V2(float x, float y) { this.x = x; this.y = y; }

    public static V2 operator +(V2 a, V2 b) => new V2(a.x + b.x, a.y + b.y);
    public static V2 operator -(V2 a, V2 b) => new V2(a.x - b.x, a.y - b.y);
    public static V2 operator -(V2 a) => new V2(-a.x, -a.y);
    public static V2 operator *(V2 a, float k) => new V2(a.x * k, a.y * k);
    public static V2 operator *(float k, V2 a) => new V2(a.x * k, a.y * k);
    public static V2 operator /(V2 a, float k) => new V2(a.x / k, a.y / k);
    public static bool operator ==(V2 a, V2 b) => a.x == b.x && a.y == b.y;
    public static bool operator !=(V2 a, V2 b) => !(a == b);

    // changes its own copies: the caller's variables must stay as they were
    public static V2 operator %(V2 a, V2 b)
    {
        a.x = a.x % b.x;
        a.y = a.y % b.y;
        b.x = 100;
        return a;
    }

    public override string ToString() => "(" + x + ", " + y + ")";
}

class Money
{
    public int cents;
    public Money(int cents) { this.cents = cents; }
    public static Money operator +(Money a, Money b) => new Money(a.cents + b.cents);
    public static Money operator +(Money a, int c) => new Money(a.cents + c);
    public static bool operator <(Money a, Money b) => a.cents < b.cents;
    public static bool operator >(Money a, Money b) => a.cents > b.cents;
    public static bool operator <=(Money a, Money b) => a.cents <= b.cents;
    public static bool operator >=(Money a, Money b) => a.cents >= b.cents;
    public static bool operator ==(Money a, Money b)
    {
        if (a is null || b is null) return a is null && b is null;
        return a.cents == b.cents;
    }
    public static bool operator !=(Money a, Money b) => !(a == b);
    public static bool operator !(Money a) => a.cents == 0;
    public override string ToString() => cents / 100 + "." + (cents % 100 < 10 ? "0" : "") + cents % 100 + " zl";
}

struct Mask
{
    public int bits;
    public Mask(int b) { bits = b; }
    public static Mask operator |(Mask a, Mask b) => new Mask(a.bits | b.bits);
    public static Mask operator &(Mask a, Mask b) => new Mask(a.bits & b.bits);
    public static Mask operator ^(Mask a, Mask b) => new Mask(a.bits ^ b.bits);
    public static Mask operator ~(Mask a) => new Mask(~a.bits & 15);
    public static Mask operator <<(Mask a, int n) => new Mask(a.bits << n);
    public static Mask operator >>(Mask a, int n) => new Mask(a.bits >> n);
}

class Program
{
    static V2 pos = new V2(1, 1);

    static void Main()
    {
        V2 a = new V2(1, 2), b = new V2(3, 4);
        Console.WriteLine(a + b);
        Console.WriteLine(b - a);
        Console.WriteLine(-a);
        Console.WriteLine(a * 2);
        Console.WriteLine(0.5f * b);
        Console.WriteLine(b / 2);
        Console.WriteLine(a + b * 2);
        Console.WriteLine((a + b) * 2);
        Console.WriteLine(a == new V2(1, 2));
        Console.WriteLine(a != b);

        V2 m = new V2(7, 9), d = new V2(4, 5);
        V2 r = m % d;
        Console.WriteLine(r + " " + m + " " + d);

        V2 s = a;
        s += b;
        s *= 10;
        Console.WriteLine(s + " " + a);
        pos -= new V2(0.5f, 0.25f);
        Console.WriteLine(pos);

        V2[] pts = { new V2(1, 0), new V2(0, 1) };
        pts[0] += pts[1];
        Console.WriteLine(pts[0] + " " + pts[1]);
        List<V2> path = new List<V2>();
        path.Add(a + b);
        Console.WriteLine(path[0] - a);

        Money x = new Money(150), y = new Money(275);
        Console.WriteLine(x + y);
        Console.WriteLine(x + 5);
        Console.WriteLine(x < y);
        Console.WriteLine(x >= y);
        Console.WriteLine(x == new Money(150));
        Console.WriteLine(x == null);
        Money none = null;
        Console.WriteLine(none == null);
        Console.WriteLine(!new Money(0));
        Money sum = new Money(0);
        sum += x;
        sum += 1;
        Console.WriteLine(sum);
        if (x < y && !(y < x)) Console.WriteLine("x mniej");

        Mask f = new Mask(1) | new Mask(4);
        Console.WriteLine(f.bits);
        Console.WriteLine((f & new Mask(4)).bits);
        Console.WriteLine((f ^ new Mask(5)).bits);
        Console.WriteLine((~f).bits);
        Console.WriteLine((f << 2).bits + " " + (f >> 2).bits);
        f |= new Mask(2);
        Console.WriteLine(f.bits);
    }
}
