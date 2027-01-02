/* The way from lib/gem.c to PC GEM. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
 *
 * On a PC the AES and the VDI are behind INT EF: CX says which, and a block of far addresses is at ES:BX, or DS:DX. With 16 bits those of
 * gem.c are just that. With 32 bits GEM sees only the first megabyte: all it is given goes there and what it answers comes back.
 * Objects are drawn and edited by objpc.c, so their trees stay where they are; only the menu, which GEM draws, has a copy there. */
#include <tos.h>
#include <gem.h>
#include <string.h>
#include <stdlib.h>
#include "dospc.h"
int _obj_aes(int op, short *in, short *out, void **addr);       /* objpc.c: 1, if it was one of its calls */
int gemtrap(void *pb, int which);
short _pc_aes;                                  /* the version that GEM says */
#define AES 200
#define VDI 0x473
static short letter_h = 16;
static void big_letters(short **p, int handle)  /* a new workstation has the small letters, and not the ones that the AES has */
{
    static short c[12], pts[2], out[8], pout[24];
    short *q[5];
    c[0] = 12;
    c[1] = 1;
    c[3] = 0;
    c[6] = handle;
    pts[0] = 0;
    pts[1] = letter_h > 8 ? 14 : 6;
    q[0] = c;
    q[1] = out;
    q[2] = pts;
    q[3] = out;
    q[4] = pout;
    (void)p;
    gemtrap(q, 0x73);
}
/* The system's letters of 16 lines have 10 points on an Atari, and programs ask for them so; a PC's driver calls them something else */
static unsigned char other_font[128];           /* for each workstation: 1, if it has another font */
static int ten_points(short **p)
{
    short *c = p[0], h = c[6];
    if (c[0] == 107 && p[1][0] >= 10 && letter_h > 8 && h > 0 && h < 128 && !other_font[h])
    {
        c[0] = 12;
        c[1] = 1;
        c[3] = 0;
        p[2][0] = 0;
        p[2][1] = 14;
        return 1;
    }
    return 0;
}
static void font_set(short **p, int op)
{
    short h = p[0][6];
    if (op == 21 && h > 0 && h < 128)
    {
        other_font[h] = p[3][0] != 1;
    }
}
/* GEM's desktop starts a program in the program's own folder, as the Atari's does; GEMVDI NAME.APP does not. The first time only */
static void go_home(void)
{
    static char done, p[130];
    int n;
    if (done)
    {
        return;
    }
    done = 1;
    n = _own_path(p);
    if (n < 3 || p[1] != ':')
    {
        return;
    }
    if (n > 3)
    {
        p[n - 1] = 0;
    }
    Dsetdrv((p[0] & 0xdf) - 'A');
    Dsetpath(p + 2);
}
static void trap_end(int which, short *control, short *global)
{
    if (which == 200 && control[0] == 10)       /* appl_init. What an Atari's AES of this number can do is not there: the library takes its careful ways */
    {
        _pc_aes = global[0];
        global[0] = 0x120;
        go_home();
    }
}
int vq_gdos(void)
{
    return 0;
}
long vq_vgdos(void)
{
    return -2;
}
/* vr_trnfm with 256 colours: the drivers for that only turn the bytes round. A byte is a dot there, and dot x of a line is byte x / 8 of
   plane x & 7: what is taken from here has the size of planes, and programs can go on thinking of them */
