/* The looks of looks.c with all pixels of the Mac's display: the same parts in the same places, but with smooth edges, gradients and soft
 * shadows. On SpriNTtoMac only; everywhere else, and for whatever is not drawn here, looks.c does it with its boxes. A program for the
 * 68000 is for the ST and has nothing of this in it, only for its memory. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#ifndef __mc68020__

int _fine_part(const struct LOOK_ *l, int part, int x, int y, int w, int h, int state)
{
    (void)l, (void)part, (void)x, (void)y, (void)w, (void)h, (void)state;
    return 0;
}

#else
#include <shapes.h>

#define P(n) ((n) * 16)                         /* a pixel */
enum { FACE, LIGHT_, DARK_, INK, MARGIN, DESK, A, B, C, D };
#define PEN(n) _look_pen[n]
enum { WHITE_ = 0xffffff, BLACK_ = 0 };

static SHAPES s;
static int width;                               /* of outlines, in 16ths of a pixel */

/* ---- pieces ---- all in pixels, from the part's upper left corner */

static void begin(int x, int y)
{
    shp_begin(&s, x, y);
    width = P(1);
}

static int done(void)
{
    return shp_draw(app_vdi, &s);
}

/* what is drawn next goes from one pen to another, by a third in the middle; across: from left to right */
static void blend(int w, int h, int across, int from, int middle, int to)
{
    shp_linear(&s, 0, 0, across ? P(w) : 0, across ? 0 : P(h));
    shp_stop(&s, 0, 256, SHP_PEN(from));
    shp_stop(&s, 128, 256, SHP_PEN(middle));
    shp_stop(&s, 256, 256, SHP_PEN(to));
}

/* white, or black, that fades */
static void veil(int x1, int y1, int x2, int y2, long rgb, int from, int to)
{
    shp_linear(&s, P(x1), P(y1), P(x2), P(y2));
    shp_stop(&s, 0, from, rgb);
    shp_stop(&s, 256, to, rgb);
}

/* an outline inside of the box; its colour is set */
static void edge(int x, int y, int w, int h, int r)
{
    int half = width / 2, in = P(r) - half;
    shp_stroke(&s, width, SHP_ROUND);
    shp_round(&s, P(x) + half, P(y) + half, P(w) - width, P(h) - width, in < 0 ? 0 : in);
    shp_fill(&s);
}

static void edge_pen(int x, int y, int w, int h, int r, int pen)
{
    shp_pen(&s, pen);
    edge(x, y, w, h, r);
}

static void shadow(int w, int h, int r, int down, int blur, int how)
{
    shp_alpha(&s, how);
    shp_rgb(&s, BLACK_);
    shp_shadow(&s, 0, P(down), P(w), P(h), P(r), P(blur));
    shp_alpha(&s, 256);
}

static void tick(int x, int y, int w, int h)
{
    shp_stroke(&s, h > 8 ? P(2) : P(3) / 2, SHP_ROUND);
    shp_path(&s);
    shp_to(&s, P(x) + w * 4, P(y) + h * 8);
    shp_line(&s, P(x) + w * 7, P(y) + h * 23 / 2);
    shp_line(&s, P(x) + w * 12, P(y) + h * 9 / 2);
    shp_done(&s);
    shp_fill(&s);
}

static void cross(int w, int h, int in, int wide)
{
    shp_stroke(&s, wide, SHP_ROUND);
    shp_path(&s);
    shp_to(&s, P(in), P(in));
    shp_line(&s, P(w - in), P(h - in));
    shp_to(&s, P(w - in), P(in));
    shp_line(&s, P(in), P(h - in));
    shp_done(&s);
    shp_fill(&s);
}

/* the same place as in looks.c */
static void square(int *x, int *y, int *w, int *h, int most)
{
    int n = *h < most ? *h : most, wide = *h <= 8 ? 2 * n - 3 : n;
    *x += 1;
    *y += (*h - n) / 2;
    *w = wide;
    *h = n;
}

