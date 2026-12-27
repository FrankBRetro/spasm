/* Sort Race: six ways to sort the same bars, all at the same time, each in a thread of its own. The first thread has the window: it draws what the
 * others have done so far, twenty times a second, and the menu, the slider and the window go on working.
 *
 * It shows what WORK.H is for:
 *   - work_start begins a thread, work_report asks whether it is to go on, and ready is called once, in the first thread, when it has ended.
 *   - The threads touch only their own numbers. Nothing in them draws, so there is nothing to lock: the picture is a look over their shoulders.
 *   - They wait with spr_wait, which costs no time, when they are faster than the slider says.
 * Without threads (TOS, MultiTOS) the same program runs, but the six take part one after another.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <formlow.h>
#include <work.h>
#include <sprthrd.h>
#include <tos.h>
#include "FORMS.H"
#include "PLOT.H"

enum { LANES = 6, BARS = 78, HIGH = 80, HZ = 200 };

typedef struct
{
    WORK work;
    unsigned char v[BARS];                      /* what it sorts: 1 to HIGH */
    volatile short a, b;                        /* the two that it has just looked at */
    volatile long steps;                        /* comparisons and moves */
    long begun, took, paid, last;               /* in ticks; paid: how many steps it was allowed so far, times HZ */
    long drawn;                                 /* steps when it was drawn */
    short place;                                /* 1: the first to be ready */
    PLOT bars, marks;
    CONTROL *view, *text;
} LANE;

static LANE lane[LANES];
static int racing, ready_ones, turns;           /* turns: one after another */
static long started;
static volatile long rate = 40;                 /* steps in a second; 0: as fast as it goes */

static long clock200(void)
{
    return *(volatile long *)0x4ba;
}

static long ticks(void)
{
    return Supexec(clock200);
}

/* ---- in the threads ---- */

/* one step: the two bars that it is about. 0: stop */
static int step(LANE *l, int a, int b)
{
    static volatile long never;
    long now;
    l->a = a;
    l->b = b;
    l->steps++;
    if (!rate)
    {
        l->paid = l->steps * HZ;
        l->last = ticks();
        return l->steps & 63 ? !l->work.stop : work_report(&l->work, 0);
    }
    while (l->paid < l->steps * HZ)             /* too early */
    {
        now = ticks();
        l->paid += (now - l->last) * (rate ? rate : 100000);
        l->last = now;
        if (l->paid >= l->steps * HZ)
        {
            break;
        }
        if (!work_report(&l->work, 0))
        {
            return 0;
        }
        if (thr_there())
        {
            spr_wait(&never, 0, 10);
        }
    }
    return !l->work.stop;
}

static void swap(LANE *l, int a, int b)
{
    unsigned char t = l->v[a];
    l->v[a] = l->v[b];
    l->v[b] = t;
}

static void bubble(LANE *l)
{
    int end = BARS - 1, i, last;
    while (end > 0)
    {
        for (i = last = 0; i < end; i++)
        {
            if (!step(l, i, i + 1))
            {
                return;
            }
            if (l->v[i] > l->v[i + 1])
            {
                swap(l, i, i + 1);
                last = i;
            }
        }
        end = last;
    }
}

static void selection(LANE *l)
{
    int i, k, least;
    for (i = 0; i < BARS - 1; i++)
    {
        for (least = i, k = i + 1; k < BARS; k++)
        {
            if (!step(l, least, k))
            {
                return;
            }
            least = l->v[k] < l->v[least] ? k : least;
        }
        if (least != i)
        {
            swap(l, i, least);
        }
    }
}

static int insert(LANE *l, int gap)             /* insertion sort is a Shell sort with the last gap alone */
{
    int i, k;
    for (i = gap; i < BARS; i++)
    {
        for (k = i; k >= gap; k -= gap)
        {
            if (!step(l, k - gap, k))
            {
                return 0;
            }
            if (l->v[k - gap] <= l->v[k])
            {
                break;
            }
            swap(l, k - gap, k);
        }
    }
    return 1;
}

static void insertion(LANE *l)
{
    insert(l, 1);
}

static void shell(LANE *l)
{
    static const short gap[] = { 40, 13, 4, 1 };
    unsigned i;
    for (i = 0; i < sizeof gap / sizeof *gap && insert(l, gap[i]); i++)
    {
        ;
    }
}