static int packed(const MFDB *s, const MFDB *d)
{
    long plane = (long)s->fd_wdwidth * 2 * s->fd_h, i;
    int k, b, in = s->fd_stand;
    unsigned char *from = s->fd_addr, *to = d->fd_addr, *free_ = NULL;
    if (s->fd_nplanes != 8 || s->fd_stand == d->fd_stand)
    {
        return 0;
    }
    if (from == to)
    {
        from = free_ = malloc(plane * 8);
        if (!from)
        {
            return 1;
        }
        memcpy(from, to, plane * 8);
    }
    for (i = 0; i < plane; i++)
    {
        unsigned char v[8], o[8];
        for (k = 0; k < 8; k++)
        {
            v[k] = from[k * plane + (in ? i ^ 1 : i)];          /* words: their upper half has the first dots */
        }
        for (b = 0; b < 8; b++)                 /* 8 x 8 bits are turned over */
        {
            int c = 0;
            for (k = 0; k < 8; k++)
            {
                c = c << 1 | (in ? v[7 - k] >> (7 - b) & 1 : v[k] >> b & 1);
            }
            o[b] = c;
        }
        for (b = 0; b < 8; b++)
        {
            to[b * plane + (in ? i : i ^ 1)] = o[b];
        }
    }
    free(free_);
    return 1;
}
#ifdef __I86__
int _gem_int(int cx, void *block);              /* gem16.s */
int gemtrap(void *pb, int which)
{
    short **p = pb;
    if (which != 200 && p[0][0] == 110 && packed(*(MFDB **)(p[0] + 7), *(MFDB **)(p[0] + 9)))
    {
        return 0;
    }
    if (which == 200)
    {
        if (_obj_aes(p[0][0], p[2], p[3], (void **)p[4]))
        {
            return p[3][0];
        }
        _gem_int(AES, pb);
        trap_end(which, p[0], p[1]);
        if (p[0][0] == 77)
        {
            letter_h = p[3][2];
        }
        return p[3][0];
    }
    if (p[0][0] == 12 && p[2][1] == 13)         /* the letters of 8 x 16 are 13 above the line on an Atari, 14 here */
    {
        p[2][1] = 14;
    }
    which = p[0][0];
    if (ten_points(p))
    {
        which = 107;
    }
    _gem_int(VDI, pb);
    if (which == 100)
    {
        big_letters(p, p[0][6]);
    }
    if (which == 107 && p[0][0] == 12)
    {
        p[3][0] = 10;
    }
    font_set(p, which);
    return p[0][6];
}
#else
/* ---- the first megabyte: a part for each call, and one for what stays ---- */
#define KEPT 80
static struct
{
    long at, n;                                 /* sorted by address */
} kept[KEPT];
static int nkept;
long _dos_keep(const void *from, long n)
{
    long at = _dos_at + DOS_BUF;
    int i, k;
    n = (n + 15) & ~15;
    for (i = 0; i < nkept && kept[i].at - at < n; i++)
    {
        at = kept[i].at + kept[i].n;
    }
    if (nkept == KEPT || at + n > _dos_at + _dos_len)
    {
        return 0;
    }
    for (k = nkept++; k > i; k--)
    {
        kept[k] = kept[k - 1];
    }
    kept[i].at = at;
    kept[i].n = n;
    if (from)
    {
        _dos_put(at, from, n);
    }
    return at;
}
void _dos_drop(long at)
{
    int i;
    for (i = 0; i < nkept && kept[i].at != at; i++)
    {
    }
    if (i < nkept && at)
    {
        for (nkept--; i < nkept; i++)
        {
            kept[i] = kept[i + 1];
        }
    }
}
#define FAR(linear) ((_dos_seg << 16) | ((linear) - _dos_at))   /* (all of it is less than 64K from there) */
static long text(const char *s)                 /* a copy that stays */
{
    return _dos_keep(s, strlen(s) + 1);
}

/* ---- the menu ---- */
static OBJECT *menu;
static long menu_at;
static int menu_n;
static void menu_gone(void)
{
    _dos_drop(menu_at);
    menu_at = 0;
    menu = NULL;
}
static long menu_down(OBJECT *t)
{
    long n, at, s;
    int i, k;
    for (i = 0; !(t[i].ob_flags & OF_LASTOB); i++)
    {
    }
    menu_n = i + 1;
    n = menu_n * (long)sizeof(OBJECT);
    for (i = 0; i < menu_n; i++)
    {
        k = t[i].ob_type & 255;
        n += k == G_STRING || k == G_TITLE || k == G_BUTTON ? strlen((char *)t[i].ob_spec) + 1 : 0;
    }
    at = _dos_keep(NULL, n);
    if (!at)
    {
        return 0;
    }
    s = at + menu_n * (long)sizeof(OBJECT);
    for (i = 0; i < menu_n; i++)
    {
        OBJECT o = t[i];
        k = o.ob_type & 255;
        if (k == G_STRING || k == G_TITLE || k == G_BUTTON)
        {
            n = strlen((char *)o.ob_spec) + 1;
            _dos_put(s, (char *)o.ob_spec, n);
            o.ob_spec = FAR(s);
            s += n;
        }
        _dos_put(at + i * (long)sizeof(OBJECT), &o, sizeof o);
    }
    return at;
}

