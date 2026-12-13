// Terminal: uzycie oglasza zdarzenie "alarm" (sluchaja go Lampka i Licznik; terminal nie wie o nich nic)
using IsoMapa;

class Alarm : MapObject
{
    public override void OnUse()
    {
        Game.Say("Alarm!");
        Events.Emit("alarm", this);
    }

    public override string Description() { return "Terminal alarmowy (uzyj)"; }
}