/* a ring with light from the upper left, as three-dimensional radio buttons have it, and what is in it */
static void ring(int w, int h, int in, int paper)
{
    shp_pen(&s, paper);
    shp_ellipse(&s, 8, 8, P(w) - 16, P(h) - 16);
    shp_linear(&s, P(w) / 5, P(h) / 5, P(w) * 4 / 5, P(h) * 4 / 5);
    shp_stop(&s, 90, 256, SHP_PEN(in ? PEN(DARK_) : PEN(LIGHT_)));
    shp_stop(&s, 166, 256, SHP_PEN(in ? PEN(LIGHT_) : PEN(DARK_)));
    shp_stroke(&s, P(3) / 2, SHP_ROUND);
    shp_ellipse(&s, 12, 12, P(w) - 24, P(h) - 24);
    shp_fill(&s);
}

static void dot(int w, int h, int in, int pen)
{
    shp_pen(&s, pen);
    shp_ellipse(&s, P(in), P(h > 8 ? in : in / 2), P(w - 2 * in), P(h - 2 * (h > 8 ? in : in / 2)));
}

/* ---- for all looks ---- */

static int arrow(int x, int y, int w, int h, int state)
{
    int side = state & (PS_LEFT | PS_RIGHT), n = (side ? w < h ? w : h : h < w ? h : w) / 4 + 1, a = P(n) - 8, t = P(n) / 2 - 4, cx = P(w) / 2, cy = P(h) / 2, k = state & (PS_UP | PS_LEFT) ? 1 : -1;
    n = n > 7 ? 7 : n;
    begin(x, y);
    shp_pen(&s, state & PS_OFF ? app_dark : app_ink);
    shp_path(&s);
    if (side)
    {
        shp_to(&s, cx - k * t, cy);
        shp_line(&s, cx + k * t, cy - a);
        shp_line(&s, cx + k * t, cy + a);
    }
    else
    {
        shp_to(&s, cx, cy - k * t);
        shp_line(&s, cx + a, cy + k * t);
        shp_line(&s, cx - a, cy + k * t);
    }
    shp_close(&s);
    shp_done(&s);
    return done();
}

/* the same folder, or drawer, as in looks.c */
static int folder(int x, int y, int h, int line, int paper, int drawer)
{
    int n = h > 8 ? 10 : 6, i;
    if (!h)
    {
        return 0;
    }
    begin(x, y + (h - n) / 2);
    for (i = 0; i < 2; i++)
    {
        shp_pen(&s, i ? line : paper);
        if (i)
        {
            shp_stroke(&s, 12, SHP_ROUND);
        }
        if (drawer)
        {
            shp_round(&s, 8, 8, P(12), P(n - 1), 16);
        }
        else
        {
            shp_path(&s);
            shp_to(&s, 8, P(n) - 24);
            shp_line(&s, 8, 24);
            shp_curve(&s, 8, 12, 12, 8, 24, 8);
            shp_line(&s, 72, 8);
            shp_line(&s, 96, 36);
            shp_line(&s, P(12) - 8, 36);
            shp_curve(&s, P(12) + 4, 36, P(12) + 8, 40, P(12) + 8, 52);
            shp_line(&s, P(12) + 8, P(n) - 24);
            shp_curve(&s, P(12) + 8, P(n) - 12, P(12) + 4, P(n) - 8, P(12) - 8, P(n) - 8);
            shp_line(&s, 24, P(n) - 8);
            shp_curve(&s, 12, P(n) - 8, 8, P(n) - 12, 8, P(n) - 24);
            shp_close(&s);
            shp_done(&s);
        }
        if (!i)                                 /* light from above */
        {
            veil(0, 0, 0, n, WHITE_, 150, 0);
            shp_round(&s, 16, drawer ? 16 : 44, P(11), drawer ? P(n - 2) : P(n) - 60, 8);
        }
    }
    if (drawer)
    {
        shp_box(&s, P(5), P(n / 2), P(3), 4);
        shp_box(&s, 8, P(n / 2 - 2), P(12), 4);
    }
    return done();
}

