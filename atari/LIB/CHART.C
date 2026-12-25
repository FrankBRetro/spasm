/* see chart.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <chart.h>
#include <stdio.h>
#include <string.h>

static CHARTTEXT write_;

static char *words(long v, int brief, char *b)
{
    if (write_)
    {
        return write_(v, brief, b);
    }
    sprintf(b, "%ld", v);
    return b;
}

static void hit(CHART *t, int x, int y, int w, int h, int item)
{
    if (t && t->n < 80)
    {
        t->hit[t->n].x = x;
        t->hit[t->n].y = y;
        t->hit[t->n].w = w;
        t->hit[t->n].h = h;
        t->hit[t->n++].item = item;
    }
}

int chart_at(CHART *t, int x, int y)
{
    int i;
    for (i = 0; i < t->n; i++)
    {
        if (x >= t->hit[i].x && x < t->hit[i].x + t->hit[i].w && y >= t->hit[i].y && y < t->hit[i].y + t->hit[i].h)
        {
            return t->hit[i].item;
        }
    }
    return -1;
}

void chart_color(int i, short *color, short *pattern)
{
    static const char many[] = { BLUE, RED, GREEN, YELLOW, MAGENTA, CYAN, DARK_YELLOW, DARK_BLUE, DARK_GREEN, DARK_RED, DARK_MAGENTA, DARK_CYAN, LIGHT_GREY, DARK_GREY };
    static const char few[] = { SOLID, 4, 2, 6, 1, 8, 3, 7, 5 };
    i = i < 0 ? -i : i;
    if (app_colours >= 16)
    {
        *color = many[i % 14];
        *pattern = i / 14 % 3 ? i / 14 % 3 * 3 : SOLID;
    }
    else if (app_colours >= 4)                  /* ST medium: red, green and black, each in several patterns */
    {
        *color = i % 3 == 0 ? RED : i % 3 == 1 ? GREEN : BLACK;
        *pattern = few[i / 3 % 9];
    }
    else
    {
        *color = BLACK;
        *pattern = few[i % 9];
    }
}

void chart_swatch(int x, int y, int w, int h, int color, int pattern)
{
    draw_color(color);
    draw_pattern(pattern);
    draw_box(x, y, w, h);
    draw_pattern(SOLID);
    draw_color(BLACK);
    draw_frame(x, y, w, h);
}

/* cut to w dots */
static void text(int x, int y, const char *s, int w, int right)
{
    int n = strlen(s), wide;
    while (n > 0 && draw_textn_width(s, n) > w)
    {
        n--;
    }
    wide = draw_textn_width(s, n);
    draw_textn(right ? x + w - wide : x, y, s, n);
}

static int few(void)
{
    return app_colours < 16;
}

/* so much of a room */
static int part(long v, long all, int room)
{
    return all <= 0 ? 0 : (int)((double)v * room / all + .5);
}

/* dots of ST medium are twice as high as wide */
static int tall(void)
{
    GRECT r;
    wind_rect(0, WF_CURRXYWH, &r);
    return r.w >= 2 * r.h + r.h / 2;
}

/* ---- a pie ---- */

/* of degrees, times 1000: near enough to place things */
static int sine(int a)
{
    int neg = 0;
    long k;
    a %= 360;
    if (a >= 180)
    {
        a -= 180;
        neg = 1;
    }
    k = (long)a * (180 - a);                    /* Bhaskara's */
    k = 4000L * k / (40500 - k);
    return neg ? -(int)k : (int)k;
}

