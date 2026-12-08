/* Unit test: the sound mixer (lib/audio.c) – what a speaker would get from lib_audio_mix after Audio.Tone, Play,
 * PlayLoop, Music, Volume, Stop: sound while it plays, silence after its end, loops that go on, clipping instead of
 * overflow, the lock of the host around every change. Prints "FAIL: ..." lines; exit code 0 = all passed. */
#include "audio.h"
#include "lib.h"
#include "ms.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
static void check(int cond, const char* what) { if (!cond) { fails++; printf("FAIL: %s\n", what); } }

static int locks, depth, badLock;
static void t_lock(void) { if (depth++) badLock = 1; locks++; }
static void t_unlock(void) { if (--depth) badLock = 1; }
static const AudioBackend HOST = { t_lock, t_unlock };

static void no_output(const char* s) { (void)s; }

/* compile and run Main; 1 = ok */
static int run(const char* src) {
    char msg[256];
    Program* p = ms_compile(src, msg, sizeof msg);
    if (!p) { printf("compile: %s\n", msg); return 0; }
    VM* vm = vm_new(p);
    int si = ms_entry(p, MS_ENTRY_STATIC_INIT);
    int ok = (si < 0 || vm_call(vm, si) == 1) && vm_call(vm, ms_entry(p, MS_ENTRY_MAIN)) == 1;
    if (!ok) printf("run: %s\n", ms_vm_error(vm));
    vm_free(vm);
    ms_free_program(p);
    return ok;
}

/* the loudest sample of 'frames' stereo frames */
static int16_t buf[2 * 48000];
static int peak(int frames) {
    lib_audio_mix(buf, frames);
    int m = 0;
    for (int i = 0; i < frames * 2; i++) { int v = buf[i] < 0 ? -buf[i] : buf[i]; if (v > m) m = v; }
    return m;
}

int main(void) {
    lib_register_all();
    lib_set_output(no_output);
    lib_set_dir("tests");
    lib_set_audio(&HOST);
    lib_audio_reset();
    check(peak(1000) == 0, "silence at the start");

    /* a tone of 0.1 s: sound, then (after 4800 frames) silence */
    check(run("class P { static void Main() { Audio.Tone(440, 0.1f); } }"), "Audio.Tone runs");
    int p = peak(2400);
    check(p > 8000 && p < 13000, "a square tone at 0.35 of full volume");
    peak(2400);
    check(peak(1000) == 0, "the tone ended after its 0.1 s");

    /* a WAV of 0.5 s at 22050 Hz: resampled to 48000, so it lasts 24000 frames */
    check(run("class P { static void Main() { Audio.Play(Audio.Load(\"assets/beep.wav\")); } }"), "Audio.Play runs");
    check(peak(12000) > 9000, "the sine of beep.wav is heard");
    check(peak(11990) > 0, "still heard just before its end");
    peak(20);
    check(peak(100) == 0, "the sound ended after 0.5 s");

    /* a loop goes on; Stop ends it */
    check(run("class P { static void Main() { Audio.PlayLoop(Audio.Load(\"assets/beep.wav\")); } }"), "Audio.PlayLoop runs");
    peak(48000);
    check(peak(1000) > 9000, "a loop is still heard after 1 s");
    check(run("class P { static void Main() { Audio.Stop(Audio.Load(\"assets/beep.wav\")); } }"), "Audio.Stop runs");
    check(peak(1000) == 0, "Stop ends the loop");

    /* the music (OGG) loops, Volume(0) mutes everything, StopMusic ends it */
    check(run("class P { static void Main() { Audio.Music(Audio.Load(\"assets/music.ogg\"), 1); } }"), "Audio.Music runs");
    peak(48000);
    check(peak(4800) > 5000, "the OGG music is heard and loops");
    check(run("class P { static void Main() { Audio.Volume(0); } }"), "Audio.Volume runs");
    check(peak(1000) == 0, "Volume(0) = silence");
    check(run("class P { static void Main() { Audio.Volume(1); Audio.StopMusic(); } }"), "StopMusic runs");
    check(peak(1000) == 0, "StopMusic ends the music");

    /* many loud tones: clipped, not wrapped around */
    check(run("class P { static void Main() { Audio.Volume(4); for (int i = 0; i < 8; i++) Audio.Tone(200, 0.5f, 4, Wave.Square); } }"), "loud tones run");
    lib_audio_mix(buf, 2000);
    int wrapped = 0;
    for (int i = 400; i < 4000; i++) if (buf[i] != 32767 && buf[i] != -32767) wrapped = 1;
    check(!wrapped, "the mix is clipped at full scale");
    lib_audio_stop_all();
    check(peak(1000) == 0, "lib_audio_stop_all = silence");

    check(locks > 0 && !badLock, "every change of the voices is inside one lock of the host");
    lib_audio_reset();
    lib_set_audio(NULL);
    if (!fails) printf("audio: ok\n");
    return fails ? 1 : 0;
}
