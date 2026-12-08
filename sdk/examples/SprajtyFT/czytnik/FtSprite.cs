// Czytnik sprajtów Fallout Tactics (.spr). Format według FreeFT (github.com/nadult/FreeFT:
// src/game/sprite_legacy.cpp i src/gfx/packed_texture.cpp).
//
// Plik .spr: nagłówek <sprite>, animacje (nazwa + numer kolekcji), tabela kolekcji, a potem dane każdej kolekcji:
// <spranim_img>, typ '1' (zwykłe bajty) albo '2' (spakowane zlibem), 4 palety (po jednej na warstwę) i obrazki.
// Każda klatka w każdym kierunku ma 4 warstwy: 0 = cień, 1 i 3 = dodatki, 2 = sam obiekt.
// Obrazek <zar>: szerokość, wysokość, pikselki zapisane RLE – bajt polecenia = liczba pikseli << 2 | rodzaj:
//   0 przezroczyste, 1 indeks koloru, 2 indeks + alfa, 3 sama alfa (kolor domyślny – tak jest zrobiony cień).
using System.IO;
using System.IO.Compression;
using System.Text;

class FtImage
{
    public int X, Y, W, H;          // położenie w klatce i rozmiar
    public byte[] Rgba;             // W * H * 4 bajty: R, G, B, A
}

class FtCollection
{
    public string Name;
    public int Frames, Dirs;
    public bool Packed;             // typ '2' – dane były spakowane
    public FtImage[] Images;        // Frames * Dirs * 4, null = pusty obrazek
    public int MinX, MinY, CellW, CellH;    // po Sheet(): komórka arkusza i gdzie w niej jest punkt (0, 0) klatki
    public int[] RectL, RectT;              // lewy górny róg prostokąta klatki (indeks: klatka * Dirs + kierunek)

    public FtImage Get(int frame, int dir, int layer)
    {
        if (Packed) return Images[layer * Frames * Dirs + dir * Frames + frame];
        return Images[(frame * Dirs + dir) * 4 + layer];
    }

    // wszystkie klatki na jednym obrazku: kolumna = klatka, wiersz = kierunek; warstwy nałożone (cień pod spodem)
    public byte[] Sheet(out int width, out int height)
    {
        int minX = 99999, minY = 99999, maxX = -99999, maxY = -99999;
        foreach (var im in Images)
        {
            if (im == null) continue;
            if (im.X < minX) minX = im.X;
            if (im.Y < minY) minY = im.Y;
            if (im.X + im.W > maxX) maxX = im.X + im.W;
            if (im.Y + im.H > maxY) maxY = im.Y + im.H;
        }
        int cw = Math.Max(maxX - minX, 1), ch = Math.Max(maxY - minY, 1);
        MinX = minX; MinY = minY; CellW = cw; CellH = ch;
        width = cw * Frames;
        height = ch * Dirs;
        byte[] sheet = new byte[width * height * 4];
        for (int d = 0; d < Dirs; d++)
            for (int f = 0; f < Frames; f++)
                for (int l = 0; l < 4; l++)
                {
                    FtImage im = Get(f, d, l);
                    if (im != null) Draw(sheet, width, im, f * cw + im.X - minX, d * ch + im.Y - minY);
                }
        return sheet;
    }

    // obrazek na arkusz z mieszaniem przezroczystości (nowy piksel "na" starym)
    static void Draw(byte[] sheet, int sw, FtImage im, int ox, int oy)
    {
        for (int y = 0; y < im.H; y++)
            for (int x = 0; x < im.W; x++)
            {
                int s = (y * im.W + x) * 4;
                int a = im.Rgba[s + 3];
                if (a == 0) continue;
                int t = ((oy + y) * sw + ox + x) * 4;
                int ta = sheet[t + 3] * (255 - a) / 255;
                int outA = a + ta;
                for (int k = 0; k < 3; k++)
                    sheet[t + k] = (byte)((im.Rgba[s + k] * a + sheet[t + k] * ta) / outA);
                sheet[t + 3] = (byte)outA;
            }
    }
}

class FtSprite
{
    public List<string> Animations = new List<string>();
    public List<FtCollection> Collections = new List<FtCollection>();
    // Pudełko sortowania zapisane w pliku (jednostki świata FT: 6 px w bok, 3 px w dół, 7 px w górę na jednostkę;
    // w MiniSharpie to rzut new IsoWorld(6, 0.5f, 45, 7)). Y FT idzie w górę. Obiekt stoi w rogu (0, 0, 0) pudełka,
    // a obrazek klatki rysuje się w: ekran(róg) + (im.X, im.Y) - (OffsetX, OffsetY). Zob. Pomoc, rozdział 32.
    public int BoxX, BoxY, BoxZ;
    public int OffsetX, OffsetY;

    public static FtSprite Load(string path)
    {
        var sprite = new FtSprite();
        using (var r = new BinaryReader(File.OpenRead(path)))
            sprite.Read(r);
        return sprite;
    }

