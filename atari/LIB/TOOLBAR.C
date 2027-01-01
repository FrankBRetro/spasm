/* see toolbar.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <toolbar.h>
#include <image.h>
#include <stdlib.h>
#include <string.h>
#define V app_vdi
#define MAXB 40
#define ARROW (2 * app_cw)
#define SMALL_W 6                       /* the VDI's smallest letters, for captions */
#define SMALL_H 8

typedef struct
{
    const char *s, *caption, *menu, *hint;
    short n, ncap, nhint, x, y, w, h, kind, down, grey, mark, ink, paper, aside;       /* kind: 0 plain, 1 !, 2 ?, 3 menu, 4 gap. paper: -1 as usual */
    IMAGE *own, *half;
    const void *half_of;
} BUTTON;
typedef struct
{
    BUTTON b[MAXB];
    int n, choice, w, h;
    int at;                             /* the button that the keyboard is on */
    int from, more;                     /* if there is no room for all: those from here on are shown, and two arrows */
    char *text;
    const PICTURE_ **icons;
} BAR;
#define B(c) ((BAR *)(c)->data)
#define SMALL(c) ((c)->flags & CF_SMALL)

/* ---- the text ---- */

static void drop(BAR *b)
{
    int i;
    for (i = 0; i < b->n; i++)
    {
        image_free(b->b[i].own);
        image_free(b->b[i].half);
    }
    memset(b->b, 0, sizeof b->b);
    b->n = 0;
}

static void parse(CONTROL *c, char *s)
{
    BAR *b = B(c);
    drop(b);
    b->from = 0;
    b->w = -1;
    b->choice = -1;
    b->text = s;
    while (*s && b->n < MAXB)
    {
        BUTTON *k = &b->b[b->n++];
        int n = strcspn(s, "\n"), m;
        k->s = s;
        k->ink = 1;
        k->paper = -1;
        for (m = 0; m < n && (s[m] != ':' || (*s == '=' && m == 2)); m++)       /* =C:\SAVE.IMG */
        {
        }
        if (m < n && m)
        {
            k->kind = 3;
            k->menu = s + m + 1;
        }
        k->n = m;
        if (!k->menu && m > 1 && (s[m-1] == '!' || s[m-1] == '?'))
        {
            k->kind = s[m-1] == '!' ? 1 : 2;
            k->n--;
        }
        if (*s == '=')                          /* =PICTURE.IMG Caption */
        {
            for (m = 1; m < k->n && s[m] != ' '; m++)
            {
            }
            if (m < k->n)
            {
                k->caption = s + m + 1;
                k->ncap = k->n - m - 1;
                k->n = m;
                if (*k->caption == '~')         /* only shown when the mouse rests on it */
                {
                    k->hint = k->caption + 1;
                    k->nhint = k->ncap - 1;
                    k->caption = NULL;
                }
            }
        }
        if (n == 1 && *s == '-')
        {
            k->kind = 4;
            k->n = 0;
        }
        s += n;
        if (*s)
        {
            s++;
        }
    }
}

/* a picture that is only half as high, for the small letters of ST medium and low */
static int flat(CONTROL *c, const IMAGE *im)
{
    GRECT r;
    int i, wide = 0;
    if (app_ch > 8 || im->h > 20)
    {
        return 0;
    }
    wind_rect(0, WF_CURRXYWH, &r);
    if (r.w >= 500)
    {
        return 1;
    }
    ctl_rect(c, &r);                            /* ST low: only if there is no room for the whole picture */
    for (i = 0; i < B(c)->n; i++)
    {
        wide += *B(c)->b[i].s == '-' ? 8 : im->w + 9;
    }
    return r.h < im->h + 3 || (r.h < 2 * (im->h + 3) && wide > r.w);
}

static int line_used(const IMAGE *im, int y)
{
    int x, k;
    for (k = 0; k < im->n; k++)
    {
        for (x = 0; x < im->words; x++)
        {
            if (im->bits[k][y * im->words + x])
            {
                return 1;
            }
        }
    }
    return 0;
}

