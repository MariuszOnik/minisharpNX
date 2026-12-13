// Wyjscie: przejscie na inna mape (drabina, schody, drzwi, strefa). Dokad - mowia wlasciwosci z edytora:
//   mapa = folder w mapy/ (np. "sala"); x, y, z = gdzie stanie gracz (bez nich: znacznik START tamtej mapy).
// Jeden skrypt na wszystkie przejscia w grze: kazde ma tylko inne wlasciwosci.
using IsoMapa;

class Wyjscie : MapObject
{
    public override void OnUse() { Idz(); }
    public override void OnEnter() { Idz(); }      // to samo, gdy to strefa: wystarczy w nia wejsc

    void Idz()
    {
        string mapa = Prop("mapa");
        if (mapa == "") { Game.Warn("Wyjscie bez wlasciwosci \"mapa\""); return; }
        if (Prop("x") == "") Game.ChangeMap(mapa);
        else Game.ChangeMap(mapa, float.Parse(Prop("x")), float.Parse(Prop("y")), float.Parse(Prop("z", "1")));
    }
}
