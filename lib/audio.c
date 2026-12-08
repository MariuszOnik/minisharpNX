/* MiniSharp - sound (lib/audio.h): loading WAV and OGG, a software mixer of up to 32 voices (one of them the
 * music), tones made on the fly. OGG is decoded by stb_vorbis (public domain, lib/third_party/stb_vorbis.c,
 * by Sean Barrett). Every sound is decoded whole into memory as 16-bit samples. */
#include "audio.h"
#include "libvalue.h"
#include "lib.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-value"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wtype-limits"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
#define STB_VORBIS_NO_PUSHDATA_API
#include "third_party/stb_vorbis.c"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#define MAX_SOUNDS 256
#define MAX_VOICES 32           /* voice 0 = the music */

enum { WAVE_SQUARE, WAVE_SINE, WAVE_TRIANGLE, WAVE_SAW, WAVE_NOISE };

typedef struct {
    int16_t* pcm;               /* interleaved, 'channels' samples per frame */
    int frames, channels, rate;
    char path[512];
} Sound;

typedef struct {
    int active;
    int sound;                  /* index in sounds, -1 = a tone */
    double pos, step;           /* in frames of the sound */
    float vol;
    int loop;
    unsigned age;               /* the oldest voice gives way when all are busy */
    /* a tone */
    int wave;
    double phase, phaseStep;
    int done, total;            /* frames played / in all */
    float noise;
    uint32_t seed;
} Voice;

static Sound sounds[MAX_SOUNDS];
static int nsounds;
static Voice voices[MAX_VOICES];
static unsigned ages;
static float master = 1.0f;
static const AudioBackend* be;

static void lock(void) { if (be && be->lock) be->lock(); }
static void unlock(void) { if (be && be->unlock) be->unlock(); }

void lib_set_audio(const AudioBackend* b) { be = b; }

void lib_audio_stop_all(void) {
    lock();
    for (int i = 0; i < MAX_VOICES; i++) voices[i].active = 0;
    unlock();
}

void lib_audio_reset(void) {
    lock();
    for (int i = 0; i < MAX_VOICES; i++) voices[i].active = 0;
    for (int i = 0; i < nsounds; i++) free(sounds[i].pcm);
    memset(sounds, 0, sizeof sounds);
    nsounds = 0;
    master = 1.0f;
    unlock();
}

/* ---------- the mixer (the host's audio thread) ---------- */
static float tone_sample(Voice* v) {
    double ph = v->phase;
    float s;
    switch (v->wave) {
    case WAVE_SINE: s = (float)sin(ph * 6.283185307179586); break;
    case WAVE_TRIANGLE: s = (float)(4 * fabs(ph - 0.5) - 1); break;
    case WAVE_SAW: s = (float)(2 * ph - 1); break;
    case WAVE_NOISE: s = v->noise; break;
    default: s = ph < 0.5 ? 1.0f : -1.0f; break;
    }
    v->phase += v->phaseStep;
    if (v->phase >= 1) {
        v->phase -= floor(v->phase);
        v->seed = v->seed * 1664525u + 1013904223u;
        v->noise = (float)(v->seed >> 8) / 8388608.0f - 1.0f;
    }
    /* no clicks: 4 ms up at the start, the last fifth down to silence */
    int a = AUDIO_RATE / 250, r = v->total / 5;
    float env = 1;
    if (v->done < a) env = (float)v->done / a;
    if (r > 0 && v->total - v->done < r) env = (float)(v->total - v->done) / r;
    v->done++;
    if (v->done >= v->total) v->active = 0;
    return s * env * 0.35f;
}

void lib_audio_mix(int16_t* out, int frames) {
    for (int f = 0; f < frames; f++) {
        float l = 0, r = 0;
        for (int i = 0; i < MAX_VOICES; i++) {
            Voice* v = &voices[i];
            if (!v->active) continue;
            if (v->sound < 0) { float s = tone_sample(v) * v->vol; l += s; r += s; continue; }
            const Sound* s = &sounds[v->sound];
            if (!s->pcm || s->frames <= 0) { v->active = 0; continue; }
            int p = (int)v->pos;
            float t = (float)(v->pos - p);
            int q = p + 1 < s->frames ? p + 1 : (v->loop ? 0 : p);
            const int16_t* a = s->pcm + (size_t)p * s->channels;
            const int16_t* b = s->pcm + (size_t)q * s->channels;
            float sl = a[0] + (b[0] - a[0]) * t, sr = sl;
            if (s->channels > 1) sr = a[1] + (b[1] - a[1]) * t;
            l += sl / 32768.0f * v->vol;
            r += sr / 32768.0f * v->vol;
            v->pos += v->step;
            if (v->pos >= s->frames) {
                if (v->loop) v->pos -= s->frames * floor(v->pos / s->frames);
                else v->active = 0;
            }
        }
        l *= master; r *= master;
        if (l > 1) l = 1;
        if (l < -1) l = -1;
        if (r > 1) r = 1;
        if (r < -1) r = -1;
        out[f * 2] = (int16_t)(l * 32767);
        out[f * 2 + 1] = (int16_t)(r * 32767);
    }
}

