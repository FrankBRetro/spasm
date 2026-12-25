/* Pictures: icons and other small .IMG files, dot by dot. One at a time, in a window of its own.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "ide.h"
#include <image.h>
#include <draw.h>
#include <toolbar.h>
#include <easy.h>

#define MOST 128                                /* dots each way */
enum { T_PEN, T_LINE, T_BOX, T_FILLED, T_FILL, T_PICK };

static char *dots, *before;                     /* a colour for each; and as they were, for Undo */
static int  wide, high, dirty, tool, pen = 1;
static char path[130];

static int bigger(int a, int b)
{
    return a > b ? a : b;
}

static void title(void)
{
    char b[80];
    sprintf(b, "%s%.40s", dirty ? "*" : "", *path ? leaf(path) : "Picture");
    form_title(&frm_picture, b);
    sprintf(b, "%d x %d dots", wide, high);
    ctl_set_text(&picture_where, b);
}

/* how big one dot is */
static int cell(void)
{
    GRECT r;
    int a, b;
    ctl_rect(&picture_dots, &r);
    a = (r.w - 1) / wide;
    b = (r.h - 1) / high;
    a = a < b ? a : b;
    return a > 16 ? 16 : a < 1 ? 1 : a;
}

static void show(void)
{
    ctl_redraw(&picture_dots);
    ctl_redraw(&picture_real);
}

static void keep(void)
{
    memcpy(before, dots, (long)wide * high);
}

static void changed(void)
{
    if (!dirty)
    {
        dirty = 1;
        title();
    }
    ctl_enable(&picture_undo, 1);
    show();
}

/* ---- drawing it ---- */

void pic_draw(FORM *f, CONTROL *c)
{
    int x, y, w, h, x0, y0, x1, y1, z = cell(), n;
    (void)f;
    (void)c;
    if (!dots)
    {
        return;
    }
    draw_area(&x, &y, &w, &h);
    x0 = x < 0 ? 0 : x / z;
    y0 = y < 0 ? 0 : y / z;
    x1 = (x + w) / z + 1;
    y1 = (y + h) / z + 1;
    x1 = x1 > wide ? wide : x1;
    y1 = y1 > high ? high : y1;
    for (y = y0; y < y1; y++)
    {
        const char *p = dots + (long)y * wide;
        for (x = x0; x < x1; x += n)
        {
            for (n = 1; x + n < x1 && p[x + n] == p[x]; n++)
            {
            }
            draw_color(p[x]);
            draw_box(x * z, y * z, n * z, z);
        }
    }
    draw_color(z > 4 && app_colours >= 16 ? LIGHT_GREY : BLACK);
    if (z > 4 && app_colours >= 4)
    {
        for (x = x0; x <= x1; x++)
        {
            draw_line(x * z, y0 * z, x * z, y1 * z);
        }
        for (y = y0; y <= y1; y++)
        {
            draw_line(x0 * z, y * z, x1 * z, y * z);
        }
    }
    draw_color(BLACK);
    draw_frame(0, 0, wide * z + 1, high * z + 1);
}

void pic_colours(FORM *f, CONTROL *c)
{
    GRECT r;
    int i;
    (void)f;
    ctl_rect(c, &r);
    for (i = 0; i < 16; i++)
    {
        int w = r.w / 2, h = r.h / 8, x = (i & 1) * w, y = i / 2 * h;
        draw_color(i);
        draw_box(x + 2, y + 2, w - 4, h - 4);
        draw_color(BLACK);
        draw_frame(x + 2, y + 2, w - 4, h - 4);
        if (i == pen)
        {
            draw_frame(x, y, w, h);
            draw_frame(x + 1, y + 1, w - 2, h - 2);
        }
    }
}

