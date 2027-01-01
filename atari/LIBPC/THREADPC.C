/* Threads: a PC with DOS has none. The library asks thr_there() first. Copyright (c) 2027 Francis C Bullen. MIT licence. */
#include <sprthrd.h>
long spr_thread(long (*entry)(void *arg), void *arg, void *stack, long size, long flags) { (void)entry; (void)arg; (void)stack; (void)size; (void)flags; return THR_EINVFN; }
void spr_thread_exit(long value) { (void)value; }
long spr_thread_join(short tid, long *value, long ms) { (void)tid; (void)value; (void)ms; return THR_EINVFN; }
long spr_thread_self(void) { return THR_EINVFN; }
long spr_wait(volatile long *addr, long expected, long ms) { (void)addr; (void)expected; (void)ms; return THR_EINVFN; }
long spr_wakeup(volatile long *addr, long n) { (void)addr; (void)n; return THR_EINVFN; }
long thr_swap(volatile long *addr, long v) { long was = *addr; *addr = v; return was; }
void _thread_fpu(void) { }
int thr_there(void) { return 0; }
void thr_lock(thr_mutex *m) { (void)m; }
void thr_unlock(thr_mutex *m) { (void)m; }
long thr_wait(thr_cond *c, thr_mutex *m, long ms) { (void)c; (void)m; (void)ms; return 0; }
void thr_signal(thr_cond *c) { (void)c; }
void thr_broadcast(thr_cond *c) { (void)c; }
void thr_post(thr_sem *s) { s->count++; }
long thr_take(thr_sem *s, long ms) { (void)ms; if (!s->count) return THR_ETIMEDOUT; s->count--; return 0; }
short thr_message(short to, const short *msg) { (void)to; (void)msg; return 0; }