/* in how many words two lines differ */
static int unlike(const IMAGE *im, int y, int z)
{
    int x, k, n = 0;
    for (k = 0; k < im->n; k++)
    {
        for (x = 0; x < im->words; x++)
        {
            n += im->bits[k][y * im->words + x] != im->bits[k][z * im->words + x];
        }
    }
    return n;
}

/* ST medium has room for 8 lines. So what is empty at the top and bottom is left out first, and of 17 or 18 lines those that are most like the next one */
static IMAGE *half_high(const IMAGE *im)
{
    enum { MOST = 16 };
    char line[20];
    IMAGE t, *half = NULL;
    int y, k, n = 0, first = 0, last = im->h - 1;
    while (first < last && !line_used(im, first))
    {
        first++;
    }
    while (last > first && !line_used(im, last))
    {
        last--;
    }
    for (y = first; y <= last && n < 20; y++)
    {
        line[n++] = (char)y;
    }
    while (n > MOST)
    {
        int best = 1, least = 30000;
        for (y = 1; y < n - 1; y++)             /* the first and the last one stay */
        {
            k = unlike(im, line[y], line[y+1]);
            if (k < least)
            {
                least = k;
                best = y;
            }
        }
        n--;
        memmove(line + best, line + best + 1, n - best);
    }
    t = *im;
    t.h = (n + 1) / 2 * 2;
    t.mask = t.dark = NULL;
    memset(t.bits, 0, sizeof t.bits);
    for (k = 0; k < im->n; k++)
    {
        t.bits[k] = calloc(t.h, im->words * 2L);
        for (y = 0; t.bits[k] && y < n; y++)
        {
            memcpy(t.bits[k] + y * im->words, im->bits[k] + line[y] * im->words, im->words * 2);
        }
        if (!t.bits[k])
        {
            break;
        }
    }
    if (k == im->n)
    {
        half = image_flat(&t);
    }
    for (k = 0; k < im->n; k++)
    {
        free(t.bits[k]);
    }
    return half;
}

/* how far a picture has to be moved to be in the middle, if it is not in the middle of its own room */
static int aside(const IMAGE *im)
{
    int y, x, k, left = im->w, right = 0;
    for (x = 0; x < im->words; x++)
    {
        unsigned short all = 0;
        int at = x * 16;
        for (k = 0; k < im->n; k++)
        {
            const unsigned short *p = (const unsigned short *)im->bits[k] + x;
            for (y = 0; y < im->h; y++, p += im->words)
            {
                all |= *p;
            }
        }
#ifdef __LITTLE_ENDIAN__
        all = all << 8 | all >> 8;
#endif
        for (; all; all <<= 1, at++)
        {
            if (all & 0x8000)
            {
                left = at < left ? at : left;
                right = at > right ? at : right;
            }
        }
    }
    return left > right ? 0 : (im->w - 1 - right - left) / 2;
}

static IMAGE *look(CONTROL *c, int i)
{
    const PICTURE_ *const *t = c->picture;
    BUTTON *k = &B(c)->b[i];
    IMAGE *im = k->own ? k->own : B(c)->icons ? _picture(B(c)->icons[i]) : t && B(c)->text == c->text ? _picture(t[i]) : NULL;
    if (!im || (!flat(c, im) && (!SMALL(c) || im->h < 24)))
    {
        return im;
    }
    if (k->half_of != im)
    {
        image_free(k->half);
        k->half = flat(c, im) ? half_high(im) : image_half(im);
        k->aside = k->half && flat(c, im) ? aside(k->half) : 0;
        k->half_of = im;
    }
    return k->half ? k->half : im;
}

/* ---- where they are ---- */

/* captions make all buttons equally wide, and can be cut a little if that saves the arrows */
static int captions(CONTROL *c, int *widest)
{
    BAR *b = B(c);
    int i, n = 0;
    *widest = 0;
    for (i = 0; i < b->n; i++)
    {
        IMAGE *im = look(c, i);
        int w = im ? im->w + 8 : 0;
        if (b->b[i].caption && !SMALL(c))
        {
            n++;
            w = w > b->b[i].ncap * SMALL_W + 4 ? w : b->b[i].ncap * SMALL_W + 4;
        }
        *widest = w > *widest ? w : *widest;
    }
    return n;
}

