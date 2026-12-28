/* Quartet: four threads, a quarter of the screen each. A thread fills its quarter with a picture, cell by cell, empties it again, and goes on with the
 * next picture. All cells are the same work, so how quickly a quarter fills and empties shows how much of the processor its thread gets.
 *
 * How the work is divided:
 *   - the threads compute and write into the page. They call nothing of the system while they do that, and never wait
 *   - the first thread has the keys, the time and the text. It has nice 0 as any other: so it does not cut the turn of a thread short when it wakes up,
 *     which one with a nice value below 0 would, 50 times a second, and then all turns were the same. It comes when a turn ends
 *   - no two threads write the same word: a quarter begins at a multiple of 16 dots, and the text has lines of its own
 *   - they belong to the screen, so they share its time by their nice values. When it changes hands (F9, F10) full_threads ends them and makes them again
 *   - with "a processor for each" they are made before the screen: only then may they go to others. They look at full_where, and sleep when that says so
 * It looks the same on any computer: measure() finds out how quick this one is, and then each cell is computed as often as there is time for.
 * Without SpriNT there are no threads. Then the quarters take turns, and a turn is as long as a thread's would be.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <full.h>
#include <sprthrd.h>
#include <stdio.h>
#include <string.h>
#include <tos.h>
#include <work.h>
#include "QUARTET.H"

typedef struct
{
    int   n;                                    /* 0 to 3 */
    short level;                                /* its priority: see below */
    short nice;                                 /* what the system knows of it */
    long  thread;
    short at;                                   /* so many cells are done */
    short empties;                              /* 1: it takes them away */
    short time;                                 /* of the picture */
    volatile long done;                         /* all cells until now */
    long  before;
    short share;                                /* % */
} PART;
static PART part[PARTS];

/* What a nice value is good for among threads that all compute: how long a turn is, in 200ths of a second. "turn" is for systems without threads */
static const struct { const char *name; short nice, turn; } level[] = { { "HIGH  ", -10, 8 }, { "NORMAL", 0, 4 }, { "LOW   ", 5, 2 }, { "LOWER ", 10, 1 }, { "IDLE  ", 20, 0 } };
enum { LEVELS = 5, NORMAL = 1 };

enum { FILL = 100 };                            /* 200ths of a second for a quarter if a thread had the processor alone: two seconds if four share it */
static int again;                               /* how often each cell is computed for that */
static volatile short over;
static short *volatile page;
static int threads, parallel;

static long ticks(void)
{
    return *(volatile long *)0x4ba;
}

/* ---- a quarter ---- */

static void cell(short *to, int x, int y, int c)                /* 2 x 2 dots */
{
    unsigned char *d = (unsigned char *)to + y * 320L + (x >> 3) * 8 + (x >> 2 & 1), m = 0xc0 >> (x & 3) * 2, n = ~m;
    int k;
    for (k = 4; k; k--, d += 2, c >>= 1)
    {
        if (c & 1)
        {
            d[0] |= m;
            d[160] |= m;
        }
        else
        {
            d[0] &= n;
            d[160] &= n;
        }
    }
}
static void step(PART *p, short *to)            /* the next cell */
{
    unsigned char (*colour)(int cell, int time) = effect[p->n].colour;
    int i, where = order[p->n][p->at], c = 0;
    for (i = again; i; i--)
    {
        c = colour(where, p->time);
    }
    c >>= 4;
    c = p->empties ? 0 : c ? c : 1;
    cell(to + (p->n >> 1) * (HIGH * 2 + 8L) * 80 + (p->n & 1) * 40, where % WIDE, where / WIDE, c);
    p->done++;
    if (++p->at == CELLS)
    {
        p->at = 0;
        p->empties ^= 1;
        p->time += 37;
    }
}
static long draw(void *arg)                     /* a thread */
{
    static volatile long never;
    while (!over)
    {
        if (full_where == FULL_ASLEEP || !page)
        {
            spr_wait(&never, 0, 100);
        }
        else
        {
            step(arg, page);
        }
    }
    return 0;
}

/* ---- the text ---- */

static void captions(int chosen)                /* only the letters that are others than before: all of them would take a plain ST a tenth of a second */
{
    static char shown[PARTS][24];
    static int was[PARTS];
    int i, k;
    char s[40];
    for (i = 0; i < PARTS; i++)
    {
        PART *p = &part[i];
        int front = i == chosen ? 0 : 7;
        sprintf(s, "%-8s%s %3d%% ", effect[i].name, level[p->level].name, p->share);
        s[20] = 0;
        if (chosen < 0 || was[i] != front)
        {
            memset(shown[i], 0, sizeof shown[i]);
        }
        was[i] = front;
        for (k = 0; k < 20 && chosen >= 0; k++)
        {
            if (s[k] != shown[i][k])
            {
                char one[2];
                one[0] = shown[i][k] = s[k];
                one[1] = 0;
                full_text(page, (i & 1) * 20 + k, (i >> 1) * (HIGH * 2 + 8) + HIGH * 2, one, front, 7 - front);
            }
        }
    }
}
static void shares(void)                        /* since the last time */
{
    long work[PARTS], all = 0;
    int i;
    for (i = 0; i < PARTS; i++)
    {
        long d = part[i].done;
        work[i] = d - part[i].before;
        part[i].before = d;
        all += work[i];
    }
    for (i = 0; i < PARTS && all; i++)
    {
        part[i].share = (short)((work[i] * 100 + all / 2) / all);
    }
}

