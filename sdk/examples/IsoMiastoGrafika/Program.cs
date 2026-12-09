// Izometryczne miasto z obrazkami (grafiki: Kenney, CC0 - zob. Licencja-Kenney.txt).
// To samo sortowanie glebokosci co w IsoMiasto, tylko zamiast klockow rysujemy kawalki arkusza miasto.png.
// Krzyzak / galka / strzalki albo przeciaganie palcem = przesuwanie, L / R (Q / W na PC) = zoom,
// A (X na PC) = nowe miasto. Stop = koniec.
using System;
using System.Collections.Generic;
using Iso;

// co narysowac dla jednego obiektu swiata
class Kawalek
{
    public int Komorka;         // komorka arkusza: parter, kafelek podlogi albo auto
    public int Pietra;          // budynek: ile pieter nad parterem
    public int[] Pietro;        // ... i ktore komorki
    public int Dach = -1;       // ... i dach (-1 = plaski)
}

class Auto
{
    public IsoObject Cialo;
    public float X, Y;          // srodek auta na mapie
    public int Kierunek;        // 0 = +x, 1 = +y, 2 = -x, 3 = -y
    public int Typ;             // 0 taksowka, 1 karetka, 2 policja
    public float Predkosc;
}

class Program
{
    // arkusz: 7 kolumn po 132 x 128 (tools/kenney_atlas.py)
    const int SZER = 132, WYS = 128, KOLUMNY = 7;
    const int DROGA_Y = 0, DROGA_X = 1, SKRZYZOWANIE = 2, CHODNIK = 3, DRZEWO = 4, TRAWA = 5, SKWER = 6;
    const int PARTER = 7, PIETRO = 21, DACH = 35, AUTA = 42;     // pierwsze komorki grup: 14 parterow, 14 pieter, 7 dachow
    const int PIETRO_WYS = 33;                                  // o tyle pikseli wyzej stoi kazde kolejne pietro (36 = rozjechane gzymsy)
    const int DACH_WYZEJ = 2;                                   // dach lezy 2 px wyzej niz ostatnie pietro
    const float PAS = 0.25f;                                    // pas ruchu: 0.25 / 0.75 kafelka, pudelka aut z naprzeciwka sie stykaja, nie przecinaja

    // Pudelka do sortowania musza obejmowac obrazki: kafelek z arkusza to gruba plyta (chodnik i ziemia, 34 px w dol),
    // wiec jego pudelko siega od z = -PLYTA do 0 (wierzch). Plaskie pudelka (wysokosc 0) nie maja miedzy soba kolejnosci
    // i sasiednie plyty raz sie przykrywaly, raz nie (miganie), a auto bywalo "pod droga".
    const float PLYTA = 34f / PIETRO_WYS;
    // Pudelko auta obejmuje caly obrazek (policzone piksel po pikselu, kazdy typ w 4 kierunkach). Za male pudelko zostawialo
    // czesc auta poza nim i droga obok potrafila ja zakryc (miganie). Karetka jest dluzsza, wyzsza i lezy nizej w komorce.
    //                                  taksowka karetka policja
    static float[] AUTO_DL = { 0.32f, 0.34f, 0.32f };      // polowa dlugosci (wzdluz jazdy)
    static float[] AUTO_WYS = { 0.7f, 1.0f, 0.7f };        // wysokosc
    static int[] AUTO_KOTWICA_Y = { 70, 77, 70 };          // punkt (66, y) komorki stoi na srodku pudelka
    const float AUTO_SZ = 0.25f;                           // polowa szerokosci: pas 0.25 -> pudelka aut z naprzeciwka sie stykaja
    // Dol pudelka auta 0.02 POD wierzchem drogi: przy rownym z (0 i 0) sortowanie nie zna kolejnosci auta i drogi obok
    // (kraweznik nachodzi na kola) i raz rysuje droge przed autem, raz po (miganie); lekko zatopione auto ma ja zawsze.
    const float AUTO_DOL = -0.02f;