static int width_of(CONTROL *c, int i, int equal)
{
    BUTTON *k = &B(c)->b[i];
    IMAGE *im = look(c, i);
    if (k->kind == 4)
    {
        return app_cw;
    }
    if (equal)
    {
        return equal;
    }
    return (im ? im->w : app_text_width(k->s, k->n)) + 8 + (k->kind == 3 ? 2 * app_cw : 0);
}

int toolbar_width(CONTROL *c, int room)
{
    BAR *b = B(c);
    int i, w = 4, equal;
    if (!b)
    {
        return 0;
    }
    if (!captions(c, &equal))
    {
        equal = 0;
    }
    if (equal && b->n && (equal + 2) * b->n + 4 > room)
    {
        i = (room - 4) / b->n - 2;
        equal = i > equal * 3 / 4 ? i : equal;
    }
    for (i = 0; i < b->n; i++)
    {
        w += width_of(c, i, equal) + 2;
    }
    return w > room ? room : w;
}

static void in_columns(CONTROL *c, const GRECT *r)
{
    BAR *b = B(c);
    int i, w = r->w / c->max, h = app_ch + app_ch / 8;
    for (i = 0; i < b->n; i++)
    {
        BUTTON *k = &b->b[i];
        k->x = i % c->max * w;
        k->y = i / c->max * h;
        k->w = k->y + h <= r->h + 1 ? w : 0;
        k->h = h;
    }
    b->more = b->from = 0;
}

/* from left to right, and in rows if there is room for more than one */
static void place(CONTROL *c, const GRECT *r)
{
    BAR *b = B(c);
    int i, x = 2, y = 2, gap = app_ch > 8 || app_3d || _theme_part ? 2 : -1, border = app_ch > 8 ? 6 : 3, high = app_ch + border, rows, equal, named;
    if (b->w == r->w && b->h == r->h)
    {
        return;
    }
    b->w = r->w;
    b->h = r->h;
    if (c->max > 0)
    {
        in_columns(c, r);
        return;
    }
    named = captions(c, &equal);
    equal = !named ? 0 : equal;
    for (i = 0; i < b->n; i++)
    {
        IMAGE *im = look(c, i);
        if (im && im->h + border > high)
        {
            high = im->h + border;
        }
    }
    high += named ? SMALL_H + 6 : 0;
    rows = r->h - 4 >= 2 * high;
    if (!rows)
    {
        high = r->h - 4;
        if (app_ch <= 8)                        /* ST medium: no line is wasted */
        {
            y = app_3d ? 1 : 0;                 /* ST low: a line is left free above and below; the picture covers the button's light and dark lines there */
            high = r->h - 2 * y;
        }
        if (equal && b->n && (equal + 2) * b->n + 2 > r->w)
        {
            i = (r->w - 2) / b->n - 2;
            equal = i > equal * 3 / 4 ? i : equal;
        }
    }
    for (i = 0; i < b->n; i++)
    {
        BUTTON *k = &b->b[i];
        int w = width_of(c, i, equal);
        if (rows && k->kind == 4)
        {
            if (x > 2)
            {
                x = 2;
                y += high + 2;
            }
            y += 4;
            k->x = k->y = k->w = k->h = 0;
            continue;
        }
        if (rows && x > 2 && x + w > r->w - 2)
        {
            x = 2;
            y += high + 2;
        }
        k->x = x;
        k->y = y;
        k->w = w;
        k->h = high;
        x += w + gap;                           /* ST medium: one line between two buttons is enough */
    }
    b->more = !rows && x > r->w;
    if (!b->more)
    {
        b->from = 0;
    }
    else
    {
        int room = r->w - 2 * ARROW - 4, off;
        while (b->from > 0 && b->b[b->n-1].x + b->b[b->n-1].w - b->b[b->from-1].x <= room)
        {
            b->from--;
        }
        off = b->b[b->from].x - 2;
        for (i = 0; i < b->n; i++)
        {
            BUTTON *k = &b->b[i];
            k->x -= off;
            if (i < b->from || k->x + k->w > room)
            {
                k->w = 0;
            }
        }
    }
}

