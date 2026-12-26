/* see full.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <full.h>
#include <gem.h>
#include <tos.h>
#include <string.h>

extern volatile unsigned char _full_down[128], _full_hits[128], _full_sticks[2];
extern void *_full_old, *_full_oldterm;
extern void _full_irq(void), _full_term(void);
extern long _xbios_call(const short *words, int n);

enum { WORKSPACE = 0x57, WORKSPACE_FULL = 6, WORKSPACE_MODE = 0x4000 };         /* shel_write: only SpriNT has these */
enum { SIZE = 32000, AWAY = 100, STEP = 4 };    /* ticks: 200 are a second, so 4 are one step */
static int is_open, sprint, naps, away, quit, page, old_rez, old_code, falcon, vdi;
static short old_colours[16], colours[16], rgb[16][3];
static void *memory, *old_log, *old_phys, *old_signal;
static char *pages;
static long next, vdo;

static long look(void)
{
    const long *p = *(const long **)0x5a0;
    sprint = 0;
    vdo = 0;
    while (p && *p)
    {
        if (*p == 0x53707254)                   /* SprT */
        {
            sprint = 1;
        }
        if (*p == 0x5f56444f)                   /* _VDO */
        {
            vdo = p[1] >> 16;
        }
        p += 2;
    }
    return 0;
}

static long counter(void)
{
    return *(volatile long *)0x4ba;
}

static long nap(int ms)                         /* MiNT's Fselect with nothing to wait for. -32: the system has no such thing */
{
    extern long _full_nap(long ms);
    return _full_nap(ms);
}

static void end_please(long signal)
{
    quit = 1;
}

static int monitor(void)                        /* VgetMonitor: 0 the ST's monochrome one, 2 VGA */
{
    static const short w[1] = { 89 };
    return (int)_xbios_call(w, 1);
}

static int falcon_mode(void)                    /* VsetMode(-1) */
{
    static const short w[2] = { 88, -1 };
    return (short)_xbios_call(w, 2);
}

/* a screen without windows, where no SpriNT does it. 0: not with this monitor */
static int own_screen(int mode)
{
    static const short code[3] = { 0x82, 0x81, 0x80 };
    short w[7];
    int i;
    if (vdo == 3)
    {
        i = monitor();
        if ((i == 0) != (mode == FULL_HIGH) && i != 2)
        {
            return 0;
        }
        falcon = 1;
        old_code = falcon_mode();
        w[0] = 5;
        w[1] = w[3] = (short)((long)pages >> 16);
        w[2] = w[4] = (short)(long)pages;
        w[5] = 3;
        w[6] = i == 2 ? code[mode] | 0x10 | (mode == FULL_HIGH ? 0 : 0x100) : code[mode] | (old_code & 0x20);
        _xbios_call(w, 7);
        return 1;
    }
    if (vdo < 2 && (old_rez == 2) != (mode == FULL_HIGH))
    {
        return 0;
    }
    Setscreen(pages, pages, mode);
    return 1;
}

static int sprint_screen(int mode)
{
    static const short vga[3] = { 0x192, 0x191, 0x90 }, tv[3] = { 0x82, 0x81, 0x80 };
    int m = mode;
    if (vdo == 3)                               /* the monitor says which one: a screen without VIDEL has no mode that would */
    {
        m = monitor() == 2 ? vga[mode] : tv[mode] | (falcon_mode() & 0x20);
    }
    return shel_write(WORKSPACE, WORKSPACE_FULL, WORKSPACE_MODE | m, "", "") > 0;
}

static void lock(int on)                        /* other programs do not draw meanwhile, and get no clicks */
{
    int i;
    short a, b, c, d;
    GRECT r;
    if (on)
    {
        vdi = graf_handle(&a, &b, &c, &d);
        for (i = 0; i < 16; i++)
        {
            vq_color(vdi, i, 0, rgb[i]);
        }
        wind_update(BEG_UPDATE);
        wind_update(BEG_MCTRL);
        graf_mouse(M_OFF, NULL);
        return;
    }
    if (falcon || vdo >= 2)                     /* other pens than the ST's 16 */
    {
        for (i = 0; i < 16; i++)
        {
            vs_color(vdi, i, rgb[i]);
        }
    }
    graf_mouse(M_ON, NULL);
    wind_update(END_MCTRL);
    wind_update(END_UPDATE);
    wind_rect(0, WF_CURRXYWH, &r);
    form_dial(FMD_FINISH, &r);                  /* all windows are drawn again */
}

