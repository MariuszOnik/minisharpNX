// Sprajty Fallout Tactics -> obrazki PNG. Czytnik formatu jest w czytnik/FtSprite.cs (dołączony przez uses.txt).
//
// przyklad.spr to mały sztuczny sprajt. Prawdziwe są w grze, w archiwach core/spr-*.bos – to zwykłe pliki ZIP
// (otwórz 7-Zipem albo zmień rozszerzenie na .zip), np. sprites/critters/MutantDog.spr z spr-critter_0.bos.
// Skopiuj plik .spr obok Program.cs i wpisz jego nazwę niżej. Każda kolekcja (animacja) da jeden obrazek:
// kolumna = klatka, wiersz = kierunek.
using System.IO;

class Program
{
    static void Main()
    {
        string plik = "przyklad.spr";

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
        }
    }
}
