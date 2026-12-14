// Kursor gry: CALY wyglad tego, co widac pod kursorem. Obiekt mowi tylko CO (Description = napis, CursorIcon = nazwa ikony),
// tu sie decyduje JAK: jakie ikony, czy napis, gdzie. Zmiana stylu calej gry = zmiana tylko tego pliku.
// Ikony sa narysowane kreskami albo (styl 3) sa to kursory FT wyeksportowane w Studiu (Menu -> Zasoby) do zasoby/cursor/.
using IsoMapa;
using System.IO;

static class Kursor
{
    // 0 = ikona + napis, 1 = sama ikona, 2 = sam napis, 3 = kursor z obrazkow + napis (B przelacza, zeby porownac)
    public static int Styl = File.Exists("zasoby/cursor/normal.png") ? 3 : 0;
    public static string[] Style = { "ikona + napis", "sama ikona", "sam napis", "kursory FT + napis" };
    public static string Folder = "zasoby/cursor/";
    public static float Skala = 2;

    // styl 3 rysuje caly wskaznik sam (gra nie rysuje wtedy krzyzyka galki)
    public static bool WlasnyWskaznik => Styl == 3;

    // ikona z obiektu -> obrazek kursora (pliki z zasoby/cursor/; brak pliku = "normal")
    static string Obrazek(string ikona)
    {
        switch (ikona)
        {
            case "use": return "use";
            case "look": return "select";
            case "talk": return "speech";
            case "door": return "use";
            case "locked": return "useCancel";
            case "go": return "climbDown";
        }
        return "normal";
    }

    // o = obiekt pod kursorem (albo null), (x, y) = czubek kursora, jest = kursor jest na ekranie (mysz albo galka)
    public static void Rysuj(MapObject o, float x, float y, bool jest)
    {
        if (Styl == 3) { RysujObrazki(o, x, y, jest); return; }
        if (o == null) return;
        string ikona = o.CursorIcon() ?? "";
        string opis = o.Description();
        if (opis == null || opis == "") opis = o.Script;    // bez opisu: chociaz nazwa skryptu
        bool zIkona = ikona != "" && Styl != 2;
        bool zNapisem = Styl != 1 || ikona == "";          // bez ikony zawsze napis, inaczej nic by nie bylo widac
        float cx = x + 30, cy = y + 30;                     // ikona po prawej, pod czubkiem myszy
        if (zIkona)
        {
            Gfx.Alpha(0.75f); Gfx.Circle(cx, cy, 19, Color.Black); Gfx.Alpha(1);
            Ikona(ikona, cx, cy);
        }
        if (!zNapisem) return;
        float sz = Gfx.TextWidth(opis, 22) + 20;
        float tx = zIkona ? cx + 24 : x + 18, ty = zIkona ? cy - 17 : y - 44;
        tx = Mathf.Min(tx, Gfx.Width() - sz - 4); ty = Mathf.Max(ty, 4);
        Gfx.Alpha(0.75f); Gfx.Rect(tx, ty, sz, 34, Color.Black); Gfx.Alpha(1);
        Gfx.Text(tx + 10, ty + 5, opis, Color.White, 22);
    }

    static void RysujObrazki(MapObject o, float x, float y, bool jest)
    {
        if (!jest) return;
        Zasob z = Zasob.Wez(Folder + Obrazek(o == null ? "" : o.CursorIcon() ?? ""));
        if (z == null) z = Zasob.Wez(Folder + "normal");
        if (z != null) z.Rysuj(x, y, Skala);
        if (o == null) return;
        string opis = o.Description();
        if (opis == null || opis == "") opis = o.Script;
        float sz = Gfx.TextWidth(opis, 22) + 20;
        float tx = Mathf.Min(x + 30, Gfx.Width() - sz - 4), ty = Mathf.Max(y + 14, 4);
        Gfx.Alpha(0.75f); Gfx.Rect(tx, ty, sz, 34, Color.Black); Gfx.Alpha(1);
        Gfx.Text(tx + 10, ty + 5, opis, Color.White, 22);
    }

    // tabela ikon: nazwa z obiektu -> rysunek (nieznana nazwa = znak zapytania, widac literowke)
    static void Ikona(string n, float x, float y)
    {
        int bialy = Color.White, ciemny = Gfx.Rgb(30, 30, 40), zloty = Gfx.Rgb(240, 200, 60);
        switch (n)
        {
            case "use":         // zebatka
                for (int i = 0; i < 8; i++) { float k = i * Mathf.PI / 4; Gfx.Circle(x + Mathf.Cos(k) * 10, y + Mathf.Sin(k) * 10, 3, bialy); }
                Gfx.Circle(x, y, 9, bialy); Gfx.Circle(x, y, 4, ciemny);
                break;
            case "look":        // oko
                Gfx.Triangle(x - 13, y, x, y - 8, x + 13, y, bialy); Gfx.Triangle(x - 13, y, x, y + 8, x + 13, y, bialy);
                Gfx.Circle(x, y, 5, Gfx.Rgb(60, 110, 200)); Gfx.Circle(x, y, 2, ciemny);
                break;
            case "talk":        // dymek
                Gfx.Rect(x - 12, y - 10, 24, 15, bialy); Gfx.Triangle(x - 6, y + 5, x + 2, y + 5, x - 8, y + 11, bialy);
                break;
            case "door":        // drzwi
                Gfx.Rect(x - 8, y - 12, 16, 24, Gfx.Rgb(170, 110, 60)); Gfx.RectLine(x - 8, y - 12, 16, 24, bialy, 2);
                Gfx.Circle(x + 4, y + 1, 2, zloty);
                break;
            case "locked":      // klodka
                Gfx.RectLine(x - 6, y - 12, 12, 12, zloty, 3);
                Gfx.Rect(x - 9, y - 2, 18, 13, zloty); Gfx.Circle(x, y + 3, 2, ciemny); Gfx.Line(x, y + 3, x, y + 8, ciemny, 2);
                break;
            case "go":          // strzalka w dol (zejscie, przejscie)
                Gfx.Rect(x - 3, y - 12, 6, 12, bialy); Gfx.Triangle(x - 10, y, x + 10, y, x, y + 12, bialy);
                break;
            default:
                Gfx.Text(x - Gfx.TextWidth("?", 26) / 2, y - 14, "?", Color.Yellow, 26);
                break;
        }
    }
}