static int last_seen(BAR *b)
{
    return !b->n || b->b[b->n-1].w != 0;
}

/* ---- drawing ---- */

static void box(int x, int y, int w, int h, int color)
{
    GRECT r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    vswr_mode(V, 1);
    vsf_perimeter(V, 0);
    vsf_color(V, color);
    vsf_interior(V, 1);
    vr_recfl(V, &r);
}

static void edge(int x, int y, int w, int h, int light, int dark)
{
    short p[6];
    vsl_color(V, light);
    p[0] = x;
    p[1] = y + h - 1;
    p[2] = x;
    p[3] = y;
    p[4] = x + w - 1;
    p[5] = y;
    v_pline(V, 3, p);
    vsl_color(V, dark);
    p[0] = x + w - 1;
    p[1] = y;
    p[2] = x + w - 1;
    p[3] = y + h - 1;
    p[4] = x;
    p[5] = y + h - 1;
    v_pline(V, 3, p);
}

/* with few colours a dark one is black with white letters, and the others the other way round */
static void paint(CONTROL *c, const BUTTON *k, int *ink, int *paper)
{
    static const char dark[16] = { 0, 1, 1, 0, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 1 };
    (void)c;
    *ink = k->ink;
    *paper = k->paper;
    if (app_colours < 16)
    {
        *paper = dark[k->paper & 15];
        *ink = !*paper;
    }
}

static void border(CONTROL *c, const BUTTON *k, int x, int y, int *in)
{
    int on = k->down;
    if (c->max)                                 /* in columns: flat ones, close together */
    {
        edge(x, y, k->w, k->h, on ? 1 : 0, on ? 0 : app_colours < 16 ? 1 : app_dark);
        *in = on;
        return;
    }
    edge(x, y, k->w, k->h, 1, 1);
    if (app_3d)
    {
        edge(x + 1, y + 1, k->w - 2, k->h - 2, on ? app_dark : app_light, on ? app_light : app_dark);
    }
}

