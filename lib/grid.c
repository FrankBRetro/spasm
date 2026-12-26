/* see grid.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <grid.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define V app_vdi
#define G(c) ((GRID *)(c)->data)
#define ROWH (app_ch + 2)
#define HEADH (app_ch + 4)

typedef struct
{
    int rows, cols, top, left, row, col, row2, col2;    /* the chosen cell, and the other end of the range */
    unsigned char *width;                       /* in letters */
    int heads;                                  /* the same for those of the rows */
    GRID_GET get;
    GRID_PUT put;
    char *typed;                                /* being typed */
    int at, off;                                /* the cursor in it, and how much of it is hidden */
    int point, pointed;                         /* a reference that was put in by a click: where it is, and its length */
    char *names;                                /* columns from the object's text */
    short bar_win, size_v, at_v, size_h, at_h;  /* what the window's scroll bars show */
} GRID;

int (*grid_point)(CONTROL *c, const char *typed, int row0, int col0, int row1, int col1, char *text);

/* ---- sizes ---- */

static int wide(GRID *g, int col)
{
    return g->width[col] * app_cw + app_cw;
}

static int head_wide(GRID *g)
{
    return g->heads ? g->heads * app_cw + app_cw : 0;
}

/* the cells, without the heads */
static void inside(CONTROL *c, GRECT *r)
{
    int w = head_wide(G(c));
    ctl_rect(c, r);
    r->x += w;
    r->w -= w;
    r->y += HEADH;
    r->h -= HEADH;
}

static int rows_seen(CONTROL *c)
{
    GRECT r;
    int n;
    inside(c, &r);
    n = r.h / ROWH;
    return n < 1 ? 1 : n;
}

/* how far to the left can it be scrolled? */
static int last_left(CONTROL *c)
{
    GRID *g = G(c);
    GRECT r;
    int col = g->cols, w = 0;
    inside(c, &r);
    while (col > 0 && w + wide(g, col - 1) <= r.w)
    {
        w += wide(g, --col);
    }
    return col >= g->cols ? g->cols - 1 : col;
}

static void hold(CONTROL *c)
{
    GRID *g = G(c);
    int n = g->rows - rows_seen(c);
    g->top = g->top > n ? n : g->top;
    g->top = g->top < 0 ? 0 : g->top;
    n = g->left > 0 ? last_left(c) : 0;
    g->left = g->left > n ? n : g->left;
    g->left = g->left < 0 ? 0 : g->left;
}

/* where a cell is; 0: it cannot be seen */
static int place(CONTROL *c, int row, int col, GRECT *r)
{
    GRID *g = G(c);
    GRECT in;
    int i;
    inside(c, &in);
    r->y = in.y + (row - g->top) * ROWH;
    r->h = ROWH;
    r->x = in.x;
    for (i = g->left; i < col; i++)
    {
        r->x += wide(g, i);
    }
    for (i = col; i < g->left; i++)
    {
        r->x -= wide(g, i);
    }
    r->w = col < g->cols && col >= 0 ? wide(g, col) : 0;
    return row >= g->top && col >= g->left && r->y < in.y + in.h && r->x < in.x + in.w;
}

static int order(int *a, int *b)
{
    int t = *a;
    if (*a > *b)
    {
        *a = *b;
        *b = t;
    }
    return *b - *a + 1;
}

/* ---- drawing ---- */

static void fill(int x, int y, int w, int h, int color)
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

static void line(int x0, int y0, int x1, int y1, int color)
{
    short p[4];
    p[0] = x0;
    p[1] = y0;
    p[2] = x1;
    p[3] = y1;
    vsl_color(V, color);
    v_pline(V, 2, p);
}

static void box(int x, int y, int w, int h, int color)
{
    line(x, y, x + w - 1, y, color);
    line(x, y + h - 1, x + w - 1, y + h - 1, color);
    line(x, y, x, y + h - 1, color);
    line(x + w - 1, y, x + w - 1, y + h - 1, color);
}

/* a text of w pixels; numbers that do not fit become ### */
static void text(int x, int y, const char *s, int w, int align)
{
    int n = strlen(s), all = n, t;
    char b[64];
    while (n > 0 && vqt_width(V, s, n) > w)
    {
        n--;
    }
    if (n < all && align == GRID_RIGHT)
    {
        n = w / app_cw;
        n = n > 63 ? 63 : n;
        memset(b, '#', n);
        s = b;
    }
    if (n > 0)
    {
        t = vqt_width(V, s, n);
        v_gtextn(V, align == GRID_RIGHT ? x + w - t : align == GRID_CENTRE ? x + (w - t) / 2 : x, y, s, n);
    }
}