/* all that has the colour there and is connected gets another one */
static void fill(char *d, int x, int y, int color)
{
    int from = d[(long)y * wide + x], k;
    long n = 0, i = 0;
    short *q;
    if (from == color || (q = malloc((long)wide * high * 2)) == NULL)
    {
        return;
    }
    d[(long)y * wide + x] = color;
    q[n++] = y * wide + x;
    while (i < n)
    {
        int at = q[i++], ax = at % wide, ay = at / wide;
        for (k = 0; k < 4; k++)
        {
            int nx = ax + (k == 0) - (k == 1), ny = ay + (k == 2) - (k == 3);
            long to = (long)ny * wide + nx;
            if (nx >= 0 && nx < wide && ny >= 0 && ny < high && d[to] == from)
            {
                d[to] = color;
                q[n++] = to;
            }
        }
    }
    free(q);
}

/* as it will look: as a picture, and as an icon, where white that reaches the edge is nothing */
void pic_real(FORM *f, CONTROL *c)
{
    GRECT r;
    char *t;
    int x, y, n, k;
    (void)f;
    if (!dots || (t = malloc((long)wide * high)) == NULL)
    {
        return;
    }
    memcpy(t, dots, (long)wide * high);
    ctl_rect(c, &r);
    draw_color(app_colours < 16 ? WHITE : LIGHT_GREY);
    draw_box(0, r.h / 2, r.w, r.h - r.h / 2);
    for (k = 0; k < 2; k++)
    {
        int left = (r.w - wide) / 2, top = k * r.h / 2 + (r.h / 2 - high) / 2;
        if (high > r.h / 2)
        {
            top = 0;
            if (k)
            {
                break;
            }
        }
        for (y = 0; y < high && k; y++)
        {
            for (x = 0; x < wide; x++)
            {
                if ((x == 0 || y == 0 || x == wide - 1 || y == high - 1) && !t[(long)y * wide + x])
                {
                    fill(t, x, y, 16);
                }
            }
        }
        left = bigger(left, 0);
        for (y = 0; y < high; y++)
        {
            const char *p = t + (long)y * wide;
            for (x = 0; x < wide; x += n)
            {
                for (n = 1; x + n < wide && p[x + n] == p[x]; n++)
                {
                }
                if (p[x] < 16)
                {
                    draw_color(p[x]);
                    draw_box(left + x, top + y, n, 1);
                }
            }
        }
    }
    free(t);
}

/* ---- the tools ---- */

static void dot(int x, int y)
{
    if (x >= 0 && x < wide && y >= 0 && y < high)
    {
        dots[(long)y * wide + x] = pen;
    }
}

static void line(int x0, int y0, int x1, int y1)
{
    int dx = abs(x1 - x0), dy = abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx - dy, e2;
    for (;;)
    {
        dot(x0, y0);
        if (x0 == x1 && y0 == y1)
        {
            return;
        }
        e2 = 2 * e;
        if (e2 > -dy)
        {
            e -= dy;
            x0 += sx;
        }
        if (e2 < dx)
        {
            e += dx;
            y0 += sy;
        }
    }
}

static void shape(int x0, int y0, int x1, int y1)
{
    int y;
    if (tool == T_LINE)
    {
        line(x0, y0, x1, y1);
        return;
    }
    for (y = y0 < y1 ? y0 : y1; y <= bigger(y0, y1); y++)
    {
        if (tool == T_FILLED || y == y0 || y == y1)
        {
            line(x0, y, x1, y);
        }
        else
        {
            dot(x0, y);
            dot(x1, y);
        }
    }
}

/* only the part between two dots again */
static void part(int x0, int y0, int x1, int y1)
{
    GRECT r, a;
    int z = cell(), x = x0 < x1 ? x0 : x1, y = y0 < y1 ? y0 : y1;
    ctl_rect(&picture_dots, &r);
    a.x = r.x + x * z;
    a.y = r.y + y * z;
    a.w = (abs(x1 - x0) + 1) * z + 1;
    a.h = (abs(y1 - y0) + 1) * z + 1;
    if (rc_intersect(&r, &a))
    {
        _form_paint(&frm_picture, &a);
    }
}

static void choose_pen(int n)
{
    pen = n;
    ctl_redraw(&picture_colours);
}

