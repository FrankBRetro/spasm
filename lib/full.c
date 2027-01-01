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
static int is_open, sprint, naps, away, quit, page, old_rez, old_code, falcon, vdi, screen_mode, wish;
static short key_end = KEY_ESC, key_sleep = KEY_F9, key_behind = KEY_F10;
volatile int full_where;
void (*full_threads)(int on);
int full_lazy;
extern volatile short _full_limit[2], _full_where[2], _full_count;
extern volatile unsigned char _full_buttons, _full_presses, _full_from, _full_step, _full_blit;
extern short _full_rgb[101];
extern volatile short *_full_reg;
extern long _full_hook(void), _full_unhook(void);
extern void (*volatile _full_blank)(void);
static int mouse;
const char *full_name = "A program";
static short old_colours[16], colours[16], rgb[16][3];
static void *memory, *old_log, *old_phys, *old_signal;
static char *pages;
static long next, vdo;
static const char *seen;                        /* the page that is shown */
static int coloured;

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

static void ports(void)                         /* joysticks, and a mouse or none */
{
    if (!mouse)
    {
        Bconout(4, 0x12);
    }
    Bconout(4, 0x14);                           /* this switches the mouse off... */
    if (mouse)
    {
        Bconout(4, 0x08);                       /* ...so it comes on after that */
    }
}

/* takes the screen and the keyboard. 0: that cannot be done, and nothing has changed */
static int take(void)
{
    int i;
    Supexec(look);
    falcon = 0;
    if (sprint && !sprint_screen(screen_mode))  /* before anything is touched */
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
    if (!sprint && !own_screen(screen_mode))
    {
        lock(0);
        return 0;
    }
    Setscreen((void *)-1L, (void *)seen, -1);
    if (coloured)
    {
        Setpalette(colours);
    }
    naps = nap(100) != -32;                     /* the key or button that started it goes up, and the system still sees that */
    old_signal = (void *)Psignal(15, end_please);
    ports();
    _full_buttons = _full_presses = 0;
    memset((void *)_full_down, 0, 128);
    _full_sticks[0] = _full_sticks[1] = 0;
    full_forget();
    _full_oldterm = (void *)Setexc(0x102, (void *)-1L);
    _full_old = (void *)Setexc(0x46, (void *)-1L);
    Setexc(0x102, _full_term);
    Setexc(0x46, _full_irq);
    if (_full_count || _full_blank)
    {
        Supexec(_full_hook);
    }
    next = Supexec(counter);
    full_where = FULL_SHOWN;
    return 1;
}