static void ask(CONTROL *c, int row, int col, GRIDCELL *q, int editing)
{
    GRID *g = G(c);
    const char *s = g->names;
    int i;
    memset(&q->align, 0, sizeof *q - GRID_TEXT);
    *q->text = 0;
    q->color = 1;
    q->editing = editing;
    if (s && col >= 0)
    {
        for (i = 0; i < col && s; i++)
        {
            s = strchr(s, '\n');
            s = s ? s + 1 : NULL;
        }
        if (s)
        {
            i = strcspn(s, ":\n");
            if (row < 0)
            {
                sprintf(q->text, "%.*s", i > 60 ? 60 : i, s);
            }
            i = strcspn(s, "\n");
            q->align = i && s[i-1] == '>' ? GRID_RIGHT : GRID_LEFT;
        }
    }
    else if (row < 0)
    {
        q->align = GRID_CENTRE;
        if (col >= 26)
        {
            sprintf(q->text, "%c%c", 'A' + col / 26 - 1, 'A' + col % 26);
        }
        else
        {
            sprintf(q->text, "%c", 'A' + col);
        }
    }
    if (col < 0)
    {
        q->align = GRID_RIGHT;
        sprintf(q->text, "%d", row + 1);
    }
    if (g->get)
    {
        g->get(c, row, col, q);
    }
}

static void head(const GRECT *r, const GRIDCELL *q, int on)
{
    if (on || !PART(PT_HEAD, r->x, r->y, r->w, r->h, 0))
    {
        fill(r->x, r->y, r->w, r->h, on ? app_pick != 1 ? app_pick : app_colours >= 16 ? 9 : 1 : app_face);
        line(r->x + r->w - 1, r->y, r->x + r->w - 1, r->y + r->h - 1, 1);
        line(r->x, r->y + r->h - 1, r->x + r->w - 1, r->y + r->h - 1, 1);
    }
    vswr_mode(V, 2);
    vst_color(V, on ? app_pick != 1 ? app_pickink : 0 : q->color == 1 ? app_ink : q->color);
    text(r->x + app_cw / 2, r->y + (r->h - app_ch) / 2, q->text, r->w - app_cw, q->align);
}

/* the cell that is typed into can be wider than the others, up to the edge */
static void typed_box(CONTROL *c, GRECT *r)
{
    GRID *g = G(c);
    GRECT in;
    int w;
    inside(c, &in);
    place(c, g->row, g->col, r);
    w = (strlen(g->typed) + 2) * app_cw;
    r->w = w > r->w ? w : r->w;
    if (r->x + r->w > in.x + in.w)
    {
        r->w = in.x + in.w - r->x;
    }
}

static void draw_typed(CONTROL *c)
{
    GRID *g = G(c);
    GRECT r;
    int n, x, room;
    typed_box(c, &r);
    room = r.w / app_cw - 1;
    if (g->at < g->off)
    {
        g->off = g->at;
    }
    if (g->at > g->off + room - 1)
    {
        g->off = g->at - room + 1;
    }
    fill(r.x - 1, r.y - 1, r.w + 1, r.h + 1, 0);
    vswr_mode(V, 1);
    box(r.x - 1, r.y - 1, r.w + 1, r.h + 1, 1);
    vswr_mode(V, 2);
    vst_color(V, 1);
    n = strlen(g->typed + g->off);
    n = n > room ? room : n;
    v_gtextn(V, r.x + app_cw / 2, r.y, g->typed + g->off, n);
    x = r.x + app_cw / 2 + vqt_width(V, g->typed + g->off, g->at - g->off);
    fill(x - 1, r.y, 2, r.h - 1, app_colours >= 16 ? 2 : 1);
}

