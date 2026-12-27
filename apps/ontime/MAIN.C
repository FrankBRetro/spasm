/* On Time: two jugglers. Each is a thread that has to be there at the right moment, three times a second, to catch a ball, while other threads compute
 * all the time. Who gets the processor too late drops it. SpriNT's priorities decide who goes first: "real time" is what sound and MIDI need.
 *
 * The rules for a real time thread are in here:
 *   - It does very little, and never waits for the others: it writes down what happened, and the first thread draws it.
 *   - It sleeps until its next moment comes, not for a fixed time after it is ready. Otherwise each delay would add to all the later ones.
 *   - The first thread, with the window, has a higher priority than those that compute. So the window answers however busy they are.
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

enum { JUGGLERS = 2, BUSY = 8, SHOWN = 118, TICK = 5, MOST = 24 };             /* a tick has 5 ms; a graph ends at 24 of them, 120 ms */
enum { BEAT = 60, BALLS = 3, KEPT = 64 };       /* ticks from one catch to the next; what happened the last times */

typedef struct
{
    WORK work;
    volatile short nice, now_nice;              /* what it is to have, and has */
    volatile unsigned char late[256];           /* the last ones, in ticks */
    volatile unsigned char at;                  /* where the next goes */
    volatile long count, sum, worst;
    volatile long begun, beat, caught, dropped; /* beat: how many catches there were, since the time begun */
    volatile unsigned char fell[KEPT];          /* 1: that one was dropped */
    volatile short clear;
    long drawn;
    PLOT body, balls, bars;
    CONTROL *view, *score, *graph, *line1, *line2;
} JUGGLER;

static JUGGLER juggler[JUGGLERS];
static WORK busy[BUSY];
static volatile short every = 4, most = 1, ticking, going;     /* in ticks: how often they wake up, how late a hand may be */
static int running, wanted;
static const short nice_of[] = { -20, -12, -6, 0, 8, 20 };     /* SpriNT's names for them: Real time, Urgent, Display, Normal, Low, Idle */
static const unsigned char sound[JUGGLERS][2][16] = {          /* for the sound chip: a short tone for a catch, a deep one for a ball that falls */
    { { 0, 0x60, 1, 0, 7, 0xfe, 8, 16, 11, 0, 12, 4, 13, 0, 0xff, 0 }, { 0, 0, 1, 8, 7, 0xfe, 8, 16, 11, 0, 12, 16, 13, 0, 0xff, 0 } },
    { { 0, 0xa0, 1, 0, 7, 0xfe, 8, 16, 11, 0, 12, 4, 13, 0, 0xff, 0 }, { 0, 0, 1, 11, 7, 0xfe, 8, 16, 11, 0, 12, 16, 13, 0, 0xff, 0 } }
};

static long clock200(void)
{
    return *(volatile long *)0x4ba;
}

static long ticks(void)
{
    return Supexec(clock200);
}

/* Prenice adds, and returns the priority, which is the nice value the other way round */
static void set_nice(short nice)
{
    int me = (int)spr_thread_self();
    short old = (short)-(short)Prenice(me, 0);
    if (old != nice)
    {
        Prenice(me, nice - old);
    }
}

/* ---- the threads ---- */

static long juggle(WORK *w)
{
    static volatile long never;
    JUGGLER *j = w->data;
    long next = 0, now, late;
    int catching;
    j->now_nice = 1000;
    j->clear = 1;
    while (!w->stop && going)
    {
        if (j->nice != j->now_nice)
        {
            j->now_nice = j->nice;
            set_nice(j->nice);
        }
        if (j->clear)
        {
            j->count = j->sum = j->worst = j->beat = j->caught = j->dropped = 0;
            memset((void *)j->late, 0, sizeof j->late);
            memset((void *)j->fell, 0, sizeof j->fell);
            j->begun = ticks();
            next = j->begun + every;
            j->clear = 0;
        }
        catching = next - (j->begun + (j->beat + 1) * BEAT) >= 0;
        if (catching)                           /* the moment itself, not the next time after it */
        {
            next = j->begun + (j->beat + 1) * BEAT;
        }
        while ((now = ticks()) - next < 0)
        {
            spr_wait(&never, 0, (next - now) * TICK);
        }
        late = now - next;
        if (catching)
        {
            int fell = late > most;
            j->fell[j->beat % KEPT] = (unsigned char)fell;
            j->beat++;
            j->caught += !fell;
            j->dropped += fell;
            if (ticking)
            {
                Dosound(sound[j - juggler][fell]);
            }
        }
        j->late[j->at] = (unsigned char)(late > 255 ? 255 : late);
        j->at++;
        j->count++;
        j->sum += late;
        j->worst = late > j->worst ? late : j->worst;
        next += every;
    }
    return 0;
}

static long compute(WORK *w)
{
    volatile long x = 1;
    set_nice(0);
    while (!w->stop && going)
    {
        int i;
        for (i = 0; i < 2000; i++)
        {
            x = x * 1103515245L + 12345;
        }
    }
    return 0;
}