/* a tab: open below. The colours of its inside are set by what: 0 a pen from top to bottom, otherwise drops of Aqua */
static void tab_path(int w, int h, int r, int in)
{
    int q = P(r) / 2;
    shp_path(&s);
    shp_to(&s, in, P(h));
    shp_line(&s, in, P(r));
    shp_curve(&s, in, P(r) - q, P(r) - q, in, P(r), in);
    shp_line(&s, P(w - r), in);
    shp_curve(&s, P(w - r) + q, in, P(w) - in, P(r) - q, P(w) - in, P(r));
    shp_line(&s, P(w) - in, P(h));
}

static int tab(int x, int y, int w, int h, int r, int top, int bottom, int line, int light, int on)
{
    begin(x, y);
    blend(w, h, 0, top, bottom, bottom);
    tab_path(w, h, r, 0);
    shp_close(&s);
    shp_done(&s);
    if (light)
    {
        shp_alpha(&s, 200);
        shp_rgb(&s, WHITE_);
        shp_stroke(&s, 8, SHP_POINTED);
        tab_path(w, h, r, P(1) + 4);
        shp_done(&s);
        shp_alpha(&s, 256);
    }
    shp_pen(&s, line);
    shp_stroke(&s, P(1), SHP_POINTED);
    tab_path(w, h, r, 8);
    shp_done(&s);
    shp_fill(&s);
    if (!on)                                    /* the line of the page goes on below it */
    {
        shp_box(&s, 0, P(h - 1), P(w), P(1));
    }
    return done();
}

/* ---- Haiku ---- */

