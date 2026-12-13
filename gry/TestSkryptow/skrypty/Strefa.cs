// Strefa: plyta podlogi; wejscie i wyjscie oglaszaja zdarzenia "strefa" i "strefa_koniec"
using IsoMapa;

class Strefa : MapObject
{
    public override void OnEnter() { Events.Emit("strefa", this); }
    public override void OnExit() { Events.Emit("strefa_koniec", this); }
}