/* ---- the pictures ---- */

static int size_of(CONTROL *c, int *w, int *h)
{
    *w = c->w * app_cw / 8 - 2;
    *h = c->h * app_ch / 16 - 2;
    return *w > 40 && *h > 40;
}

/* All balls are thrown from one hand to the other, one for each beat, and are in the air for as many beats as there are balls. So the picture
 * follows from the time, and from which ones fell */
static void picture(JUGGLER *j)
{
    int w, h, x, i, d, floor, hand, left, right, head, high;
    long t = going || running ? ticks() - j->begun : 0, beat = t / BEAT, part = t % BEAT;
    if (!size_of(j->view, &w, &h) || !plot_size(&j->body, w, h) || !plot_size(&j->balls, w, h))
    {
        return;
    }
    if (j->clear || !running || t < 0)
    {
        beat = part = 0;
    }
    if (beat > j->beat)                         /* it was not there yet: so its hands are still */
    {
        beat = j->beat;
        part = BEAT - 1;
    }
    x = w / 2;
    d = h / 12;                                 /* a ball */
    floor = h - 3;
    hand = h * 5 / 8;
    head = h / 8;
    left = x - w / 7;
    right = x + w / 7;
    high = hand - d;
    plot_bar(&j->body, 0, floor, w, 3);
    plot_disc(&j->body, x, hand - h / 6, head);
    plot_bar(&j->body, x - h / 20, hand - h / 12, h / 10, h / 5);
    plot_line(&j->body, x - h / 40, hand + h / 10, x - h / 12, floor, 4);
    plot_line(&j->body, x + h / 40, hand + h / 10, x + h / 12, floor, 4);
    {
        int up = (int)(part < BEAT / 2 ? part : BEAT - part) * h / (12 * BEAT / 2);            /* the arms go up and down */
        plot_line(&j->body, x - h / 20, hand - h / 14, left, hand + 4 + (beat & 1 ? up : 0), 4);
        plot_line(&j->body, x + h / 20, hand - h / 14, right, hand + 4 + (beat & 1 ? 0 : up), 4);
    }
    for (i = 0; i < BALLS; i++)                 /* thrown i beats ago */
    {
        long thrown = beat - i;
        int from = thrown & 1 ? right : left, to = (thrown + BALLS) & 1 ? right : left, bx, by;
        long k = i * BEAT + part, all = BALLS * BEAT;
        if (thrown > 0 && j->fell[(thrown - 1) % KEPT])        /* that hand came too late */
        {
            long fall = k * 3;
            bx = from + (int)((from < x ? -1L : 1L) * k * (w / 3) / all);
            by = fall < BEAT ? hand + (int)((floor - d / 2 - hand) * fall / BEAT * fall / BEAT) : floor - d / 2;
            if (fall >= BEAT && fall < 3 * BEAT)               /* it jumps once */
            {
                long u = fall - BEAT, all2 = 2 * BEAT;
                by -= (int)(4 * u * (all2 - u) / all2 * (h / 8) / all2);
            }
            plot_disc(&j->body, bx, by, d);
            continue;
        }
        bx = from + (int)((to - from) * k / all);
        by = hand - (int)(4 * k * (all - k) / all * high / all);
        plot_disc(&j->balls, bx, by < d / 2 ? d / 2 : by, d);
    }
}

static int color(JUGGLER *j)
{
    return j == juggler ? BLUE : DARK_GREEN;
}

static void graph(JUGGLER *j)
{
    int w, h, i, k, step;
    unsigned char from = (unsigned char)(j->at - SHOWN);
    if (!size_of(j->graph, &w, &h) || !plot_size(&j->bars, w, h))
    {
        return;
    }
    step = w / SHOWN;
    for (i = 0; i < SHOWN; i++)
    {
        k = j->late[(unsigned char)(from + i)];
        k = k > MOST ? MOST : k;
        plot_bar(&j->bars, i * step, h - 1 - k * (h - 1) / MOST, step > 1 ? step - 1 : 1, 1 + k * (h - 1) / MOST);
    }
}

static void line(CONTROL *c, const char *s)
{
    if (strcmp(ctl_text(c), s))
    {
        ctl_set_text(c, s);
    }
}

static void look(FORM *f, CONTROL *c)           /* as often as the pictures can be drawn */
{
    static int turn;
    char b[80];
    int i;
    (void)f;
    (void)c;
    turn = (turn + 1) & 3;
    for (i = 0; i < JUGGLERS; i++)
    {
        JUGGLER *j = &juggler[i];
        long n = j->count;
        if (running)
        {
            picture(j);
            plot_show(j->view, &j->body, color(j), &j->balls, RED);
            sprintf(b, "Caught %ld, dropped %ld", j->caught, j->dropped);
            line(j->score, b);
        }
        if (turn || !frm_details.win || n == j->drawn)
        {
            continue;
        }
        j->drawn = n;
        graph(j);
        plot_show(j->graph, &j->bars, color(j), NULL, 0);
        sprintf(b, "%ld times", n);
        line(j->line1, b);
        sprintf(b, "Late: %ld ms, at worst %ld ms", n ? j->sum * TICK / n : 0, j->worst * TICK);
        line(j->line2, b);
    }
}

