class Test : IsoObiekt
{
    float zegar;                       // pole: każdy obiekt ma swój

    public override void Start()
    {
        Gra.Napisz("Test gotowy");
    }

    public override void Update()
    {
        zegar += Time.Delta();
        if (zegar > 0.5f) { zegar = 0; Widoczny = !Widoczny; }
    }
}