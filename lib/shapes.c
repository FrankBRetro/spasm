/* see shapes.h, and SpriNTtoMac's SHAPES-FOR-SPIDE.txt. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <gem.h>
#include <shapes.h>
#include <stdarg.h>
#include <addr.h>
#ifdef __SPRINT64__
#include <string.h>
#include <tos.h>
#endif

int gemtrap(void *pb, int which);

enum
{
    END, PEN, RGB, ALPHA, LINEAR, RADIAL, FILL, STROKE, RULE, MOVE, BOX, ROUND, CORNERS, ELLIPSE, PATH, SVG, SHADOW
};

/* an escape of the VDI, "SH". A system that does not know it leaves the answer alone */
static int call(int vdi, int n, short *list, short *origin)
{
    static short control[12], out[12];
    static void *pb[5];
    control[0] = 5;
    control[1] = 1;
    control[2] = 0;
    control[3] = n;
    control[4] = 0;
    control[5] = 0x5348;
    control[6] = vdi;
    out[0] = 0;
    pb[0] = control;
    pb[1] = list;
    pb[2] = origin;
    pb[3] = out;
    pb[4] = out + 2;
    gemtrap(pb, 115);
    return control[4] == 1 && out[0] == 1;
}

int shp_there(int vdi)
{
    static short none[2];
    return call(vdi, 0, none, none);
}

void shp_begin(SHAPES *s, int x, int y)
{
    s->x = x;
    s->y = y;
    s->n = s->full = 0;
}

int shp_draw(int vdi, SHAPES *s)
{
    return !s->full && s->n && call(vdi, s->n, s->w, &s->x);
}

/* n words */
static void put(SHAPES *s, int n, ...)
{
    va_list a;
    if (s->n + n >= SHP_MOST)
    {
        s->full = 1;
        return;
    }
    va_start(a, n);
    while (n--)
    {
        s->w[s->n++] = va_arg(a, int);
    }
    va_end(a);
}

void shp_pen(SHAPES *s, int pen)
{
    put(s, 2, PEN, pen);
}

void shp_rgb(SHAPES *s, long rgb)
{
    put(s, 3, RGB, (int)(rgb >> 16), (int)(rgb & 0xffff));
}

void shp_alpha(SHAPES *s, int part)
{
    put(s, 2, ALPHA, part);
}

void shp_linear(SHAPES *s, int x1, int y1, int x2, int y2)
{
    put(s, 6, LINEAR, x1, y1, x2, y2, 0);
    s->part = s->n - 1;
}

void shp_radial(SHAPES *s, int cx, int cy, int r)
{
    put(s, 5, RADIAL, cx, cy, r, 0);
    s->part = s->n - 1;
}

void shp_stop(SHAPES *s, int at, int alpha, long rgb)
{
    put(s, 4, at, alpha, (int)(rgb >> 16 & 0xffff), (int)(rgb & 0xffff));
    s->w[s->part]++;
}

void shp_fill(SHAPES *s)
{
    put(s, 1, FILL);
}

void shp_stroke(SHAPES *s, int width, int corners)
{
    put(s, 3, STROKE, width, corners);
}

void shp_rule(SHAPES *s, int evenodd)
{
    put(s, 2, RULE, evenodd);
}

void shp_box(SHAPES *s, int x, int y, int w, int h)
{
    put(s, 5, BOX, x, y, w, h);
}

void shp_round(SHAPES *s, int x, int y, int w, int h, int r)
{
    put(s, 6, ROUND, x, y, w, h, r);
}

void shp_corners(SHAPES *s, int x, int y, int w, int h, int r1, int r2, int r3, int r4)
{
    put(s, 9, CORNERS, x, y, w, h, r1, r2, r3, r4);
}

void shp_ellipse(SHAPES *s, int x, int y, int w, int h)
{
    put(s, 5, ELLIPSE, x, y, w, h);
}

void shp_shadow(SHAPES *s, int x, int y, int w, int h, int r, int blur)
{
    put(s, 7, SHADOW, x, y, w, h, r, blur);
}

void shp_svg(SHAPES *s, int x, int y, int w, int h, const char *text, long len)
{
    uint32_t a;
#ifdef __SPRINT64__
    static char *copy[4];                       /* it has to be in the machine's memory until it has been drawn */
    static int turn;
    char *b = Malloc(len + 1);
    if (!b)
    {
        s->full = 1;
        return;
    }
    memcpy(b, text, len);
    turn = (turn + 1) & 3;
    if (copy[turn])
    {
        Mfree(copy[turn]);
    }
    copy[turn] = b;
    text = b;
#endif
    a = ADDR_OF(text);
    put(s, 9, SVG, x, y, w, h, (int)(a >> 16 & 0xffff), (int)(a & 0xffff), (int)(len >> 16), (int)(len & 0xffff));
}

void shp_path(SHAPES *s)
{
    put(s, 2, PATH, 0);
    s->part = s->n - 1;
}

void shp_to(SHAPES *s, int x, int y)
{
    put(s, 3, 1, x, y);
}

void shp_line(SHAPES *s, int x, int y)
{
    put(s, 3, 2, x, y);
}

void shp_curve(SHAPES *s, int x1, int y1, int x2, int y2, int x, int y)
{
    put(s, 7, 4, x1, y1, x2, y2, x, y);
}

void shp_close(SHAPES *s)
{
    put(s, 1, 0);
}

void shp_done(SHAPES *s)
{
    s->w[s->part] = s->n - s->part - 1;
}