static void draw(CONTROL *c, const GRECT *clip)
{
    GRID *g = G(c);
    GRECT o, in, r, q;
    GRIDCELL *cell, *next;
    int row, col, y, x, r0, r1, c0, c1, faint = app_colours >= 16 ? 8 : 1, many;
    if (!g || (cell = malloc(2 * sizeof *cell)) == NULL)
    {
        return;
    }
    next = cell + 1;
    hold(c);
    ctl_rect(c, &o);
    inside(c, &in);
    r0 = g->row;
    r1 = g->row2;
    c0 = g->col;
    c1 = g->col2;
    many = order(&r0, &r1) + order(&c0, &c1) > 2;
    /* the heads */
    vswr_mode(V, 1);
    if (clip->y < in.y)
    {
        r.x = in.x;
        r.y = o.y;
        r.h = HEADH;
        for (col = g->left; col < g->cols && r.x < clip->x + clip->w; col++, r.x += r.w)
        {
            r.w = wide(g, col);
            if (r.x + r.w > clip->x)
            {
                ask(c, -1, col, cell, 0);
                head(&r, cell, col >= c0 && col <= c1);
            }
        }
        if (r.x < in.x + in.w)
        {
            fill(r.x, o.y, in.x + in.w - r.x, HEADH, app_face);
            line(r.x, o.y + HEADH - 1, in.x + in.w - 1, o.y + HEADH - 1, 1);
        }
        r.x = o.x;
        r.w = in.x - o.x;
        if (r.w)
        {
            *cell->text = 0;
            head(&r, cell, 0);
        }
    }
    if (clip->x < in.x)
    {
        r.x = o.x;
        r.w = in.x - o.x;
        r.h = ROWH;
        for (row = g->top, r.y = in.y; row < g->rows && r.y < clip->y + clip->h; row++, r.y += ROWH)
        {
            if (r.y + ROWH > clip->y)
            {
                ask(c, row, -1, cell, 0);
                head(&r, cell, row >= r0 && row <= r1);
            }
        }
        if (r.y < in.y + in.h)
        {
            fill(o.x, r.y, r.w, in.y + in.h - r.y, app_face);
        }
    }
    /* the cells */
    q = in;
    if (rc_intersect(clip, &q))
    {
        vs_clip(V, 1, &q);
        fill(q.x, q.y, q.w, q.h, app_paper);
        for (row = g->top, y = in.y; row < g->rows && y < q.y + q.h; row++, y += ROWH)
        {
            if (y + ROWH <= q.y)
            {
                continue;
            }
            for (col = g->left, x = in.x; col < g->cols && x < q.x + q.w; x += wide(g, col), col++)
            {
                int w = wide(g, col), more = 0, on = many && row >= r0 && row <= r1 && col >= c0 && col <= c1 && (row != g->row || col != g->col), n, k, ink;
                if (x + w <= q.x && !(col == g->left))
                {
                    /* a long text may reach into what has to be drawn */
                    if (x + w + 40 * app_cw < q.x)
                    {
                        continue;
                    }
                }
                ask(c, row, col, cell, 0);
                n = vqt_width(V, cell->text, strlen(cell->text));
                for (k = col + 1; cell->align == GRID_LEFT && n > w + more - app_cw && k < g->cols && !g->names; k++)
                {
                    ask(c, row, k, next, 0);
                    if (*next->text)
                    {
                        break;
                    }
                    more += wide(g, k);
                }
                ink = cell->color;
                if (on && app_colours < 16)
                {
                    fill(x, y, w - 1, ROWH - 1, 1);
                    ink = 0;
                }
                else if (on || cell->paper)
                {
                    fill(x, y, w - 1, ROWH - 1, on ? 8 : cell->paper);
                }
                vswr_mode(V, 1);
                if (app_colours < 16)
                {
                    vsl_type(V, 3);
                }
                line(x + w - 1, y, x + w - 1, y + ROWH - 1, faint);
                line(x, y + ROWH - 1, x + w - 1, y + ROWH - 1, faint);
                vsl_type(V, 1);
                vswr_mode(V, 2);
                vst_color(V, ink);
                vst_effects(V, cell->style);
                if (*cell->text)
                {
                    text(x + app_cw / 2, y, cell->text, w + more - app_cw + (more ? 0 : app_cw / 2 - 1), cell->align);
                }
                vst_effects(V, 0);
                vst_color(V, 1);
            }
        }
        /* the chosen one */
        vswr_mode(V, 1);
        if (g->typed)
        {
            draw_typed(c);
        }
        else if (g->rows && g->cols)
        {
            place(c, g->row, g->col, &r);
            box(r.x - 1, r.y - 1, r.w + 1, r.h + 1, 1);
            box(r.x, r.y, r.w - 1, r.h - 1, 1);
        }
        vs_clip(V, 1, clip);
    }
    vswr_mode(V, 1);
    line(o.x, o.y, o.x + o.w - 1, o.y, 1);
    if (!(c->flags & CF_BAR))
    {
        box(o.x, o.y, o.w, o.h, 1);
    }
    free(cell);
}

