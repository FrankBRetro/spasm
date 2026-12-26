/* see work.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <work.h>
#include <sprthrd.h>
#include <formlow.h>
#include <tos.h>
#include <stdlib.h>

enum { MESSAGE = 0x7057, SHOW = 1, READY = 2, STACK = 16384, PATIENCE = 5000, BETWEEN = 20 };       /* thousandths of a second; ticks of 5 ms */

static WORK *all;
static thr_mutex library;
static short ready_to_go, me, ending;
static int (*before)(short *m);
static void (*after)(void);

/* malloc, fopen and the like have one list for all threads: see start.s */
static void one_at_a_time(int on)
{
    if (on)
    {
        thr_lock(&library);
    }
    else
    {
        thr_unlock(&library);
    }
}

static void say(WORK *w, int what)
{
    short m[8];
    m[0] = MESSAGE;
    m[1] = me;
    m[2] = 0;
    m[3] = (short)((long)w >> 16);
    m[4] = (short)(long)w;
    m[5] = (short)what;
    m[6] = m[7] = 0;
    thr_message(me, m);
}

/* a thread begins here */
void _thread_fpu(void); short *_aes_array(void);

static long body(void *p)
{
    WORK *w = p;
    long v;
    _thread_fpu();
    v = w->work(w);
    if (!ending)
    {
        say(w, READY);
    }
    return v;
}

static void forget(WORK *w)
{
    WORK **p;
    for (p = &all; *p && *p != w; p = &(*p)->next)
    {
        ;
    }
    if (*p)
    {
        *p = w->next;
    }
}

static void finish(WORK *w, long ms)
{
    long v = 0, r = spr_thread_join(w->thread, &v, ms);
    if (r == THR_ETIMEDOUT || r == THR_EAGAIN)
    {
        return;                                 /* it does not listen: it ends with the program */
    }
    forget(w);
    w->value = v;
    w->running = 0;
    if (!all && _lib_lock == one_at_a_time)
    {
        _lib_lock = 0;                          /* nobody else is there now */
    }
    if (w->ready)
    {
        w->ready(w);
    }
}

static int message(short *m)
{
    WORK *w, *who;
    if (m[0] == MESSAGE && m[1] == me)
    {
        who = (WORK *)((long)m[3] << 16 | (unsigned short)m[4]);
        for (w = all; w && w != who; w = w->next)
        {
            ;
        }
        if (w && m[5] == SHOW)
        {
            w->told = 0;
            if (w->show && !w->stop)
            {
                w->show(w);
            }
        }
        if (w && m[5] == READY)
        {
            finish(w, THR_FOREVER);
        }
        return 1;
    }
    return before ? before(m) : 0;
}

/* the program ends: all are asked first, so that they can end at the same time */
static void leave(void)
{
    WORK *w, *next;
    ending = 1;
    for (w = all; w; w = w->next)
    {
        w->stop = 1;
    }
    for (w = all; w; w = next)
    {
        next = w->next;
        finish(w, PATIENCE);
    }
    if (after)
    {
        after();
    }
}

static long ticks(void)
{
    return *(volatile long *)0x4ba;
}

static long last_look;

int work_start(WORK *w, long (*work)(WORK *w), void (*show)(WORK *w), void (*ready)(WORK *w), void *data)
{
    long id = -1;
    if (w->running || ending)
    {
        return 0;
    }
    w->work = work;
    w->show = show;
    w->ready = ready;
    w->data = data;
    w->value = 0;
    w->percent = w->stop = w->told = w->thread = 0;
    w->running = 1;
    if (thr_there() && !_debugged)              /* SpIDE's debugger knows only one flow */
    {
        if (!ready_to_go)
        {
            ready_to_go = 1;
            me = _aes_array()[2];
            before = hook_first;
            after = hook_end;
            hook_first = message;
            hook_end = leave;
        }
        w->next = all;
        all = w;
        _lib_lock = one_at_a_time;
        w->thread = -1;                         /* it may be faster than we are. Its number is there before we read its messages */
        id = spr_thread(body, w, 0, w->stack ? w->stack : STACK, 0);
        if (id > 0)
        {
            w->thread = (short)id;
            return 1;
        }
        w->thread = 0;
        forget(w);
        if (!all)
        {
            _lib_lock = 0;
        }
    }
    graf_mouse(BUSYBEE, NULL);
    last_look = Supexec(ticks);
    w->value = work(w);
    w->running = 0;
    graf_mouse(ARROW, NULL);
    if (ready)
    {
        ready(w);
    }
    return 1;
}

int work_report(WORK *w, int percent)
{
    long now;
    if (w->thread)
    {
        if (!w->stop && w->show && percent != w->percent && !w->told)
        {
            w->told = 1;                        /* one message at a time: there is only room for eight */
            w->percent = (short)percent;
            say(w, SHOW);
        }
        w->percent = (short)percent;
        return !w->stop;
    }
    now = Supexec(ticks);
    if (now - last_look >= BETWEEN && !w->stop)
    {
        if (w->show && percent != w->percent)
        {
            w->percent = (short)percent;
            w->show(w);
        }
        if (!app_poll())
        {
            w->stop = 1;
        }
        last_look = Supexec(ticks);
    }
    w->percent = (short)percent;
    return !w->stop;
}

void work_stop(WORK *w)
{
    if (w->running)
    {
        w->stop = 1;
    }
}
