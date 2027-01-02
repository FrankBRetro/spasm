/* The calls of gemlib and MiNTLib for old sources: see port.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <portdefs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>

long _port_trap(int which, const short *words, int n);
int gemtrap(void *pb, int which);
void vq_extnd(int h, int what, short *out);
short vqt_ext_name(int h, int number, char *name, unsigned short *kind, unsigned short *flags);

/* ---- AES ---- */
short port_appl_write(int id, int len, void *msg)
{
    return appl_write(id, len, msg);
}

short port_appl_getinfo(int what, short *a, short *b, short *c, short *d)
{
    return appl_getinfo(what, a, b, c, d);
}

short port_evnt_timer(unsigned long ms)
{
    return evnt_timer(ms);
}

short port_evnt_multi(int flags, int clicks, int mask, int state, int m1, int x1, int y1, int w1, int h1, int m2, int x2, int y2, int w2, int h2, short *msg, unsigned long ms, short *mx, short *my, short *mb, short *ks, short *key, short *br)
{
    GRECT a, b;
    a.x = x1;
    a.y = y1;
    a.w = w1;
    a.h = h1;
    b.x = x2;
    b.y = y2;
    b.w = w2;
    b.h = h2;
    return evnt_multi(flags, clicks, mask, state, m1, &a, m2, &b, msg, ms, mx, my, mb, ks, key, br);
}

short port_menu_bar(void *t, int on)
{
    return menu_bar(t, on);
}

short port_objc_draw_grect(void *t, int s, int d, const GRECT *r)
{
    return objc_draw(t, s, d, r);
}

short port_objc_draw(void *t, int s, int d, int x, int y, int w, int h)
{
    GRECT r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return objc_draw(t, s, d, &r);
}

short port_objc_find(void *t, int s, int d, int x, int y)
{
    return objc_find(t, s, d, x, y);
}

short port_objc_offset(void *t, int o, short *x, short *y)
{
    return objc_offset(t, o, x, y);
}

short port_form_dial(int what, int x0, int y0, int w0, int h0, int x, int y, int w, int h)
{
    short in[9];
    in[0] = what;
    in[1] = x0;
    in[2] = y0;
    in[3] = w0;
    in[4] = h0;
    in[5] = x;
    in[6] = y;
    in[7] = w;
    in[8] = h;
    return aes_call(51, in, 9, NULL, 0, NULL, 1);
}

short port_form_center(void *t, short *x, short *y, short *w, short *h)
{
    GRECT r;
    form_center(t, &r);
    *x = r.x;
    *y = r.y;
    *w = r.w;
    *h = r.h;
    return 1;
}

short port_form_do(void *t, int edit)
{
    return form_do(t, edit);
}

short port_menu_icheck(void *t, int item, int on)
{
    return menu_icheck(t, item, on);
}

short port_menu_ienable(void *t, int item, int on)
{
    return menu_ienable(t, item, on);
}

short port_menu_tnormal(void *t, int title, int normal)
{
    return menu_tnormal(t, title, normal);
}

short port_rsrc_obfix(void *t, int ob)
{
    return rsrc_obfix(t, ob);
}

short port_graf_mouse(int form, const void *def)
{
    return graf_mouse(form, def);
}

short port_wind_create(int kind, int x, int y, int w, int h)
{
    GRECT r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return wind_create(kind, &r);
}

short port_wind_open(int win, int x, int y, int w, int h)
{
    GRECT r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return wind_open(win, &r);
}

short port_wind_get_int(int w, int f, short *v)
{
    short a, b, c;
    return wind_get(w, f, v, &a, &b, &c);
}

short port_wind_calc(int type, int kind, int x, int y, int w, int h, short *ox, short *oy, short *ow, short *oh)
{
    GRECT i, o;
    int r;
    i.x = x;
    i.y = y;
    i.w = w;
    i.h = h;
    r = wind_calc(type, kind, &i, &o);
    *ox = o.x;
    *oy = o.y;
    *ow = o.w;
    *oh = o.h;
    return r;
}