void chart_pie(CHART *t, int w, int h, const CHARTITEM *it, int n, CHARTTEXT write)
{
    int ch = draw_text_height(), cw = draw_text_width("n"), row = ch + 3, lx, ly, lw, lh, pw, ph, d, dy, x, y, i, a, b, beside, cols = 1;
    long all = 0, before = 0;
    char s[60], v[24];
    write_ = write;
    if (t)
    {
        t->n = 0;
    }
    for (i = 0; i < n; i++)
    {
        all += it[i].value > 0 ? it[i].value : 0;
    }
    if (all <= 0)
    {
        return;
    }
    lw = 32 * cw;
    beside = w > lw + 10 * ch;
    if (beside)
    {
        pw = w - lw;
        ph = h;
        lx = pw;
        ly = ch / 2;
        lh = h - ly;
    }
    else                                        /* the list is below, in columns */
    {
        cols = w / (26 * cw);
        cols = cols < 1 ? 1 : cols > 3 ? 3 : cols;
        lh = (n + cols - 1) / cols * row + ch / 2;
        lh = lh > h / 2 ? h / 2 : lh;
        pw = w;
        ph = h - lh;
        lx = 0;
        ly = ph;
        lw = w;
    }
    d = pw - 8 * cw;
    dy = ph - 3 * ch;
    if (tall())
    {
        d = d > 2 * dy ? 2 * dy : d;
        dy = d / 2;
    }
    else
    {
        d = d > dy ? dy : d;
        dy = d;
    }
    x = (pw - d) / 2;
    y = (ph - dy) / 2;
    for (i = 0; i < n && d > 8; i++)
    {
        if (it[i].value <= 0)
        {
            continue;
        }
        a = part(before, all, 360);
        before += it[i].value;
        b = part(before, all, 360);
        if (b <= a)
        {
            continue;                           /* less than a degree */
        }
        draw_color(it[i].color);
        draw_pattern(it[i].pattern);
        draw_slice(x, y, d, dy, a, b);
        draw_pattern(SOLID);
        draw_color(BLACK);
        {
            int k = (a + b) / 2, sn, cs;
            sn = sine(k);
            cs = sine(k + 90);
            if (b - a >= 18)
            {
                sprintf(s, "%d%%", part(it[i].value, all, 100));
                draw_text(x + d / 2 + (d / 2 + 2 * cw) * sn / 1000 - draw_text_width(s) / 2, y + dy / 2 - (dy / 2 + ch * 3 / 4) * cs / 1000 - ch / 2, s);
            }
            sn = sine(a);
            cs = sine(a + 90);
            draw_line(x + d / 2, y + dy / 2, x + d / 2 + d / 2 * sn / 1000, y + dy / 2 - dy / 2 * cs / 1000);
        }
    }
    draw_ring(x, y, d, dy);
    for (i = 0; i < n; i++)
    {
        int cx = lx + i % cols * (lw / cols), cy = ly + i / cols * row, wide = lw / cols - cw;
        if (cy + row > ly + lh)
        {
            break;
        }
        chart_swatch(cx + 2, cy + 1, 2 * cw, ch - 1, it[i].color, it[i].pattern);
        sprintf(s, "%s %3d%%", words(it[i].value, 0, v), part(it[i].value, all, 100));
        text(cx, cy, s, wide, 1);
        text(cx + 3 * cw, cy, it[i].name, wide - 4 * cw - draw_text_width(s), 0);
        hit(t, cx, cy, wide, row, i);
    }
}

/* ---- bars ---- */

void chart_bars(CHART *t, int w, int h, const CHARTITEM *it, int n, CHARTTEXT write)
{
    int ch = draw_text_height(), cw = draw_text_width("n"), names = 0, values = 0, row, i, x, room, k;
    long most = 1;
    char v[28];
    write_ = write;
    if (t)
    {
        t->n = 0;
    }
    for (i = 0; i < n; i++)
    {
        k = draw_text_width(it[i].name);
        names = k > names ? k : names;
        k = draw_text_width(words(it[i].value, 0, v));
        values = k > values ? k : values;
        most = it[i].value > most ? it[i].value : most;
        most = it[i].mark > most ? it[i].mark : most;
    }
    names = names > w / 3 ? w / 3 : names;
    x = names + 2 * cw;
    room = w - x - values - 2 * cw;
    if (!n || room < 10)
    {
        return;
    }
    row = (h - 4) / n;
    row = row > 2 * ch + 6 ? 2 * ch + 6 : row < ch + 2 ? ch + 2 : row;
    for (i = 0; i < n; i++)
    {
        int y = 2 + i * row, long_ = part(it[i].value, most, room), over = it[i].mark > 0 && it[i].value > it[i].mark;
        if (y + row > h)
        {
            break;
        }
        draw_color(BLACK);
        text(cw / 2, y + (row - ch) / 2, it[i].name, names, 1);
        if (long_ > 0)
        {
            chart_swatch(x, y + 2, long_, row - 4, it[i].color, it[i].pattern);
        }
        if (it[i].mark > 0)
        {
            k = x + part(it[i].mark, most, room);
            draw_color(few() ? BLACK : RED);
            draw_box(k, y, 2, row);
        }
        draw_color(over && !few() ? RED : BLACK);
        draw_style(over ? BOLD : PLAIN);
        words(it[i].value, 0, v);
        text(x + room, y + (row - ch) / 2, v, values + cw, 1);
        draw_style(PLAIN);
        hit(t, 0, y, w, row, i);
    }
    draw_color(BLACK);
    draw_line(x - 1, 2, x - 1, 2 + i * row);
}

/* ---- columns ---- */

static long step_for(long most, int lines)      /* 1, 2 or 5 and noughts, so that at most so many lines are needed */
{
    long s = 1;
    int k = 0;
    while (most / s >= lines && s < 500000000L)
    {
        s = k % 3 == 1 ? s / 2 * 5 : s * 2;     /* 1 2 5 10 20 50 */
        k++;
    }
    return s;
}

