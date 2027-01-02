/* see work.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <work.h>
#include <sprthrd.h>
#include <formlow.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>


enum { CREW = 15 };                             /* as many threads at most help the one that calls work_all */
enum { MESSAGE = 0x7057, SHOW = 1, READY = 2, CALL = 3, STACK = 16384, PATIENCE = 5000, BETWEEN = 20 };       /* thousandths of a second; ticks of 5 ms */

static WORK *all;
static thr_mutex library, telling;
int work_parallel, work_nice = 5;
static short ready_to_go, me;
static volatile short ending;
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

/* it stays: a thread that the program has started itself may still be there when the last WORK is over */
void work_threads(void)
{
    if (!_lib_lock)
    {
        _lib_lock = one_at_a_time;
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
#ifdef __LP64__
    m[6] = (short)((long)w >> 32);
    m[7] = (short)((long)w >> 48);
#else
    m[6] = m[7] = 0;
#endif
    thr_message(me, m);
}

/* a thread begins here */
long thr_swap(volatile long *p, long n);        /* sprthr.s: in one step, on a 68000 too */
void _thread_fpu(void); short *_aes_array(void);

static long body(void *p)
{
    WORK *w = p;
    long v;
    _thread_fpu();
    if (work_nice)
    {
        Prenice((int)spr_thread_self(), work_nice);              /* the windows first: they need little, and somebody waits for them */
    }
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

static long ticks(void)
{
    return TICKS200;
}

static void answer(WORK *w, long v)
{
    w->answer = v;
    w->answered = 1;
    spr_wakeup(&w->answered, 1);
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
#ifdef __LP64__
        who = (WORK *)((long)m[7] << 48 | (long)(unsigned short)m[6] << 32 | (long)(unsigned short)m[3] << 16 | (unsigned short)m[4]);
#else
        who = (WORK *)((long)m[3] << 16 | (unsigned short)m[4]);
#endif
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
        if (w && m[5] == CALL)
        {
            answer(w, w->call(w->with));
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
    w->last = 0;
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
        work_threads();
        w->thread = -1;                         /* it may be faster than we are. Its number is there before we read its messages */
        id = spr_thread(body, w, 0, w->stack ? w->stack : STACK, work_parallel ? THREAD_PARALLEL : 0);
        if (id > 0)
        {
            w->thread = (short)id;
            return 1;
        }
        w->thread = 0;
        forget(w);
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
        int now_is_it = 0;
        w->percent = (short)percent;
        if (!w->stop && w->show && !w->told)    /* one message at a time: there is only room for eight */
        {
            now = Supexec(ticks);
            if (now - w->last >= BETWEEN || now < w->last)
            {
                thr_lock(&telling);             /* those of a crew can be here together */
                if (!w->told)
                {
                    w->last = now;
                    w->told = 1;
                    now_is_it = 1;
                }
                thr_unlock(&telling);
                if (now_is_it)
                {
                    say(w, SHOW);
                }
            }
        }
        return !w->stop;
    }
    now = Supexec(ticks);
    if (now - last_look >= BETWEEN && !w->stop)
    {
        w->percent = (short)percent;
        if (w->show)
        {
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

long work_call(WORK *w, long (*routine)(void *p), void *p)
{
    if (!w->thread)
    {
        return routine(p);
    }
    w->call = routine;
    w->with = p;
    w->answered = 0;
    if (ending)
    {
        return 0;
    }
    say(w, CALL);
    while (!w->answered)
    {
        if (ending)
        {
            return 0;
        }
        spr_wait(&w->answered, 0, 200);
    }
    return w->answer;
}

void work_stop(WORK *w)
{
    if (w->running)
    {
        w->stop = 1;
    }
}

/* ---- many pieces: a crew ---- */

static struct
{
    thr_mutex lock, taken;                      /* taken: somebody has the crew */
    thr_cond go, over;
    int next, all, left;                        /* pieces: the next one, how many, and how many are not done */
    void (*piece)(int i, void *p);
    void *p;
    int members, asked;
} crew;

int work_processors(void)
{
    static int n;
    if (!n)
    {
        n = 1;
        if (thr_there() && !_debugged)
        {
            char b[1000], *p;
            long h = Fopen("U:\\KERN\\cpus", 0), k; /* a line for each of them. Without that file there is one */
            if (h >= 0)
            {
                k = Fread((int)h, sizeof(b) - 1, b);
                Fclose((int)h);
                b[k > 0 ? k : 0] = 0;
                for (p = b, k = 0; (p = strstr(p, "cpu")) != NULL; p += 3)
                {
                    k++;
                }
                n = k < 1 ? 1 : k > CREW + 1 ? CREW + 1 : (int)k;
            }
        }
    }
    return n;
}

/* with the lock: does pieces until none is left to begin */
static void take(void)
{
    while (crew.next < crew.all)
    {
        int i = crew.next++;
        void (*piece)(int i, void *p) = crew.piece;
        void *p = crew.p;
        thr_unlock(&crew.lock);
        piece(i, p);
        thr_lock(&crew.lock);
        if (!--crew.left)
        {
            thr_broadcast(&crew.over);
        }
    }
}

static long member(void *p)
{
    (void)p;
    _thread_fpu();
    thr_lock(&crew.lock);
    for (;;)                                    /* they end with the program */
    {
        take();
        thr_wait(&crew.go, &crew.lock, THR_FOREVER);
    }
    return 0;
}

void work_all(int n, void (*piece)(int i, void *p), void *p)
{
    int i, others = work_processors() - 1;
    if (others < 1 || n < 2 || thr_swap(&crew.taken.v, 1))      /* one processor, or a crew that has work: then without it */
    {
        for (i = 0; i < n; i++)
        {
            piece(i, p);
        }
        return;
    }
    if (!crew.asked)
    {
        crew.asked = 1;
        work_threads();
        while (crew.members < others && spr_thread(member, NULL, NULL, STACK, THREAD_PARALLEL) > 0)
        {
            crew.members++;
        }
    }
    thr_lock(&crew.lock);
    crew.piece = piece;
    crew.p = p;
    crew.left = n;
    crew.next = 0;
    crew.all = n;
    thr_broadcast(&crew.go);
    take();
    while (crew.left)
    {
        thr_wait(&crew.over, &crew.lock, THR_FOREVER);
    }
    thr_unlock(&crew.lock);
    thr_unlock(&crew.taken);
}