/* ---- the titles of windows stay with GEM ---- */
#define TITLES 32
static struct
{
    short win, what;
    long at;
} title[TITLES];
static long keep_title(int win, int what, const char *s)        /* s NULL: the window is gone */
{
    int i, free_ = -1;
    for (i = 0; i < TITLES; i++)
    {
        if (title[i].at && title[i].win == win && (title[i].what == what || !s))
        {
            _dos_drop(title[i].at);
            title[i].at = 0;
        }
        if (!title[i].at)
        {
            free_ = i;
        }
    }
    if (!s || free_ < 0)
    {
        return 0;
    }
    title[free_].win = win;
    title[free_].what = what;
    return title[free_].at = text(s);
}

/* ---- the AES ---- */
enum { CONTROL = 32, GLOBAL = 48, INTIN = 96, INTOUT = 368, ADDRIN = 448, ADDROUT = 464, FREE = 480 };
static DOSREGS r;
static void call(int cx)
{
    memset(&r, 0, sizeof r);
    r.ax = cx;
    r.cx = cx;
    r.es = r.ds = _dos_seg;
    _dos_int(0xef, &r);
}
static int aes(short **p)
{
    short *c = p[0], *in = p[2], *out = p[3];
    char **addr = (char **)p[4];
    int32_t block[6], a[4];
    long at = _dos_at + FREE, n[2];
    int op = c[0], i, back = 0;                 /* back: how many addresses get something */
    static long registered;
    n[0] = n[1] = 0;
    for (i = 0; i < 4; i++)
    {
        a[i] = 0;
    }
    switch (op)
    {
    case 12:                                    /* appl_write */
        n[0] = in[1];
        break;
    case 23:                                    /* a message */
    case 25:
        n[0] = 16;
        back = 1;
        break;
    case 30:                                    /* menu_bar */
        menu_gone();
        if (in[0])
        {
            menu_at = menu_down((OBJECT *)addr[0]);
            if (!menu_at)
            {
                out[0] = 0;
                return 0;
            }
            menu = (OBJECT *)addr[0];
            a[0] = FAR(menu_at);
        }
        break;
    case 31:                                    /* an entry of it: here, and in GEM's copy */
    case 32:
    case 33:
    {
        OBJECT *t = (OBJECT *)addr[0];
        int bit = op == 31 ? OS_CHECKED : op == 32 ? OS_DISABLED : OS_SELECTED, ob = in[0] & 0x7fff;
        if (!in[1] == (op != 31))
        {
            t[ob].ob_state |= bit;
        }
        else
        {
            t[ob].ob_state &= ~bit;
        }
        if (t != menu)
        {
            out[0] = 1;
            return 1;
        }
        a[0] = FAR(menu_at);
        break;
    }
    case 34:                                    /* menu_text: the new one is no longer than the old one */
        strcpy((char *)((OBJECT *)addr[0])[in[0]].ob_spec, addr[1]);
        if ((OBJECT *)addr[0] == menu)
        {
            long s = 0;
            _dos_get(menu_at + in[0] * (long)sizeof(OBJECT) + 12, &s, 4);
            _dos_put(_dos_at + (s & 0xffff), addr[1], strlen(addr[1]) + 1);
        }
        out[0] = 1;
        return 1;
    case 35:                                    /* menu_register */
        _dos_drop(registered);
        registered = text(addr[0]);
        a[0] = FAR(registered);
        break;
    case 13:
    case 52:                                    /* appl_find, form_alert, scrp_write */
    case 81:
        n[0] = strlen(addr[0]) + 1;
        break;
    case 78:                                    /* graf_mouse: a shape of its own */
        n[0] = in[0] == 255 && addr[0] ? 74 : 0;
        break;
    case 80:
    case 124:
        n[0] = 128;
        back = 1;
        break;
    case 120:                                   /* shel_read */
        n[0] = n[1] = 128;
        back = 2;
        break;
    case 90:                                    /* fsel_input */
        n[0] = 128;
        n[1] = 16;
        back = 2;
        break;
    case 103:                                   /* wind_delete */
        keep_title(in[0], 0, NULL);
        break;
    case 105:                                   /* wind_set: a name or an information line */
        if (in[1] == WF_NAME || in[1] == WF_INFO)
        {
            long s = keep_title(in[0], in[1], (char *)((long)in[3] << 16 | (unsigned short)in[2]));
            s = s ? FAR(s) : 0;
            in[2] = s;
            in[3] = s >> 16;
        }
        else if (in[1] == WF_NEWDESK)
        {
            in[2] = in[3] = 0;
        }
        break;
    case 121:                                   /* shel_write */
        n[0] = addr[0] ? strlen(addr[0]) + 1 : 0;
        n[1] = addr[1] ? (unsigned char)addr[1][0] + 2 : 0;
        break;
    case 125:
        *(char **)addr[0] = NULL;
        out[0] = 1;
        return 1;
    default:                                    /* GEM must not get an address that means something else to it */
        if (c[3])
        {
            out[0] = 0;
            return 0;
        }
    }
    for (i = 0; i < 2; i++)
    {
        if (n[i])
        {
            a[i] = FAR(at);
            _dos_put(at, addr[i], n[i]);
            at += (n[i] + 1) & ~1;
        }
    }
    _dos_put(_dos_at + CONTROL, c, 10);
    _dos_put(_dos_at + GLOBAL, p[1], 30);
    if (c[1])
    {
        _dos_put(_dos_at + INTIN, in, c[1] * 2);
    }
    _dos_put(_dos_at + ADDRIN, a, 16);
    block[0] = FAR(_dos_at + CONTROL);
    block[1] = FAR(_dos_at + GLOBAL);
    block[2] = FAR(_dos_at + INTIN);
    block[3] = FAR(_dos_at + INTOUT);
    block[4] = FAR(_dos_at + ADDRIN);
    block[5] = FAR(_dos_at + ADDROUT);
    _dos_put(_dos_at, block, 24);
    call(AES);
    _dos_get(_dos_at + INTOUT, out, (c[2] > 1 ? c[2] : 1) * 2);
    for (i = 0, at = _dos_at + FREE; i < back; i++)
    {
        _dos_get(at, addr[i], n[i]);
        at += (n[i] + 1) & ~1;
    }
    if (op == 10)
    {
        _dos_get(_dos_at + GLOBAL, p[1], 30);
    }
    trap_end(200, c, p[1]);
    if (op == 77)
    {
        letter_h = out[2];
    }
    return out[0];
}

