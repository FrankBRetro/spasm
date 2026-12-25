/* Other programs in the background, with what they print. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * This needs MiNT, MultiTOS or the like: task_start tells whether it worked. Look now and then, for example in an app_every routine:
 *
 *     TASK t; char b[200]; int n;
 *     if (!task_start(&t, "C:\\BIN\\LS.TTP", "-l C:\\", NULL)) ...
 *     while ((n = task_read(&t, b, sizeof b)) > 0) ...        0: nothing new, -1: it has ended, with t.code, and all has been read */
#ifndef TASK_H
#define TASK_H
typedef struct TASK { short pid, pipe, ended, code; } TASK;
int task_start(TASK *t, const char *program, const char *args, const char *more);     /* args can be longer than 125 letters if the program knows ARGV, as most do; what stands between two \001 is one word, with all its quotes.
                                                   more: "NAME=value" for its environment, or NULL. 1: it runs; 0: it could not be started, or this system cannot do it */
int task_read(TASK *t, char *buf, int size);    /* what it has printed since: how many letters, with a 0 behind them */
void task_stop(TASK *t);                        /* asks it, and what it has started, to end. Go on reading until -1 */
#endif