/* the window's scroll bars */
static void bars(CONTROL *c)
{
    GRID *g = G(c);
    int win = c->form ? c->form->win : 0, seen = rows_seen(c), size, at, most;
    if (!win || !(c->flags & CF_BAR))
    {
        return;
    }
    if (win != g->bar_win)
    {
        g->size_v = g->at_v = g->size_h = g->at_h = -1;
        g->bar_win = win;
    }
    size = g->rows > seen ? seen * 1000L / g->rows : 1000;
    size = size < 1 ? 1 : size;
    at = g->rows > seen ? g->top * 1000L / (g->rows - seen) : 0;
    if (size != g->size_v)
    {
        wind_set(win, WF_VSLSIZE, g->size_v = size, 0, 0, 0);
    }
    if (at != g->at_v)
    {
        wind_set(win, WF_VSLIDE, g->at_v = at, 0, 0, 0);
    }
    most = last_left(c);
    size = g->cols > 0 ? (g->cols - most) * 1000L / g->cols : 1000;
    at = most > 0 ? g->left * 1000L / most : 0;
    if (size != g->size_h)
    {
        wind_set(win, WF_HSLSIZE, g->size_h = size, 0, 0, 0);
    }
    if (at != g->at_h)
    {
        wind_set(win, WF_HSLIDE, g->at_h = at, 0, 0, 0);
    }
}

void grid_redraw(CONTROL *c, int row0, int col0, int row1, int col1)
{
    GRID *g = G(c);
    GRECT a, b, o, in;
    int x1, y1;
    if (!g || !c->form || !c->form->win)
    {
        return;
    }
    ctl_rect(c, &o);
    order(&row0, &row1);
    order(&col0, &col1);
    row0 = row0 < g->top && row0 >= 0 ? g->top : row0;
    col0 = col0 < g->left && col0 >= 0 ? g->left : col0;
    if ((row1 < row0 && row1 >= 0) || (col1 < col0 && col1 >= 0))
    {
        return;
    }
    if (row1 > g->top + rows_seen(c) + 1)
    {
        row1 = g->top + rows_seen(c) + 1;
    }
    inside(c, &in);
    place(c, row0 < 0 ? g->top : row0, col0 < 0 ? g->left : col0, &a);
    place(c, row1 < 0 ? g->top : row1, col1 < 0 ? g->left : col1, &b);
    x1 = col1 < 0 ? in.x : b.x + b.w + 1;       /* the frame of the chosen cell reaches over its edge */
    y1 = row1 < 0 ? in.y : b.y + b.h + 1;
    b.x = col0 < 0 ? o.x : a.x - 1;
    b.y = row0 < 0 ? o.y : a.y - 1;
    b.w = x1 - b.x;
    b.h = y1 - b.y;
    if (rc_intersect(&o, &b))
    {
        _form_paint(c->form, &b);
    }
}

/* ---- moving ---- */

static void tell(CONTROL *c)
{
    c->value = G(c)->row;
    if (c->change)
    {
        c->change(c->form, c);
    }
}

/* scrolls. If the window is in front, what stays is copied */
static void scroll(CONTROL *c, int top, int left)
{
    GRID *g = G(c);
    GRECT r, s;
    int was = g->top, left_was = g->left, by, k;
    short w, d;
    g->top = top;
    g->left = left;
    hold(c);
    by = g->top - was;
    if (!by && g->left == left_was)
    {
        return;
    }
    if (c->form->win)
    {
        ctl_rect(c, &r);
        wind_rect(0, WF_WORKXYWH, &s);
        wind_get(0, WF_TOP, &w, &d, &d, &d);
        r.y += HEADH;
        r.h -= HEADH;
        k = (by < 0 ? -by : by) * ROWH;
        if (g->left == left_was && w == c->form->win && r.x >= s.x && r.x + r.w <= s.x + s.w && r.y + r.h <= s.y + s.h && k < r.h && !g->typed)
        {
            s = r;
            s.h -= k;
            s.y += by > 0 ? k : 0;
            wind_update(BEG_UPDATE);
            graf_mouse(M_OFF, NULL);
            vro_scroll(V, &s, 0, by > 0 ? -k : k);
            graf_mouse(M_ON, NULL);
            wind_update(END_UPDATE);
            if (by > 0)
            {
                r.y += r.h - k;
            }
            r.h = k;
            _form_paint(c->form, &r);
            bars(c);
            return;
        }
    }
    ctl_redraw(c);
}