    const int N = 21;           // miasto N x N kafelkow, ulice co 5
    static IsoWorld swiat;
    static int arkusz;
    static List<Kawalek> kawalki = new List<Kawalek>();     // po Id obiektu
    static List<Auto> auta = new List<Auto>();
    static int seed = 3;
    static int widoczne;
    static float fps = 60;
    static int ostatnio;
    static float palecX, palecY;

    static void Main()
    {
        arkusz = Gfx.LoadImage("miasto.png");
        // kafelek 132 px szerokosci = 2 * 66, wysoki na 66; jednostka wysokosci = jedno pietro
        swiat = new IsoWorld(66, 0.5f, 45, PIETRO_WYS);
        Zbuduj();
    }

    static bool Ulica(int i) { return i % 5 == 0; }

    static void Zbuduj()
    {
        Random.Seed(seed++);
        swiat.Clear();
        kawalki.Clear();
        auta.Clear();
        swiat.Zoom = 0.7f;
        Vector2 srodek = swiat.ToScreen(N / 2f, N / 2f, 0);
        swiat.CameraX += Gfx.Width() / 2 - srodek.x;
        swiat.CameraY += Gfx.Height() / 2 - srodek.y;
        for (int x = 0; x < N; x++)
            for (int y = 0; y < N; y++)
            {
                if (Ulica(x) && Ulica(y)) { Podloga(x, y, SKRZYZOWANIE); continue; }
                if (Ulica(x)) { Podloga(x, y, DROGA_Y); continue; }
                if (Ulica(y)) { Podloga(x, y, DROGA_X); continue; }
                int los = Random.Next(100);
                if (los < 62) Budynek(x, y);
                else if (los < 75) Podloga(x, y, DRZEWO);
                else if (los < 83) Podloga(x, y, SKWER);
                else if (los < 88) Podloga(x, y, TRAWA);
                else Podloga(x, y, CHODNIK);
            }
        for (int i = 0; i < 36; i++) NoweAuto();
    }

    static Kawalek Zapisz(IsoObject o, int komorka)
    {
        Kawalek k = new Kawalek();
        k.Komorka = komorka;
        while (kawalki.Count <= o.Id) kawalki.Add(null);
        kawalki[o.Id] = k;
        return k;
    }

    static void Podloga(int x, int y, int komorka)
    {
        float drzewo = komorka == DRZEWO || komorka == TRAWA ? 1.3f : 0;     // drzewo wystaje nad plyte
        Zapisz(swiat.Add(x, y, -PLYTA, 1, 1, PLYTA + drzewo), komorka);
    }

    static void Budynek(int x, int y)
    {
        int pietra = Random.Next(4);
        if (Random.Next(4) == 0) pietra += 2;                    // czasem wyzszy
        IsoObject o = swiat.Add(x, y, -PLYTA, 1, 1, PLYTA + 1.5f + pietra + 0.6f);
        Kawalek k = Zapisz(o, PARTER + Random.Next(14));
        k.Pietra = pietra;
        k.Pietro = new int[pietra];
        int styl = PIETRO + Random.Next(14);                     // zwykle wszystkie pietra takie same
        for (int i = 0; i < pietra; i++) k.Pietro[i] = Random.Next(5) == 0 ? PIETRO + Random.Next(14) : styl;
        if (Random.Next(3) > 0) k.Dach = DACH + Random.Next(7);
    }

    static void NoweAuto()
    {
        Auto a = new Auto();
        a.Typ = Random.Next(3);
        a.Predkosc = 0.025f + Random.Next(100) * 0.0002f;
        int linia = Random.Next(N / 5 + 1) * 5, gdzie = Random.Next(N);
        a.Kierunek = Random.Next(4);
        // pas ruchu: prawa strona drogi
        if (a.Kierunek == 0) { a.X = gdzie + 0.5f; a.Y = linia + PAS; }
        if (a.Kierunek == 1) { a.X = linia + 1 - PAS; a.Y = gdzie + 0.5f; }
        if (a.Kierunek == 2) { a.X = gdzie + 0.5f; a.Y = linia + 1 - PAS; }
        if (a.Kierunek == 3) { a.X = linia + PAS; a.Y = gdzie + 0.5f; }
        a.Cialo = swiat.Add(a.X - PolX(a), a.Y - PolY(a), AUTO_DOL, 2 * PolX(a), 2 * PolY(a), AUTO_WYS[a.Typ] - AUTO_DOL, true);
        Zapisz(a.Cialo, AUTA + a.Typ * 4 + a.Kierunek);
        auta.Add(a);
    }

