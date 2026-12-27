/* Long work that does not hold the program up: it goes on beside the windows, in a thread where SpriNT is the system. Elsewhere the program
 * does it at once, and deals with what has happened whenever the work says how far it is. The same source is right for both.
 * Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 *     static WORK w;
 *     static long add(WORK *w)                         the work. It may use files, malloc and sprintf, but no windows, objects or pictures
 *     {
 *         long i, sum = 0;
 *         for (i = 0; i < 1000000; i++)
 *         {
 *             sum += i;
 *             if (!(i & 1023) && !work_report(w, (int)(i / 10000)))
 *             {
 *                 return -1;                           the user does not want it any more
 *             }
 *         }
 *         return sum;
 *     }
 *     static void show(WORK *w) { ctl_set(&main_bar, w->percent); }                now and then, among the other events
 *     static void ready(WORK *w) { if (!w->stop) ... w->value ... }                once, after the work
 *     ...
 *     work_start(&w, add, show, ready, NULL);
 */
#ifndef WORK_H
#define WORK_H
typedef struct WORK
{
    void *data;                                 /* the program's own: what it is to work on */
    long value;                                 /* what the work has returned */
    volatile short percent;                     /* the last number of work_report */
    volatile short stop;                        /* 1: it is to end soon */
    volatile short running;
    long stack;                                 /* set it before the start if 16 KB are not enough */
    struct WORK *next;                          /* the rest is for the library */
    long (*work)(struct WORK *w);
    void (*show)(struct WORK *w), (*ready)(struct WORK *w);
    volatile short told;
    short thread;
    long (*call)(void *p);
    void *with;
    volatile long answered, answer;
    long last;
} WORK;
int work_start(WORK *w, long (*work)(WORK *w), void (*show)(WORK *w), void (*ready)(WORK *w), void *data);       /* show and ready can be NULL. 0: it is running already. Where there are no threads the work is done when this returns */
int work_report(WORK *w, int percent);          /* only in the work: how far it is. 0: stop now, and return. Call it a few times a second at least; show is called ten times a second at most */
long work_call(WORK *w, long (*routine)(void *p), void *p);        /* only in the work: lets the first thread call a routine that uses windows, a question for example, and waits for what it returns. 0 if the program is ending */
void work_stop(WORK *w);                        /* asks it to end. ready is called all the same, with w->stop 1: free there what it uses. The end of the program does this for all */

/* Many pieces of the same kind: piece(0, p) to piece(n - 1, p), in any order, and on all processors at once if there are several (SpriNTtoMac). It returns when all of them are done.
 * With one processor, or without threads, it is a plain loop: nothing is started, and nothing costs more than a call. Two pieces must not write to the same place, not even x++, without
 * a thr_mutex (sprthrd.h). No windows, objects or pictures in there; files, malloc, sprintf and work_report are fine. Its stack has 16 KB. A piece should take a tenth of a millisecond at least. */
void work_all(int n, void (*piece)(int i, void *p), void *p);
int work_processors(void);                      /* how many there are for work_all: 1 on an ST */
extern int work_parallel;                       /* 1 before work_start: the work may also run on another processor than the windows. Only if what they share has a thr_mutex: x++ is not one step any more then */
extern int work_nice;                           /* 5: a thread of work_start goes after the windows and after other programs that are as busy. 0: like everybody */
void work_threads(void);                        /* before a program uses spr_thread itself: malloc and files become safe for several threads */
#endif
