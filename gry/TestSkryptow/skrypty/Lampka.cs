// Komputer: slucha zdarzenia "alarm" i mruga przez 3 sekundy. Opis bierze z mapy (wlasciwosc "opis").
using IsoMapa;

class Lampka : MapObject
{
    float miga;                         // ile sekund jeszcze mruga

    public override void Start()
    {
        On(Zd.Alarm, d => miga = 3);     // On w obiekcie: przestaje sluchac, gdy obiekt zniknie z mapy
    }

    public override void Update()
    {
        if (miga <= 0) return;
        miga -= Time.Delta();
        IsVisible = miga <= 0 || (int)(miga * 6) % 2 == 0;
    }
}
