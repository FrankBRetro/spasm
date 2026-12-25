/* see meta.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <meta.h>
#include <easy.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>

extern void (*_vdi_tap)(short *control, short *intin, short *ptsin);      /* gem.c */
#define TAPPED 0x7ff0                           /* a handle that is none */

/* ---- writing ---- */

static short *buf;                              /* what goes to the file next */
static int   used, bad, screen, colours;
static long  out;
#define ROOM 2000

static void flush(void)
{
    if (used && Fwrite(out, used * 2L, buf) != used * 2L)
    {
        bad = 1;
    }
    used = 0;
}

static void words(const short *p, int n)
{
    if (used + n > ROOM)
    {
        flush();
    }
    memcpy(buf + used, p, n * 2);
    used += n;
}

/* sees every VDI call that is meant for the file. 1: the screen's VDI has to answer too */
static void tap(short *control, short *intin, short *ptsin)
{
    short h[4];
    int op = control[0], ask = op == 116 || op == 117 || op == 131 || op == 38 || op == 26 || op == 35 || op == 37 || op == 130;
    if (!ask && op != 129)                      /* questions, and the clipping, are not part of the drawing */
    {
        h[0] = op;
        h[1] = control[1];
        h[2] = control[3];
        h[3] = control[5];
        words(h, 4);
        words(ptsin, control[1] * 2);
        words(intin, control[3]);
    }
    control[6] = ask || op == 12 || op == 107 || op == 21 || op == 106 ? screen : 0;
}

static int page_w, page_h;
void meta_size(int w, int h)
{
    page_w = w;
    page_h = h;
}

int meta_begin(const char *path, int w, int h)
{
    static short head[24];
    GRECT all;
    if (buf || (buf = malloc(ROOM * 2)) == NULL)
    {
        return 0;
    }
    out = Fcreate(path, 0);
    if (out < 0)
    {
        free(buf);
        buf = NULL;
        return 0;
    }
    memset(head, 0, sizeof head);
    head[0] = -1;
    head[1] = 24;
    head[2] = 101;
    head[3] = 2;                                /* 0, 0 is at the top left */
    head[6] = head[10] = head[12] = w - 1;
    head[7] = head[9] = head[11] = h - 1;
    head[10] = head[6];
    head[4] = head[5] = 0;                      /* extent: left, top, right, bottom */
    head[8] = page_w ? page_w : w * 254L / 90;  /* the page, in tenths of a millimetre */
    head[9] = page_h ? page_h : h * 254L / 90;
    page_w = page_h = 0;
    head[10] = 0;                               /* the corners: lower left, upper right */
    head[11] = h - 1;
    head[12] = w - 1;
    head[13] = 0;
    used = bad = 0;
    words(head, 24);
    _vdi_tap = tap;
    screen = app_vdi;
    app_vdi = TAPPED;
    colours = app_colours;
    app_colours = colours < 16 ? 16 : colours;  /* a file has them all */
    vst_alignment(app_vdi, 0, 5);
    all.x = all.y = 0;
    all.w = w;
    all.h = h;
    _draw_begin(0, 0, &all);
    return 1;
}

int meta_end(void)
{
    static const short end = -1;
    if (!buf)
    {
        return 0;
    }
    _draw_end();
    app_vdi = screen;
    app_colours = colours;
    _vdi_tap = NULL;
    words(&end, 1);
    flush();
    Fclose(out);
    free(buf);
    buf = NULL;
    return !bad;
}

/* ---- reading ---- */

int meta_next(META *m, long *at, METAITEM *i)
{
    const short *p = m->data;
    long k = *at ? *at : p[1], n = m->size / 2;
    if (k + 4 > n || p[k] == -1)
    {
        return 0;
    }
    i->op = p[k];
    i->npoint = p[k + 1];
    i->nint = p[k + 2];
    i->sub = p[k + 3];
    i->point = p + k + 4;
    i->num = i->point + i->npoint * 2;
    k += 4 + i->npoint * 2 + i->nint;
    if (i->npoint < 0 || i->nint < 0 || k > n)
    {
        return 0;
    }
    *at = k;
    return 1;
}