/* ---- the first thread ---- */

static void set_level(PART *p, int to)
{
    p->level = to < 0 ? 0 : to >= LEVELS ? LEVELS - 1 : to;
    if (threads && p->thread > 0)
    {
        Prenice((int)p->thread, level[p->level].nice - p->nice);
        p->nice = level[p->level].nice;
    }
}
static void begin_all(void)
{
    int i;
    if (!threads)
    {
        return;
    }
    over = 0;
    for (i = 0; i < PARTS; i++)
    {
        PART *p = &part[i];
        p->thread = spr_thread(draw, p, NULL, 6000, parallel ? THREAD_PARALLEL : 0);
        p->nice = 0;                            /* a thread begins with that of the one that makes it */
        set_level(p, p->level);
    }
}
static void end_all(void)
{
    int i;
    over = 1;
    for (i = 0; i < PARTS; i++)
    {
        PART *p = &part[i];
        if (p->thread > 0)
        {
            Prenice((int)p->thread, -p->nice);          /* one with IDLE would take long to come to its end */
            spr_thread_join((short)p->thread, NULL, THR_FOREVER);
        }
        p->thread = 0;
    }
}
static void moves(int on)                       /* the screen changes hands */
{
    if (!parallel)
    {
        on ? begin_all() : end_all();
    }
}
static void measure(short *to)                      /* how quick is this computer? */
{
    PART p;
    long begin, t, n;
    memset(&p, 0, sizeof p);
    again = 1;
    for (;;)
    {
        n = 0;
        p.at = p.empties = 0;
        begin = Supexec(ticks);
        while ((t = Supexec(ticks)) == begin)
        {
        }
        begin = t;
        do
        {
            step(&p, to);                      /* it draws, too: the first quarter begins already */
            n++;
        } while ((t = Supexec(ticks)) - begin < 10 && n < 500);
        if (t - begin >= 5 || again > 1000000)
        {
            break;
        }
        again *= 4;                             /* too quick to measure */
    }
    n = CELLS / 10 * (t - begin) * 10 / n;      /* so long would it take for all of them */
    again = n > FILL ? again : (int)((double)again * FILL / n + 0.5);
    again = again < 1 ? 1 : again;
    part[0].at = p.at;
}
int show(int processors)
{
    int i, k, steps, chosen = 0, round = 0, fresh = 1;
    long looked = 0, now = 0;
    short *first;
    threads = thr_there();
    work_threads();                             /* the rule, though these call neither malloc nor files */
    memset(part, 0, sizeof part);
    for (i = 0; i < PARTS; i++)
    {
        part[i].n = i;
        part[i].level = NORMAL;
        part[i].time = i * 50;
    }
    parallel = threads && processors;
    page = NULL;
    if (parallel)                               /* they wait until there is a page */
    {
        begin_all();
    }
    if (!full_open(FULL_LOW))                   /* first of all, for the user has clicked and wants to see something. What takes long comes after it */
    {
        end_all();
        return 0;
    }
    full_name = "Quartet";
    full_threads = moves;
    full_colours(palette);
    first = full_page();                        /* one page is enough: all draw into it while it is shown */
    full_show();
    full_text(first, 0, 192, "ONE MOMENT", 8, 0);
    tables_make();
    measure(first);
    full_text(first, 0, 192, threads ? "1-4 CHOOSE  + - PRIORITY  F9 F10 ESC    " : "TAKING TURNS: NO THREADS  1-4 + - ESC   ", 8, 0);
    captions(-1);                               /* nothing is shown yet */
    page = first;                               /* now they may draw */
    if (!parallel)
    {
        begin_all();
    }
    while ((steps = full_wait()) != 0)
    {
        now += steps;
        if (!threads)
        {
            round++;
            for (i = 0; i < PARTS; i++)
            {
                k = level[part[i].level].turn;
                if (k || !(round & 7))
                {
                    long end = Supexec(ticks) + k;
                    do
                    {
                        step(&part[i], page);
                    } while (Supexec(ticks) < end);
                }
            }
        }
        for (k = 0; k < PARTS; k++)
        {
            if (full_hit(2 + k))                /* the keys 1 to 4 */
            {
                chosen = k;
                fresh = 1;
            }
        }
        k = (full_hit(12) || full_hit(74) || full_hit(KEY_DOWN)) - (full_hit(13) || full_hit(27) || full_hit(78) || full_hit(KEY_UP));          /* - and +, wherever they are */
        if (k)
        {
            set_level(&part[chosen], part[chosen].level + k);
            fresh = 1;
        }
        if (now - looked >= 50)
        {
            shares();
            looked = now;
            fresh = 1;
        }
        if (fresh)
        {
            captions(chosen);
            fresh = 0;
        }
    }
    end_all();
    full_threads = NULL;
    full_close();
    return 1;
}