static void see(CONTROL *c, int row, int col)
{
    GRID *g = G(c);
    GRECT in;
    int seen = rows_seen(c), top = g->top, left = g->left, w = 0, i;
    inside(c, &in);
    if (row < top)
    {
        top = row;
    }
    if (row >= top + seen)
    {
        top = row - seen + 1;
    }
    if (col < left)
    {
        left = col;
    }
    for (i = left; i <= col; i++)
    {
        w += wide(g, i);
    }
    while (w > in.w && left < col)
    {
        w -= wide(g, left++);
    }
    if (top != g->top || left != g->left)
    {
        scroll(c, top, left);
    }
}

static int within(int v, int n)
{
    return v >= n ? n - 1 : v < 0 ? 0 : v;
}

/* more: the range grows; else it is one cell */
static void go(CONTROL *c, int row, int col, int more)
{
    GRID *g = G(c);
    int r0 = g->row, r1 = g->row2, c0 = g->col, c1 = g->col2;
    row = within(row, g->rows);
    col = within(col, g->cols);
    if (!g->rows || !g->cols)
    {
        return;
    }
    if (more)
    {
        if (row == r1 && col == c1)
        {
            return;
        }
        g->row2 = row;
        g->col2 = col;
    }
    else
    {
        g->row = g->row2 = row;
        g->col = g->col2 = col;
    }
    order(&r0, &r1);
    order(&c0, &c1);
    grid_redraw(c, r0, c0, r1, c1);
    grid_redraw(c, r0, -1, r1, -1);
    grid_redraw(c, -1, c0, -1, c1);
    see(c, row, col);
    r0 = g->row;
    r1 = g->row2;
    c0 = g->col;
    c1 = g->col2;
    grid_redraw(c, r0, c0, r1, c1);
    grid_redraw(c, r0, -1, r1, -1);
    grid_redraw(c, -1, c0, -1, c1);
    tell(c);
}

/* ---- typing ---- */

const char *grid_typed(CONTROL *c)
{
    return G(c) ? G(c)->typed : NULL;
}

static void typed_again(CONTROL *c)
{
    GRID *g = G(c);
    GRECT r, in;
    inside(c, &in);
    place(c, g->row, g->col, &r);
    r.x--;
    r.y--;
    r.h += 2;
    r.w = in.x + in.w - r.x;
    _form_paint(c->form, &r);
    tell(c);
}

int grid_edit(CONTROL *c, const char *s)
{
    GRID *g = G(c);
    GRIDCELL *q;
    if (!g || !g->put || g->typed || !g->rows || !g->cols || (g->typed = malloc(GRID_TEXT)) == NULL)
    {
        return 0;
    }
    q = NULL;
    if (!s && (q = malloc(sizeof *q)) != NULL)
    {
        ask(c, g->row, g->col, q, 1);
        s = q->text;
    }
    sprintf(g->typed, "%.250s", s ? s : "");
    free(q);
    g->at = strlen(g->typed);
    g->off = g->pointed = 0;
    g->row2 = g->row;
    g->col2 = g->col;
    see(c, g->row, g->col);
    typed_again(c);
    return 1;
}

int grid_stop(CONTROL *c, int keep)
{
    GRID *g = G(c);
    char *s;
    if (!g || !g->typed)
    {
        return 1;
    }
    s = g->typed;
    if (keep && !g->put(c, g->row, g->col, s))
    {
        return 0;
    }
    g->typed = NULL;
    free(s);
    if (c->form->win)
    {
        typed_again(c);
    }
    return 1;
}

static void put_in(GRID *g, const char *s)
{
    int n = strlen(s), all = strlen(g->typed);
    if (all + n < GRID_TEXT - 4)
    {
        memmove(g->typed + g->at + n, g->typed + g->at, all - g->at + 1);
        memcpy(g->typed + g->at, s, n);
        g->at += n;
    }
}

static void take_out(GRID *g, int at, int n)
{
    memmove(g->typed + at, g->typed + at + n, strlen(g->typed + at + n) + 1);
}

