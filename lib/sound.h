/* Sounds: samples with 8 or 16 bits, from files, played by the STE's and TT's DMA sound or the Falcon's. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 *     SOUND *s = sound_load("BANG.WAV");
 *     sound_play(s, 0, s->frames, 0);          and then sound_at() again and again, for example every 100 ms with app_every: it also gives
 *                                              the sound chip what comes next. -1: it has ended
 *
 * A frame is one sample, or two of them (left and right) if there are two channels. An ST without DMA sound cannot play. */
#ifndef SOUND_H
#define SOUND_H
typedef struct SOUND
{
    void *data;                                 /* signed: bytes, or shorts; left, right, left... */
    long frames, rate;                          /* rate: so many frames are a second */
    short bits, channels;                       /* 8 or 16; 1 or 2 */
} SOUND;
SOUND *sound_new(long frames, long rate, int bits, int channels);       /* silent. NULL: not enough memory */
SOUND *sound_load(const char *path);            /* .WAV, .AVR and .AU; NULL: it cannot be read */
SOUND *sound_make(const void *file, long size); /* the same from memory */
int    sound_save(const SOUND *s, const char *path);        /* by its ending: .AVR, .AU, .RAW, or else .WAV. 1: written */
void   sound_free(SOUND *s);
int    sound_get(const SOUND *s, long frame, int channel);  /* -32768 to 32767, also with 8 bits */
void   sound_set(SOUND *s, long frame, int channel, int value);

int    sound_can(void);                         /* 0: this machine cannot play; 1: 8 bits, STE and TT; 2: 16 bits, Falcon */
int    sound_play(const SOUND *s, long from, long to, int again);       /* again: over and over. The sound must stay in memory. 0: not possible */
long   sound_at(void);                          /* the frame that is heard now, or -1 */
void   sound_stop(void);
#endif
