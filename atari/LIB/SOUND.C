/* see sound.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <sound.h>
#include <easy.h>
#include <tos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- in memory ---- */

SOUND *sound_new(long frames, long rate, int bits, int channels)
{
    SOUND *s = calloc(1, sizeof *s);
    if (!s)
    {
        return NULL;
    }
    s->data = calloc(frames + 1, bits / 8 * channels);
    if (!s->data)
    {
        free(s);
        return NULL;
    }
    s->frames = frames;
    s->rate = rate;
    s->bits = bits;
    s->channels = channels;
    return s;
}

void sound_free(SOUND *s)
{
    if (s)
    {
        free(s->data);
        free(s);
    }
}

int sound_get(const SOUND *s, long f, int c)
{
    f = s->channels == 2 ? 2 * f + c : f;
    return s->bits == 16 ? ((short *)s->data)[f] : ((signed char *)s->data)[f] * 256;
}

void sound_set(SOUND *s, long f, int c, int v)
{
    v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
    f = s->channels == 2 ? 2 * f + c : f;
    if (s->bits == 16)
    {
        ((short *)s->data)[f] = v;
    }
    else
    {
        ((signed char *)s->data)[f] = v >= 32640 ? 127 : (v + 128) >> 8;
    }
}

/* ---- files ---- */

static long le(const unsigned char *p, int n)
{
    long v = 0;
    while (n--)
    {
        v = v << 8 | p[n];
    }
    return v;
}

static long be(const unsigned char *p, int n)
{
    long v = 0;
    while (n--)
    {
        v = v << 8 | *p++;
    }
    return v;
}

/* what the file has, in our order: flip: bytes 0 to 255 instead of -128 to 127; swap: the low byte first. deep: 8, 16, 24 or 32 bits */
static SOUND *take(const unsigned char *p, long size, long rate, int deep, int channels, int flip, int swap)
{
    int each = deep / 8, bits = deep > 8 ? 16 : 8;
    long n, i;
    SOUND *s;
    if (size <= 0 || (channels != 1 && channels != 2) || each < 1 || each > 4 || deep & 7 || rate < 100 || rate > 200000)
    {
        return NULL;
    }
    s = sound_new(size / each / channels, rate, bits, channels);
    if (!s)
    {
        return NULL;
    }
    n = s->frames * channels;
    if (bits == 8)
    {
        memcpy(s->data, p, n);
        for (i = 0; flip && i < n; i++)
        {
            ((char *)s->data)[i] ^= 128;
        }
    }
    else
    {
        unsigned char *o = s->data;
        for (i = 0; i < n; i++, p += each, o += 2)
        {
            o[0] = p[swap ? each - 1 : 0];
            o[1] = p[swap ? each - 2 : 1];
            if (flip)
            {
                o[0] ^= 128;
            }
        }
    }
    return s;
}

