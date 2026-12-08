/* MiniSharp - sound: Audio.Load / Play / Music / Tone (lib/audio.c).
 * The library mixes every playing voice itself into 48000 Hz stereo 16-bit; the host only plays what
 * lib_audio_mix gives (Studio: an SDL audio device whose callback calls it). Without a host nothing is heard,
 * but the program works the same (tests). */
#ifndef MS_AUDIO_H
#define MS_AUDIO_H
#include <stdint.h>

#define AUDIO_RATE 48000

typedef struct {
    void (*lock)(void);         /* around changes of the voices: the mixer runs on the host's audio thread */
    void (*unlock)(void);
} AudioBackend;

void lib_set_audio(const AudioBackend* b);      /* NULL = none (default) */
/* fills 'frames' stereo frames (2 * frames samples); the host calls it from its audio thread */
void lib_audio_mix(int16_t* out, int frames);
void lib_audio_stop_all(void);                  /* the program stopped: silence (the sounds stay loaded) */
void lib_audio_reset(void);                     /* a new program: silence and forget every sound */
void lib_register_audio(void);                  /* Audio, Wave */

#endif