static int haiku(int part, int x, int y, int w, int h, int state)
{
    int on = state & PS_ON, r = part == PT_BUTTON ? 4 : part == PT_TOOL ? 3 : 2;
    switch (part)
    {
        case PT_FOLDER:
            return folder(x, y, h, PEN(DARK_), 6, 0);
        case PT_BUTTON:
        case PT_KNOB:
        case PT_TOOL:
        case PT_THUMB:
            if (part == PT_TOOL && !on)
            {
                return 1;
            }
            begin(x, y);
            if (part == PT_BUTTON && state & PS_DEFAULT)
            {
                shp_pen(&s, PEN(B));
                shp_round(&s, P(-2), P(-2), P(w + 4), P(h + 4), P(6));
                edge_pen(-2, -2, w + 4, h + 4, 6, PEN(DARK_));
            }
            blend(w, h, part == PT_THUMB && h > w, on ? PEN(B) : PEN(A), PEN(FACE), on ? PEN(A) : PEN(B));
            shp_round(&s, 0, 0, P(w), P(h), P(r));
            if (!on)
            {
                veil(0, 1, 0, h - 1, WHITE_, 256, 30);
            }
            else
            {
                veil(0, 1, 0, h - 1, BLACK_, 60, 0);
            }
            edge(1, 1, w - 2, h - 2, r - 1);
            edge_pen(0, 0, w, h, r, state & PS_OFF ? PEN(B) : PEN(DARK_));
            return done();
        case PT_CHECK:
            square(&x, &y, &w, &h, 13);
            begin(x, y);
            shp_pen(&s, 0);
            shp_round(&s, 0, 0, P(w), P(h), P(2));
            veil(0, 0, 0, h / 2, BLACK_, 36, 0);
            shp_round(&s, 0, 0, P(w), P(h), P(2));
            edge_pen(0, 0, w, h, 2, PEN(DARK_));
            if (on)
            {
                shp_pen(&s, PEN(C));
                cross(w, h, h > 8 ? 4 : 3, h > 8 ? 36 : 24);
            }
            return done();
        case PT_RADIO:
            square(&x, &y, &w, &h, 13);
            begin(x, y);
            shp_pen(&s, 0);
            shp_ellipse(&s, 0, 0, P(w), P(h));
            veil(0, 0, 0, h / 2, BLACK_, 36, 0);
            shp_ellipse(&s, 0, 0, P(w), P(h));
            shp_pen(&s, PEN(DARK_));
            shp_stroke(&s, P(1), SHP_ROUND);
            shp_ellipse(&s, 8, 8, P(w - 1), P(h - 1));
            shp_fill(&s);
            if (on)
            {
                dot(w, h, 3, PEN(C));
                veil(0, 3, 0, h - 3, WHITE_, 110, 0);
                shp_ellipse(&s, P(3), P(h > 8 ? 3 : 1), P(w - 6), P(h - (h > 8 ? 6 : 2)));
            }
            return done();
        case PT_TAB:
            if (state & PS_FLAT)
            {
                return 0;
            }
            return tab(x, y + (on ? 0 : 3), w, h - (on ? 0 : 3), 4, on ? PEN(A) : PEN(FACE), on ? PEN(FACE) : PEN(B), PEN(DARK_), on, on);
        case PT_HEAD:
            begin(x, y);
            blend(w, h, 0, on ? PEN(B) : PEN(A), PEN(FACE), on ? PEN(A) : PEN(B));
            shp_box(&s, 0, 0, P(w), P(h));
            shp_pen(&s, PEN(DARK_));
            shp_box(&s, P(w - 1), 0, P(1), P(h));
            return done();
        case PT_GROOVE:
            begin(x, y - 1);
            r = (w < h ? w : h + 2) / 2;
            blend(w, h + 2, w < h, PEN(DARK_), PEN(B), PEN(A));
            shp_round(&s, 0, 0, P(w), P(h + 2), P(r));
            edge_pen(0, 0, w, h + 2, r, PEN(DARK_));
            return done();
        case PT_FILL:
            begin(x, y);
            shp_pen(&s, PEN(C));
            shp_box(&s, 0, 0, P(w), P(h));
            veil(0, 0, 0, h, WHITE_, 110, 0);
            shp_box(&s, 0, 0, P(w), P(h));
            return done() ? 3 : 0;
        case PT_FOCUS:
            begin(x, y);
            shp_alpha(&s, 180);
            width = 24;
            edge_pen(0, 0, w, h, 3, PEN(C));
            return done();
    }
    return 0;
}

/* ---- Platinum ---- */