static int sink(LANE *l, int top, int n)
{
    int child;
    while ((child = 2 * top + 1) < n)
    {
        if (child + 1 < n)
        {
            if (!step(l, child, child + 1))
            {
                return 0;
            }
            child += l->v[child + 1] > l->v[child];
        }
        if (!step(l, top, child))
        {
            return 0;
        }
        if (l->v[top] >= l->v[child])
        {
            break;
        }
        swap(l, top, child);
        top = child;
    }
    return 1;
}

static void heap(LANE *l)
{
    int i;
    for (i = BARS / 2 - 1; i >= 0; i--)
    {
        if (!sink(l, i, BARS))
        {
            return;
        }
    }
    for (i = BARS - 1; i > 0; i--)
    {
        swap(l, 0, i);
        if (!sink(l, 0, i))
        {
            return;
        }
    }
}

static int part(LANE *l, int from, int to)
{
    int i = from, k = to, middle = l->v[(from + to) / 2];
    while (i <= k)
    {
        while (l->v[i] < middle)
        {
            if (!step(l, i, k))
            {
                return 0;
            }
            i++;
        }
        while (l->v[k] > middle)
        {
            if (!step(l, i, k))
            {
                return 0;
            }
            k--;
        }
        if (i <= k)
        {
            if (!step(l, i, k))
            {
                return 0;
            }
            swap(l, i++, k--);
        }
    }
    return (from >= k || part(l, from, k)) && (i >= to || part(l, i, to));
}

static void quick(LANE *l)
{
    part(l, 0, BARS - 1);
}

static void (*const way[LANES])(LANE *l) = { bubble, selection, insertion, shell, heap, quick };

/* a thread's work */
static long sort(WORK *w)
{
    LANE *l = w->data;
    l->begun = l->last = ticks();
    way[l - lane](l);
    l->took = ticks() - l->begun;
    return 0;
}

/* ---- in the first thread ---- */

static void picture(LANE *l)
{
    int x, high = l->view->h * app_ch / 16 - 2, wide = l->view->w * app_cw / 8 - 2, w = wide / BARS;
    int left = (wide - w * BARS) / 2, marks = l->work.running && l->steps, a = l->a, b = l->b;
    if (!plot_size(&l->bars, wide, high) || !plot_size(&l->marks, wide, high))
    {
        return;
    }
    for (x = 0; x < BARS; x++)
    {
        int h = l->v[x] * (high - 2) / HIGH;
        plot_bar(marks && (x == a || x == b) ? &l->marks : &l->bars, left + x * w, high - h, w > 1 ? w - 1 : 1, h);
    }
}

static void say(LANE *l)
{
    static const char *const th[LANES] = { "1st", "2nd", "3rd", "4th", "5th", "6th" };
    char b[60];
    if (l->place)
    {
        sprintf(b, "%s%s%ld in %ld.%ld s", turns ? "" : th[l->place - 1], turns ? "" : ": ", l->steps, l->took / HZ, l->took % HZ * 10 / HZ);
    }
    else
    {
        sprintf(b, l->steps ? "%ld" : "", l->steps);
    }
    if (strcmp(ctl_text(l->text), b))
    {
        ctl_set_text(l->text, b);
    }
}

static int color(LANE *l)
{
    return l->place == 1 && !turns ? DARK_GREEN : l->place ? DARK_GREY : BLUE;
}

static void show(LANE *l)
{
    l->drawn = l->steps;
    picture(l);
    plot_show(l->view, &l->bars, color(l), &l->marks, RED);
    say(l);
}

void on_draw(FORM *f, CONTROL *c)
{
    int i;
    (void)f;
    for (i = 0; i < LANES; i++)
    {
        if (lane[i].view == c)
        {
            picture(&lane[i]);
            plot_draw(c, &lane[i].bars, color(&lane[i]), 1);
            plot_draw(c, &lane[i].marks, RED, 0);
        }
    }
}

static void look(FORM *f, CONTROL *c)           /* twenty times a second */
{
    int i;
    (void)f;
    (void)c;
    for (i = 0; i < LANES; i++)
    {
        if (lane[i].steps != lane[i].drawn)
        {
            show(&lane[i]);
        }
    }
}

static void buttons(void)
{
    ctl_enable(&main_go, !racing);
    ctl_enable(&main_order, !racing);
    ctl_enable(&main_how, !racing && thr_there());
    ctl_enable(&main_halt, racing);
}