static void button(CONTROL *c, int i, const GRECT *r)
{
    BUTTON *k = &B(c)->b[i];
    IMAGE *im = look(c, i);
    int x = r->x + k->x, y = r->y + k->y, on = k->down, in = on && app_3d, back = on ? app_3d ? 0 : 1 : app_face, ink = on && !app_3d ? 0 : app_ink, tx, room = k->h - 4;
    if (!k->w)
    {
        return;
    }
    if (k->kind == 4)
    {
        if (!c->max && (app_ch > 8 || app_3d || _theme_part))          /* ST medium: the lines of the buttons beside it are enough */
        {
            edge(x + k->w / 2, y + 1, 1, k->h - 2, 1, 1);
        }
        return;
    }
    if (k->paper >= 0)
    {
        paint(c, k, &ink, &back);
    }
    if (k->paper < 0 && PART(PT_TOOL, x, y, k->w, k->h, (on ? PS_ON : 0) | (k->grey || c->flags & CF_DISABLED ? PS_OFF : 0) | (c->max ? PS_FLAT : 0)))
    {
        in = on;
        ink = app_ink;
    }
    else
    {
        box(x, y, k->w, k->h, back);
        border(c, k, x, y, &in);
    }
    if (k->caption && !SMALL(c))
    {
        int n = k->ncap;
        n = n > (k->w - 4) / SMALL_W ? (k->w - 4) / SMALL_W : n;
        room -= SMALL_H + 5;
        _form_font(0);
        vst_font(V, 1);
        vst_height(V, 4, NULL, NULL, NULL, NULL);
        vswr_mode(V, 2);
        vst_color(V, ink);
        vst_effects(V, k->grey || c->flags & CF_DISABLED ? 2 : 0);
        v_gtextn(V, x + (k->w - n * SMALL_W) / 2 + in, y + 2 + room + in, k->caption, n);
        vst_effects(V, 0);
        vst_height(V, app_th == 8 ? 6 : app_th * 13 / 16, NULL, NULL, NULL, NULL);
        _form_font(1);
    }
    else if (k->mark && im && k->h - 8 > im->h)
    {
        room -= 5;
    }
    tx = c->max || k->caption ? x + (k->w - (im ? im->w : vqt_width(V, k->s, k->n))) / 2 + in : x + 4 + in;
    if (im)
    {
        int iy = y + 2 + (room - im->h) / 2 + in;
        if (on && !app_3d)
        {
            box(x + 1, y + 1, k->w - 2, k->h - 2, 0);
        }
        _image_outline(im);
        _image_icon(im, tx + (im == k->half ? k->aside : 0), iy, k->grey || c->flags & CF_DISABLED ? 2 : on && !app_3d);
        tx += im->w;
    }
    else if (*k->s != '=')
    {
        int n = k->n;
        while (c->max && n > 1 && vqt_width(V, k->s, n) > k->w - 4)
        {
            n--;
        }
        vswr_mode(V, 2);
        vst_color(V, ink);
        vst_effects(V, k->grey || c->flags & CF_DISABLED ? 2 : 0);
        v_gtextn(V, tx < x + 2 ? x + 2 : tx, y + (k->h - app_ch) / 2 + in, k->s, n);
        tx += vqt_width(V, k->s, n);
        vst_effects(V, 0);
        vst_color(V, 1);
    }
    if (k->mark)                                /* a dot at the bottom */
    {
        int dx = x + k->w / 2, dy = y + k->h - 6;
        box(dx - 1, dy - 1, 3, 5, app_colours >= 16 ? k->mark : 1);
        box(dx - 2, dy, 5, 3, app_colours >= 16 ? k->mark : 1);
    }
    if (k->kind == 3)
    {
        int j, n = app_ch / 4 + 1, ax = tx + app_cw + app_cw / 2, ay = y + (k->h - n) / 2;
        short p[4];
        vsl_color(V, ink);
        for (j = 0; j < n; j++)
        {
            p[0] = ax - j;
            p[2] = ax + j;
            p[1] = p[3] = ay + n - 1 - j;
            v_pline(V, 2, p);
        }
    }
}

static void arrows(CONTROL *c, const GRECT *r)
{
    BAR *b = B(c);
    int k, j, n = app_ch / 4 + 2;
    short p[4];
    for (k = 0; k < 2; k++)
    {
        int x = r->x + r->w - (2 - k) * (ARROW + 1) - 1, y = r->y + 2, h = r->h - 4, off = k ? last_seen(b) : !b->from;
        if (!PART(PT_KNOB, x, y, ARROW, h, off ? PS_OFF : 0))
        {
            box(x, y, ARROW, h, app_face);
            edge(x, y, ARROW, h, 1, 1);
            if (app_3d)
            {
                edge(x + 1, y + 1, ARROW - 2, h - 2, app_light, app_dark);
            }
        }
        if (PART(PT_ARROW, x, y, ARROW, h, (k ? PS_RIGHT : PS_LEFT) | (off ? PS_OFF : 0)))
        {
            continue;
        }
        vsl_color(V, off && app_3d ? app_dark : app_ink);
        for (j = 0; j < n && !(off && !app_3d); j++)
        {
            p[0] = p[2] = x + (ARROW - n) / 2 + (k ? n - 1 - j : j);
            p[1] = y + h / 2 - j;
            p[3] = y + h / 2 + j;
            v_pline(V, 2, p);
        }
    }
}

/* ---- what programs call ---- */

int toolbar_at(CONTROL *c, int x, int y)
{
    BAR *b = B(c);
    GRECT r;
    int i;
    if (!b)
    {
        return -1;
    }
    ctl_rect(c, &r);
    place(c, &r);
    for (i = 0; i < b->n; i++)
    {
        BUTTON *k = &b->b[i];
        if (k->kind != 4 && x >= k->x && x < k->x + k->w && y >= k->y && y < k->y + k->h)
        {
            return i;
        }
    }
    return -1;
}