void on_draw(FORM *f, CONTROL *c)
{
    JUGGLER *j = c == juggler[0].view ? &juggler[0] : &juggler[1];
    (void)f;
    if (j->view)
    {
        picture(j);
        plot_draw(c, &j->body, color(j), 1);
        plot_draw(c, &j->balls, RED, 0);
    }
}

void on_graph(FORM *f, CONTROL *c)
{
    JUGGLER *j = c == juggler[0].graph ? &juggler[0] : &juggler[1];
    (void)f;
    if (j->graph)
    {
        graph(j);
        plot_draw(c, &j->bars, color(j), 1);
    }
}

/* ---- what the user does ---- */

static void stopped(WORK *w)
{
    (void)w;
    running--;
    if (!running && wanted)                     /* started again before all had ended */
    {
        wanted = 0;
        on_go(NULL, NULL);
    }
}

static void neighbours(void)                    /* as many as the slider says: those that are there stay, the others come or go */
{
    static const char *const word[] = { "Not at all", "A little", "Busy", "Busy", "Very busy", "Very busy", "Very busy", "Hectic", "Hectic" };
    int i, n = (int)ctl_value(&main_load);
    line(&main_busy, word[n < 0 || n > BUSY ? BUSY : n]);
    for (i = 0; going && i < BUSY; i++)
    {
        if (i < n && !busy[i].running)
        {
            busy[i].stack = 4096;
            running += work_start(&busy[i], compute, NULL, stopped, NULL) != 0;
        }
        else if (i >= n && busy[i].running)
        {
            work_stop(&busy[i]);
        }
    }
}

void on_load(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    neighbours();
}

void on_go(FORM *f, CONTROL *c)
{
    int i;
    (void)f;
    (void)c;
    if (!thr_there())
    {
        return;
    }
    if (going)
    {
        going = 0;
        ctl_set_text(&main_go, "Start");
        return;
    }
    if (running)
    {
        wanted = 1;                             /* the last ones are just ending */
        return;
    }
    going = 1;
    for (i = 0; i < JUGGLERS; i++)
    {
        juggler[i].work.stack = 8192;
        running += work_start(&juggler[i].work, juggle, NULL, stopped, &juggler[i]) != 0;
    }
    neighbours();
    ctl_set_text(&main_go, "Stop");
}

void on_clear(FORM *f, CONTROL *c)
{
    int i;
    (void)f;
    (void)c;
    for (i = 0; i < JUGGLERS; i++)
    {
        juggler[i].clear = 1;
    }
    if (!going)
    {
        on_go(NULL, NULL);
    }
}

void on_level(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (thr_there())
    {
        juggler[0].nice = nice_of[ctl_value(&main_first)];
        juggler[1].nice = nice_of[ctl_value(&main_second)];
        set_nice(nice_of[ctl_value(&details_window)]);
    }
}

void on_every(FORM *f, CONTROL *c)
{
    static const short t[] = { 2, 4, 10 }, m[] = { 1, 2, 3, 5, 9 };
    (void)f;
    (void)c;
    every = t[ctl_value(&details_every)];
    most = m[ctl_value(&details_most)];
}

void on_tick(FORM *f, CONTROL *c)
{
    (void)f;
    ticking = (short)ctl_value(c);
}

void on_more(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    form_show(&frm_details);
}

void app_start(void)
{
    work_nice = 0;                              /* here every thread says itself how important it is */
    juggler[0].view = &main_c1;
    juggler[0].score = &main_a1;
    juggler[0].graph = &details_g1;
    juggler[0].line1 = &details_a1;
    juggler[0].line2 = &details_a2;
    juggler[1].view = &main_c2;
    juggler[1].score = &main_b1;
    juggler[1].graph = &details_g2;
    juggler[1].line1 = &details_b1;
    juggler[1].line2 = &details_b2;
    ctl_set(&main_first, 0);
    ctl_set(&main_second, 3);
    ctl_set(&main_load, 4);
    ctl_set(&details_window, 2);
    ctl_set(&details_every, 1);
    ctl_set(&details_most, 0);
    form_show(&frm_main);
    if (!thr_there())
    {
        ctl_set_text(&main_note, "This needs SpriNT and its threads.");
        ctl_enable(&main_go, 0);
        ctl_enable(&main_again, 0);
        ctl_enable(&main_load, 0);
        return;
    }
    ctl_set_text(&main_note, "Real time means: whoever has it never waits for the others.");
    on_level(NULL, NULL);
    on_every(NULL, NULL);
    on_go(NULL, NULL);
    app_every(40, look);
}
