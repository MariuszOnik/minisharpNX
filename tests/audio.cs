// Sound: Audio.Load (WAV 16 bit mono, WAV 8 bit stereo, OGG), the same file once, Length, Play / Playing / Stop,
// the music, tones. Without a speaker nothing advances, so a sound played stays "playing" until stopped.
class Program
{
    static void Main()
    {
        int beep = Audio.Load("assets/beep.wav");
        int click = Audio.Load("assets/click8.wav");
        int music = Audio.Load("assets/music.ogg");
        Console.WriteLine(beep + " " + click + " " + music);
        Console.WriteLine(Audio.Load("assets/beep.wav") == beep);
        Console.WriteLine(Audio.Length(beep).ToString("F2") + " " + Audio.Length(click).ToString("F2") + " " + Audio.Length(music).ToString("F2"));

        Console.WriteLine(Audio.Playing(beep));
        Audio.Play(beep);
        Audio.Play(click, 0.5f, 1.5f);
        Console.WriteLine(Audio.Playing(beep) + " " + Audio.Playing(click));
        Audio.Stop(beep);
        Console.WriteLine(Audio.Playing(beep) + " " + Audio.Playing(click));
        Audio.PlayLoop(beep, 0.3f);
        Audio.StopAll();
        Console.WriteLine(Audio.Playing(beep) + " " + Audio.Playing(click));

        Audio.Music(music, 0.6f);
        Audio.Music(music);                 // the same music: it goes on
        Console.WriteLine(Audio.Playing(music));
        Audio.StopAll();                    // the effects only
        Console.WriteLine(Audio.Playing(music));
        Audio.StopMusic();
        Console.WriteLine(Audio.Playing(music));

        Audio.Volume(0.8f);
        Audio.Tone(440, 0.2f);
        Audio.Tone(880, 0.1f, 0.5f);
        Audio.Tone(110, 0.3f, 0.5f, Wave.Noise);
        Console.WriteLine(Wave.Square + " " + Wave.Sine + " " + Wave.Triangle + " " + Wave.Saw + " " + Wave.Noise);
        Console.WriteLine("ok");
    }
}