SOUND *sound_make(const void *file, long size)
{
    const unsigned char *b = file, *p, *end = b + size;
    int deep = 0, channels = 0, kind = 0;
    long rate = 0, n;
    if (size > 12 && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WAVE", 4))
    {
        for (p = b + 12; p + 8 <= end; p += 8 + n + (n & 1))
        {
            n = le(p + 4, 4);
            if (!memcmp(p, "fmt ", 4) && p + 24 <= end)
            {
                kind = le(p + 8, 2);
                channels = le(p + 10, 2);
                rate = le(p + 12, 4);
                deep = le(p + 22, 2);
                if (kind == 0xfffe && n >= 40)
                {
                    kind = le(p + 32, 2);
                }
            }
            else if (!memcmp(p, "data", 4))
            {
                if (n < 0 || n > end - p - 8)   /* some programs do not know the length */
                {
                    n = end - p - 8;
                }
                return kind == 1 ? take(p + 8, n, rate, deep, channels, deep == 8, 1) : NULL;
            }
            if (n < 0)
            {
                break;
            }
        }
        return NULL;
    }
    if (size > 128 && !memcmp(b, "2BIT", 4))    /* AVR, from the Atari */
    {
        channels = be(b + 12, 2) ? 2 : 1;
        deep = be(b + 14, 2);
        return take(b + 128, size - 128, be(b + 22, 4) & 0xffffff, deep, channels, be(b + 16, 2) == 0, 0);
    }
    if (size > 24 && !memcmp(b, ".snd", 4))     /* AU, from Sun and NeXT */
    {
        n = be(b + 4, 4);
        kind = be(b + 12, 4);
        return n < 24 || n > size || (kind != 2 && kind != 3) ? NULL : take(b + n, size - n, be(b + 16, 4), kind == 3 ? 16 : 8, be(b + 20, 4), 0, 0);
    }
    return NULL;
}

SOUND *sound_load(const char *path)
{
    long size;
    char *b = file_read(path, &size);
    SOUND *s = b ? sound_make(b, size) : NULL;
    free(b);
    return s;
}

static unsigned char *put(unsigned char *p, long v, int n, int low_first)
{
    int i;
    for (i = 0; i < n; i++)
    {
        p[low_first ? i : n - 1 - i] = v >> 8 * i;
    }
    return p + n;
}

int sound_save(const SOUND *s, const char *path)
{
    unsigned char head[128], *p = head, *b;
    const char *e = strrchr(path, '.');
    long all = s->frames * s->channels * (s->bits / 8), f, i, n, done;
    int wav = 0, ok;
    memset(head, 0, sizeof head);
    if (e && !stricmp(e, ".AVR"))
    {
        memcpy(p, "2BIT", 4);
        put(p + 12, s->channels == 2 ? -1 : 0, 2, 0);
        put(p + 14, s->bits, 2, 0);
        put(p + 16, -1, 2, 0);
        put(p + 20, -1, 2, 0);                  /* no MIDI note */
        put(p + 22, 0xff000000 | s->rate, 4, 0);
        put(p + 26, s->frames, 4, 0);
        put(p + 34, s->frames, 4, 0);
        p += 128;
    }
    else if (e && !stricmp(e, ".AU"))
    {
        memcpy(p, ".snd", 4);
        p = put(p + 4, 24, 4, 0);
        p = put(p, all, 4, 0);
        p = put(p, s->bits == 16 ? 3 : 2, 4, 0);
        p = put(p, s->rate, 4, 0);
        p = put(p, s->channels, 4, 0);
    }
    else if (!e || stricmp(e, ".RAW"))
    {
        wav = 1;
        memcpy(p, "RIFF", 4);
        put(p + 4, 36 + all + (all & 1), 4, 1);
        memcpy(p + 8, "WAVEfmt ", 8);
        p = put(p + 16, 16, 4, 1);
        p = put(p, 1, 2, 1);
        p = put(p, s->channels, 2, 1);
        p = put(p, s->rate, 4, 1);
        p = put(p, s->rate * s->channels * (s->bits / 8), 4, 1);
        p = put(p, s->channels * (s->bits / 8), 2, 1);
        p = put(p, s->bits, 2, 1);
        memcpy(p, "data", 4);
        p = put(p + 4, all, 4, 1);
    }
    f = Fcreate(path, 0);
    if (f < 0)
    {
        return 0;
    }
    ok = p == head || Fwrite(f, p - head, head) == p - head;
    b = wav ? malloc(8192) : NULL;
    if (wav && !b)
    {
        ok = 0;
    }
    for (done = 0; ok && done < all; done += n)
    {
        const char *from = (const char *)s->data + done;
        n = all - done;
        if (wav)                                /* the other order */
        {
            n = n > 8192 ? 8192 : n;
            for (i = 0; i < n; i++)
            {
                b[i] = s->bits == 16 ? from[i ^ 1] : from[i] ^ 128;
            }
            from = (const char *)b;
        }
        ok = Fwrite(f, n, from) == n;
    }
    if (wav && ok && all & 1)
    {
        ok = Fwrite(f, 1, "") == 1;
    }
    free(b);
    Fclose(f);
    if (!ok)
    {
        Fdelete(path);
    }
    return ok;
}

#if !defined(__i386__) && !defined(__LP64__)
/* ---- playing ---- a ring of two halves goes round and round; sound_at fills the half that is not heard */

long _xbios_call(const short *words, int n);
void _snd_fill(char *out, const void *in, int n, long step, int part, int kind);

static const SOUND *now;
static long from_, to_, pos, part, step_;              /* pos: what goes into the ring next, and part of 65536; step_: how far for each frame */
static int again_, chip = -1, halves, filled_end;       /* halves: how many have been filled; filled_end: the half that has the last frame, or -1 */
static char *ring, *ring_memory;
static long half, out_rate;                     /* bytes; frames a second */
static int heard, wide;                         /* halves that have been heard; bytes for a frame in the ring */

static long cookie_;
static long look(void)
{
    const long *p = COOKIE_JAR;
    cookie_ = 0;
    while (p && *p)
    {
        if (*p == 0x5f534e44)                   /* _SND */
        {
            cookie_ = p[1];
        }
        p += 2;
    }
    return 0;
}

int sound_can(void)
{
    if (chip < 0)
    {
        Supexec(look);
        chip = cookie_ & 4 ? 2 : cookie_ & 2 ? 1 : 0;
    }
    return chip;
}

#define DMA(n) (*(volatile unsigned char *)(0xffff8901 + (n)))
static int mode;

static long dma_start(void)
{
    unsigned long a = (unsigned long)ring, e = a + 2 * half;
    DMA(0) = 0;
    DMA(2) = a >> 16;
    DMA(4) = a >> 8;
    DMA(6) = a;
    DMA(14) = e >> 16;
    DMA(16) = e >> 8;
    DMA(18) = e;
    DMA(32) = mode;
    DMA(0) = 3;
    return 0;
}

static long dma_stop(void)
{
    DMA(0) = 0;
    return 0;
}

static long dma_where(void)
{
    long a, b;
    do                                          /* it moves while we look */
    {
        a = (long)DMA(8) << 16 | (long)DMA(10) << 8 | DMA(12);
        b = (long)DMA(8) << 16 | (long)DMA(10) << 8 | DMA(12);
    }
    while (a >> 8 != b >> 8);
    return b;
}

static long call(int n, int w1, int w2, int w3, int w4, int w5, int op)
{
    short w[6];
    w[0] = op;
    w[1] = w1;
    w[2] = w2;
    w[3] = w3;
    w[4] = w4;
    w[5] = w5;
    return _xbios_call(w, n);
}

/* one half: as the chip wants it */
static void fill(char *o)
{
    long n = half / wide, left, m, on;
    int kind = (now->bits == 16) + (now->channels == 2 ? 2 : 0) + (chip == 2 ? 4 : 0), size = now->bits / 8 * now->channels;
    while (n > 0)
    {
        if (pos >= to_)
        {
            if (!again_)
            {
                if (filled_end < 0)
                {
                    filled_end = halves;
                }
                memset(o, 0, n * wide);
                break;
            }
            pos = from_ + (pos - to_) % (to_ - from_);
        }
        left = to_ - pos > 8000 ? 8000 : to_ - pos;             /* so many of the sound at most */
        m = ((left << 16) - part + step_ - 1) / step_;
        m = m > n ? n : m;
        _snd_fill(o, (const char *)now->data + pos * size, m, step_, part, kind);
        on = part + m * step_;
        pos += on >> 16;
        part = on & 0xffff;
        o += m * wide;
        n -= m;
    }
    halves++;
}

int sound_play(const SOUND *s, long from, long to, int again)
{
    static const long ste[] = { 6258, 12517, 25033, 50066 };
    static const char div[] = { 1, 2, 3, 4, 5, 7, 9, 11 };
    int i, best = 0;
    if (now)
    {
        sound_stop();
    }
    if (!s || !sound_can() || from < 0 || to > s->frames || from >= to)
    {
        return 0;
    }
    if (!ring)
    {
        half = 32768;
        ring_memory = Mxalloc(2 * half + 4, 0);         /* the chip hears only ST memory */
        if ((long)ring_memory <= 0)
        {
            ring_memory = Malloc(2 * half + 4);
        }
        if ((long)ring_memory <= 0)
        {
            ring_memory = NULL;
            return 0;
        }
        ring = (char *)(((long)ring_memory + 3) & ~3L);
    }
    if (chip == 2)
    {
        for (i = 0; i < 8; i++)
        {
            if (98340 / (div[i] + 1) * 51 >= s->rate * 50)      /* the slowest one that is fast enough */
            {
                best = i;
            }
        }
        out_rate = 98340 / (div[best] + 1);
        wide = 4;
    }
    else
    {
        while (best < 3 && ste[best] * 51 < s->rate * 50)
        {
            best++;
        }
        out_rate = ste[best];
        wide = s->channels;
        mode = best | (wide == 1 ? 128 : 0);
    }
    if (labs(out_rate - s->rate) * 50 < s->rate)        /* less than 2 %: as it is, nobody hears that */
    {
        step_ = 65536;
    }
    else
    {
        step_ = (s->rate / out_rate << 16) + ((s->rate % out_rate << 14) / out_rate << 2);
    }
    now = s;
    from_ = pos = from;
    to_ = to;
    part = 0;
    again_ = again;
    halves = heard = 0;
    filled_end = -1;
    fill(ring);
    fill(ring + half);
    if (chip == 2)
    {
        short w[6];
        unsigned long e = (unsigned long)ring + 2 * half;
        if (call(1, 0, 0, 0, 0, 0, 128) < 0)    /* another program has it */
        {
            now = NULL;
            return 0;
        }
        call(2, 1, 0, 0, 0, 0, 140);
        call(3, 4, 2, 0, 0, 0, 130);            /* the sound memory is heard, */
        call(2, 1, 0, 0, 0, 0, 132);            /* 16 bits and stereo, */
        call(3, 0, 0, 0, 0, 0, 133);
        call(2, 0, 0, 0, 0, 0, 134);
        call(6, 0, 8, 0, div[best], 1, 139);    /* it goes to the loudspeaker */
        w[0] = 131;
        w[1] = 0;
        w[2] = (unsigned long)ring >> 16;
        w[3] = (unsigned long)ring;
        w[4] = e >> 16;
        w[5] = e;
        _xbios_call(w, 6);
        call(2, 3, 0, 0, 0, 0, 136);            /* and goes round and round */
    }
    else
    {
        Supexec(dma_start);
    }
    return 1;
}

void sound_stop(void)
{
    if (!now)
    {
        return;
    }
    if (chip == 2)
    {
        call(2, 0, 0, 0, 0, 0, 136);
        call(1, 0, 0, 0, 0, 0, 129);
    }
    else
    {
        Supexec(dma_stop);
    }
    now = NULL;
}

long sound_at(void)
{
    long at, f;
    if (!now)
    {
        return -1;
    }
    if (chip == 2)
    {
        long where[4];
        short w[3];
        w[0] = 141;
        w[1] = (unsigned long)where >> 16;
        w[2] = (unsigned long)where;
        where[0] = (long)ring;
        _xbios_call(w, 3);
        at = where[0] - (long)ring;
    }
    else
    {
        at = Supexec(dma_where) - (long)ring;
    }
    at = at < 0 || at >= 2 * half ? 0 : at;
    if ((heard & 1) != (at >= half))            /* the other half is heard now: this one can be filled again */
    {
        heard++;
        if (filled_end >= 0 && heard > filled_end)
        {
            sound_stop();
            return -1;
        }
        fill(ring + (heard & 1 ? 0 : half));
    }
    f = (heard / 2 * 2 * half + at) / wide;     /* frames that have been heard */
    f = step_ == 65536 ? f : (long)((double)f * now->rate / out_rate);
    if (again_)
    {
        f %= to_ - from_;
    }
    return from_ + f >= to_ ? to_ - 1 : from_ + f;
}

#elif defined(__LP64__)                         /* programs in the Mac's own code: SpriNTtoMac's native/spide/tos64.c has them */

#elif !defined(__SPRINT__)
int sound_can(void)                             /* PC GEM: nobody there plays */
{
    return 0;
}

int sound_play(const SOUND *s, long from, long to, int again)
{
    (void)s;
    (void)from;
    (void)to;
    (void)again;
    return 0;
}

long sound_at(void)
{
    return -1;
}

void sound_stop(void)
{
}

#else
/* ---- playing with SpriNTtoDOS ---- its U:\\DEV\\AUDIO reads a ring of ours, and mixes it with what others play; sound_at fills it */

typedef struct                                  /* spraudio.h there */
{
    long rate, frames;
    short *out, *in;
    long in_channels, r[3];
    volatile unsigned long written, played, missed, recorded, lost;
    volatile long out_late, in_late, in_state, more[4];
} SHARE;
enum { RING = 16384, VERSION = 0x4130, SHARE_IT = 0x4131 };

static const SOUND *now;
static SHARE *share;
static long from_, to_, pos, ends;              /* pos: what goes into the ring next; ends: the last frame, or -1 */
static int again_, chip = -1, twice, done;      /* twice: each frame so often, for rates that are too low; done: of this one */
static short handle;

int sound_can(void)
{
    if (chip < 0)
    {
        long h = Fopen("U:\\DEV\\AUDIO", 1), v = 0;
        chip = h > 0 && Fcntl((short)h, (long)&v, VERSION) >= 0 && v >= 2 ? 2 : 0;
        if (h > 0)
        {
            Fclose((short)h);
        }
    }
    return chip;
}

static void fill(void)
{
    short *ring = (short *)(share + 1);
    unsigned long w = share->written, p = share->played;
    if ((long)(w - p) < 0)                      /* we were too late */
    {
        w = p + 256;
    }
    for (; (long)(w - p) < RING - 64; w++)
    {
        short *o = ring + (w & (RING - 1)) * 2;
        if (pos >= to_ && again_)
        {
            pos = from_;
        }
        if (pos >= to_)
        {
            if (ends < 0)
            {
                ends = (long)w;
            }
            o[0] = o[1] = 0;
            continue;
        }
        o[0] = (short)sound_get(now, pos, 0);
        o[1] = now->channels == 2 ? (short)sound_get(now, pos, 1) : o[0];
        if (++done == twice)
        {
            done = 0;
            pos++;
        }
    }
    share->written = w;
}

int sound_play(const SOUND *s, long from, long to, int again)
{
    long h;
    if (now)
    {
        sound_stop();
    }
    if (!s || !sound_can() || from < 0 || to > s->frames || from >= to)
    {
        return 0;
    }
    if (!share)
    {
        share = (SHARE *)Mxalloc(sizeof(SHARE) + RING * 4L, 0x23);
        if ((long)share <= 0)
        {
            share = NULL;
            return 0;
        }
    }
    h = Fopen("U:\\DEV\\AUDIO", 1);
    if (h <= 0)
    {
        return 0;
    }
    handle = (short)h;
    memset(share, 0, sizeof *share);
    for (twice = 1; s->rate * twice < 8000; twice++)
    {
    }
    share->rate = s->rate * twice > 96000 ? 96000 : s->rate * twice;
    share->frames = RING;
    share->out = (short *)(share + 1);
    now = s;
    from_ = pos = from;
    to_ = to;
    again_ = again;
    ends = -1;
    done = 0;
    fill();
    if (Fcntl(handle, (long)share, SHARE_IT) < 0)
    {
        sound_stop();
        return 0;
    }
    return 1;
}

void sound_stop(void)
{
    if (now)
    {
        Fclose(handle);
        now = NULL;
    }
}

long sound_at(void)
{
    long f;
    if (!now)
    {
        return -1;
    }
    f = (long)share->played;
    if (ends >= 0 && f >= ends)
    {
        sound_stop();
        return -1;
    }
    fill();
    f = f / twice;
    if (again_)
    {
        f %= to_ - from_;
    }
    return from_ + f >= to_ ? to_ - 1 : from_ + f;
}
#endif