static int platinum(int part, int x, int y, int w, int h, int state)
{
    int on = state & PS_ON, r = h > 13 ? 4 : 3, i;
    switch (part)
    {
        case PT_FOLDER:
            return folder(x, y, h, PEN(D), PEN(B), 0);
        case PT_BUTTON:
            begin(x, y);
            if (state & PS_DEFAULT)
            {
                shp_linear(&s, 0, P(-3), 0, P(h + 3));
                shp_stop(&s, 0, 256, SHP_PEN(PEN(LIGHT_)));
                shp_stop(&s, 60, 256, SHP_PEN(PEN(MARGIN)));
                shp_stop(&s, 256, 256, SHP_PEN(PEN(DARK_)));
                shp_round(&s, P(-3), P(-3), P(w + 6), P(h + 6), P(r + 3));
                edge_pen(-3, -3, w + 6, h + 6, r + 3, PEN(INK));
            }
        case PT_KNOB:
            if (part == PT_KNOB)
            {
                begin(x, y);
                r = 1;
            }
            if (on)
            {
                blend(w, h, 0, PEN(INK), PEN(DARK_), PEN(DARK_));
                shp_round(&s, 0, 0, P(w), P(h), P(r));
                veil(0, 0, 0, h, WHITE_, 0, 60);
            }
            else
            {
                blend(w, h, 0, PEN(LIGHT_), PEN(FACE), PEN(MARGIN));
                shp_round(&s, 0, 0, P(w), P(h), P(r));
                veil(0, 0, 0, h, WHITE_, 256, 0);
            }
            edge(1, 1, w - 2, h - 2, r - 1);
            edge_pen(0, 0, w, h, r, state & PS_OFF ? PEN(DARK_) : PEN(INK));
            return done();
        case PT_THUMB:
            begin(x, y);
            blend(w, h, h >= w, PEN(A), PEN(B), PEN(D));
            shp_box(&s, 0, 0, P(w), P(h));
            veil(0, 0, w, 0, WHITE_, 200, 0);
            edge(1, 1, w - 2, h - 2, 0);
            edge_pen(0, 0, w, h, 0, PEN(INK));
            for (i = -4; i < 4 && h > 14; i += 2)
            {
                shp_pen(&s, PEN(A));
                shp_box(&s, P(4), P(h / 2 + i), P(w - 9), 12);
                shp_pen(&s, PEN(D));
                shp_box(&s, P(5), P(h / 2 + i) + 12, P(w - 9), 12);
            }
            return done();
        case PT_CHECK:
            square(&x, &y, &w, &h, 12);
            begin(x, y);
            blend(w, h, 0, PEN(LIGHT_), PEN(FACE), PEN(MARGIN));
            shp_round(&s, 0, 0, P(w), P(h), P(1));
            edge_pen(0, 0, w, h, 1, PEN(INK));
            if (on)
            {
                tick(0, 0, w, h);
            }
            return done();
        case PT_RADIO:
            square(&x, &y, &w, &h, 13);
            begin(x, y);
            blend(w, h, 0, PEN(on ? DARK_ : LIGHT_), PEN(on ? MARGIN : FACE), PEN(on ? FACE : MARGIN));
            shp_ellipse(&s, 0, 0, P(w), P(h));
            shp_pen(&s, PEN(INK));
            shp_stroke(&s, P(1), SHP_ROUND);
            shp_ellipse(&s, 8, 8, P(w - 1), P(h - 1));
            shp_fill(&s);
            if (on)
            {
                dot(w, h, 4, PEN(INK));
            }
            return done();
        case PT_TAB:
            if (state & PS_FLAT)
            {
                return 0;
            }
            return tab(x, y + (on ? 0 : 3), w, h - (on ? 0 : 3), 5, on ? PEN(LIGHT_) : PEN(FACE), on ? PEN(FACE) : PEN(MARGIN), PEN(INK), 1, on);
        case PT_GROOVE:
            begin(x, y - 1);
            r = (w < h ? w : h + 2) / 2;
            blend(w, h + 2, w < h, PEN(DARK_), PEN(MARGIN), PEN(LIGHT_));
            shp_round(&s, 0, 0, P(w), P(h + 2), P(r));
            edge_pen(0, 0, w, h + 2, r, PEN(INK));
            return done();
        case PT_FILL:
            begin(x, y);
            blend(w, h, 0, PEN(D), PEN(A), PEN(D));
            shp_box(&s, 0, 0, P(w), P(h));
            return done() ? 2 : 0;
        case PT_FOCUS:
            begin(x, y);
            shp_alpha(&s, 200);
            width = 32;
            edge_pen(0, 0, w, h, 3, PEN(D));
            return done();
    }
    return 0;
}

/* ---- Aqua ---- */

/* a drop: its colour is deepest in the middle, it shines above, and is lit from below. across: it stands, and the light comes from the left */
static void drop(int w, int h, int r, int blue, int line, int across)
{
    shadow(w, h, r, 1, 2, blue ? 90 : 60);
    if (blue)
    {
        blend(w, h, across, PEN(A), PEN(B), PEN(C));
    }
    else
    {
        blend(w, h, across, PEN(D), PEN(MARGIN), PEN(LIGHT_));
    }
    shp_round(&s, 0, 0, P(w), P(h), P(r));
    if (across)
    {
        veil(1, 0, w / 2, 0, WHITE_, 235, 70);
        shp_round(&s, 24, P(r) / 2 + 8, P(w) * 2 / 5, P(h - r) - 16, P(w) / 5);
    }
    else
    {
        veil(0, 1, 0, h / 2, WHITE_, 240, 70);
        shp_round(&s, P(r) / 2 + 4, 16, P(w - r) - 8, P(h) * 2 / 5, h > 13 || r < h / 2 ? P(h) / 5 : P(h) / 4);
    }
    shp_alpha(&s, 215);
    edge_pen(0, 0, w, h, r, line);
    shp_alpha(&s, 256);
}

