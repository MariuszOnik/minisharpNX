// Strefa: pusta strefa z edytora (fioletowe pudelko); wejscie i wyjscie oglaszaja zdarzenia "strefa" i "strefa_koniec"
using IsoMapa;

class Strefa : MapObject
{
    public override void OnEnter() { Events.Emit(Zd.Strefa, this); }
    public override void OnExit() { Events.Emit(Zd.StrefaKoniec, this); }
}