int full_open(int mode)
{
    int i;
    if (is_open)
    {
        return 1;
    }
    Supexec(look);
    memory = Mxalloc(3L * SIZE + 512, 0);       /* where the video chip can see it */
    if ((long)memory == -32)
    {
        memory = Malloc(3L * SIZE + 512);
    }
    if ((long)memory <= 0)
    {
        return 0;
    }
    pages = (char *)(((long)memory + 255) & ~255L);
    memset(pages, 0, 3L * SIZE);
    falcon = 0;
    if (sprint && !sprint_screen(mode))         /* before anything is touched */
    {
        sprint = 0;                             /* an AES or a SpriNT that has no workspaces for this: as on other systems */
    }
    if (!sprint)
    {
        lock(1);
    }
    old_rez = (int)Getrez();
    old_log = Logbase();
    old_phys = Physbase();
    for (i = 0; i < 16; i++)
    {
        old_colours[i] = (short)Setcolor(i, -1);
    }
    if (!sprint && !own_screen(mode))
    {
        lock(0);
        Mfree(memory);
        return 0;
    }
    page = 1;
    Setscreen((void *)-1L, pages, -1);
    naps = nap(100) != -32;                     /* the key or button that started it goes up, and the system still sees that */
    quit = away = 0;
    old_signal = (void *)Psignal(15, end_please);
    Bconout(4, 0x12);                           /* no mouse... */
    Bconout(4, 0x14);                           /* ...but joysticks */
    full_forget();
    _full_oldterm = (void *)Setexc(0x102, (void *)-1L);
    _full_old = (void *)Setexc(0x46, (void *)-1L);
    Setexc(0x102, _full_term);
    Setexc(0x46, _full_irq);
    next = Supexec(counter);
    is_open = 1;
    return 1;
}

static void pause_(void)
{
    if (!naps || nap(5) == -32)
    {
        Vsync();
    }
}

static int held(void)
{
    int i, r = 0;
    for (i = 0; i < 128; i++)
    {
        r |= _full_down[i];
    }
    return r;
}

void full_close(void)
{
    long end;
    if (!is_open)
    {
        return;
    }
    end = Supexec(counter) + 100;               /* until no key is held, or half a second: the system did not see it go down */
    while (held() && Supexec(counter) < end)
    {
        pause_();
    }
    Setexc(0x46, _full_old);
    Setexc(0x102, _full_oldterm);
    _full_old = NULL;
    Kbshift((int)Kbshift(-1) & 0x10);           /* no Shift that nobody holds any more */
    Bconout(4, 0x08);                           /* the mouse is a mouse again */
    if (naps)
    {
        Psignal(15, (void (*)(long))old_signal);
    }
    if (falcon)
    {
        short w[7];
        w[0] = 5;
        w[1] = (short)((long)old_log >> 16);
        w[2] = (short)(long)old_log;
        w[3] = (short)((long)old_phys >> 16);
        w[4] = (short)(long)old_phys;
        w[5] = 3;
        w[6] = old_code;
        _xbios_call(w, 7);
    }
    else
    {
        Setscreen(old_log, old_phys, sprint ? -1 : old_rez);
    }
    Setpalette(old_colours);
    /* the chip takes both at the next picture; the pages are still ours until then */
    if (sprint)
    {
        nap(40);
        shel_write(WORKSPACE, WORKSPACE_FULL, 0, "", "");       /* when all is as it was */
    }
    else
    {
        Vsync();
        lock(0);
    }
    Mfree(memory);
    is_open = 0;
}

short *full_page(void)
{
    return (short *)(pages + (long)page * SIZE);
}

int full_page_number(void)
{
    return page;
}

void full_show(void)
{
    Setscreen((void *)-1L, full_page(), -1);
    page = page == 2 ? 0 : page + 1;
}

void full_colours(const short *c)
{
    memcpy(colours, c, sizeof colours);         /* the system reads them later, at the next picture */
    Setpalette(colours);
}

int full_wait(void)
{
    long now = Supexec(counter);
    int steps = 1;
    if (now - next > AWAY)                      /* another workspace was shown, or a debugger: do not catch up */
    {
        away = 1;
        next = now;
        full_forget();
        memset((void *)_full_down, 0, 128);     /* what was let go meanwhile we have not seen */
        _full_sticks[0] = _full_sticks[1] = 0;
    }
    next += STEP;
    while (now < next && !quit)
    {
        pause_();
        now = Supexec(counter);
    }
    while (now - next >= STEP && steps < 5)
    {
        next += STEP;
        steps++;
    }
    return quit ? 0 : steps;
}

int full_was_away(void)
{
    int r = away;
    away = 0;
    return r;
}

int full_down(int key)
{
    return _full_down[key & 127] != 0;
}

int full_hit(int key)
{
    int r = _full_hits[key & 127] != 0;
    _full_hits[key & 127] = 0;
    return r;
}

void full_forget(void)
{
    memset((void *)_full_hits, 0, 128);
}

int full_any(void)
{
    static int before;
    int i, r = 0, fire = (_full_sticks[1] | _full_sticks[0]) & STICK_FIRE;
    for (i = 0; i < 128; i++)
    {
        r |= full_hit(i);
    }
    r |= fire && !before;
    before = fire;
    return r;
}

int full_stick(void)
{
    int r = _full_sticks[1];
    r |= full_down(KEY_UP) ? STICK_UP : 0;
    r |= full_down(KEY_DOWN) ? STICK_DOWN : 0;
    r |= full_down(KEY_LEFT) ? STICK_LEFT : 0;
    r |= full_down(KEY_RIGHT) ? STICK_RIGHT : 0;
    return full_down(KEY_SPACE) || full_down(KEY_CONTROL) ? r | STICK_FIRE : r;
}

int full_stick0(void)
{
    return _full_sticks[0];
}
