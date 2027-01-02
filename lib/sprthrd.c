/*
 * sprthrd.c - locks, conditions and semaphores for threads: see sprthrd.h
 *
 * SpriNT. Copyright (C) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 */
#include <sprthrd.h>

long thr_swap(volatile long *p, long n);        /* sprthr.s */
void thr_aes(void *pb);

int thr_there(void)
{
    return spr_thread_self() > 0;
}

#ifdef __SPRINT__
/* A PC with several processors: whoever has a lock is at work on another one, and ready in a moment. So it is
 * worth looking again for some microseconds before the kernel is asked to wait. */
long gemdos_call(int number, const char *kinds, ...);
static short thr_turns(void)
{
    static short turns = -1;

    if (turns < 0)
        turns = gemdos_call(0x1f6, "ww", 6, -1) > 1 ? 400 : 0;  /* how many there are */
    return turns;
}
static void thr_spin(volatile long *p)          /* until it is 0 */
{
    short i;

    for (i = thr_turns(); i > 0 && *p != 0; i--)
        ;
}
static void thr_changes(volatile long *p, long seen)
{
    short i;

    for (i = thr_turns() * 5; i > 0 && *p == seen; i--)
        ;
}
#endif

void thr_lock(thr_mutex *m)
{
    if (thr_swap(&m->v, 1) == 0)
        return;
#ifdef __SPRINT__
    thr_spin(&m->v);
    /* 2: the 1 above may have taken the place of a 2, and then somebody sleeps of whom nobody knows any more */
    if (m->v == 0 && thr_swap(&m->v, 2) == 0)
        return;
#endif
    /* perhaps others wait, too: whoever unlocks it has to call the kernel */
    while (thr_swap(&m->v, 2) != 0)
        spr_wait(&m->v, 2, THR_FOREVER);
}

void thr_unlock(thr_mutex *m)
{
    if (thr_swap(&m->v, 0) == 2)
        spr_wakeup(&m->v, 1);
}

long thr_wait(thr_cond *c, thr_mutex *m, long ms)
{
    long seen = c->v, r;

    thr_unlock(m);
#ifdef __SPRINT__
    thr_changes(&c->v, seen);
#endif
    r = spr_wait(&c->v, seen, ms);
    thr_lock(m);

    return (r == THR_ETIMEDOUT) ? r : 0;
}

/* with the mutex held, both */
void thr_signal(thr_cond *c)
{
    c->v = (c->v + 1) & 0x3fffffffL;
    spr_wakeup(&c->v, 1);
}

void thr_broadcast(thr_cond *c)
{
    c->v = (c->v + 1) & 0x3fffffffL;
    spr_wakeup(&c->v, 0x7fffffffL);
}

void thr_post(thr_sem *s)
{
    thr_lock(&s->m);
    s->count++;
    thr_signal(&s->c);
    thr_unlock(&s->m);
}

long thr_take(thr_sem *s, long ms)
{
    long r = 0;

    thr_lock(&s->m);
    while (s->count == 0 && r == 0)
        r = thr_wait(&s->c, &s->m, ms);
    if (s->count > 0)
    {
        s->count--;
        r = 0;
    }
    thr_unlock(&s->m);

    return r;
}

short thr_message(short to, const short *msg)
{
    short control[5], global[16], in[8], out[8];
    const void *addr[4];
    void *ao[2], *pb[6];
    int i;

    for (i = 0; i < 16; i++)
        global[i] = 0;
    control[0] = 12;                    /* appl_write() */
    control[1] = 2;
    control[2] = 1;
    control[3] = 1;
    control[4] = 0;
    in[0] = to;
    in[1] = 16;
    out[0] = 0;
    addr[0] = msg;
    pb[0] = control;
    pb[1] = global;
    pb[2] = in;
    pb[3] = out;
    pb[4] = addr;
    pb[5] = ao;
    thr_aes(pb);

    return out[0];
}