short port_shel_read(char *cmd, char *tail)
{
    void *a[2];
    a[0] = cmd;
    a[1] = tail;
    return aes_call(120, NULL, 0, a, 2, NULL, 1);
}

short port_fsel_input(char *path, char *name, short *button)
{
    return fsel_exinput(path, name, button, "");
}

short port_wind_new(void)
{
    return aes_call(109, NULL, 0, NULL, 0, NULL, 0);
}

/* ---- VDI ---- */
#define C_(h, op, sub, pts, np, in, ni) vdi_call(h, op, sub, pts, np, in, ni, NULL, 0, NULL, 0)

static void one(int h, int op, int v)
{
    short in = v;
    C_(h, op, 0, NULL, 0, &in, 1);
}

static short one_of(int h, int op, int v)
{
    short in = v, out[2];
    vdi_call(h, op, 0, NULL, 0, &in, 1, NULL, 0, out, 1);
    return out[0];
}

static void opened(int op, int nin, short *in, short *handle, short *out)
{
    short pts[24];
    *handle = vdi_call(*handle, op, op == 100 && nin == 20, NULL, 0, in, nin, pts, 6, out, 45);
    memcpy(out + 45, pts, 24);
}

void port_v_opnvwk(short *in, short *handle, short *out)
{
    opened(100, 11, in, handle, out);
}

void port_v_opnwk(short *in, short *handle, short *out)
{
    *handle = 0;
    opened(1, 11, in, handle, out);
}

#ifdef __LP64__
extern const MFDB *_gem_fdb[2];
#endif
/* the bitmap goes into the control array, as with raster copies: the VDI writes its address there */
void port_v_opnbm(short *in, MFDB *bitmap, short *handle, short *out)
{
    short control[12], pts[24];
    void *pb[5];
    memset(control, 0, sizeof control);
    control[0] = 100;
    control[3] = 20;
    control[5] = 1;
    control[6] = *handle;
#ifdef __LP64__
    _gem_fdb[0] = bitmap;
#else
    *(void **)(control + 7) = bitmap;
#endif
    pb[0] = control;
    pb[1] = in;
    pb[2] = pts;
    pb[3] = out;
    pb[4] = out + 45;
    gemtrap(pb, 0x73);
    *handle = control[6];
}

void v_clswk(int h)
{
    C_(h, 2, 0, NULL, 0, NULL, 0);
}

void v_clsbm(int h)
{
    C_(h, 101, 1, NULL, 0, NULL, 0);
}

void v_clrwk(int h)
{
    C_(h, 3, 0, NULL, 0, NULL, 0);
}

void v_updwk(int h)
{
    C_(h, 4, 0, NULL, 0, NULL, 0);
}

void port_vq_extnd(int h, int what, short *out)
{
    vq_extnd(h, what, out);
}

/* EdDI: how the dots of the screen are made; out has 272 words */
void vq_scrninfo(int h, short *out)
{
    short control[12], in = 2, pts[24];
    void *pb[5];
    memset(control, 0, sizeof control);
    memset(out, 0, 544);
    control[0] = 102;
    control[3] = 1;
    control[5] = 1;
    control[6] = h;
    pb[0] = control;
    pb[1] = &in;
    pb[2] = pts;
    pb[3] = out;
    pb[4] = pts;
    gemtrap(pb, 0x73);
}

void port_vs_clip(int h, int on, const short *p)
{
    short in = on, none[4];
    memset(none, 0, sizeof none);
    C_(h, 129, 0, p ? p : none, 2, &in, 1);
}

void port_vs_clip_grect(int h, const GRECT *r)
{
    vs_clip(h, 1, r);
}

void port_vr_recfl(int h, const short *p)
{
    C_(h, 114, 0, p, 2, NULL, 0);
}

void port_v_bar(int h, const short *p)
{
    C_(h, 11, 1, p, 2, NULL, 0);
}

