/* For native programs only: what the Atari has in assembler, and the system in its first 2 KB. Copyright (c) 2027 Francis C Bullen. MIT licence. */
#include <tos.h>
#include <sprthrd.h>
#include <formlow.h>
#include <time.h>

void (*_lib_lock)(int on);
short _debugged, _isacc;

long _ticks200(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long)(t.tv_sec * 200 + t.tv_nsec / 5000000);
}

/* (weak: SpriNTtoMac's library may have them one day) */
__attribute__((weak)) long Tgetdate(void)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    return (long)(t->tm_year - 80) << 9 | (t->tm_mon + 1) << 5 | t->tm_mday;
}

__attribute__((weak)) long Tgettime(void)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    return (long)t->tm_hour << 11 | t->tm_min << 5 | t->tm_sec / 2;
}

/* There are no other registers and no other mode here, so a routine is simply called */
long Supexec(long (*f)(void))
{
    return f();
}

/* Threads: not yet, as only one of them could call GEM at a time. So work.c does everything at once */
long spr_thread(long (*entry)(void *arg), void *arg, void *stack, long size, long flags)
{
    (void)entry;
    (void)arg;
    (void)stack;
    (void)size;
    (void)flags;
    return -32;
}

long spr_thread_join(short tid, long *value, long ms)
{
    (void)tid;
    (void)value;
    (void)ms;
    return -32;
}

long spr_thread_self(void)
{
    return -32;
}

long spr_wait(volatile long *addr, long expected, long ms)
{
    (void)addr;
    (void)expected;
    (void)ms;
    return 0;
}

long spr_wakeup(volatile long *addr, long n)
{
    (void)addr;
    (void)n;
    return 0;
}

long thr_swap(volatile long *p, long n)
{
    return __atomic_exchange_n(p, n, __ATOMIC_SEQ_CST);
}

int gemtrap(void *pb, int which);
void thr_aes(void *pb)
{
    gemtrap(pb, 200);
}

void _thread_fpu(void)
{
}

/* the AES cannot call a routine of ours, so a background has its icons and its wallpaper, but not what its Draw routine draws */
void _desk_glue(void)
{
}

int _heap_fixed;

/* SpriNT has its own GDOS, XGDOS */
int vq_gdos(void)
{
    return 1;
}