    // polowa pudelka auta wzdluz x i y: dluzsze w kierunku jazdy
    static float PolX(Auto a) { return a.Kierunek % 2 == 0 ? AUTO_DL[a.Typ] : AUTO_SZ; }
    static float PolY(Auto a) { return a.Kierunek % 2 == 0 ? AUTO_SZ : AUTO_DL[a.Typ]; }

    static float DX(int k) { return k == 0 ? 1 : (k == 2 ? -1 : 0); }
    static float DY(int k) { return k == 1 ? 1 : (k == 3 ? -1 : 0); }

    // skrzyzowanie: jedz prosto albo skrec (nie zawracaj, chyba ze nie ma wyjscia)
    static void Skrzyzowanie(Auto a, int ix, int iy)
    {
        int[] mozliwe = new int[4];
        int ile = 0;
        for (int k = 0; k < 4; k++)
        {
            if (k == (a.Kierunek + 2) % 4) continue;
            int nx = ix + (int)DX(k), ny = iy + (int)DY(k);
            if (nx >= 0 && ny >= 0 && nx < N && ny < N) mozliwe[ile++] = k;
        }
        int nowy = ile > 0 ? mozliwe[Random.Next(ile)] : (a.Kierunek + 2) % 4;
        a.Kierunek = nowy;
        if (nowy == 0) { a.X = ix + 0.5f; a.Y = iy + PAS; }
        if (nowy == 1) { a.X = ix + 1 - PAS; a.Y = iy + 0.5f; }
        if (nowy == 2) { a.X = ix + 0.5f; a.Y = iy + 1 - PAS; }
        if (nowy == 3) { a.X = ix + PAS; a.Y = iy + 0.5f; }
        kawalki[a.Cialo.Id].Komorka = AUTA + a.Typ * 4 + nowy;
        a.Cialo.Resize(2 * PolX(a), 2 * PolY(a), AUTO_WYS[a.Typ] - AUTO_DOL);      // pudelko obraca sie z autem
    }

    // czy ktos stoi tuz przed autem na tym samym pasie
    static bool Zablokowane(Auto a)
    {
        foreach (Auto b in auta)
        {
            if (b == a || b.Kierunek != a.Kierunek) continue;
            float przod = (b.X - a.X) * DX(a.Kierunek) + (b.Y - a.Y) * DY(a.Kierunek);
            float bok = (b.X - a.X) * DY(a.Kierunek) - (b.Y - a.Y) * DX(a.Kierunek);
            // staje, zanim pudelka sie zetkna: pudelka nie moga sie przecinac
            if (przod > 0.01f && przod < AUTO_DL[a.Typ] + AUTO_DL[b.Typ] + 0.06f && bok > -0.05f && bok < 0.05f) return true;
        }
        return false;
    }

    static void Jedz(Auto a)
    {
        if (Zablokowane(a)) return;
        float px = a.X, py = a.Y;
        a.X += DX(a.Kierunek) * a.Predkosc;
        a.Y += DY(a.Kierunek) * a.Predkosc;
        // przejechal przez srodek kafelka skrzyzowania?
        float przed = a.Kierunek % 2 == 0 ? px : py, po = a.Kierunek % 2 == 0 ? a.X : a.Y;
        int kafel = (int)Mathf.Floor(po);
        bool minal = (po - przed > 0) ? (przed < kafel + 0.5f && po >= kafel + 0.5f) : (przed > kafel + 0.5f && po <= kafel + 0.5f);
        if (minal && Ulica(kafel))
        {
            int ix = a.Kierunek % 2 == 0 ? kafel : (int)Mathf.Floor(a.X);
            int iy = a.Kierunek % 2 == 0 ? (int)Mathf.Floor(a.Y) : kafel;
            Skrzyzowanie(a, ix, iy);
        }
        a.Cialo.MoveTo(a.X - PolX(a), a.Y - PolY(a), AUTO_DOL);
    }