/* 1: the key was for the cell that is typed into, and typing goes on */
static int type(CONTROL *c, int k, int ch)
{
    GRID *g = G(c);
    char b[2];
    int all = strlen(g->typed);
    if (k == 0x4b && g->at > 0)
    {
        g->at--;
    }
    else if (k == 0x4d && g->at < all)
    {
        g->at++;
    }
    else if (k == 0x47)
    {
        g->at = g->at ? 0 : all;
    }
    else if (ch == 8 && g->at > 0)
    {
        take_out(g, --g->at, 1);
    }
    else if (ch == 127 && g->at < all)
    {
        take_out(g, g->at, 1);
    }
    else if (ch >= 32 && ch != 127)
    {
        b[0] = ch;
        b[1] = 0;
        put_in(g, b);
    }
    else if (k != 0x4b && k != 0x4d && ch != 8 && ch != 127)
    {
        return 0;
    }
    g->pointed = 0;
    typed_again(c);
    return 1;
}

static void key(CONTROL *c, int ks)
{
    GRID *g = G(c);
    int k = c->form->keycode >> 8 & 255, ch = c->form->keycode & 255, more = (ks & 3) != 0, row, col, page = rows_seen(c) - 1;
    if (!g || !g->rows || !g->cols)
    {
        return;
    }
    if (g->typed)
    {
        if (ch == 27)
        {
            grid_stop(c, 0);
            return;
        }
        if (type(c, k, ch) || !grid_stop(c, 1))
        {
            return;
        }
        more = 0;
        ks = ch == 9 ? ks : 0;
    }
    row = more ? g->row2 : g->row;
    col = more ? g->col2 : g->col;
    page = page < 1 ? 1 : page;
    if (k == 0x48)
    {
        row--;
    }
    else if (k == 0x50 || ch == 13)
    {
        row++;
        more = ch == 13 ? 0 : more;
        col = ch == 13 ? g->col : col;
    }
    else if (k == 0x4b)
    {
        col--;
    }
    else if (k == 0x4d)
    {
        col++;
    }
    else if (ch == 9)
    {
        col = g->col + (ks & 3 ? -1 : 1);
        row = g->row;
        more = 0;
        if (col >= g->cols && row + 1 < g->rows)
        {
            col = 0;
            row++;
        }
    }
    else if (k == 0x49 || k == 0x51)            /* page up and down, where there are such keys */
    {
        row += k == 0x49 ? -page : page;
    }
    else if (k == 0x47)
    {
        row = more ? g->rows - 1 : 0;
        col = 0;
        more = 0;
    }
    else if (k == 0x3c || k == 0x52 && !ch)     /* F2 */
    {
        grid_edit(c, NULL);
        return;
    }
    else if (ch >= 32 && ch != 127 && g->put)
    {
        char b[2];
        b[0] = ch;
        b[1] = 0;
        grid_edit(c, b);
        return;
    }
    else
    {
        return;
    }
    go(c, row, col, more);
}

/* ---- the mouse ---- */

int grid_at(CONTROL *c, int x, int y, int *row, int *col)
{
    GRID *g = G(c);
    int w;
    if (!g)
    {
        return 0;
    }
    *row = y < HEADH ? -1 : g->top + (y - HEADH) / ROWH;
    x -= head_wide(g);
    *col = -1;
    if (x >= 0)
    {
        for (*col = g->left; *col < g->cols && x >= (w = wide(g, *col)); ++*col)
        {
            x -= w;
        }
    }
    return *row < g->rows && *col < g->cols;
}

/* the right edge of a column's head: 1, and which */
static int at_edge(CONTROL *c, int x, int *col)
{
    GRID *g = G(c);
    int i, e = head_wide(g);
    for (i = g->left; i < g->cols && e < x + 4; i++)
    {
        e += wide(g, i);
        if (e >= x - 3 && e <= x + 3)
        {
            *col = i;
            return 1;
        }
    }
    return 0;
}

static void widen(CONTROL *c, int col)
{
    FORM *f = c->form;
    GRID *g = G(c);
    int from = f->x, was = g->width[col], n;
    wind_update(BEG_MCTRL);
    while (form_drag(f))
    {
        n = was + (int)(f->x - from + (f->x > from ? app_cw / 2 : -app_cw / 2)) / app_cw;
        n = n < 1 ? 1 : n > 80 ? 80 : n;
        if (n != g->width[col])
        {
            g->width[col] = n;
            ctl_redraw(c);
        }
    }
    wind_update(END_MCTRL);
    tell(c);
}