void v_rbox(int h, const short *p)
{
    C_(h, 11, 8, p, 2, NULL, 0);
}

void v_rfbox(int h, const short *p)
{
    C_(h, 11, 9, p, 2, NULL, 0);
}

void port_v_pline(int h, int n, const short *p)
{
    C_(h, 6, 0, p, n, NULL, 0);
}

void port_v_fillarea(int h, int n, const short *p)
{
    C_(h, 9, 0, p, n, NULL, 0);
}

void v_pmarker(int h, int n, const short *p)
{
    C_(h, 7, 0, p, n, NULL, 0);
}

void v_circle(int h, int x, int y, int r)
{
    short p[6];
    p[0] = x;
    p[1] = y;
    p[2] = p[3] = p[5] = 0;
    p[4] = r;
    C_(h, 11, 4, p, 3, NULL, 0);
}

static void round_part(int h, int sub, int x, int y, int r, int from, int to)
{
    short p[8], in[2];
    memset(p, 0, sizeof p);
    p[0] = x;
    p[1] = y;
    p[6] = r;
    in[0] = from;
    in[1] = to;
    C_(h, 11, sub, p, 4, in, 2);
}

void v_arc(int h, int x, int y, int r, int from, int to)
{
    round_part(h, 2, x, y, r, from, to);
}

void v_pieslice(int h, int x, int y, int r, int from, int to)
{
    round_part(h, 3, x, y, r, from, to);
}

void v_ellpie(int h, int x, int y, int rx, int ry, int from, int to)
{
    short p[4], in[2];
    p[0] = x;
    p[1] = y;
    p[2] = rx;
    p[3] = ry;
    in[0] = from;
    in[1] = to;
    C_(h, 11, 7, p, 2, in, 2);
}

void v_contourfill(int h, int x, int y, int color)
{
    short p[2], in = color;
    p[0] = x;
    p[1] = y;
    C_(h, 103, 0, p, 1, &in, 1);
}

static int letters(const char *s, short *to, int max)
{
    int n = 0;
    while (n < max && s[n])
    {
        to[n] = (unsigned char)s[n];
        n++;
    }
    return n;
}

void port_v_gtext(int h, int x, int y, const char *s)
{
    short p[2], in[132];
    int n = letters(s, in, 132);
    p[0] = x;
    p[1] = y;
    C_(h, 8, 0, p, 1, in, n);
}

void v_justified(int h, int x, int y, const char *s, int length, int words, int between)
{
    short p[4], in[132];
    int n = letters(s, in + 2, 130);
    in[0] = words;
    in[1] = between;
    p[0] = x;
    p[1] = y;
    p[2] = length;
    p[3] = 0;
    C_(h, 11, 10, p, 2, in, n + 2);
}

short v_get_pixel(int h, int x, int y, short *value, short *pen)
{
    short p[2], out[2];
    p[0] = x;
    p[1] = y;
    vdi_call(h, 105, 0, p, 1, NULL, 0, NULL, 0, out, 2);
    *value = out[0];
    *pen = out[1];
    return out[0];
}

void v_show_c(int h, int force)
{
    one(h, 122, force);
}

void v_hide_c(int h)
{
    C_(h, 123, 0, NULL, 0, NULL, 0);
}

void port_v_bit_image(int h, const char *name, int aspect, int xs, int ys, int ha, int va, const short *p)
{
    short in[132];
    int n = letters(name, in + 5, 127);
    in[0] = aspect;
    in[1] = xs;
    in[2] = ys;
    in[3] = ha;
    in[4] = va;
    C_(h, 5, 23, p, 2, in, n + 5);
}

void vsf_udpat(int h, const short *pattern, int planes)
{
    C_(h, 112, 0, NULL, 0, pattern, 16 * planes);
}

void vsl_udsty(int h, int pattern)
{
    one(h, 113, pattern);
}

void vsl_ends(int h, int first, int last)
{
    short in[2];
    in[0] = first;
    in[1] = last;
    C_(h, 108, 0, NULL, 0, in, 2);
}