    static void Update()
    {
        float s = 8;
        if (Input.Held(Btn.Up)) swiat.CameraY += s;
        if (Input.Held(Btn.Down)) swiat.CameraY -= s;
        if (Input.Held(Btn.Left)) swiat.CameraX += s;
        if (Input.Held(Btn.Right)) swiat.CameraX -= s;
        if (Input.Touching())
        {
            float tx = Input.TouchX(), ty = Input.TouchY();
            if (!Input.Touched()) { swiat.CameraX += tx - palecX; swiat.CameraY += ty - palecY; }
            palecX = tx; palecY = ty;
        }
        // zoom wokol srodka ekranu
        float stary = swiat.Zoom;
        if (Input.Held(Btn.L)) swiat.Zoom = Mathf.Max(0.3f, swiat.Zoom - 0.01f);
        if (Input.Held(Btn.R)) swiat.Zoom = Mathf.Min(2f, swiat.Zoom + 0.01f);
        if (swiat.Zoom != stary)
        {
            float cx = Gfx.Width() / 2, cy = Gfx.Height() / 2;
            swiat.CameraX = cx + (swiat.CameraX - cx) * swiat.Zoom / stary;
            swiat.CameraY = cy + (swiat.CameraY - cy) * swiat.Zoom / stary;
        }
        if (Input.Pressed(Btn.A)) Zbuduj();
        foreach (Auto a in auta) Jedz(a);
    }

    // jedna komorka arkusza; x, y = lewy gorny rog na ekranie
    static void Rysuj(int komorka, float x, float y)
    {
        Gfx.ImagePart(arkusz, (komorka % KOLUMNY) * SZER, (komorka / KOLUMNY) * WYS, SZER, WYS, x, y, swiat.Zoom);
    }

    static void Draw()
    {
        Gfx.Clear(Gfx.Rgb(70, 110, 150));
        float z = swiat.Zoom;
        // obrazki wystaja poza pudelka (podstawa kafelka, wysokie dachy): sortuj troche wiecej niz ekran
        List<IsoObject> lista = swiat.Sort(-SZER * z, -WYS * z, Gfx.Width() + 2 * SZER * z, Gfx.Height() + 3 * WYS * z);
        widoczne = lista.Count;
        foreach (IsoObject o in lista)
        {
            Kawalek k = kawalki[o.Id];
            if (k.Komorka >= AUTA)
            {
                // auto: punkt (66, AUTO_KOTWICA_Y[typ]) komorki stoi na srodku pudelka
                Vector2 c = swiat.ToScreen(o.X + o.SizeX / 2, o.Y + o.SizeY / 2, 0);
                Rysuj(k.Komorka, c.x - 66 * z, c.y - AUTO_KOTWICA_Y[(k.Komorka - AUTA) / 4] * z);
                continue;
            }
            // kafelek i parter: blizszy rog gornej sciany jest 94 px pod gora komorki
            Vector2 p = swiat.ToScreen(o.X, o.Y, 0);
            float x = p.x - 66 * z, y = p.y - 94 * z;
            Rysuj(k.Komorka, x, y);
            for (int i = 0; i < k.Pietra; i++) Rysuj(k.Pietro[i], x, y - (i + 1) * PIETRO_WYS * z);
            if (k.Dach >= 0) Rysuj(k.Dach, x, y - (k.Pietra * PIETRO_WYS + DACH_WYZEJ) * z);    // dach lezy na gorze ostatniego pietra
        }
        int teraz = Time.Millis();
        if (ostatnio > 0 && teraz > ostatnio) fps = fps * 0.9f + 1000f / (teraz - ostatnio) * 0.1f;
        ostatnio = teraz;
        Gfx.Rect(10, 10, 520, 70, Gfx.Rgb(0, 0, 0));
        Gfx.Text(20, 16, "Obiekty: " + swiat.Count + "   widoczne: " + widoczne + "   kl/s: " + (int)fps, Color.White, 24);
        Gfx.Text(20, 44, "Krzyzak / palec = kamera, L R = zoom, A = nowe", Color.Yellow, 22);
    }
}