static void click(CONTROL *c)
{
    GRID *g = G(c);
    FORM *f = c->form;
    GRECT o;
    int row, col, x = f->x, y = f->y, there, k, r0, c0, twice = f->clicks > 1;
    char t[40];
    if (!g)
    {
        return;
    }
    there = grid_at(c, x, y, &row, &col);
    ctl_rect(c, &o);
    if (row < 0 && col >= 0 && at_edge(c, x, &k))
    {
        widen(c, k);
        return;
    }
    if (!there)
    {
        return;
    }
    if (g->typed && row == g->row && col == g->col)
    {
        return;
    }
    if (g->typed && row >= 0 && col >= 0 && grid_point && grid_point(c, g->typed, row, col, row, col, t))
    {
        r0 = row;
        c0 = col;
        if (g->pointed && g->point + g->pointed == g->at)       /* another one instead */
        {
            take_out(g, g->point, g->pointed);
            g->at = g->point;
        }
        wind_update(BEG_MCTRL);
        do
        {
            if (!grid_at(c, f->x, f->y, &row, &col) || row < 0 || col < 0 || !grid_point(c, g->typed, r0, c0, row, col, t))
            {
                continue;
            }
            if (g->pointed)
            {
                take_out(g, g->point, g->pointed);
                g->at = g->point;
            }
            g->point = g->at;
            put_in(g, t);
            g->pointed = g->at - g->point;
            typed_again(c);
        }
        while (form_drag(f));
        wind_update(END_MCTRL);
        return;
    }
    if (g->typed && !grid_stop(c, 1))
    {
        return;
    }
    if (row < 0 || col < 0)                     /* a head: all of the row or column */
    {
        grid_select(c, row < 0 ? 0 : row, col < 0 ? 0 : col, row < 0 ? g->rows - 1 : row, col < 0 ? g->cols - 1 : col);
        tell(c);
        return;
    }
    if (twice && row == g->row && col == g->col)
    {
        if (g->put)
        {
            grid_edit(c, NULL);
        }
        else if (c->click)
        {
            c->click(f, c);
        }
        return;
    }
    go(c, row, col, _form_shift & 3);
    wind_update(BEG_MCTRL);
    while (form_drag(f))
    {
        GRECT in;
        inside(c, &in);
        x = o.x + f->x;
        y = o.y + f->y;
        grid_at(c, f->x, f->y, &row, &col);
        if (y < in.y)
        {
            row = g->top - 1;
        }
        else if (y >= in.y + in.h)
        {
            row = g->top + rows_seen(c);
        }
        if (x < in.x)
        {
            col = g->left - 1;
        }
        go(c, row, col, 1);
    }
    wind_update(END_MCTRL);
}

/* ---- what programs call ---- */

void grid_source(CONTROL *c, GRID_GET get, GRID_PUT put)
{
    if (G(c))
    {
        G(c)->get = get;
        G(c)->put = put;
    }
}

void grid_size(CONTROL *c, int rows, int cols)
{
    GRID *g = G(c);
    unsigned char *w;
    char b[8];
    int i;
    if (!g || (w = malloc(cols + 1)) == NULL)
    {
        return;
    }
    for (i = 0; i < cols; i++)
    {
        w[i] = i < g->cols ? g->width[i] : g->cols ? g->width[g->cols - 1] : 9;
    }
    free(g->width);
    g->width = w;
    g->cols = cols;
    if (g->heads && rows != g->rows)
    {
        i = sprintf(b, "%d", rows);
        g->heads = i < 3 ? 3 : i;
    }
    g->rows = rows;
    g->row = within(g->row, rows);
    g->row2 = within(g->row2, rows);
    g->col = within(g->col, cols);
    g->col2 = within(g->col2, cols);
}

void grid_set_width(CONTROL *c, int col, int letters)
{
    GRID *g = G(c);
    letters = letters > 200 ? 200 : letters < 0 ? 0 : letters;
    if (g && col == -1)
    {
        g->heads = letters;
    }
    else if (g && col >= 0 && col < g->cols)
    {
        g->width[col] = letters < 1 ? 1 : letters;
    }
}

int grid_width(CONTROL *c, int col)
{
    GRID *g = G(c);
    return !g ? 0 : col == -1 ? g->heads : col >= 0 && col < g->cols ? g->width[col] : 0;
}

