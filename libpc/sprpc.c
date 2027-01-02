/* What programs for SpriNTtoDOS ask the kernel for where those of the Atari look into the system's memory. Copyright (c) 2027 Francis C Bullen.
 * MIT licence, see LICENSE. */
#include <stdint.h>
#include <tos.h>
#include <sprthrd.h>
volatile uint32_t *_spr_page(void);        /* trapspr.s: a page of the kernel's that everybody can read: the clock, ... */
long _ticks200(void)
{
    static volatile uint32_t *page;
    if (!page)
    {
        page = _spr_page();
    }
    return page[0];
}
void _spr_low(int on);                          /* trapspr.s: the system's variables of an Atari are at their addresses, or not */
long Supexec(long (*f)(void))                   /* there is no supervisor mode for programs, but what it is mostly for works */
{
    long r;
    _spr_low(1);
    r = f();
    _spr_low(0);
    return r;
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
/* see-through windows, the address of the screen and the blitter: not on a PC */
void ctl_glass(void *c, int how)
{
    (void)c;
    (void)how;
}
int app_glass(int percent)
{
    (void)percent;
    return 0;
}
void *Physbase(void)
{
    return (void *)0;
}
int Blitmode(int mode)
{
    (void)mode;
    return 0;
}
void *Logbase(void)
{
    return (void *)0;
}
int (*glass_own)(void *c, void *r, short *rgb, int *blur);