void vsm_type(int h, int type)
{
    one(h, 18, type);
}

void vsm_color(int h, int c)
{
    one(h, 20, c);
}

void vsm_height(int h, int px)
{
    short p[2];
    p[0] = 0;
    p[1] = px;
    C_(h, 19, 0, p, 1, NULL, 0);
}

void vst_rotation(int h, int angle)
{
    one(h, 13, angle);
}

static void cells(const short *p, short *cw, short *ch, short *bw, short *bh)
{
    *cw = p[0];
    *ch = p[1];
    *bw = p[2];
    *bh = p[3];
}

void port_vst_height(int h, int px, short *cw, short *ch, short *bw, short *bh)
{
    vst_height(h, px, cw, ch, bw, bh);
}

short vst_point(int h, int pt, short *cw, short *ch, short *bw, short *bh)
{
    short in = pt, out[2], p[4];
    vdi_call(h, 107, 0, NULL, 0, &in, 1, p, 2, out, 1);
    cells(p, cw, ch, bw, bh);
    return out[0];
}

short vst_arbpt(int h, int pt, short *cw, short *ch, short *bw, short *bh)
{
    short in = pt, out[2], p[4];
    vdi_call(h, 246, 0, NULL, 0, &in, 1, p, 2, out, 1);
    cells(p, cw, ch, bw, bh);
    return out[0];
}

void port_vst_alignment(int h, int across, int down, short *a, short *d)
{
    short in[2], out[2];
    in[0] = across;
    in[1] = down;
    vdi_call(h, 39, 0, NULL, 0, in, 2, NULL, 0, out, 2);
    *a = out[0];
    *d = out[1];
}

short port_vst_load_fonts(int h, int which)
{
    return one_of(h, 119, which);
}

void port_vst_unload_fonts(int h, int which)
{
    one(h, 120, which);
}

void vst_scratch(int h, int mode)
{
    one(h, 244, mode);
}

void vst_kern(int h, int track, int pair, short *a, short *b)
{
    short in[2], out[2];
    in[0] = track;
    in[1] = pair;
    vdi_call(h, 237, 0, NULL, 0, in, 2, NULL, 0, out, 2);
    *a = out[0];
    *b = out[1];
}

void port_vst_error(int h, int mode, short *where)
{
    short in[3];
    in[0] = mode;
#ifdef __LP64__                                 /* the system writes there: it gets a place of its own */
    {
        static short *there;
        there = there ? there : Mxalloc(2, 0x23);
        in[1] = (long)SYSTEM_ADDRESS(there) >> 16;
        in[2] = (long)SYSTEM_ADDRESS(there);
        *where = 0;
    }
#else
    in[1] = (long)where >> 16;
    in[2] = (long)where;
#endif
    C_(h, 245, 0, NULL, 0, in, 3);
}

void vst_charmap(int h, int mode)
{
    one(h, 236, mode);
}

void vqt_extent(int h, const char *s, short *corners)
{
    short in[132];
    int n = letters(s, in, 132);
    memset(corners, 0, 16);
    vdi_call(h, 116, 0, NULL, 0, in, n, corners, 4, NULL, 0);
}

void vqt_advance(int h, int c, short *x, short *y, short *xr, short *yr)
{
    short in = c, p[4];
    vdi_call(h, 247, 0, NULL, 0, &in, 1, p, 2, NULL, 0);
    cells(p, x, y, xr, yr);
}

void vqt_advance32(int h, int c, long *x, long *y)
{
    short in = c, p[8];
    memset(p, 0, sizeof p);
    vdi_call(h, 247, 0, NULL, 0, &in, 1, p, 4, NULL, 0);
#ifdef __LP64__                                 /* the words have been turned round, and the high one is first */
    *x = (long)p[4] * 65536 + (unsigned short)p[5];
    *y = (long)p[6] * 65536 + (unsigned short)p[7];
    return;
#endif
    memcpy(x, p + 4, 4);                        /* in the machine's own order */
    memcpy(y, p + 6, 4);
}

