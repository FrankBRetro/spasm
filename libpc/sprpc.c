/* What programs for SpriNTtoDOS ask the kernel for where those of the Atari look into the system's memory. Copyright (c) 2027 Francis C Bullen.
 * MIT licence, see LICENSE. */
#include <tos.h>
#include <sprthrd.h>
volatile unsigned long *_spr_page(void);        /* trapspr.s: a page of the kernel's that everybody can read: the clock, ... */
long _ticks200(void)
{
    static volatile unsigned long *page;
    if (!page)
    {
        page = _spr_page();
    }
    return page[0];
}
long Supexec(long (*f)(void))                   /* there is no supervisor mode for programs */
{
    return f();
}
long Ssystem(int mode, long a, long b)
{
    (void)mode;
    (void)a;
    (void)b;
    return -32;
}
long Keytbl(void)
{
    return 0;
}