int full_open(int mode)
{
    if (is_open)
    {
        return 1;
    }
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
    seen = pages;
    page = 1;
    screen_mode = mode;
    coloured = quit = away = wish = mouse = _full_count = 0;
    if (!take())
    {
        Mfree(memory);
        return 0;
    }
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

static void give(void)                          /* the screen and the keyboard are the system's again */
{
    long end = Supexec(counter) + 100;          /* until no key is held, or half a second: the system did not see it go down */
    while (held() && Supexec(counter) < end)
    {
        pause_();
    }
    Supexec(_full_unhook);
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
}

/* ---- on the desktop meanwhile: a small window with two buttons ---- */

extern void (*_gem_busy)(short *message);       /* gem.c: form.c looks after the program's own windows, as far as they have to be drawn and moved */
enum { TEXT = 1, BACK, END };
static OBJECT small[4];
static int window;
static void make_small(void)
{
    static const char *const label[2] = { "Go back", "End" };
    short w, h, d, e;
    GRECT desk, r;
    int i;
    graf_handle(&w, &h, &d, &e);
    memset(small, 0, sizeof small);
    for (i = 0; i < 4; i++)
    {
        small[i].ob_next = i == 3 ? 0 : i + 1;
        small[i].ob_head = small[i].ob_tail = -1;
        small[i].ob_type = i > TEXT ? 26 : i ? 28 : 20;         /* G_BUTTON, G_STRING, G_BOX */
        small[i].ob_height = h;
    }
    small[0].ob_next = -1;
    small[0].ob_head = TEXT;
    small[0].ob_tail = END;
    small[0].ob_spec = 0x1100;                  /* white, without a frame */
    small[0].ob_width = 27 * w;
    small[0].ob_height = 4 * h + h / 2;
    small[TEXT].ob_spec = (long)(full_where == FULL_ASLEEP ? "It sleeps." : "It runs on.");
    small[TEXT].ob_x = 2 * w;
    small[TEXT].ob_y = h / 2;
    small[TEXT].ob_width = 23 * w;
    for (i = BACK; i <= END; i++)
    {
        small[i].ob_spec = (long)label[i - BACK];
        small[i].ob_flags = 1 | (i == END ? 0x20 : 0);          /* SELECTABLE, LASTOB */
        small[i].ob_x = i == BACK ? 2 * w : 14 * w;
        small[i].ob_y = 2 * h + h / 2;
        small[i].ob_width = 11 * w;
        small[i].ob_height = h + h / 4;
    }
    wind_rect(0, WF_WORKXYWH, &desk);
    r.x = r.y = 0;
    r.w = small[0].ob_width;
    r.h = small[0].ob_height;
    r.w += 2;                                   /* about: how thick the frame is, the open window tells */
    r.h += h + 5;
    r.x = desk.x + desk.w - r.w - 2 * w;
    r.y = desk.y + h;
    window = wind_create(NAME | CLOSER | MOVER, &r);
    if (window > 0)
    {
        wind_str(window, WF_NAME, full_name);
        wind_open(window, &r);
        wind_rect(window, WF_WORKXYWH, &desk);
        r.w += small[0].ob_width - desk.w;
        r.h += small[0].ob_height - desk.h;
        wind_set(window, WF_CURRXYWH, r.x, r.y, r.w, r.h);
    }
}
static void drop_small(void)
{
    if (window > 0)
    {
        wind_close(window);
        wind_delete(window);
    }
    window = 0;
}
static void draw_small(const GRECT *part)
{
    GRECT r;
    wind_update(BEG_UPDATE);
    graf_mouse(M_OFF, NULL);
    wind_rect(window, WF_WORKXYWH, &r);
    small[0].ob_x = r.x;
    small[0].ob_y = r.y;
    wind_rect(window, WF_FIRSTXYWH, &r);
    while (r.w && r.h)
    {
        if (rc_intersect(part, &r))
        {
            objc_draw(small, 0, 8, &r);
        }
        wind_rect(window, WF_NEXTXYWH, &r);
    }
    graf_mouse(M_ON, NULL);
    wind_update(END_UPDATE);
}
/* the desktop's events for so many ms, or without an end if that is -1. BACK: the user wants to come back; END: it is to end; 0: neither */
static int aside(int ms)
{
    short m[8], x, y, b, k, key, n;
    int e = evnt_multi(MU_MESAG | MU_BUTTON | MU_KEYBD | (ms < 0 ? 0 : MU_TIMER), 1, 1, 1, 0, NULL, 0, NULL, m, ms, &x, &y, &b, &k, &key, &n);
    if (e & MU_MESAG)
    {
        if (m[0] == AP_TERM)
        {
            if (_gem_busy)
            {
                _gem_busy(m);                   /* not only what is shown in full, but the whole program */
            }
            return END;
        }
        if (m[0] < WM_REDRAW || m[0] >= AC_OPEN || m[3] != window)
        {
            if (_gem_busy)
            {
                _gem_busy(m);
            }
        }
        else if (m[0] == WM_REDRAW)
        {
            draw_small((GRECT *)&m[4]);
        }
        else if (m[0] == WM_CLOSED)
        {
            return END;
        }
        else if (m[0] == WM_TOPPED)
        {
            wind_set(window, WF_TOP, window, 0, 0, 0);
        }
        else if (m[0] == WM_MOVED)
        {
            wind_set(window, WF_CURRXYWH, m[4], m[5], m[6], m[7]);
        }
    }
    if (e & MU_BUTTON && wind_find(x, y) == window)
    {
        int o = objc_find(small, 0, 8, x, y);
        if (o >= BACK)
        {
            objc_change(small, o, (GRECT *)&small[0].ob_x, 1, 1);
            evnt_button(1, 1, 0, &x, &y, &b, &k);
            objc_change(small, o, (GRECT *)&small[0].ob_x, 0, 1);
            return o;
        }
    }
    if (e & MU_KEYBD)
    {
        key &= 255;
        return key == 13 ? BACK : key == 27 ? END : 0;
    }
    return 0;
}
static void threads(int on)
{
    if (full_threads)
    {
        full_threads(on);
    }
}
static void come_back(void)
{
    int was = full_where;
    if (was != FULL_ASLEEP)
    {
        threads(0);
    }
    drop_small();
    if (take())
    {
        away = 1;
    }
    else                                        /* the monitor is another one now */
    {
        make_small();
    }
    if (full_where != FULL_ASLEEP)
    {
        threads(1);
    }
}
static void leave(int how)
{
    int r;
    threads(0);
    give();
    full_where = how;
    make_small();
    if (how != FULL_ASLEEP)
    {
        threads(1);
    }
    if (window <= 0)                            /* no window is left: then it cannot stay here */
    {
        come_back();
        return;
    }
    while ((how == FULL_ASLEEP || full_lazy) && full_where == how && !quit)
    {
        r = aside(-1);
        quit |= r == END;
        if (r == BACK)
        {
            come_back();
        }
    }
}
static void behind(int ms)                      /* it runs on, and looks at the desktop's events now and then */
{
    int r = aside(ms);
    quit |= r == END;
    if (r == BACK)
    {
        come_back();
    }
}
void full_keys(int end, int sleep, int b)
{
    key_end = end;
    key_sleep = sleep;
    key_behind = b;
}
void full_leave(int how)
{
    wish = how;
}
static void look_at_keys(void)
{
    int how = wish;
    if (full_where != FULL_SHOWN)
    {
        wish = 0;
        return;
    }
    quit |= key_end && full_hit(key_end);
    how = key_sleep && full_hit(key_sleep) ? FULL_ASLEEP : key_behind && full_hit(key_behind) ? FULL_BEHIND : how;
    wish = 0;
    if (how && !quit)
    {
        leave(how);
    }
}

void full_close(void)
{
    if (!is_open)
    {
        return;
    }
    if (full_where == FULL_SHOWN)
    {
        give();
    }
    drop_small();
    full_where = FULL_SHOWN;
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
    seen = (const char *)full_page();
    if (full_where == FULL_SHOWN)
    {
        Setscreen((void *)-1L, (void *)seen, -1);
    }
    page = page == 2 ? 0 : page + 1;
}

void full_colours(const short *c)
{
    memcpy(colours, c, sizeof colours);         /* the system reads them later, at the next picture */
    coloured = 1;
    if (full_where == FULL_SHOWN)
    {
        Setpalette(colours);
    }
}

int full_wait(void)
{
    long now;
    int steps = 1;
    look_at_keys();
    now = Supexec(counter);
    if (full_where && now >= next + STEP)       /* no time to wait: but somebody has to answer the desktop */
    {
        behind(0);
    }
    if (now - next > AWAY)                      /* another workspace was shown, or a debugger: do not catch up */
    {
        look_at_keys();                         /* a slow program is late, too: these keys always count */
        now = Supexec(counter);
        away = 1;
        next = now;
        full_forget();
        memset((void *)_full_down, 0, 128);     /* what was let go meanwhile we have not seen */
        _full_sticks[0] = _full_sticks[1] = 0;
    }
    next += STEP;
    while (now < next && !quit)
    {
        if (full_where)
        {
            behind(5);
        }
        else
        {
            pause_();
            look_at_keys();
        }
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

int full_key_with;
int full_key(void)
{
    const volatile long *p = (const volatile long *)_full_hits;
    int i, k;
    for (i = 0; i < 128; i += 4)                /* four at once: most of the time there is none */
    {
        if (*p++)
        {
            for (k = i; k < i + 4; k++)
            {
                if (k && _full_hits[k])
                {
                    full_key_with = _full_hits[k] >> 1;
                    _full_hits[k] = 0;
                    return k;
                }
            }
        }
    }
    return 0;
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

/* ---- text ---- */

static const char known[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ%+-:.";
static const unsigned char letter[][7] =        /* 5 dots wide */
{
    { 0, 0, 0, 0, 0, 0, 0 },
    { 14, 17, 19, 21, 25, 17, 14 }, { 4, 12, 4, 4, 4, 4, 14 }, { 14, 17, 1, 6, 8, 16, 31 }, { 31, 2, 4, 2, 1, 17, 14 }, { 2, 6, 10, 18, 31, 2, 2 },
    { 31, 16, 30, 1, 1, 17, 14 }, { 6, 8, 16, 30, 17, 17, 14 }, { 31, 1, 2, 4, 8, 8, 8 }, { 14, 17, 17, 14, 17, 17, 14 }, { 14, 17, 17, 15, 1, 2, 12 },
    { 14, 17, 17, 31, 17, 17, 17 }, { 30, 17, 17, 30, 17, 17, 30 }, { 14, 17, 16, 16, 16, 17, 14 }, { 30, 17, 17, 17, 17, 17, 30 }, { 31, 16, 16, 30, 16, 16, 31 },
    { 31, 16, 16, 30, 16, 16, 16 }, { 14, 17, 16, 23, 17, 17, 15 }, { 17, 17, 17, 31, 17, 17, 17 }, { 14, 4, 4, 4, 4, 4, 14 }, { 7, 2, 2, 2, 2, 18, 12 },
    { 17, 18, 20, 24, 20, 18, 17 }, { 16, 16, 16, 16, 16, 16, 31 }, { 17, 27, 21, 21, 17, 17, 17 }, { 17, 17, 25, 21, 19, 17, 17 }, { 14, 17, 17, 17, 17, 17, 14 },
    { 30, 17, 17, 30, 16, 16, 16 }, { 14, 17, 17, 17, 21, 18, 13 }, { 30, 17, 17, 30, 20, 18, 17 }, { 15, 16, 16, 14, 1, 1, 30 }, { 31, 4, 4, 4, 4, 4, 4 },
    { 17, 17, 17, 17, 17, 17, 14 }, { 17, 17, 17, 17, 17, 10, 4 }, { 17, 17, 17, 21, 21, 27, 17 }, { 17, 17, 10, 4, 10, 17, 17 }, { 17, 17, 10, 4, 4, 4, 4 },
    { 31, 1, 2, 4, 8, 16, 31 }, { 24, 25, 2, 4, 8, 19, 3 }, { 0, 4, 4, 31, 4, 4, 0 }, { 0, 0, 0, 31, 0, 0, 0 }, { 0, 4, 0, 0, 0, 4, 0 }, { 0, 0, 0, 0, 0, 4, 4 }
};
void full_text(short *to, int column, int y, const char *s, int front, int back)
{
    for (; *s; s++, column++)
    {
        const char *k = strchr(known, *s);
        const unsigned char *g = letter[k ? k - known : 0];
        unsigned char *d = (unsigned char *)to + y * 160L + (column >> 1) * 8 + (column & 1);
        int i, n;
        for (i = 0; i < 8; i++, d += 160)
        {
            int bits = i < 7 ? g[i] << 2 : 0;
            for (n = 0; n < 4; n++)
            {
                d[n * 2] = (unsigned char)((front >> n & 1 ? bits : 0) | (back >> n & 1 ? ~bits : 0));
            }
        }
    }
}

/* ---- the mouse, a colour that changes from line to line, and the next workspace ---- */

void full_mouse(int on)
{
    if (is_open)
    {
        mouse = on;
        _full_limit[0] = screen_mode ? 639 : 319;
        _full_limit[1] = screen_mode == FULL_HIGH ? 399 : 199;
        full_mouse_x = (_full_limit[0] + 1) / 2;
        full_mouse_y = (_full_limit[1] + 1) / 2;
        ports();
    }
}
int full_button(int which)
{
    return (_full_buttons & which) != 0;
}
int full_press(int which, short *x, short *y)
{
    if (!(_full_presses & which))
    {
        return 0;
    }
    _full_presses &= ~which;
    *x = _full_where[0];
    *y = _full_where[1];
    return 1;
}
static long has_blitter(void)
{
    const long *p = *(const long **)0x5a0;
    while (p && *p)
    {
        if (*p == 0x5f4d4348)                   /* _MCH: the STE and the Falcon have one, the TT has none */
        {
            return p[1] >> 16 == 1 || p[1] >> 16 == 3;
        }
        p += 2;
    }
    return 0;
}
int full_raster(int colour, const short *rgb, int n, int first, int step)
{
    int i;
    _full_count = 0;
    if (n < 2)
    {
        if (!_full_blank)
        {
            Supexec(_full_unhook);
        }
        return n == 0;
    }
    if (!is_open || full_where || screen_mode != FULL_LOW || n > 100 || first < 1 || step < 1 || first + (n - 2) * step > 199)
    {
        return 0;
    }
    for (i = 0; i < n; i++)                     /* the STE's lowest bit is its highest one */
    {
        _full_rgb[i] = rgb[i];
    }
    _full_rgb[n] = rgb[0];
    _full_reg = (volatile short *)0xffff8240L + colour;
    _full_from = first;
    _full_step = step;
    _full_blit = (Blitmode(-1) & 2) && Supexec(has_blitter);
    if (!Supexec(_full_hook))
    {
        return 0;
    }
    _full_count = first + (n - 1) * step > 199 ? n - 1 : n;     /* and the first one again under it, if there is something under it */
    return 1;
}
int full_blank(void (*what)(void))
{
    _full_blank = what;
    if (!what && !_full_count)
    {
        Supexec(_full_unhook);
    }
    return !what || is_open && (full_where || Supexec(_full_hook));
}
int full_next(void)
{
    enum { SHOW = 1 };
    short n, own, shown;
    int i, r = 0, w = -1;
    if (!is_open || full_where || !sprint || !appl_getinfo(0x5753, &n, &own, &shown, NULL) || n < 2)
    {
        return 0;
    }
    for (i = 1; i < 20 && !r; i++)              /* their numbers may have gaps */
    {
        w = (own - 1 + i) % 20 + 1;
        r = w != own && shel_write(WORKSPACE, SHOW, w, "", "") > 0;
    }
    return r;
}