short port_vqt_width(int h, int c, short *cell, short *left, short *right)
{
    short in = c, out[2], p[6];
    vdi_call(h, 117, 0, NULL, 0, &in, 1, p, 3, out, 1);
    *cell = p[0];
    *left = p[2];
    *right = p[4];
    return out[0];
}

short vqt_name(int h, int number, char *name)
{
    unsigned short kind, flags;
    return vqt_ext_name(h, number, name, &kind, &flags);
}

/* kind and flags: with an FSM or Speedo GDOS */
short vqt_ext_name(int h, int number, char *name, unsigned short *kind, unsigned short *flags)
{
    short in = number, out[36];
    int i;
    memset(out, 0, sizeof out);
    vdi_call(h, 130, 0, NULL, 0, &in, 1, NULL, 0, out, 35);
    for (i = 0; i < 32; i++)
    {
        name[i] = out[i + 1];
    }
    name[32] = 0;
    *flags = out[33];
    *kind = out[34];
    return out[0];
}

void vqt_fontinfo(int h, short *first, short *last, short *d, short *width, short *effects)
{
    short out[2], p[10];
    memset(p, 0, sizeof p);
    vdi_call(h, 131, 0, NULL, 0, NULL, 0, p, 5, out, 2);
    *first = out[0];
    *last = out[1];
    *width = p[0];
    d[0] = p[1];
    d[1] = p[3];
    d[2] = p[5];
    d[3] = p[7];
    d[4] = p[9];
    effects[0] = p[2];
    effects[1] = p[4];
    effects[2] = p[6];
}

void vqt_attributes(int h, short *out)
{
    vdi_call(h, 38, 0, NULL, 0, NULL, 0, out + 6, 2, out, 6);
}

short port_vq_color(int h, int i, int real, short *rgb)
{
    return vq_color(h, i, real, rgb) ? i : -1;
}

void vq_mouse(int h, short *b, short *x, short *y)
{
    short out[1], p[2];
    vdi_call(h, 124, 0, NULL, 0, NULL, 0, p, 1, out, 1);
    *b = out[0];
    *x = p[0];
    *y = p[1];
}

void port_vr_trnfm(int h, MFDB *a, MFDB *b)
{
    vr_trnfm(h, a, b);
}

#ifndef __LP64__                                /* native programs: SpriNTtoMac has them */
/* ---- GEMDOS and the BIOS ---- */
long gemdos_call(int number, const char *kinds, ...)
{
    short w[16];
    int n = 1;
    long v;
    va_list ap;
    w[0] = number;
    va_start(ap, kinds);
    for (; *kinds && n < 14; kinds++)
    {
        if (*kinds == 'l')
        {
            v = va_arg(ap, long);
#ifdef __LITTLE_ENDIAN__                        /* the low half first */
            w[n++] = v;
            w[n++] = v >> 16;
#else
            w[n++] = v >> 16;
            w[n++] = v;
#endif
        }
        else
        {
            w[n++] = va_arg(ap, int);
        }
    }
    va_end(ap);
    return _port_trap(1, w, n);
}

long bios_drives(void)
{
    short w = 10;
    return _port_trap(13, &w, 1);
}

long xbios_call(int number)
{
    short w = number;
    return _port_trap(14, &w, 1);
}

static long wanted, *found;

static long jar(void)
{
    long *p = COOKIE_JAR;
    for (found = NULL; p && p[0]; p += 2)
    {
        if (p[0] == wanted)
        {
            found = p + 1;
            wanted = p[1];
            break;
        }
    }
    return 0;
}

long Getcookie(long id, long *value)
{
    wanted = id;
    Supexec(jar);
    if (!found)
    {
        return C_NOTFOUND;
    }
    if (value)
    {
        *value = wanted;
    }
    return C_FOUND;
}
#endif
