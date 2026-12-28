/* Four pictures for Quartet: a tunnel, a plasma, ripples and a flower. They come out of small tables and short integers, for a 68000's sake.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "QUARTET.H"

/* 0 is an empty cell; the others go round in a circle: blue, white, yellow, red, night */
const short palette[16] = { 0x000, 0x014, 0x025, 0x037, 0x147, 0x357, 0x567, 0x777, 0x775, 0x763, 0x750, 0x730, 0x611, 0x413, 0x304, 0x103 };

short order[PARTS][CELLS];
static unsigned char wave[256];                                 /* a sine, 0 to 255 */
static unsigned char angle[CELLS], depth[CELLS], far[CELLS];    /* of a cell, seen from the middle, and how far down a tunnel */
static unsigned char column[CELLS], row[CELLS];

/* A plain ST has to make the tables, too, while somebody waits: so there is no floating point, the first quarter of the sine and the angles are here,
 * and only a quarter of the places is computed. The others are its mirror images */
static const unsigned char quarter[65] =
{
    127, 130, 133, 136, 139, 143, 146, 149, 152, 155, 158, 161, 164, 167, 170, 173,
    176, 179, 181, 184, 187, 190, 192, 195, 198, 200, 203, 205, 208, 210, 213, 215,
    217, 219, 221, 223, 225, 227, 229, 231, 233, 235, 236, 238, 239, 241, 242, 243,
    245, 246, 247, 248, 249, 250, 251, 251, 252, 253, 253, 253, 254, 254, 254, 254,
    254
};
static const unsigned char arc[65] =            /* the angle whose tangent is n/64: 32 is an eighth of a circle */
{
    0, 1, 1, 2, 3, 3, 4, 4, 5, 6, 6, 7, 8, 8, 9, 9,
    10, 11, 11, 12, 12, 13, 13, 14, 15, 15, 16, 16, 17, 17, 18, 18,
    19, 19, 20, 20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 25, 26,
    26, 27, 27, 27, 28, 28, 29, 29, 29, 30, 30, 30, 31, 31, 31, 32,
    32
};


static void places(void)
{
    short x, y, i;
    for (i = 0; i <= 64; i++)
    {
        wave[i] = wave[128 - i] = quarter[i];
        wave[128 + i & 255] = wave[256 - i & 255] = 255 - quarter[i];
    }
    for (y = 0; y < HIGH / 2; y++)              /* down from the middle, and to the right of it */
    {
        short dy = 2 * y + 1, r = dy, square = dy * dy + 1, next = (r + 1) * (r + 1);           /* r: twice the distance */
        short below = (HIGH / 2 + y) * WIDE + WIDE / 2, above = (HIGH / 2 - 1 - y) * WIDE + WIDE / 2;
        for (x = 0; x < WIDE / 2; x++)
        {
            short dx = 2 * x + 1, a = dx > dy ? arc[(short)(dy << 6) / dx] : 64 - arc[(short)(dx << 6) / dy], d;
            while (next <= square)
            {
                r++;
                next += 2 * r + 1;
            }
            square += 4 * dx + 4;               /* of the next dx, that is 2 more */
            d = (short)3000 / (short)(r + 2);
            d = d > 255 ? 255 : d;
            angle[below + x] = a;
            angle[below - 1 - x] = 128 - a;
            angle[above + x] = -a;
            angle[above - 1 - x] = 128 + a;
            far[below + x] = far[below - 1 - x] = far[above + x] = far[above - 1 - x] = r;
            depth[below + x] = depth[below - 1 - x] = depth[above + x] = depth[above - 1 - x] = d;
        }
    }
    for (y = i = 0; y < HIGH; y++)
    {
        for (x = 0; x < WIDE; x++, i++)
        {
            column[i] = x;
            row[i] = y;
        }
    }
}

/* ---- in which order ---- */

static void iris(short *to)                     /* from the middle outwards: sorted by the distance */
{
    static short from[101];
    short i, n = 0, k;
    for (i = 0; i <= 100; i++)
    {
        from[i] = 0;
    }
    for (i = 0; i < CELLS; i++)
    {
        from[far[i]]++;
    }
    for (i = 0; i <= 100; i++)
    {
        k = from[i];
        from[i] = n;
        n += k;
    }
    for (i = 0; i < CELLS; i++)
    {
        to[from[far[i]]++] = i;
    }
}
static void dissolve(short *to)                 /* a shift register that comes to each number from 1 to 4095 once */
{
    unsigned short r = 1;
    short n = 0;
    while (n < CELLS)
    {
        if (r <= CELLS)
        {
            to[n++] = r - 1;
        }
        r = r & 1 ? r >> 1 ^ 0xe08 : r >> 1;
    }
}
static void spiral(short *to)                   /* along the edge, and round and round to the middle */
{
    short left = 0, right = WIDE - 1, top = 0, bottom = HIGH - 1, i;
    while (left <= right && top <= bottom)
    {
        for (i = left; i <= right; i++)
        {
            *to++ = top * WIDE + i;
        }
        top++;
        for (i = top; i <= bottom; i++)
        {
            *to++ = i * WIDE + right;
        }
        right--;
        for (i = right; i >= left && top <= bottom; i--)
        {
            *to++ = bottom * WIDE + i;
        }
        bottom--;
        for (i = bottom; i >= top && left <= right; i--)
        {
            *to++ = i * WIDE + left;
        }
        left++;
    }
}
static void sweep(short *to)                    /* from corner to corner */
{
    short d, y;
    for (d = 0; d < WIDE + HIGH - 1; d++)
    {
        for (y = d < WIDE ? 0 : d - WIDE + 1; y < HIGH && y <= d; y++)
        {
            *to++ = y * WIDE + d - y;
        }
    }
}
void tables_make(void)
{
    places();
    iris(order[0]);
    dissolve(order[1]);
    spiral(order[2]);
    sweep(order[3]);
}

/* ---- in which colour: two waves each ---- */

static unsigned char tunnel(int cell, int time)
{
    short d = depth[cell];
    return (unsigned char)((wave[d + time & 255] + wave[(angle[cell] << 2) + (d >> 1) + time & 255]) >> 1);
}
static unsigned char plasma(int cell, int time)
{
    short x = column[cell];
    return (unsigned char)((wave[(x << 1) + x + time & 255] + wave[(row[cell] << 2) + x - time & 255]) >> 1);
}
static unsigned char ripples(int cell, int time)
{
    short r = far[cell];
    return (unsigned char)((wave[(r << 3) - time & 255] + wave[(column[cell] << 1) + r + time & 255]) >> 1);
}
static unsigned char flower(int cell, int time)
{
    short r = far[cell];
    return (unsigned char)((wave[(angle[cell] * 5) + r + time & 255] + wave[(r << 1) + r - time & 255]) >> 1);
}

const EFFECT effect[PARTS] = { { "TUNNEL", tunnel }, { "PLASMA", plasma }, { "RIPPLES", ripples }, { "FLOWER", flower } };
