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
    short n, ncap, nhint, x, y, w, h, kind, down, grey, mark, ink, paper;      /* kind: 0 plain, 1 !, 2 ?, 3 menu, 4 gap. paper: -1 as usual */
    IMAGE *own, *half;
    const void *half_of;
} BUTTON;
typedef struct
{
    BUTTON b[MAXB];
    int n, choice, w, h;
    int from, more;                     /* if there is no room for all: those from here on are shown, and two arrows */
    char *text;
    const PICTURE_ **icons;
} BAR;
#define B(c) ((BAR *)(c)->data)
#define SMALL(c) ((c)->flags & CF_SMALL)

/* ---- the text ---- */

static void hint(CONTROL *c, int x, int y);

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
                    _hint_look = hint;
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
    return r.h < im->h + 3 || (r.h < 2 * (im->h + 3) && B(c)->n * (im->w + 10) > r.w);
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
        k->half = flat(c, im) ? image_flat(im) : image_half(im);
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
    int i, x = 2, y = 2, border = app_ch > 8 ? 6 : 3, high = app_ch + border, rows, equal, named;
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
            high = r->h;
            y = 0;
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
        x += w + 2;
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

static void button(CONTROL *c, int i, const GRECT *r)
{
    BUTTON *k = &B(c)->b[i];
    IMAGE *im = look(c, i);
    int x = r->x + k->x, y = r->y + k->y, on = k->down, in = on && app_3d, back = on ? app_3d ? 0 : 1 : app_face, ink = on && !app_3d ? 0 : 1, tx, room = k->h - 4;
    if (!k->w)
    {
        return;
    }
    if (k->kind == 4)
    {
        if (!c->max)
        {
            edge(x + k->w / 2, y + 1, 1, k->h - 2, 1, 1);
        }
        return;
    }
    if (k->paper >= 0)
    {
        paint(c, k, &ink, &back);
    }
    box(x, y, k->w, k->h, back);
    if (c->max)                                 /* in columns: flat ones, close together */
    {
        edge(x, y, k->w, k->h, on ? 1 : 0, on ? 0 : app_colours < 16 ? 1 : app_dark);
        in = on;
    }
    else if (_theme_knob && k->paper < 0)
    {
        _theme_knob(x, y, k->w, k->h, on);
    }
    else
    {
        edge(x, y, k->w, k->h, 1, 1);
        if (app_3d)
        {
            edge(x + 1, y + 1, k->w - 2, k->h - 2, on ? app_dark : app_light, on ? app_light : app_dark);
        }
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
        _image_icon(im, tx, iy, k->grey || c->flags & CF_DISABLED ? 2 : on && !app_3d);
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
        vsl_color(V, on && !app_3d ? 0 : 1);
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
        box(x, y, ARROW, h, app_face);
        edge(x, y, ARROW, h, 1, 1);
        if (app_3d)
        {
            edge(x + 1, y + 1, ARROW - 2, h - 2, app_light, app_dark);
        }
        vsl_color(V, off && app_3d ? app_dark : 1);
        for (j = 0; j < n && !(off && !app_3d); j++)
        {
            p[0] = p[2] = x + (ARROW - n) / 2 + (k ? n - 1 - j : j);
            p[1] = y + h / 2 - j;
            p[3] = y + h / 2 + j;
            v_pline(V, 2, p);
        }
    }
}

/* ---- hints ---- what a button is for, when the mouse has been on it for a while. form.c calls this ten times a second, and with NULL when something happens */

static void hint(CONTROL *c, int x, int y)
{
    static CONTROL *was;
    static int button, ticks, shown;
    static GRECT at;
    GRECT r;
    BUTTON *k;
    int i = -1;
    if (c && c->type == CT_TOOLBAR && B(c))
    {
        ctl_rect(c, &r);
        i = toolbar_at(c, x - r.x, y - r.y);
    }
    if (i < 0 || c != was || i != button)
    {
        was = i < 0 ? NULL : c;
        button = i;
        ticks = 0;
        if (shown)
        {
            shown = 0;
            _form_again(&at);
        }
        return;
    }
    k = &B(c)->b[i];
    ticks += ticks < 1000;
    if (shown && ticks > 60)                    /* long enough to read it */
    {
        shown = 0;
        _form_again(&at);
    }
    if (ticks != 7 || shown || !k->hint)
    {
        return;
    }
    wind_rect(0, WF_WORKXYWH, &r);
    at.w = k->nhint * app_tw + 10;
    at.h = app_th + 6;
    {
        GRECT b;
        ctl_rect(c, &b);
        at.x = b.x + k->x;
        at.y = b.y + k->y + k->h + 3;
        if (at.y + at.h > r.y + r.h)
        {
            at.y = b.y + k->y - at.h - 3;
        }
    }
    at.x = at.x + at.w > r.x + r.w ? r.x + r.w - at.w : at.x;
    wind_update(BEG_UPDATE);
    graf_mouse(M_OFF, NULL);
    vs_clip(V, 1, &at);
    box(at.x, at.y, at.w, at.h, app_colours >= 16 ? 6 : 0);
    edge(at.x, at.y, at.w, at.h, 1, 1);
    vswr_mode(V, 2);
    vst_color(V, 1);
    vst_effects(V, 0);
    v_gtextn(V, at.x + 5, at.y + 3, k->hint, k->nhint);
    vs_clip(V, 0, &at);
    graf_mouse(M_ON, NULL);
    wind_update(END_UPDATE);
    shown = 1;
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

void toolbar_press(CONTROL *c, int i, int down)
{
    press(c, i, down);
    ctl_redraw(c);
}

void toolbar_enable(CONTROL *c, int i, int on)
{
    if (B(c) && i >= 0 && i < B(c)->n)
    {
        B(c)->b[i].grey = !on;
        ctl_redraw(c);
    }
}

/* ---- the mouse ---- */

/* only this button again: the others would flicker */
static void one_again(CONTROL *c, int i, int down)
{
    int old = B(c)->b[i].down;
    B(c)->b[i].down = down;
    ctl_redraw(c);
    B(c)->b[i].down = old;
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
    k = &b->b[i];
    one_again(c, i, 1);
    if (k->kind == 3)
    {
        char t[400];
        const char *s = k->menu;
        int n = strcspn(s, "\n"), j;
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
            c->click(f, c);
        }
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
        press(c, i, k->kind == 2 ? 1 : !k->down);
    }
    ctl_redraw(c);
    if (!in)
    {
        return;
    }
    b->choice = -1;
    c->value = i;
    if (c->click)
    {
        c->click(f, c);
    }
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
            box(r.x, r.y, r.w, r.h, app_face);
            if (!c->max)
            {
                edge(r.x, r.y, r.w, r.h, app_3d ? app_light : app_dark, app_dark);
            }
            for (i = 0; i < b->n; i++)
            {
                button(c, i, &r);
            }
            if (b->more)
            {
                arrows(c, &r);
            }
            break;
        case O_CLICK:
            click(c);
            break;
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