void pic_click(FORM *f, CONTROL *c)
{
    int z = cell(), x = f->x / z, y = f->y / z, x0 = x, y0 = y, ox = x, oy = y;
    char b[40];
    (void)c;
    if (x < 0 || y < 0 || x >= wide || y >= high)
    {
        return;
    }
    if (tool == T_PICK)
    {
        choose_pen(dots[(long)y * wide + x]);
        return;
    }
    keep();
    if (tool == T_FILL)
    {
        fill(dots, x, y, pen);
        changed();
        return;
    }
    wind_update(BEG_MCTRL);
    dot(x, y);
    part(x, y, x, y);
    while (form_drag(f))
    {
        x = f->x < 0 ? 0 : f->x / z;
        y = f->y < 0 ? 0 : f->y / z;
        x = x >= wide ? wide - 1 : x;
        y = y >= high ? high - 1 : y;
        if (x == ox && y == oy)
        {
            continue;
        }
        if (tool == T_PEN)
        {
            line(ox, oy, x, y);
            part(ox, oy, x, y);
        }
        else
        {
            memcpy(dots, before, (long)wide * high);
            shape(x0, y0, x, y);
            part(x0, y0, ox, oy);
            part(x0, y0, x, y);
            sprintf(b, "%d x %d dots", abs(x - x0) + 1, abs(y - y0) + 1);
            ctl_set_text(&picture_where, b);
        }
        ox = x;
        oy = y;
    }
    wind_update(END_MCTRL);
    changed();
    title();
}

void pic_colour(FORM *f, CONTROL *c)
{
    GRECT r;
    int i;
    ctl_rect(c, &r);
    i = f->x / (r.w / 2) + f->y / (r.h / 8) * 2;
    if (i >= 0 && i < 16)
    {
        choose_pen(i);
    }
}

void pic_tool(FORM *f, CONTROL *c)
{
    (void)f;
    tool = ctl_value(c);
}

void pic_undo(FORM *f, CONTROL *c)
{
    char *t = dots;
    (void)f;
    (void)c;
    if (!(picture_undo.flags & CF_DISABLED))
    {
        dots = before;                          /* once more: undoes the undo */
        before = t;
        changed();
    }
}

/* another size: what fits stays. 0: no memory */
static int resize(int w, int h, const char *from)
{
    char *a = calloc(h, w), *b = calloc(h, w);
    int y;
    if (!a || !b)
    {
        free(a);
        free(b);
        return 0;
    }
    for (y = 0; from && y < h && y < high; y++)
    {
        memcpy(a + (long)y * w, from + (long)y * wide, w < wide ? w : wide);
    }
    free(dots);
    free(before);
    dots = a;
    before = b;
    wide = w;
    high = h;
    ctl_enable(&picture_undo, 0);
    return 1;
}

static void turn(int how)
{
    int x, y;
    if (how == 2 && wide != high)
    {
        app_say("Only a picture that is as wide as it is high can be turned.");
        return;
    }
    keep();
    for (y = 0; y < high; y++)
    {
        for (x = 0; x < wide; x++)
        {
            int fx = x, fy = y;
            switch (how)
            {
                case 0: fx = wide - 1 - x; break;
                case 1: fy = high - 1 - y; break;
                case 2: fx = y; fy = high - 1 - x; break;
                case 3: fx = (x + 1) % wide; break;
                case 4: fx = (x + wide - 1) % wide; break;
                case 5: fy = (y + 1) % high; break;
                case 6: fy = (y + high - 1) % high; break;
            }
            dots[(long)y * wide + x] = how == 7 ? 0 : before[(long)fy * wide + fx];
        }
    }
    changed();
}

void pic_change(FORM *f, CONTROL *c)
{
    (void)f;
    turn(toolbar_choice(c));
}

static int ask_size(int *w, int *h)
{
    char b[20], *q;
    sprintf(b, "%d x %d", *w, *h);
    if (!app_ask("Width x height, in dots:", b, 12))
    {
        return 0;
    }
    *w = strtol(b, &q, 10);
    while (*q && !isdigit(*q))
    {
        q++;
    }
    *h = *q ? atoi(q) : *w;
    if (*w < 1 || *h < 1 || *w > MOST || *h > MOST)
    {
        app_say("From 1 to 128 dots each way.");
        return 0;
    }
    return 1;
}