void grid_goto(CONTROL *c, int row, int col)
{
    if (G(c) && c->form && c->form->win)
    {
        go(c, row, col, 0);
    }
    else if (G(c))
    {
        G(c)->row = G(c)->row2 = within(row, G(c)->rows);
        G(c)->col = G(c)->col2 = within(col, G(c)->cols);
        c->value = G(c)->row;
    }
}

void grid_select(CONTROL *c, int row0, int col0, int row1, int col1)
{
    GRID *g = G(c);
    if (g)
    {
        g->row = within(row0, g->rows);
        g->col = within(col0, g->cols);
        g->row2 = within(row1, g->rows);
        g->col2 = within(col1, g->cols);
        c->value = g->row;
        ctl_redraw(c);
    }
}

void grid_where(CONTROL *c, int *row, int *col)
{
    *row = G(c) ? G(c)->row : 0;
    *col = G(c) ? G(c)->col : 0;
}

void grid_range(CONTROL *c, int *row0, int *col0, int *row1, int *col1)
{
    GRID *g = G(c);
    *row0 = *row1 = *col0 = *col1 = 0;
    if (g)
    {
        *row0 = g->row;
        *row1 = g->row2;
        *col0 = g->col;
        *col1 = g->col2;
        order(row0, row1);
        order(col0, col1);
    }
}

/* "100 26 9", or "Name:14\nPrice:8>" */
static void setup(CONTROL *c, const char *s)
{
    GRID *g = G(c);
    int rows, cols = 0, i, n[3];
    const char *p;
    free(g->names);
    g->names = NULL;
    if (strchr(s, ':'))
    {
        for (p = s; *p; p += strcspn(p, "\n"), p += *p != 0)
        {
            cols++;
        }
        g->names = malloc(strlen(s) + 1);
        if (g->names)
        {
            strcpy(g->names, s);
        }
        grid_size(c, g->rows, cols);
        for (p = s, i = 0; i < cols; i++, p += strcspn(p, "\n") + 1)
        {
            const char *q = p + strcspn(p, ":\n");
            grid_set_width(c, i, *q == ':' ? atoi(q + 1) : 10);
        }
        return;
    }
    n[0] = 100;
    n[1] = 26;
    n[2] = 9;
    for (p = s, i = 0; i < 3 && *p; i++)
    {
        n[i] = atoi(p);
        p += strcspn(p, " \n");
        p += *p != 0;
    }
    rows = n[0];
    g->heads = 3;
    g->rows = -1;
    grid_size(c, rows, n[1]);
    for (i = 0; i < n[1]; i++)
    {
        grid_set_width(c, i, n[2]);
    }
}

long _grid_object(CONTROL *c, int what, void *p)
{
    GRID *g = G(c);
    const short *m = p;
    int seen;
    if (!g && what != O_MAKE)
    {
        return 0;
    }
    switch (what)
    {
        case O_MAKE:
            c->data = calloc(1, sizeof(GRID));
            if (c->data)
            {
                setup(c, c->text);
            }
            break;
        case O_TEXT:
            setup(c, p);
            break;
        case O_FREE:
            free(g->width);
            free(g->names);
            free(g->typed);
            free(g);
            c->data = NULL;
            break;
        case O_DRAW:
            draw(c, p);
            bars(c);
            break;
        case O_CLICK:
            click(c);
            break;
        case O_KEY:
            key(c, *(int *)p);
            break;
        case O_VALUE:
            grid_goto(c, c->value, g->col);
            break;
        case O_SCROLL:
            seen = rows_seen(c);
            if (m[0] == WM_VSLID)
            {
                scroll(c, g->rows > seen ? (int)((long)(g->rows - seen) * m[1] / 1000) : 0, g->left);
            }
            else if (m[0] == WM_HSLID)
            {
                scroll(c, g->top, (int)((last_left(c) * (long)m[1] + 500) / 1000));
            }
            else
            {
                static const char dy[] = { 2, 3, -1, 1, 0, 0, 0, 0 }, dx[] = { 0, 0, 0, 0, -4, 4, -1, 1 };
                int d = m[1] & 7;
                scroll(c, g->top + (dy[d] == 2 ? 1 - seen : dy[d] == 3 ? seen - 1 : dy[d]), g->left + dx[d]);
            }
            break;
    }
    return 0;
}