    void Read(BinaryReader r)
    {
        Expect(r, "<sprite>\0");
        r.ReadInt16();
        BoxZ = r.ReadByte(); BoxY = r.ReadByte(); BoxX = r.ReadByte();   // pudełko obiektu w świecie FT (y = w górę)
        // przesunięcie obrazka; FreeFT odejmuje od niego worldToScreen(BoxX, 0, BoxZ) = (6 (x - z), 3 (x + z) - 7 y)
        OffsetX = r.ReadInt32() - 6 * (BoxX - BoxZ);
        OffsetY = r.ReadInt32() - 3 * (BoxX + BoxZ);
        r.ReadBytes(3);
        int animCount = r.ReadInt32();
        for (int i = 0; i < animCount; i++)
        {
            int entries = r.ReadInt16();
            r.ReadInt16();
            r.ReadBytes(entries * 2 + entries * 4);      // numery klatek i ich parametry
            string name = Text(r);
            int col = r.ReadInt16();
            Animations.Add(name + " (kolekcja " + col + ")");
        }

        int count = r.ReadInt32();
        int[] offset = new int[count];
        for (int c = 0; c < count; c++)
        {
            Expect(r, "<spranim>\0" + "1\0");
            offset[c] = r.ReadInt32();
            var col = new FtCollection();
            col.Name = Text(r);
            col.Frames = r.ReadInt32();
            col.Dirs = r.ReadInt32();
            // prostokąt każdej klatki (kolejność: klatka * Dirs + kierunek): klatka rysuje się w ekran(obiekt) + (L, T) - Offset
            col.RectL = new int[col.Frames * col.Dirs];
            col.RectT = new int[col.Frames * col.Dirs];
            for (int i = 0; i < col.Frames * col.Dirs; i++)
            {
                col.RectL[i] = r.ReadInt32(); col.RectT[i] = r.ReadInt32();
                r.ReadInt32(); r.ReadInt32();            // prawy i dolny brzeg
            }
            Collections.Add(col);
        }

        for (int c = 0; c < count; c++)
        {
            int end = c + 1 < count ? offset[c + 1] : (int)r.BaseStream.Length;
            r.BaseStream.Position = offset[c];
            ReadImages(r, Collections[c], end);
        }
    }

    static void ReadImages(BinaryReader r, FtCollection col, int end)
    {
        Expect(r, "<spranim_img>\0");
        int type = r.ReadInt16();
        if (type != '1' && type != '2') throw new InvalidDataException("unknown collection type " + type);
        col.Packed = type == '2';
        byte[] data;
        if (col.Packed)
        {
            int plainSize = r.ReadInt32();
            var packed = new MemoryStream(r.ReadBytes(end - (int)r.BaseStream.Position));
            var plain = new MemoryStream();
            using (var z = new ZLibStream(packed, CompressionMode.Decompress))
                z.CopyTo(plain);
            data = plain.ToArray();
            if (data.Length != plainSize) throw new InvalidDataException("unpacked " + data.Length + " bytes, expected " + plainSize);
        }
        else data = r.ReadBytes(end - (int)r.BaseStream.Position);

        var ir = new BinaryReader(new MemoryStream(data));
        byte[][] pals = new byte[4][];
        for (int l = 0; l < 4; l++) pals[l] = Palette(ir);
        int perLayer = col.Frames * col.Dirs;
        col.Images = new FtImage[perLayer * 4];
        for (int i = 0; i < col.Images.Length; i++)
        {
            int kind = ir.ReadByte();
            if (kind == '<') break;                     // początek następnej kolekcji
            if (kind != 1) continue;                    // 0 = pusty
            int x = ir.ReadInt32(), y = ir.ReadInt32();
            int layer = col.Packed ? i / perLayer : i % 4;
            FtImage im = Zar(ir, pals[layer]);
            im.X = x; im.Y = y;
            col.Images[i] = im;
        }
    }

    static FtImage Zar(BinaryReader r, byte[] pal)
    {
        Expect(r, "<zar>\0");
        r.ReadByte(); r.ReadByte();                      // typ (0x33 / 0x34), nieużywany
        var im = new FtImage();
        im.W = r.ReadInt32();
        im.H = r.ReadInt32();
        bool ownPalette = r.ReadByte() != 0;
        if (ownPalette) pal = Palette(r);
        int value = r.ReadInt32();
        int def = ownPalette ? value & 255 : 0;          // kolor rodzaju 3: z nagłówka tylko przy własnej palecie
        byte[] px = new byte[im.W * im.H * 4];
        int at = 0, total = im.W * im.H;
        while (at < total)
        {
            int cmd = r.ReadByte();
            int n = cmd >> 2, kind = cmd & 3;
            if (at + n > total) throw new InvalidDataException("too many pixels in <zar>");
            if (kind != 0)
                for (int i = 0; i < n; i++)
                {
                    int c = kind == 3 ? def : r.ReadByte();
                    int a = kind == 1 ? 255 : r.ReadByte();
                    int o = (at + i) * 4;
                    px[o] = pal[c * 3]; px[o + 1] = pal[c * 3 + 1]; px[o + 2] = pal[c * 3 + 2]; px[o + 3] = (byte)a;
                }
            at += n;
        }
        im.Rgba = px;
        return im;
    }

    // paleta: liczba kolorów, potem po 4 bajty B, G, R, (nieużywany) -> 256 kolorów po 3 bajty R, G, B
    static byte[] Palette(BinaryReader r)
    {
        int n = r.ReadInt32();
        if (n < 0 || n > 256) throw new InvalidDataException("palette of " + n + " colors");
        byte[] pal = new byte[256 * 3];
        for (int i = 0; i < n; i++)
        {
            byte b = r.ReadByte(), g = r.ReadByte(), red = r.ReadByte();
            r.ReadByte();
            pal[i * 3] = red; pal[i * 3 + 1] = g; pal[i * 3 + 2] = b;
        }
        return pal;
    }

    static string Text(BinaryReader r) => Encoding.ASCII.GetString(r.ReadBytes(r.ReadInt32()));

    static void Expect(BinaryReader r, string sig)
    {
        int at = r.BaseStream.Position;
        if (Encoding.ASCII.GetString(r.ReadBytes(sig.Length)) != sig)
            throw new InvalidDataException("expected " + sig.Replace("\0", "") + " at byte " + at);
    }
}
