/* The balloons fly. BLIT.H draws them, with the blitter if there is one, and that is all that this program does by itself:
 *   - for each picture there is one list: first the pieces of background where balloons were, then the balloons, the far ones first
 *   - there are three pages, so each remembers what is on it. The background is a fourth one, that is never shown
 *   - they move by time, not by picture: with fewer pictures a second they are just as quick
 *   - F9 lets it sleep and F10 lets it go on behind the desktop: full_wait does that, there is nothing about it here
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <blit.h>
#include <full.h>
#include <stdio.h>
#include <string.h>
#include <tos.h>
#include "SCENE.H"

enum { MOST = 40, SIZE = 32000 };
static struct
{
    int   n;                                    /* so many are on this page */
    short x[MOST], y[MOST];
} seen[3];
static BLIT list[2 * MOST];

/* 0 to 255 and back, softly at both ends */
static int swing(long t)
{
    int v = (int)(t >> 2) & 255, up = v < 128 ? v : 255 - v;    /* 0 to 127 */
    up = up < 64 ? up * up >> 5 : 255 - ((127 - up) * (127 - up) >> 5);
    return up;
}
/* one in four is large, and in front of the others */
static int is_large(int i, int n)
{
    return i >= n - (n + 3) / 4 * 2;
}
static void place(int i, int width, long t, short *x, short *y)
{
    int far = width == 16;
    long go = far ? t >> 2 : t >> 1;            /* what is far away seems to be slower */
    *x = (short)(swing(go * (3 + i % 3) / 3 + i * 397L) * (long)(320 - width) >> 8);
    *y = (short)((far ? 6 : 2) + (swing(go * (2 + i % 5) / 2 + i * 211L) * (long)(far ? 100 : 150) >> 8));
}

int fly(void)
{
    int steps, i, k, page_no, count = 12, blitter, fresh = 3, pictures = 0, rate = 0;
    long t = 0, since = 0;
    char *room = (char *)Mxalloc(SIZE, 0), text[60];            /* where the blitter can see it */
    short *background, *page;
    if ((long)room == -32)
    {
        room = Malloc(SIZE);
    }
    if ((long)room <= 0)
    {
        return 0;
    }
    if (!full_open(FULL_LOW))
    {
        Mfree(room);
        return 0;
    }
    full_name = "Balloons";
    background = (short *)room;
    page = full_page();
    full_colours(palette);
    full_show();                                /* the user sees how it is painted */
    scene_paint(page);
    memcpy(background, page, SIZE);
    balloons_make();
    for (i = 0; i < 3; i++)
    {
        memcpy(full_page() == page ? background : full_page(), background, SIZE);
        full_show();
        seen[i].n = 0;
    }
    blitter = blit_can();
    while ((steps = full_wait()) != 0)
    {
        int n = 0;
        t += steps;
        k = (full_hit(13) || full_hit(27) || full_hit(78) || full_hit(KEY_UP)) - (full_hit(12) || full_hit(74) || full_hit(KEY_DOWN));          /* + and -, wherever they are */
        if (k)
        {
            count += k * 4;
            count = count < 4 ? 4 : count > MOST ? MOST : count;
            fresh = 3;
        }
        if (full_hit(48))                       /* B */
        {
            blit_use(!blitter);
            blitter = blit_can();
            fresh = 3;
        }
        if (t - since >= 50)                    /* a second */
        {
            k = (int)((pictures * 50L + (t - since) / 2) / (t - since));
            if (k != rate)
            {
                rate = k;
                fresh = 3;
            }
            pictures = 0;
            since = t;
        }
        page = full_page();
        page_no = full_page_number();
        for (i = 0; i < seen[page_no].n; i++)
        {
            k = is_large(i, seen[page_no].n) ? 32 : 16;
            n = blit_back(list, n, page, background, seen[page_no].x[i], seen[page_no].y[i], k, k);
        }
        for (i = 0; i < count; i++)
        {
            short x, y;
            k = is_large(i, count) ? 32 : 16;
            place(i, k, t, &x, &y);
            n = blit_sprite(list, n, page, x, y, k == 32 ? large[i % KINDS] : small[i % KINDS], k, k);
            seen[page_no].x[i] = x;
            seen[page_no].y[i] = y;
        }
        seen[page_no].n = count;
        blit_run(list, n);
        if (fresh)                              /* on each of the pages */
        {
            sprintf(text, "%2d BALLOONS + -  %s B  %2d A SEC", count, blitter ? "BLITTER  " : "PROCESSOR", rate);
            full_text(page, 0, GROUND, text, 11, 10);
            fresh--;
        }
        full_show();
        pictures++;
    }
    full_close();
    Mfree(room);
    return 1;
}
