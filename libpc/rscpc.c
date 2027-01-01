/* Resource files of Atari programs, which have the high byte of each number first: resource_turn() makes one in memory right for this processor,
 * before its offsets become addresses. Not for colour icons. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE. */
#include <gem.h>
static void words(char *p, long n)
{
    for (; n > 0; n--, p += 2)
    {
        char c = p[0];
        p[0] = p[1];
        p[1] = c;
    }
}
static void longs(char *p, long n)
{
    for (; n > 0; n--, p += 4)
    {
        char c = p[0], d = p[1];
        p[0] = p[3];
        p[1] = p[2];
        p[2] = d;
        p[3] = c;
    }
}
/* n structures, each of some longs and then some words */
static void both(char *p, int n, int l, int w)
{
    for (; n > 0; n--, p += l * 4 + w * 2)
    {
        longs(p, l);
        words(p + l * 4, w);
    }
}
void resource_turn(void *rsc)
{
    char *r = rsc;
    unsigned short *h = rsc;
    int i;
    if (r[0] || !r[1] && h[9] < h[17] && h[1] < h[17] && h[5] < h[17] && h[17] > 36 && h[1] >= 36 && h[11] < 0x100)
    {
        return;                                 /* it is right already */
    }
    words(r, 18);
    for (i = 0; i < h[10]; i++)
    {
        char *o = r + h[1] + i * 24L;
        words(o, 6);
        longs(o + 12, 1);
        words(o + 16, 4);
    }
    both(r + h[2], h[12], 3, 8);
    both(r + h[3], h[13], 3, 11);
    both(r + h[4], h[14], 1, 5);
    longs(r + h[5], h[15]);
    longs(r + h[8], h[16]);
    longs(r + h[9], h[11]);
}