void pic_size(FORM *f, CONTROL *c)
{
    int w = wide, h = high;
    (void)f;
    (void)c;
    if (ask_size(&w, &h) && (w != wide || h != high) && resize(w, h, dots))
    {
        dirty = 0;
        changed();
        ctl_enable(&picture_undo, 0);
        form_redraw(&frm_picture);
    }
}

/* ---- files ---- */

static int store(void)
{
    char b[140];
    if (!*path)
    {
        strcpy(b, prj_dir);
        if (!pick(b, "Save the picture as", "*.IMG"))
        {
            return 0;
        }
        if (!strchr(leaf(b), '.'))
        {
            strcat(b, ".IMG");
        }
        if (ide_exists(b) && !app_yes("This file exists already. Replace it?"))
        {
            return 0;
        }
        strcpy(path, b);
    }
    if (!image_write(path, dots, wide, high))
    {
        cannot(leaf(path), "It cannot be written.");
        return 0;
    }
    dirty = 0;
    title();
    pictures_again();                           /* forms that show it */
    return 1;
}

void pic_save(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    store();
}

void pic_saveas(FORM *f, CONTROL *c)
{
    char was[130];
    (void)f;
    (void)c;
    strcpy(was, path);
    *path = 0;
    if (!store())
    {
        strcpy(path, was);
    }
}

/* for the menus: is it in front? */
int picture_top(void)
{
    return frm_picture.win && form_top() == &frm_picture;
}

void pic_front(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    menus();
}

/* 0: the user wants to stay */
int picture_leave(void)
{
    int r;
    if (!frm_picture.win || !dirty)
    {
        return 1;
    }
    form_front(&frm_picture);
    r = ask_save(*path ? leaf(path) : "UNTITLED");
    if (r == 3 || (r == 1 && !store()))
    {
        return 0;
    }
    dirty = 0;
    return 1;
}

void pic_close(FORM *f, CONTROL *c)
{
    (void)c;
    f->tag = picture_leave() ? 0 : -1;
}

void pic_leave(FORM *f, CONTROL *c)
{
    (void)c;
    if (picture_leave())
    {
        form_close(f);
    }
}

void pic_key(FORM *f, CONTROL *c)
{
    int k = f->keycode & 255;
    (void)c;
    if (f->keycode >> 8 == 0x61 || k == 26)     /* Undo, Control-Z */
    {
        pic_undo(f, NULL);
        f->keycode = 0;
    }
    else if (k == 19)                           /* Control-S */
    {
        store();
        f->keycode = 0;
    }
}

/* name: a file, there already or not */
void picture_open(const char *name)
{
    char *d = NULL;
    int w = 32, h = 32;
    if (frm_picture.win && !stricmp(name, path))
    {
        form_front(&frm_picture);
        return;
    }
    if (!picture_leave())
    {
        return;
    }
    if (ide_exists(name))
    {
        d = image_read(name, &w, &h);
        if (!d || w > MOST || h > MOST)
        {
            cannot(leaf(name), d ? "It is bigger than 128 x 128 dots." : "It is not a picture that can be read.");
            free(d);
            return;
        }
    }
    else if (!ask_size(&w, &h))
    {
        return;
    }
    if (d)
    {
        wide = w;
        high = h;
    }
    if (!resize(w, h, d))
    {
        free(d);
        cannot(leaf(name), "There is not enough memory.");
        return;
    }
    sprintf(path, "%.129s", name);
    dirty = !d;
    free(d);
    if (form_show(&frm_picture))
    {
        toolbar_press(&picture_tools, tool, 1);
        title();
        form_redraw(&frm_picture);
    }
}

void picture_menu(void)
{
    char p[140];
    strcpy(p, prj_dir);
    if (pick(p, "A picture: one that is there, or a new name", "*.IMG") && *leaf(p))
    {
        if (!strchr(leaf(p), '.'))
        {
            strcat(p, ".IMG");
        }
        picture_open(p);
    }
}