/* ---- the VDI ---- */
enum { VIN = 64, VPTS = 336, VOUT = 864, VPOUT = 1136, FROM = 1184, TO = 1204, DOTS = 1232 };
static void vdi_call_(short **p)
{
    short *c = p[0];
    int k;
    _dos_put(_dos_at + CONTROL, c, 24);
    if (c[3])
    {
        _dos_put(_dos_at + VIN, p[1], c[3] * 2);
    }
    if (c[1])
    {
        _dos_put(_dos_at + VPTS, p[2], c[1] * 4);
    }
    call(VDI);
    _dos_get(_dos_at + CONTROL, c, 24);
    k = c[4] < 0 ? 0 : c[4] > 128 ? 128 : c[4];
    if (k)
    {
        _dos_get(_dos_at + VOUT, p[3], k * 2);
    }
    k = c[2] < 0 ? 0 : c[2] > 12 ? 12 : c[2];
    if (k)
    {
        _dos_get(_dos_at + VPOUT, p[4], k * 4);
    }
}
/* dots from or to memory of the program: some lines at a time through the first megabyte */
static void part(const MFDB *m, long at, int y, int h, int up)
{
    long line = m->fd_wdwidth * 2L;
    int k, planes = m->fd_nplanes > 0 ? m->fd_nplanes : 1;
    for (k = 0; k < planes; k++)
    {
        char *b = (char *)m->fd_addr + (k * (long)m->fd_h + y) * line;
        if (up)
        {
            _dos_get(at, b, line * h);
        }
        else
        {
            _dos_put(at, b, line * h);
        }
        at += line * h;
    }
}
static void blit(short **p)
{
    short *c = p[0], *pts = p[2], was[8], n1 = c[1], n3 = c[3];
    MFDB *s = *(MFDB **)(c + 7), *d = *(MFDB **)(c + 9), m;
    long room = DOS_BUF - DOTS, ls = 0, ld = 0;
    int h, y, n, op = c[0];
    memcpy(was, pts, 16);
    if (op == 110)                              /* vr_trnfm: the whole of it */
    {
        was[1] = was[5] = 0;
        was[3] = was[7] = s->fd_h - 1;
    }
    if (s->fd_addr)
    {
        ls = s->fd_wdwidth * 2L * (s->fd_nplanes > 0 ? s->fd_nplanes : 1);
    }
    if (d->fd_addr)
    {
        ld = d->fd_wdwidth * 2L * (d->fd_nplanes > 0 ? d->fd_nplanes : 1);
    }
    h = was[3] - was[1] + 1;
    n = ls + ld ? room / (ls + ld) : h;
    if (n < 1)
    {
        return;
    }
    for (y = 0; y < h; y += n)
    {
        long from = _dos_at + DOTS, to;
        int k = h - y < n ? h - y : n;
        to = from + ls * k;
        m = *s;
        if (ls)
        {
            part(s, from, was[1] + y, k, 0);
            m.fd_addr = (void *)FAR(from);
            m.fd_h = k;
        }
        _dos_put(_dos_at + FROM, &m, 20);
        m = *d;
        if (ld)
        {
            part(d, to, was[5] + y, k, 0);
            m.fd_addr = (void *)FAR(to);
            m.fd_h = k;
        }
        _dos_put(_dos_at + TO, &m, 20);
        pts[1] = ls ? 0 : was[1] + y;
        pts[3] = pts[1] + k - 1;
        pts[5] = ld ? 0 : was[5] + y;
        pts[7] = pts[5] + k - 1;
        c[0] = op;
        c[1] = n1;
        c[3] = n3;
        *(int32_t *)(c + 7) = FAR(_dos_at + FROM);
        *(int32_t *)(c + 9) = FAR(_dos_at + TO);
        vdi_call_(p);
        if (ld)
        {
            part(d, to, was[5] + y, k, 1);
        }
    }
}
int gemtrap(void *pb, int which)
{
    short **p = pb;
    static short block[10];
    if (which != 200 && p[0][0] == 110 && packed(*(MFDB **)(p[0] + 7), *(MFDB **)(p[0] + 9)))
    {
        return 0;
    }
    if (which == 200)
    {
        return _obj_aes(p[0][0], p[2], p[3], (void **)p[4]) ? p[3][0] : aes(p);
    }
    *(int32_t *)block = FAR(_dos_at + CONTROL);
    *(int32_t *)(block + 2) = FAR(_dos_at + VIN);
    *(int32_t *)(block + 4) = FAR(_dos_at + VPTS);
    *(int32_t *)(block + 6) = FAR(_dos_at + VOUT);
    *(int32_t *)(block + 8) = FAR(_dos_at + VPOUT);
    _dos_put(_dos_at, block, 20);
    if (p[0][0] == 12 && p[2][1] == 13)
    {
        p[2][1] = 14;
    }
    if (p[0][0] == 109 || p[0][0] == 110 || p[0][0] == 121)
    {
        blit(p);
    }
    else
    {
        which = p[0][0];
        if (ten_points(p))
        {
            which = 107;
        }
        vdi_call_(p);
        if (which == 100)
        {
            big_letters(p, p[0][6]);
        }
        if (which == 107 && p[0][0] == 12)
        {
            p[3][0] = 10;
        }
        font_set(p, which);
    }
    return p[0][6];
}
#endif