static META *take(char *b, long size)
{
    META *m = calloc(1, sizeof *m);
    METAITEM i;
    const short *p = (short *)b;
    long at = 0;
    int k;
    if (!m || size < 40 || p[0] != -1 || p[1] < 14 || p[1] * 2L > size)
    {
        free(m);
        free(b);
        return NULL;
    }
    m->data = (short *)b;
    m->size = size;
    if (p[10] || p[11] || p[12] || p[13])
    {
        m->x0 = p[10];
        m->y0 = p[13];
        m->x1 = p[12];
        m->y1 = p[11];
    }
    else                                        /* it does not say: look */
    {
        m->x0 = m->y0 = 32767;
        m->x1 = m->y1 = -32767;
        while (meta_next(m, &at, &i))
        {
            for (k = 0; k < i.npoint && (i.op == 6 || i.op == 9 || i.op == 114 || i.op == 8); k++)
            {
                int x = i.point[2 * k], y = i.point[2 * k + 1];
                m->x0 = x < m->x0 ? x : m->x0;
                m->x1 = x > m->x1 ? x : m->x1;
                m->y0 = y < m->y0 ? y : m->y0;
                m->y1 = y > m->y1 ? y : m->y1;
            }
        }
    }
    if (m->x0 == m->x1 || m->y0 == m->y1)
    {
        meta_free(m);
        return NULL;
    }
    m->w = p[8] > 0 ? p[8] * 90L / 254 : abs(m->x1 - m->x0) + 1;
    m->h = p[9] > 0 ? p[9] * 90L / 254 : abs(m->y1 - m->y0) + 1;
    return m;
}

META *meta_make(const void *file, long size)
{
    char *b = malloc(size);
    if (!b)
    {
        return NULL;
    }
    memcpy(b, file, size);
    return take(b, size);
}

META *meta_load(const char *path)
{
    long size;
    char *b = file_read(path, &size);
    return b ? take(b, size) : NULL;
}

void meta_free(META *m)
{
    if (m)
    {
        free(m->data);
        free(m);
    }
}

/* only what draws and how, nothing that would change the screen for others */
static int harmless(int op)
{
    static const unsigned char ok[] = { 6, 7, 8, 9, 11, 12, 13, 15, 16, 17, 18, 19, 20, 22, 23, 24, 25, 32, 39, 104, 106, 107, 108, 113, 114, 0 };
    return op > 0 && op < 256 && strchr((const char *)ok, op) != NULL;
}

void meta_draw(META *m, int x, int y, int w, int h)
{
    static short p[260];
    METAITEM i;
    int ox, oy, k, dx, dy;
    long at = 0;
    if (!m || !_draw_active() || w < 1 || h < 1)
    {
        return;
    }
    draw_origin(&ox, &oy);
    x += ox;
    y += oy;
    dx = m->x1 - m->x0;
    dy = m->y1 - m->y0;
    vswr_mode(app_vdi, 1);
    _form_font(1);
    while (meta_next(m, &at, &i))
    {
        if (!harmless(i.op) || i.npoint > 128 || i.nint > 128)
        {
            continue;
        }
        for (k = 0; k < i.npoint; k++)
        {
            p[2 * k] = x + (long)(i.point[2 * k] - m->x0) * (w - 1) / dx;
            p[2 * k + 1] = y + (long)(i.point[2 * k + 1] - m->y0) * (h - 1) / dy;
        }
        if (i.op == 16 || i.op == 11 && i.npoint >= 2)          /* widths and radii, not places */
        {
            k = i.op == 16 ? 0 : 2;
            p[k] = labs((long)i.point[k] * (w - 1) / dx);
            p[k + 1] = labs((long)i.point[k + 1] * (h - 1) / dy);
            if (i.op == 16)
            {
                p[0] = p[0] | 1;
            }
            if (i.op == 11 && (i.sub >= 2 && i.sub <= 4))       /* a circle has its radius elsewhere */
            {
                k = i.sub == 4 ? 4 : 6;
                p[k] = labs((long)i.point[k] * (w - 1) / dx);
                p[k + 1] = 0;
            }
            else if (i.op == 11 && (i.sub == 1 || i.sub >= 8))  /* boxes have two corners */
            {
                p[2] = x + (long)(i.point[2] - m->x0) * (w - 1) / dx;
                p[3] = y + (long)(i.point[3] - m->y0) * (h - 1) / dy;
            }
        }
        if (i.op == 12)
        {
            p[0] = 0;
            p[1] = labs((long)i.point[1] * (h - 1) / dy);
            p[1] = p[1] < 4 ? 4 : p[1];
        }
        _vdi_play(app_vdi, i.op, i.sub, i.npoint, p, i.nint, i.num);
    }
    vst_alignment(app_vdi, 0, 5);
    vsl_type(app_vdi, 1);
    vsl_width(app_vdi, 1);
    vst_effects(app_vdi, 0);
    vswr_mode(app_vdi, 1);
    _form_font(0);
}