/* ---------- loading ---------- */
static int rd16(const unsigned char* p) { return p[0] | p[1] << 8; }
static uint32_t rd32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* PCM WAV: 8, 16, 24 or 32 bit integers or 32-bit floats; the result has at most 2 channels */
static int16_t* load_wav(const unsigned char* d, size_t n, int* ch, int* rate, int* frames, const char** why) {
    if (n < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) { *why = "not a WAV file"; return NULL; }
    int fmt = 0, chans = 0, bits = 0, hz = 0;
    const unsigned char* data = NULL;
    size_t dataLen = 0;
    for (size_t p = 12; p + 8 <= n;) {
        uint32_t len = rd32(d + p + 4);
        const unsigned char* c = d + p + 8;
        if (len > n - p - 8) len = (uint32_t)(n - p - 8);
        if (!memcmp(d + p, "fmt ", 4) && len >= 16) {
            fmt = rd16(c); chans = rd16(c + 2); hz = (int)rd32(c + 4); bits = rd16(c + 14);
            if (fmt == 0xFFFE && len >= 26) fmt = rd16(c + 24);     /* WAVE_FORMAT_EXTENSIBLE: the real format */
        } else if (!memcmp(d + p, "data", 4)) { data = c; dataLen = len; }
        p += 8 + len + (len & 1);
    }
    if (!data || !chans || !hz) { *why = "no sound data in the WAV file"; return NULL; }
    if (!(fmt == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) && !(fmt == 3 && bits == 32)) {
        *why = "this WAV format is not supported (use PCM 8/16/24/32 bit or float)"; return NULL;
    }
    int bps = bits / 8, outCh = chans > 2 ? 2 : chans;
    int fr = (int)(dataLen / ((size_t)bps * chans));
    int16_t* pcm = (int16_t*)malloc((size_t)(fr > 0 ? fr : 1) * outCh * sizeof(int16_t));
    if (!pcm) { *why = "out of memory"; return NULL; }
    for (int i = 0; i < fr; i++)
        for (int c = 0; c < outCh; c++) {
            const unsigned char* s = data + ((size_t)i * chans + c) * bps;
            int v;
            if (fmt == 3) { float f; memcpy(&f, s, 4); if (f > 1) f = 1; if (f < -1) f = -1; v = (int)(f * 32767); }
            else if (bits == 8) v = (s[0] - 128) << 8;
            else if (bits == 16) v = (int16_t)rd16(s);
            else if (bits == 24) v = (int16_t)(s[1] | s[2] << 8);
            else v = (int16_t)(s[2] | s[3] << 8);
            pcm[(size_t)i * outCh + c] = (int16_t)v;
        }
    *ch = outCh; *rate = hz; *frames = fr;
    return pcm;
}

static int16_t* load_ogg(const unsigned char* d, size_t n, int* ch, int* rate, int* frames, const char** why) {
    short* out = NULL;
    int chans = 0, hz = 0;
    int fr = stb_vorbis_decode_memory(d, (int)n, &chans, &hz, &out);
    if (fr < 0 || !out) { *why = "cannot decode the OGG file"; return NULL; }
    if (chans > 2) {                    /* keep the first two channels */
        for (int i = 0; i < fr; i++) { out[i * 2] = out[i * chans]; out[i * 2 + 1] = out[i * chans + 1]; }
        chans = 2;
    }
    *ch = chans; *rate = hz; *frames = fr;
    return out;
}