static int aqua(int part, int x, int y, int w, int h, int state)
{
    int on = state & PS_ON, blue = on || state & PS_DEFAULT, line = PEN(state & PS_OFF ? MARGIN : blue ? A : DARK_), r = (h < w ? h : w) / 2, i;
    switch (part)
    {
        case PT_FOLDER:
            return folder(x, y, h, PEN(A), PEN(B), 0);
        case PT_BUTTON:
        case PT_KNOB:
            begin(x, y);
            drop(w, h, r, part == PT_BUTTON && blue, line, 0);
            return done();
        case PT_THUMB:
            begin(x + 1, y);
            drop(w - 2, h, (w - 2 < h ? w - 2 : h) / 2, 1, PEN(A), h > w);
            return done();
        case PT_TOOL:
            if (!on)
            {
                return 1;
            }
            begin(x, y);
            veil(0, 0, 0, h, BLACK_, 70, 30);
            shp_round(&s, 0, 0, P(w), P(h), P(4));
            shp_alpha(&s, 150);
            edge_pen(0, 0, w, h, 4, PEN(DARK_));
            return done();
        case PT_TRACK:
            begin(x, y);
            blend(w, h, h > w, PEN(MARGIN), PEN(D), PEN(LIGHT_));
            shp_box(&s, 0, 0, P(w), P(h));
            shp_pen(&s, PEN(DARK_));
            shp_box(&s, 0, 0, h > w ? 8 : P(w), h > w ? P(h) : 8);
            return done();
        case PT_CHECK:
            square(&x, &y, &w, &h, 13);
            begin(x, y);
            drop(w, h, 3, on, PEN(on ? A : DARK_), 0);
            if (on)
            {
                shp_pen(&s, PEN(INK));
                tick(1, -1, w, h);
            }
            return done();
        case PT_RADIO:
            square(&x, &y, &w, &h, 13);
            begin(x, y);
            drop(w, h, h / 2, on, PEN(on ? A : DARK_), 0);
            if (on)
            {
                dot(w, h, 4, PEN(INK));
            }
            return done();
        case PT_TAB:
            if (state & PS_FLAT)
            {
                return 0;
            }
            begin(x, y);
            shp_linear(&s, 0, 0, 0, P(h));
            shp_stop(&s, 0, 256, SHP_PEN(PEN(on ? C : LIGHT_)));
            shp_stop(&s, 125, 256, SHP_PEN(PEN(on ? C : D)));
            shp_stop(&s, 130, 256, SHP_PEN(PEN(on ? B : MARGIN)));
            shp_stop(&s, 256, 256, SHP_PEN(PEN(on ? C : D)));
            tab_path(w, h, 5, 0);
            shp_close(&s);
            shp_done(&s);
            shp_pen(&s, line);
            shp_stroke(&s, P(1), SHP_POINTED);
            tab_path(w, h, 5, 8);
            shp_done(&s);
            shp_fill(&s);
            if (!on)
            {
                shp_box(&s, 0, P(h - 1), P(w), P(1));
            }
            return done();
        case PT_HEAD:
            begin(x, y);
            shp_linear(&s, 0, 0, 0, P(h));
            shp_stop(&s, 0, 256, SHP_PEN(PEN(on ? C : LIGHT_)));
            shp_stop(&s, 125, 256, SHP_PEN(PEN(on ? C : D)));
            shp_stop(&s, 130, 256, SHP_PEN(PEN(on ? B : MARGIN)));
            shp_stop(&s, 256, 256, SHP_PEN(PEN(on ? C : LIGHT_)));
            shp_box(&s, 0, 0, P(w), P(h));
            shp_pen(&s, PEN(DARK_));
            shp_box(&s, P(w) - 8, 0, 8, P(h));
            return done();
        case PT_GROOVE:
            begin(x, y - 1);
            r = (w < h ? w : h + 2) / 2;
            blend(w, h + 2, w < h, PEN(DARK_), PEN(MARGIN), PEN(LIGHT_));
            shp_round(&s, 0, 0, P(w), P(h + 2), P(r));
            shp_alpha(&s, 180);
            edge_pen(0, 0, w, h + 2, r, PEN(DARK_));
            return done();
        case PT_FILL:
            begin(x, y);
            blend(w, h, 0, PEN(A), PEN(B), PEN(C));
            shp_box(&s, 0, 0, P(w), P(h));
            for (i = 0; i < w && i < 24 * 12; i += 24)          /* waves */
            {
                int l = i + 12 < w ? 12 : w - i;
                veil(i, 0, i + 6, 0, WHITE_, 0, 70);
                shp_box(&s, P(i), 0, P(l < 6 ? l : 6), P(h));
                if (l > 6)
                {
                    veil(i + 6, 0, i + 12, 0, WHITE_, 70, 0);
                    shp_box(&s, P(i + 6), 0, P(l - 6), P(h));
                }
            }
            veil(0, 0, 0, h / 2, WHITE_, 220, 60);
            shp_box(&s, 0, 0, P(w), P(h) * 2 / 5);
            return done() ? 2 : 0;
        case PT_FOCUS:
            begin(x, y);
            shp_alpha(&s, 150);
            width = 40;
            edge_pen(0, 0, w, h, 4, PEN(B));
            return done();
    }
    return 0;
}