void toolbar_set(CONTROL *c, const char *lines, const PICTURE *const *icons)
{
    BAR *b = B(c);
    int i, from;
    if (!b)
    {
        return;
    }
    from = b->from;
    ctl_set_text(c, lines);
    b->from = from < b->n ? from : 0;           /* it stays where it was */
    if (icons && (b->icons = malloc(MAXB * sizeof *b->icons)) != NULL)
    {
        for (i = 0; i < MAXB; i++)
        {
            b->icons[i] = i < b->n ? (const PICTURE_ *)icons[i] : NULL;
        }
        b->w = -1;
    }
    ctl_redraw(c);
}

void toolbar_colour(CONTROL *c, int i, int ink, int paper)
{
    if (B(c) && i >= 0 && i < B(c)->n)
    {
        B(c)->b[i].ink = ink;
        B(c)->b[i].paper = paper;
        ctl_redraw(c);
    }
}

void toolbar_mark(CONTROL *c, int i, int color)
{
    if (B(c) && i >= 0 && i < B(c)->n && B(c)->b[i].mark != color)
    {
        B(c)->b[i].mark = color;
        ctl_redraw(c);
    }
}

void toolbar_small(CONTROL *c, int on)
{
    if (on)
    {
        c->flags |= CF_SMALL;
    }
    else
    {
        c->flags &= ~CF_SMALL;
    }
    if (B(c))
    {
        B(c)->w = -1;
        ctl_redraw(c);
    }
}

int toolbar_choice(CONTROL *c)
{
    return B(c) ? B(c)->choice : -1;
}

int toolbar_down(CONTROL *c, int i)
{
    return B(c) && i >= 0 && i < B(c)->n && B(c)->b[i].down;
}

static void press(CONTROL *c, int i, int down)
{
    BAR *b = B(c);
    int j;
    if (!b || i < 0 || i >= b->n)
    {
        return;
    }
    if (b->b[i].kind == 2 && down)
    {
        for (j = i - 1; j >= 0 && b->b[j].kind == 2; j--)
        {
            b->b[j].down = 0;
        }
        for (j = i + 1; j < b->n && b->b[j].kind == 2; j++)
        {
            b->b[j].down = 0;
        }
    }
    if (b->b[i].kind == 1 || b->b[i].kind == 2)
    {
        b->b[i].down = down != 0;
    }
}

/* one button again, and nothing else */
static void only(CONTROL *c, int i)
{
    GRECT r;
    if (!c->form || !c->form->win || c->form->iconified || c->form->kind == FK_DESKTOP || _form_away(c))
    {
        ctl_redraw(c);
        return;
    }
    ctl_rect(c, &r);
    place(c, &r);
    r.x += B(c)->b[i].x;
    r.y += B(c)->b[i].y;
    r.w = B(c)->b[i].w;
    r.h = B(c)->b[i].h;
    if (r.w > 0 && r.h > 0)
    {
        _form_paint(c->form, &r);
    }
}

void toolbar_press(CONTROL *c, int i, int down)
{
    press(c, i, down);
    ctl_redraw(c);
}

void toolbar_enable(CONTROL *c, int i, int on)
{
    if (B(c) && i >= 0 && i < B(c)->n && B(c)->b[i].grey != !on)
    {
        B(c)->b[i].grey = !on;
        only(c, i);
    }
}

/* ---- the mouse ---- */

/* only this button again: the others would flicker */
static void one_again(CONTROL *c, int i, int down)
{
    int old = B(c)->b[i].down;
    B(c)->b[i].down = down;
    only(c, i);
    B(c)->b[i].down = old;
}

/* the button i has done its work: it is down or up now, and the program is told */
static void chosen(CONTROL *c, int i)
{
    BAR *b = B(c);
    press(c, i, b->b[i].kind == 2 ? 1 : !b->b[i].down);
    ctl_redraw(c);
    b->choice = -1;
    c->value = i;
    if (c->click)
    {
        c->click(c->form, c);
    }
}

