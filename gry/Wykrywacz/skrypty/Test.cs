class Test : MapObject
{
    float zegar;                       // pole: każdy obiekt ma swój

    public override void Start()
    {
        Game.Say("Test gotowy");
    }

    public override void Update()
    {
        zegar += Time.Delta();
        if (zegar > 0.5f) { zegar = 0; IsVisible = !IsVisible; }
    }
}