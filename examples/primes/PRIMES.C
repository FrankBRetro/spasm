/* Long work that does not hold a program up: it counts prime numbers, and one can type, move the window or stop it meanwhile.
 * With SpriNT the work is done by a thread; elsewhere work_report looks after the window. Nothing here depends on it.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <stdio.h>
#include <stdlib.h>
#include <form.h>
#include <work.h>
#include <strex.h>
#include "FORMS.H"

static WORK work;
static long limit;

/* the work: no windows and no objects here */
static long count(WORK *w)
{
    long top = *(long *)w->data, n, d, found = top >= 2;
    for (n = 3; n <= top; n += 2)
    {
        for (d = 3; d * d <= n && n % d; d += 2)
        {
            ;
        }
        found += d * d > n;
        if (!(n & 63) || (n & 63) == 1)
        {
            if (!work_report(w, (int)(n / (top / 100 + 1))))
            {
                break;
            }
        }
    }
    return found;
}

/* now and then, while it works */
static void progress(WORK *w)
{
    ctl_set(&main_bar, w->percent);
}

/* once, after it */
static void finished(WORK *w)
{
    char s[60];
    sprintf(s, w->stop ? "Stopped. %ld until then" : "There are %ld", w->value);
    ctl_set_text(&main_found, s);
    ctl_set(&main_bar, w->stop ? w->percent : 100);
    ctl_enable(&main_go, 1);
    ctl_enable(&main_halt, 0);
}

void start(FORM *f, CONTROL *c)
{
    limit = atol(ctl_text(&main_limit));
    ctl_set_text(&main_found, "Counting...");
    ctl_enable(&main_go, 0);
    ctl_enable(&main_halt, 1);
    work_start(&work, count, progress, finished, &limit);
}

/* scripts can use it, too: SET limit 1000, CLICK Start, GET found */
void main_open(FORM *f, CONTROL *c)
{
    strex_open("PRIMES", NULL);
}

void halt(FORM *f, CONTROL *c)
{
    work_stop(&work);
}