/* the menu of a button */
static void pull(CONTROL *c, int i)
{
    BAR *b = B(c);
    BUTTON *k = &b->b[i];
    char t[400];
    const char *s = k->menu;
    int n = strcspn(s, "\n"), j;
    GRECT r;
    ctl_rect(c, &r);
    n = n > 399 ? 399 : n;
    memcpy(t, s, n);
    t[n] = 0;
    for (j = 0; j < n; j++)
    {
        if (t[j] == ';')
        {
            t[j] = '\n';
        }
    }
    r.x += k->x;
    r.y += k->y;
    r.w = k->w;
    r.h = k->h;
    j = _popup(&r, t, -1);
    ctl_redraw(c);
    if (j < 0)
    {
        return;
    }
    b->choice = j;
    c->value = i;
    if (c->click)
    {
        c->click(c->form, c);
    }
}

/* goes on as long as the mouse button is down */
static void scroll(CONTROL *c, int by)
{
    BAR *b = B(c);
    short x, y, mb, ks;
    int wait = 250;
    wind_update(BEG_MCTRL);
    do
    {
        if (by > 0 ? last_seen(b) : !b->from)
        {
            break;
        }
        b->from += by;
        b->w = -1;
        ctl_redraw(c);
        evnt_timer(wait);
        wait = 100;
        graf_mkstate(&x, &y, &mb, &ks);
    }
    while (mb & 1);
    wind_update(END_MCTRL);
}

static void click(CONTROL *c)
{
    BAR *b = B(c);
    FORM *f = c->form;
    GRECT r;
    BUTTON *k;
    int i, in, was = 1;
    short x, y, mb, ks;
    if (!b || c->flags & CF_DISABLED)
    {
        return;
    }
    ctl_rect(c, &r);
    i = toolbar_at(c, f->x, f->y);
    if (b->more && f->x >= r.w - 2 * (ARROW + 1) - 1)
    {
        scroll(c, f->x >= r.w - ARROW - 2 ? 1 : -1);
        return;
    }
    if (i < 0 || b->b[i].grey)
    {
        return;
    }
    b->at = i;
    k = &b->b[i];
    one_again(c, i, 1);
    if (k->kind == 3)
    {
        pull(c, i);
        return;
    }
    wind_update(BEG_MCTRL);
    do
    {
        graf_mkstate(&x, &y, &mb, &ks);
        in = x >= r.x + k->x && x < r.x + k->x + k->w && y >= r.y + k->y && y < r.y + k->y + k->h;
        if (in != was)
        {
            one_again(c, i, in);
            was = in;
        }
    }
    while (mb & 1);
    wind_update(END_MCTRL);
    if (in)
    {
        chosen(c, i);
    }
    else
    {
        ctl_redraw(c);
    }
}

/* ---- the keyboard ---- */

/* the next one from i that can be pressed; -1: there is none */
static int usable(BAR *b, int i, int by)
{
    for (i += by; i >= 0 && i < b->n; i += by)
    {
        if (b->b[i].kind != 4 && !b->b[i].grey)
        {
            return i;
        }
    }
    return -1;
}

/* 1: the key was for the bar */
static int key(CONTROL *c, int code)
{
    BAR *b = B(c);
    int k = code >> 8 & 255, a = code & 255, i = -1, cols = c->max > 0 ? c->max : 1;
    if (!b || !b->n)
    {
        return 0;
    }
    if (b->at >= b->n || b->b[b->at].kind == 4 || b->b[b->at].grey)
    {
        b->at = usable(b, -1, 1);
        if (b->at < 0)
        {
            b->at = 0;
            return 0;
        }
    }
    if (a == 32 || (k == 0x50 && b->b[b->at].kind == 3))
    {
        one_again(c, b->at, 1);
        if (b->b[b->at].kind == 3)
        {
            pull(c, b->at);
        }
        else
        {
            evnt_timer(80);
            chosen(c, b->at);
        }
        return 1;
    }
    if (k == 0x4b || k == 0x4d)
    {
        i = usable(b, b->at, k == 0x4b ? -1 : 1);
    }
    else if (k == 0x48 || k == 0x50)
    {
        i = b->at + (k == 0x48 ? -cols : cols);
        i = i < 0 || i >= b->n || b->b[i].kind == 4 || b->b[i].grey ? usable(b, b->at, k == 0x48 ? -1 : 1) : i;
    }
    else if (k == 0x47)
    {
        i = usable(b, -1, 1);
    }
    else
    {
        return 0;
    }
    if (i >= 0)
    {
        b->at = i;
        if (!b->b[i].w && b->more)              /* it has to be moved into sight */
        {
            GRECT r;
            ctl_rect(c, &r);
            do
            {
                b->from += i < b->from ? -1 : 1;
                b->w = -1;
                place(c, &r);
            }
            while (!b->b[i].w && b->from > 0 && b->from < b->n - 1);
        }
        ctl_redraw(c);
    }
    return 1;
}

