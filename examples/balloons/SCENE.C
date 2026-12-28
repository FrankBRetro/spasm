/* The background and the balloons: nothing is loaded, all of it is computed when the program begins, in about a second on a plain ST.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <string.h>
#include "SCENE.H"

enum { SUN = 7, FAR, NEAR, DARK, WHITE, RED, YELLOW, GREEN, BLUE };            /* 0 to 6 are the sky, from the top down */
enum { SHORE = 136, SUN_X = 212, SUN_Y = 100, SUN_R = 15 };
const short palette[16] = { 0x013, 0x124, 0x235, 0x435, 0x634, 0x743, 0x753, 0x775, 0x323, 0x112, 0x001, 0x777, 0x711, 0x760, 0x151, 0x146 };

short large[KINDS][32 * 10], small[KINDS][16 * 5];
static const unsigned char raster[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

/* where the mask has a 1, 16 dots get this colour */
static void dots(short *to, unsigned short mask, int colour)
{
    int k;
    for (k = 0; k < 4; k++, colour >>= 1)
    {
        to[k] = to[k] & ~mask | (colour & 1 ? mask : 0);
    }
}
/* a line of mountains: for each column of 320 how high they are. Halfway between two known places, and a little higher or lower */
static void ridge(unsigned char *h, int seed, int low, int rough)
{
    int step, x;
    unsigned short r = seed;
    for (x = 0; x <= 320; x += 64)
    {
        r = r * 25173 + 13849;
        h[x] = low + (r >> 8) % rough;
    }
    for (step = 32; step; step >>= 1, rough = rough * 5 / 8)
    {
        for (x = step; x < 320; x += 2 * step)
        {
            int v = h[x - step] + h[x + step] >> 1;
            r = r * 25173 + 13849;
            v += (r >> 8) % (rough + 1) - rough / 2;
            h[x] = v < 1 ? 1 : v;
        }
    }
}
static void mountains(short *page, const unsigned char *h, int colour)
{
    int g, i, y, top;
    for (g = 0; g < 20; g++, h += 16)
    {
        for (top = 0, i = 0; i < 16; i++)
        {
            top = h[i] > top ? h[i] : top;
        }
        for (y = top; y > 0; y--)
        {
            unsigned short m = 0;
            for (i = 0; i < 16; i++)
            {
                m = m << 1 | (h[i] >= y);
            }
            dots(page + (SHORE - y) * 80 + g * 4, m, colour);
        }
    }
}
void scene_paint(short *page)
{
    static unsigned char h[321];
    int x, y, i, g;
    for (y = 0; y < SHORE; y++)                 /* the sky: seven colours, and mixed ones between them */
    {
        int v = y * 96 / SHORE, colour = v >> 4, part = v & 15;
        unsigned short m = 0;
        short *line = page + y * 80;
        for (i = 0; i < 16; i++)
        {
            m = m << 1 | (raster[y & 3][i & 3] < part);
        }
        dots(line, 0xffff, colour);
        dots(line, m, colour + 1);
        for (g = 1; g < 20; g++)
        {
            memcpy(line + g * 4, line, 8);
        }
    }
    for (y = -SUN_R; y <= SUN_R; y++)
    {
        for (g = (SUN_X - SUN_R) >> 4; g <= (SUN_X + SUN_R) >> 4; g++)
        {
            unsigned short m = 0;
            for (i = 0; i < 16; i++)
            {
                x = g * 16 + i - SUN_X;
                m = m << 1 | (x * x + y * y <= SUN_R * SUN_R + 8);
            }
            dots(page + (SUN_Y + y) * 80 + g * 4, m, SUN);
        }
    }
    ridge(h, 4711, 18, 34);
    mountains(page, h, FAR);
    ridge(h, 815, 4, 20);
    mountains(page, h, NEAR);
    for (y = SHORE; y < GROUND; y++)            /* the lake: what is over it, upside down and longer. The waves are lines that are dark, or show another place */
    {
        int deep = y - SHORE, wave = deep * (deep + 7) >> 2 & 7;
        short *line = page + y * 80;
        memcpy(line, page + (SHORE - 1 - (deep * 3 >> 1) - (wave == 3 ? 5 : 0)) * 80, 160);
        for (g = 0; g < 20; g++)
        {
            unsigned short m = y & 1 ? 0x5555 : 0;
            if (wave == 1)
            {
                m = 0xffff;
            }
            dots(line + g * 4, m, deep < 28 ? 1 : 0);
        }
    }
}

/* the balloon has 32 x 32 dots. What colour is this one? -1: none */
static int balloon(int x, int y, int kind)
{
    static const unsigned char cloth[KINDS][2] = { { RED, WHITE }, { YELLOW, RED }, { GREEN, YELLOW }, { BLUE, WHITE } };
    static const unsigned char half[25] = { 3, 6, 8, 9, 10, 11, 12, 13, 13, 13, 13, 13, 13, 12, 12, 11, 10, 9, 9, 8, 7, 6, 5, 4, 3 };
    int dx = x * 2 - 31, a = dx < 0 ? -dx : dx, h, u;           /* dx: twice as far as it is from the middle */
    if (y < 25)
    {
        h = half[y] * 2;
        if (a > h)
        {
            return -1;
        }
        if (y == 24)
        {
            return DARK;
        }
        u = a * 16 / h;                         /* the stripes run from the top to the bottom, narrower at the sides: it is round */
        u = u < 4 ? 0 : u < 10 ? 1 : u < 14 ? 2 : 3;
        if (dx > 0 && a * 16 / h + (raster[y & 3][x & 3] >> 1) > 17)
        {
            return DARK;                        /* the shadow, for the sun is on the other side */
        }
        return cloth[kind][u & 1];
    }
    if (y < 28)
    {
        return a == 5 ? DARK : -1;              /* ropes */
    }
    return a <= 7 ? y == 28 ? YELLOW : DARK : -1;
}
static void picture(short *to, int kind, int words, int by)
{
    int x, y, k, c;
    for (y = 0; y < words * 16; y++, to += words * 5)
    {
        for (x = 0; x < words * 16; x++)
        {
            c = balloon(x * by + (by >> 1), y * by, kind);
            if (c >= 0)
            {
                unsigned short bit = 0x8000 >> (x & 15);
                to[x >> 4] |= bit;              /* the mask */
                for (k = 0; k < 4; k++)
                {
                    if (c >> k & 1)
                    {
                        to[(k + 1) * words + (x >> 4)] |= bit;
                    }
                }
            }
        }
    }
}
void balloons_make(void)
{
    int i;
    memset(large, 0, sizeof large);
    memset(small, 0, sizeof small);
    for (i = 0; i < KINDS; i++)
    {
        picture(large[i], i, 2, 1);
        picture(small[i], i, 1, 2);
    }
}