/* ---- the classic Macintosh ---- */

static int mac(int part, int x, int y, int w, int h, int state)
{
    int on = state & PS_ON, r = h > 13 ? 6 : 4;
    switch (part)
    {
        case PT_FOLDER:
            return folder(x, y, h, 1, 0, 0);
        case PT_BUTTON:
            begin(x, y);
            if (state & PS_DEFAULT)
            {
                width = P(h > 13 ? 3 : 2);
                edge_pen(h > 13 ? -4 : -3, h > 13 ? -4 : -3, w + (h > 13 ? 8 : 6), h + (h > 13 ? 8 : 6), r + 4, 1);
                width = P(1);
            }
            shp_pen(&s, on ? 1 : 0);
            shp_round(&s, 0, 0, P(w), P(h), P(r));
            edge_pen(0, 0, w, h, r, 1);
            return done();
        case PT_CHECK:
            square(&x, &y, &w, &h, 12);
            begin(x, y);
            shp_pen(&s, 0);
            shp_box(&s, 0, 0, P(w), P(h));
            edge_pen(0, 0, w, h, 0, 1);
            if (on)
            {
                cross(w, h, 1, 12);
            }
            return done();
        case PT_RADIO:
            square(&x, &y, &w, &h, 13);
            begin(x, y);
            shp_pen(&s, 0);
            shp_ellipse(&s, 0, 0, P(w), P(h));
            shp_pen(&s, 1);
            shp_stroke(&s, P(1), SHP_ROUND);
            shp_ellipse(&s, 8, 8, P(w - 1), P(h - 1));
            shp_fill(&s);
            if (on)
            {
                dot(w, h, 3, 1);
            }
            return done();
        case PT_TAB:
            if (state & PS_FLAT)
            {
                return 0;
            }
            return tab(x, y + (on ? 0 : 3), w, h - (on ? 0 : 3), 4, 0, 0, 1, 0, on);
    }
    return 0;
}

/* ---- looks that are made of square pixels ---- only what is round, and the ticks: the boxes stay */