/* the button below the mouse, or the one that the keyboard is on */
static int part_of(CONTROL *c, struct PARTOF *p)
{
    BUTTON *k;
    GRECT r;
    int i;
    if (!B(c))
    {
        return 0;
    }
    ctl_rect(c, &r);
    i = p->keys ? B(c)->at : toolbar_at(c, p->r.x - r.x, p->r.y - r.y);
    if (i < 0 || i >= B(c)->n)
    {
        return 0;
    }
    place(c, &r);
    k = &B(c)->b[i];
    p->n = i;
    p->r.x = r.x + k->x;
    p->r.y = r.y + k->y;
    p->r.w = k->w;
    p->r.h = k->h;
    p->hint = k->hint;
    p->len = k->nhint;
    return 1;
}

long _toolbar_object(CONTROL *c, int what, void *p)
{
    BAR *b = B(c);
    GRECT r;
    int i;
    switch (what)
    {
        case O_MAKE:
            c->data = calloc(1, sizeof(BAR));
            if (c->data)
            {
                parse(c, c->text);
            }
            break;
        case O_FREE:
            if (b)
            {
                drop(b);
                free(b->icons);
                if (b->text != c->text)
                {
                    free(b->text);
                }
                free(b);
                c->data = NULL;
            }
            break;
        case O_DRAW:
            if (!b)
            {
                break;
            }
            ctl_rect(c, &r);
            place(c, &r);
            if (PART(PT_BAR, r.x, r.y, r.w, r.h, c->max ? PS_FLAT : 0))
            {
            }
            else
            {
                box(r.x, r.y, r.w, r.h, app_face);
            }
            if (!c->max && !_theme_part)
            {
                edge(r.x, r.y, r.w, r.h, app_3d ? app_light : app_dark, app_dark);
            }
            for (i = 0; i < b->n; i++)
            {
                GRECT one;
                one.x = r.x + b->b[i].x;
                one.y = r.y + b->b[i].y;
                one.w = b->b[i].w;
                one.h = b->b[i].h;
                if (rc_intersect(p, &one))      /* half a second for all of them, on an ST */
                {
                    button(c, i, &r);
                }
            }
            if (b->more)
            {
                arrows(c, &r);
            }
            break;
        case O_CLICK:
            click(c);
            break;
        case O_KEY:
            return key(c, c->form->keycode);
        case O_PART:
            return part_of(c, p);
        case O_VALUE:
            press(c, c->value, 1);
            break;
        case O_GET:
            return (long)(b ? b->text : "");
        case O_TEXT:
        {
            const char *s = p;
            char *t, *old;
            if (!b || (t = malloc(strlen(s) + 1)) == NULL)
            {
                break;
            }
            free(b->icons);
            b->icons = NULL;
            strcpy(t, s);
            old = b->text;
            parse(c, t);
            if (old != c->text)
            {
                free(old);
            }
            for (i = 0; i < b->n; i++)
            {
                if (*b->b[i].s == '=' && b->b[i].n > 2)
                {
                    b->b[i].own = _picture_file(b->b[i].s + 1, b->b[i].n - 1);
                }
            }
            break;
        }
    }
    return 0;
}