static void ready(WORK *w)
{
    LANE *l = w->data;
    char b[90];
    if (!w->stop)
    {
        l->place = ++ready_ones;
    }
    show(l);
    if (turns && !w->stop && l - lane < LANES - 1)             /* the next one's turn */
    {
        work_start(&l[1].work, sort, NULL, ready, &l[1]);
        return;
    }
    racing = turns ? 0 : racing - 1;
    if (!racing)
    {
        long t = ticks() - started;
        if (ready_ones < LANES)
        {
            strcpy(b, "Stopped");
        }
        else
        {
            sprintf(b, "%s: all six were ready after %ld.%ld seconds", turns ? "One after another" : "At the same time", t / HZ, t % HZ * 10 / HZ);
        }
        ctl_set_text(&main_note, b);
        buttons();
    }
}

static unsigned char chance(int most)           /* 0 to most - 1 */
{
    static unsigned long seed;
    seed = (seed ? seed : ticks() | 1) * 1103515245UL + 12345;
    return (unsigned char)((seed >> 16) % most);
}

/* all six get the same bars */
static void deal(void)
{
    int kind = (int)ctl_value(&main_order), i, k;
    LANE *l = &lane[0];
    for (i = 0; i < BARS; i++)
    {
        l->v[i] = (unsigned char)(kind == 1 ? HIGH - i : kind == 3 ? (i % 6 + 1) * 13 : i + 2);
    }
    if (kind == 0 || kind == 3)
    {
        for (i = BARS - 1; i > 0; i--)
        {
            swap(l, i, chance(i + 1));
        }
    }
    for (i = 0; kind == 2 && i < 8; i++)
    {
        k = chance(BARS - 4);
        swap(l, k, k + 1 + chance(3));
    }
    for (i = 0; i < LANES; i++)
    {
        l = &lane[i];
        if (i)
        {
            memcpy(l->v, lane[0].v, BARS);
        }
        l->steps = l->drawn = l->paid = 0;
        l->place = 0;
        show(l);
    }
}

void on_order(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (!racing && lane[0].view)
    {
        deal();
    }
}

void on_how(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (!racing && lane[0].view)
    {
        deal();
    }
}

void on_speed(FORM *f, CONTROL *c)
{
    long v = ctl_value(&main_speed);
    (void)f;
    (void)c;
    rate = ctl_value(&main_flat) ? 0 : v * v / 5 + 4;          /* 4 to 2004 steps in a second */
}

void on_start(FORM *f, CONTROL *c)
{
    int i;
    (void)f;
    (void)c;
    if (racing)
    {
        return;
    }
    deal();
    ready_ones = 0;
    racing = LANES;
    buttons();
    turns = ctl_value(&main_how) == 1;
    started = ticks();
    ctl_set_text(&main_note, !thr_there() ? "This system has no threads: they have to go one after another" : turns ? "Each has to wait until the one before it is ready" : "Six threads, one for each: nobody waits");
    if (turns)
    {
        work_start(&lane[0].work, sort, NULL, ready, &lane[0]);
        return;
    }
    for (i = 0; i < LANES; i++)
    {
        if (!work_start(&lane[i].work, sort, NULL, ready, &lane[i]))
        {
            racing--;
        }
    }
}

void on_stop(FORM *f, CONTROL *c)
{
    int i;
    (void)f;
    (void)c;
    for (i = 0; i < LANES; i++)
    {
        if (lane[i].work.running)
        {
            work_stop(&lane[i].work);
        }
    }
}

void app_start(void)
{
    static CONTROL *const view[LANES] = { &main_c1, &main_c2, &main_c3, &main_c4, &main_c5, &main_c6 };
    static CONTROL *const text[LANES] = { &main_t1, &main_t2, &main_t3, &main_t4, &main_t5, &main_t6 };
    int i;
    for (i = 0; i < LANES; i++)
    {
        lane[i].view = view[i];
        lane[i].text = text[i];
    }
    ctl_set(&main_speed, 45);
    on_speed(NULL, NULL);
    form_show(&frm_main);
    deal();
    ctl_set(&main_how, thr_there() ? 0 : 1);
    buttons();
    ctl_set_text(&main_note, "Six ways to put the bars in order. Who is first?");
    app_every(50, look);
}