static int squares(const struct LOOK_ *l, int part, int x, int y, int w, int h, int state)
{
    int on = state & PS_ON, most = l->fine_kind == FINE_WINDOWS || l->fine_kind == FINE_AMIGA ? 13 : 14, risc = l->fine_kind == FINE_RISCOS;
    switch (part)
    {
        case PT_FOLDER:
            return folder(x, y, h, l->fine_kind == FINE_WINDOWS || l->fine_kind == FINE_AMIGA ? PEN(DARK_) : PEN(INK), l->fine_kind == FINE_AMIGA || l->fine_kind == FINE_NEXT ? PEN(FACE) : risc ? 5 : 6, l->fine_kind == FINE_AMIGA);
        case PT_CHECK:
            if (!on)
            {
                return 0;
            }
            l->part(part, x, y, w, h, state & ~PS_ON);          /* its box */
            square(&x, &y, &w, &h, most);
            begin(x, y);
            shp_pen(&s, PEN(risc ? A : INK));
            tick(0, 0, w, h);
            return done();
        case PT_RADIO:
            square(&x, &y, &w, &h, risc ? 15 : most);
            begin(x, y);
            if (risc)                           /* a diamond */
            {
                int i;
                for (i = 0; i < 2; i++)
                {
                    int in = i ? P(5) / 2 : 0;
                    if (i)
                    {
                        shp_pen(&s, PEN(on ? A : FACE));
                    }
                    else
                    {
                        shp_linear(&s, 0, P(h) / 2 - 16, 0, P(h) / 2 + 16);
                        shp_stop(&s, 0, 256, SHP_PEN(PEN(on ? DARK_ : LIGHT_)));
                        shp_stop(&s, 256, 256, SHP_PEN(PEN(on ? LIGHT_ : DARK_)));
                    }
                    shp_path(&s);
                    shp_to(&s, P(w) / 2, in);
                    shp_line(&s, P(w) - in, P(h) / 2);
                    shp_line(&s, P(w) / 2, P(h) - in);
                    shp_line(&s, in, P(h) / 2);
                    shp_close(&s);
                    shp_done(&s);
                }
                return done();
            }
            if (l->fine_kind == FINE_WINDOWS)
            {
                ring(w, h, 1, 0);
            }
            else
            {
                ring(w, h, l->fine_kind == FINE_NEXT || on, PEN(on && l->fine_kind == FINE_AMIGA ? A : FACE));
            }
            if (on && l->fine_kind != FINE_AMIGA)
            {
                dot(w, h, l->fine_kind == FINE_NEXT ? 3 : 4, PEN(l->fine_kind == FINE_NEXT ? LIGHT_ : INK));
            }
            return done();
    }
    return 0;
}

/* 1, 2, 3: drawn, as with l->part. 0: not here. l NULL: does this screen have shapes? */
int _fine_part(const struct LOOK_ *l, int part, int x, int y, int w, int h, int state)
{
    if (!l)
    {
        return shp_there(app_vdi);
    }
    if (w < 0 || w > 2000 || h < 0 || h > 2000 || (part != PT_FOLDER && (!w || !h)))
    {
        return 0;                               /* more than the numbers hold */
    }
    if (part == PT_ARROW)
    {
        return arrow(x, y, w, h, state);
    }
    if (part == PT_BUTTON || part == PT_CHECK || part == PT_RADIO ? w < 6 || h < 6 : part != PT_FOLDER && part != PT_FILL && (w < 4 || h < 3))
    {
        return 0;
    }
    switch (l->fine_kind)
    {
        case FINE_HAIKU:
            return haiku(part, x, y, w, h, state);
        case FINE_PLATINUM:
            return platinum(part, x, y, w, h, state);
        case FINE_AQUA:
            return aqua(part, x, y, w, h, state);
        case FINE_MAC:
            return mac(part, x, y, w, h, state);
        case FINE_NOT:
            return 0;
    }
    return squares(l, part, x, y, w, h, state);
}
#endif
