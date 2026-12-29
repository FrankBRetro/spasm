/* see blit.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <blit.h>
#include <stddef.h>
#include <tos.h>

extern const BLIT *_blit_list;
extern long _blit_count, _blit_top, _blit_cache;
extern long _blit_super(void);                  /* with the blitter, for Supexec */
extern void _blit_plain(void);                  /* with the processor */
static int can = -1;

static long look(void)
{
    const long *p = *(const long **)0x5a0;
    int cpu = 0;
    while (p && *p)
    {
        if (*p == 0x5f435055)                   /* _CPU */
        {
            cpu = (int)p[1];
        }
        p += 2;
    }
    _blit_top = *(long *)0x42e;                 /* the end of the memory that the blitter can reach */
    _blit_cache = cpu == 30;
    can = cpu < 40;
    return 0;
}

int blit_can(void)
{
    if (can < 0)
    {
        Supexec(look);
        can = can && (Blitmode(-1) & 3) == 3;   /* it is there, and the user has it switched on */
    }
    return can;
}

void blit_use(int on)
{
    can = on ? -1 : 0;
}

static void add(BLIT *b, short *page, int x, int y, const short *picture, int width, int lines)
{
    b->to = page + y * 80 + (x >> 4 << 2);
    b->picture = picture;
    b->lines = lines;
    b->shift = x & 15;
    b->kind = width > 16;
    b->width = 0;
}

int blit_sprite(BLIT *list, int n, short *page, int x, int y, const short *picture, int width, int lines)
{
    add(&list[n], page, x, y, picture, width, lines);
    return n + 1;
}

int blit_wipe(BLIT *list, int n, short *page, int x, int y, int width, int lines)
{
    add(&list[n], page, x, y, NULL, width, lines);
    return n + 1;
}

int blit_back(BLIT *list, int n, short *page, const short *background, int x, int y, int width, int lines)
{
    add(&list[n], page, x, y, background + y * 80 + (x >> 4 << 2), width, lines);
    list[n].kind |= 2;
    return n + 1;
}

int blit_fill(BLIT *list, int n, short *page, int x, int y, int width, int lines, int colour)
{
    add(&list[n], page, x, y, NULL, 0, width > 0 ? lines : 0);
    list[n].kind = 4 | colour << 4;
    list[n].width = width;
    return n + 1;
}

void blit_run(const BLIT *list, int n)
{
    if (n <= 0)
    {
        return;
    }
    _blit_list = list;
    _blit_count = n;
    if (blit_can())
    {
        Supexec(_blit_super);
    }
    else
    {
        _blit_plain();
    }
}
