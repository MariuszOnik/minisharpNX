// Sprajty Fallout Tactics -> obrazki PNG i iso.json. Czytnik formatu jest w czytnik/FtSprite.cs (dołączony przez uses.txt).
//
// przyklad.spr to mały sztuczny sprajt. Prawdziwe są w grze, w archiwach core/spr-*.bos – to zwykłe pliki ZIP
// (otwórz 7-Zipem albo zmień rozszerzenie na .zip), np. sprites/critters/MutantDog.spr z spr-critter_0.bos.
// Skopiuj pliki .spr obok Program.cs: program zamieni każdy. Każda kolekcja (animacja) da jeden obrazek
// (kolumna = klatka, wiersz = kierunek), a wszystkie razem jeden iso.json z pudełkami z plików - do obejrzenia
// w Studio (Menu -> Sprajty iso) albo w przykładzie IsoObrys (Pomoc, rozdział 32).
using System.IO;

class Program
{
    static void Main()
    {
        IsoMeta meta = new IsoMeta();
        List<string> pliki = new List<string>(Directory.GetFiles(".", "*.spr"));
        pliki.Sort();
        foreach (string p in pliki) Zamien(Path.GetFileName(p), meta);
        JsonSerializerOptions op = new JsonSerializerOptions();
        op.WriteIndented = true;
        File.WriteAllText("iso.json", JsonSerializer.Serialize(meta, op));
    }

    static void Zamien(string plik, IsoMeta meta)
    {
        FtSprite sprajt = FtSprite.Load(plik);
        Console.WriteLine("Animacje:");
        foreach (string a in sprajt.Animations) Console.WriteLine("  " + a);

        string nazwa = plik.Substring(0, plik.Length - 4);
        for (int c = 0; c < sprajt.Collections.Count; c++)
        {
            FtCollection k = sprajt.Collections[c];
            int w, h;
            byte[] obraz = k.Sheet(out w, out h);
            string png = nazwa + "_" + c + ".png";
            Png.Save(png, obraz, w, h);

            int widoczne = 0;
            for (int i = 3; i < obraz.Length; i += 4) if (obraz[i] != 0) widoczne++;
            Console.WriteLine(png + ": '" + k.Name + "', " + k.Frames + " klatek x " + k.Dirs + " kierunkow, " +
                              w + "x" + h + ", widocznych pikseli: " + widoczne + (k.Packed ? " (spakowane)" : ""));

            // meta dane dla Studio / IsoObrys i gry: pudelko z pliku .spr, kotwica = gdzie w komorce stoi rog obiektu
            IsoObraz io = new IsoObraz();
            io.Plik = png; io.KomorkaSzer = k.CellW; io.KomorkaWys = k.CellH;
            io.Sprajty = new List<IsoSprajt>();
            for (int i = 0; i < k.Frames * k.Dirs; i++)
            {
                IsoSprajt s = new IsoSprajt();
                s.Komorka = i;
                // komorka i = wiersz (kierunek) * Frames + kolumna (klatka); prostokat klatki: klatka * Dirs + kierunek.
                // FreeFT rysuje klatke w ekran(obiekt) + rect - Offset, a w komorce arkusza punkt (0, 0) klatki lezy
                // w -MinX, -MinY: wiec obiekt stoi w komorce w (Offset - rect - Min)
                int r = (i % k.Frames) * k.Dirs + i / k.Frames;
                s.KotwicaX = sprajt.OffsetX - k.RectL[r] - k.MinX;
                s.KotwicaY = sprajt.OffsetY - k.RectT[r] - k.MinY;
                // os x FT idzie w prawo-dol, z w lewo-dol, y w gore; w IsoWorld x i y rosna "w glab", wiec
                // x = -z FT, y = -x FT, z = y FT: pudelko lezy od rogu obiektu w strone mniejszych x i y
                s.DX = -sprajt.BoxZ; s.DY = -sprajt.BoxX; s.Z = 0;
                s.SX = sprajt.BoxZ; s.SY = sprajt.BoxX; s.SZ = sprajt.BoxY;
                io.Sprajty.Add(s);
            }
            meta.Obrazy.Add(io);
        }
        Console.WriteLine("pudelko z pliku: " + sprajt.BoxX + " x " + sprajt.BoxY + " x " + sprajt.BoxZ +
                          " (x, w gore, z), przesuniecie " + sprajt.OffsetX + ", " + sprajt.OffsetY + " -> iso.json");
    }
}

// format iso.json taki sam jak w IsoObrys (Pomoc, rozdzial 32); rzut Fallout Tactics: 6 px w bok, 7 px w gore
class IsoSprajt
{
    public int Komorka { get; set; }
    public float KotwicaX { get; set; }
    public float KotwicaY { get; set; }
    public float DX { get; set; }
    public float DY { get; set; }
    public float Z { get; set; }
    public float SX { get; set; }
    public float SY { get; set; }
    public float SZ { get; set; }
}

class IsoObraz
{
    public string Plik { get; set; }
    public int KomorkaSzer { get; set; }
    public int KomorkaWys { get; set; }
    public List<IsoSprajt> Sprajty { get; set; }
}

class IsoMeta
{
    public float Kafel { get; set; } = 6;
    public float Proporcja { get; set; } = 0.5f;
    public float Kat { get; set; } = 45;
    public float JednostkaZ { get; set; } = 7;
    public List<IsoObraz> Obrazy { get; set; } = new List<IsoObraz>();
}
