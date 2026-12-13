// Skrypt calej gry: liczy uzycia (zdarzenie silnika Ev.Use), slucha alarmu, strefy i klucza; licznik w prawym gornym rogu
using IsoMapa;

class Licznik : GameScript
{
    int uzycia, alarmy;
    bool wStrefie, klucz;

    public override void Start()
    {
        Events.On(Ev.Use, d => uzycia++);
        Events.On(Zd.Alarm, d => alarmy++);
        Events.On(Zd.Strefa, d => { wStrefie = true; Game.Say("Jestes w strefie"); });
        Events.On(Zd.StrefaKoniec, d => wStrefie = false);
        Events.On(Zd.Klucz, d => klucz = true);
    }

    public override void Draw()
    {
        string t = "Uzycia: " + uzycia + "   Alarmy: " + alarmy + (klucz ? "   Klucz" : "") + (wStrefie ? "   W STREFIE" : "");
        float w = Gfx.TextWidth(t, 22);
        Gfx.Alpha(0.6f);
        Gfx.Rect(Gfx.Width() - w - 32, 60, w + 20, 34, Color.Black);
        Gfx.Alpha(1);
        Gfx.Text(Gfx.Width() - w - 22, 65, t, wStrefie ? Color.Yellow : Color.White, 22);
    }
}