void chart_columns(CHART *t, int w, int h, const CHARTITEM *it, int n, int columns, long (*value)(int item, int column), char *(*label)(int column, char *buf), const long *line, const char *line_name, CHARTTEXT write)
{
    int ch = draw_text_height(), cw = draw_text_width("n"), x, y, wide, high, i, c, each, bar, left = 0, k, per, rows, every, px = 0, py = 0;
    long most = 0, v, step;
    char b[28];
    write_ = write;
    if (t)
    {
        t->n = 0;
    }
    if (columns < 1)
    {
        return;
    }
    for (c = 0; c < columns; c++)
    {
        for (v = 0, i = 0; i < n; i++)
        {
            v += value(i, c);
        }
        most = v > most ? v : most;
        most = line && line[c] > most ? line[c] : most;
    }
    most = most < 1 ? 1 : most;
    per = w / (16 * cw);
    per = per < 1 ? 1 : per;
    rows = (n + (line ? 1 : 0) + per - 1) / per;
    rows = rows * (ch + 2) > h / 3 ? h / 3 / (ch + 2) : rows;
    high = h - rows * (ch + 2) - 2 * ch - 8;
    if (high < 2 * ch)
    {
        return;
    }
    step = step_for(most, high / (ch + 4));
    most = (most + step - 1) / step * step;
    for (v = 0; v <= most; v += step)
    {
        k = draw_text_width(words(v, 1, b));
        left = k > left ? k : left;
    }
    x = left + cw + 3;
    y = ch / 2 + 2;
    wide = w - x - cw;
    for (v = 0; v <= most; v += step)
    {
        k = y + high - part(v, most, high);
        draw_color(few() ? BLACK : LIGHT_GREY);
        draw_dash(few() ? 2 : 0);
        draw_line(x, k, x + wide - 1, k);
        draw_dash(0);
        draw_color(BLACK);
        text(3, k - ch / 2, words(v, 1, b), left, 1);
    }
    each = wide / columns;
    bar = each * 2 / 3;
    bar = bar < 1 ? 1 : bar > 5 * ch ? 5 * ch : bar;
    for (k = 0, c = 0; label && c < columns; c++)
    {
        i = draw_text_width(label(c, b));
        k = i > k ? i : k;
    }
    every = each > 0 ? (k + cw + each - 1) / each : columns;
    every = every < 1 ? 1 : every;
    for (c = 0; c < columns; c++)
    {
        int cx = x + c * each + (each - bar) / 2, from = y + high;
        long sum = 0;
        for (i = 0; i < n; i++)
        {
            v = value(i, c);
            if (v > 0)
            {
                int to;
                sum += v;
                to = y + high - part(sum, most, high);
                if (to < from)
                {
                    chart_swatch(cx, to, bar, from - to + 1, it[i].color, it[i].pattern);
                }
                from = to;
            }
        }
        if (label && c % every == 0)
        {
            label(c, b);
            draw_text(x + c * each + each / 2 - draw_text_width(b) / 2, y + high + 3, b);
        }
        hit(t, x + c * each, y, each, high + ch, c);
    }
    draw_color(BLACK);
    draw_line(x, y, x, y + high);
    draw_line(x, y + high, x + wide - 1, y + high);
    for (c = 0; line && c < columns; c++)
    {
        int nx = x + c * each + each / 2, ny = y + high - part(line[c], most, high);
        draw_color(few() ? BLACK : DARK_GREEN);
        draw_width(3);
        if (c)
        {
            draw_line(px, py, nx, ny);
        }
        draw_width(1);
        draw_box(nx - 2, ny - 2, 5, 5);
        px = nx;
        py = ny;
    }
    for (i = 0; i < n + (line ? 1 : 0); i++)    /* what the colours are. The line's name takes the last place if there is not room for all */
    {
        int what = i;
        int lx = i % per * (w / per) + 4, ly = h - rows * (ch + 2) + i / per * (ch + 2);
        if (i / per >= rows)
        {
            break;
        }
        if (line && (long)rows * per <= n && i == rows * per - 1)
        {
            what = n;
        }
        if (what < n)
        {
            chart_swatch(lx, ly + 1, 2 * cw, ch - 1, it[what].color, it[what].pattern);
        }
        else
        {
            draw_color(few() ? BLACK : DARK_GREEN);
            draw_box(lx, ly + ch / 2 - 1, 2 * cw, 3);
        }
        draw_color(BLACK);
        text(lx + 3 * cw, ly, what < n ? it[what].name : line_name, w / per - 4 * cw, 0);
    }
}