static Value n_load(VM* vm, Value* a) {
    const char* name = vstr(a[0]);
    if (!*name) { ms_vm_fail(vm, "Audio.Load: no file name"); return vint(0); }
    char path[512];
    lib_path(name, path, sizeof path);
    for (int i = 0; i < nsounds; i++) if (!strcmp(sounds[i].path, path)) return vint(i + 1);
    if (nsounds == MAX_SOUNDS) { ms_vm_fail(vm, "Audio.Load: at most %d sounds", MAX_SOUNDS); return vint(0); }
    FILE* f = fopen(path, "rb");
    if (!f) { ms_vm_fail(vm, "Audio.Load: cannot read '%s' (no such file)", path); return vint(0); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* d = (unsigned char*)malloc(n > 0 ? (size_t)n : 1);
    if (!d || (n > 0 && fread(d, 1, (size_t)n, f) != (size_t)n)) { fclose(f); free(d); ms_vm_fail(vm, "Audio.Load: cannot read '%s'", path); return vint(0); }
    fclose(f);
    int ch = 0, rate = 0, frames = 0;
    const char* why = "";
    int16_t* pcm = NULL;
    if (n >= 4 && !memcmp(d, "OggS", 4)) pcm = load_ogg(d, (size_t)n, &ch, &rate, &frames, &why);
    else if (n >= 4 && !memcmp(d, "RIFF", 4)) pcm = load_wav(d, (size_t)n, &ch, &rate, &frames, &why);
    else why = "not a WAV or OGG file";
    free(d);
    if (!pcm) { ms_vm_fail(vm, "Audio.Load: '%s': %s", path, why); return vint(0); }
    lock();
    Sound* s = &sounds[nsounds];
    s->pcm = pcm; s->channels = ch; s->rate = rate; s->frames = frames;
    snprintf(s->path, sizeof s->path, "%s", path);
    nsounds++;
    unlock();
    return vint(nsounds);
}

static int sound_of(VM* vm, Value v, const char* what) {
    int i = v.as.i;
    if (i < 1 || i > nsounds) { ms_vm_fail(vm, "%s: %d is not a sound from Audio.Load", what, i); return -1; }
    return i - 1;
}

/* a free voice (1..), else the oldest one */
static Voice* new_voice(void) {
    Voice* best = &voices[1];
    for (int i = 1; i < MAX_VOICES; i++) {
        if (!voices[i].active) { best = &voices[i]; break; }
        if (voices[i].age < best->age) best = &voices[i];
    }
    memset(best, 0, sizeof *best);
    best->age = ++ages;
    return best;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

static void play(VM* vm, Value* a, float vol, float pitch, int loop, const char* what) {
    int s = sound_of(vm, a[0], what);
    if (s < 0) return;
    lock();
    Voice* v = new_voice();
    v->sound = s;
    v->vol = clampf(vol, 0, 4);
    v->step = (double)sounds[s].rate / AUDIO_RATE * clampf(pitch, 0.05f, 20);
    v->loop = loop;
    v->active = 1;
    unlock();
}

static Value n_play(VM* vm, Value* a) { play(vm, a, 1, 1, 0, "Audio.Play"); return vnone(); }
static Value n_play2(VM* vm, Value* a) { play(vm, a, a[1].as.f, 1, 0, "Audio.Play"); return vnone(); }
static Value n_play3(VM* vm, Value* a) { play(vm, a, a[1].as.f, a[2].as.f, 0, "Audio.Play"); return vnone(); }
static Value n_loop(VM* vm, Value* a) { play(vm, a, 1, 1, 1, "Audio.PlayLoop"); return vnone(); }
static Value n_loop2(VM* vm, Value* a) { play(vm, a, a[1].as.f, 1, 1, "Audio.PlayLoop"); return vnone(); }

static Value n_stop(VM* vm, Value* a) {
    int s = sound_of(vm, a[0], "Audio.Stop");
    if (s < 0) return vnone();
    lock();
    for (int i = 1; i < MAX_VOICES; i++) if (voices[i].active && voices[i].sound == s) voices[i].active = 0;
    unlock();
    return vnone();
}
static Value n_stopall(VM* vm, Value* a) {
    (void)vm; (void)a;
    lock();
    for (int i = 1; i < MAX_VOICES; i++) voices[i].active = 0;
    unlock();
    return vnone();
}
static Value n_playing(VM* vm, Value* a) {
    int s = sound_of(vm, a[0], "Audio.Playing");
    if (s < 0) return vbool(0);
    int on = 0;
    lock();
    for (int i = 0; i < MAX_VOICES; i++) if (voices[i].active && voices[i].sound == s) on = 1;
    unlock();
    return vbool(on);
}
static Value n_length(VM* vm, Value* a) {
    int s = sound_of(vm, a[0], "Audio.Length");
    if (s < 0 || sounds[s].rate <= 0) return vfloat(0);
    return vfloat((float)sounds[s].frames / sounds[s].rate);
}
static Value n_volume(VM* vm, Value* a) { (void)vm; master = clampf(a[0].as.f, 0, 4); return vnone(); }

static void music(VM* vm, Value* a, float vol) {
    int s = sound_of(vm, a[0], "Audio.Music");
    if (s < 0) return;
    lock();
    Voice* v = &voices[0];
    if (!(v->active && v->sound == s)) {        /* the same music again: it goes on, only the volume changes */
        memset(v, 0, sizeof *v);
        v->sound = s;
        v->step = (double)sounds[s].rate / AUDIO_RATE;
        v->loop = 1;
        v->active = 1;
    }
    v->vol = clampf(vol, 0, 4);
    unlock();
}
static Value n_music(VM* vm, Value* a) { music(vm, a, 1); return vnone(); }
static Value n_music2(VM* vm, Value* a) { music(vm, a, a[1].as.f); return vnone(); }
static Value n_stopmusic(VM* vm, Value* a) { (void)vm; (void)a; lock(); voices[0].active = 0; unlock(); return vnone(); }

static void tone(float freq, float seconds, float vol, int wave) {
    if (seconds <= 0 || freq <= 0) return;
    if (seconds > 10) seconds = 10;
    lock();
    Voice* v = new_voice();
    v->sound = -1;
    v->wave = wave < WAVE_SQUARE || wave > WAVE_NOISE ? WAVE_SQUARE : wave;
    v->phaseStep = clampf(freq, 1, 20000) / AUDIO_RATE;
    if (v->wave == WAVE_NOISE) v->phaseStep *= 8;    /* noise: a new random value several times per period */
    v->total = (int)(seconds * AUDIO_RATE);
    if (v->total < 1) v->total = 1;
    v->vol = clampf(vol, 0, 4);
    v->seed = ages * 2654435761u;
    v->active = 1;
    unlock();
}
static Value n_tone2(VM* vm, Value* a) { (void)vm; tone(a[0].as.f, a[1].as.f, 1, WAVE_SQUARE); return vnone(); }
static Value n_tone3(VM* vm, Value* a) { (void)vm; tone(a[0].as.f, a[1].as.f, a[2].as.f, WAVE_SQUARE); return vnone(); }
static Value n_tone4(VM* vm, Value* a) { (void)vm; tone(a[0].as.f, a[1].as.f, a[2].as.f, a[3].as.i); return vnone(); }

static const NativeDef audio[] = {
    {"Audio", "Load", 1, {S}, I, n_load},
    {"Audio", "Play", 1, {I}, VD, n_play},
    {"Audio", "Play", 2, {I, F}, VD, n_play2},
    {"Audio", "Play", 3, {I, F, F}, VD, n_play3},
    {"Audio", "PlayLoop", 1, {I}, VD, n_loop},
    {"Audio", "PlayLoop", 2, {I, F}, VD, n_loop2},
    {"Audio", "Stop", 1, {I}, VD, n_stop},
    {"Audio", "StopAll", 0, {0}, VD, n_stopall},
    {"Audio", "Playing", 1, {I}, B, n_playing},
    {"Audio", "Length", 1, {I}, F, n_length},
    {"Audio", "Volume", 1, {F}, VD, n_volume},
    {"Audio", "Music", 1, {I}, VD, n_music},
    {"Audio", "Music", 2, {I, F}, VD, n_music2},
    {"Audio", "StopMusic", 0, {0}, VD, n_stopmusic},
    {"Audio", "Tone", 2, {F, F}, VD, n_tone2},
    {"Audio", "Tone", 3, {F, F, F}, VD, n_tone3},
    {"Audio", "Tone", 4, {F, F, F, I}, VD, n_tone4},
};

static const ConstDef audio_consts[] = {
    {"Wave", "Square", 0, WAVE_SQUARE, 0}, {"Wave", "Sine", 0, WAVE_SINE, 0}, {"Wave", "Triangle", 0, WAVE_TRIANGLE, 0},
    {"Wave", "Saw", 0, WAVE_SAW, 0}, {"Wave", "Noise", 0, WAVE_NOISE, 0},
};

void lib_register_audio(void) { MS_REGISTER(audio); MS_REGISTER_CONSTS(audio_consts); }
