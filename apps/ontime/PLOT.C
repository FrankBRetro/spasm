/* see PLOT.H. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <gem.h>
#include <stdlib.h>
#include <string.h>
#include "PLOT.H"

int plot_size(PLOT *p, int w, int h)
{
    if (p->map.fd_addr && p->w == w && p->h == h)
    {
        plot_clear(p);
        return 1;
    }
    free(p->map.fd_addr);
    memset(p, 0, sizeof *p);
    p->map.fd_w = w;
    p->map.fd_h = h;
    p->map.fd_wdwidth = (w + 15) / 16;
    p->map.fd_nplanes = 1;
    p->map.fd_addr = malloc((long)p->map.fd_wdwidth * 2 * h);
    if (!p->map.fd_addr)
    {
        return 0;
    }
    p->w = w;
    p->h = h;
    plot_clear(p);
    return 1;
}

void plot_clear(PLOT *p)
{
    if (p->map.fd_addr)
    {
        memset(p->map.fd_addr, 0, (long)p->map.fd_wdwidth * 2 * p->h);
    }
}

void plot_bar(PLOT *p, int x, int y, int w, int h)
{
    int x2 = x + w > p->w ? p->w : x + w, y2 = y + h > p->h ? p->h : y + h, k, first, last;
    x = x < 0 ? 0 : x;
    y = y < 0 ? 0 : y;
    if (x >= x2 || y >= y2 || !p->map.fd_addr)
    {
        return;
    }
    first = x >> 4;
    last = (x2 - 1) >> 4;
    for (k = first; k <= last; k++)
    {
        unsigned short bits = 0xffff, *to = (unsigned short *)p->map.fd_addr + (long)y * p->map.fd_wdwidth + k;
        int n;
        if (k == first)
        {
            bits &= 0xffff >> (x & 15);
        }
        if (k == last)
        {
            bits &= 0xffff << (15 - ((x2 - 1) & 15));
        }
        for (n = y; n < y2; n++, to += p->map.fd_wdwidth)
        {
            *to |= bits;
        }
    }
}

void plot_disc(PLOT *p, int x, int y, int across)
{
    int k, w = 0;
    for (k = 0; k < across; k++)
    {
        int d = 2 * k + 1 - across;
        for (w = 0; w < across && (2 * w + 1 - across) * (2 * w + 1 - across) + d * d > across * across; w++)
        {
            ;
        }
        plot_bar(p, x - across / 2 + w, y - across / 2 + k, across - 2 * w, 1);
    }
}

void plot_line(PLOT *p, int x1, int y1, int x2, int y2, int thick)
{
    int dx = x2 - x1, dy = y2 - y1, n = abs(dx) > abs(dy) ? abs(dx) : abs(dy), i;
    for (i = 0; i <= n; i++)
    {
        plot_bar(p, x1 + (n ? dx * i / n : 0) - thick / 2, y1 + (n ? dy * i / n : 0) - thick / 2, thick, thick);
    }
}

static void copy(PLOT *p, int x, int y, int color, int ground)
{
    static const MFDB screen;
    short at[8], pens[2];
    if (!p->map.fd_addr)
    {
        return;
    }
    at[0] = at[1] = 0;
    at[2] = p->w - 1;
    at[3] = p->h - 1;
    at[4] = x;
    at[5] = y;
    at[6] = x + p->w - 1;
    at[7] = y + p->h - 1;
    pens[0] = app_colours < 16 && color != WHITE ? BLACK : color;
    pens[1] = WHITE;
    vrt_cpyfm(app_vdi, ground ? 1 : 2, at, &p->map, (MFDB *)&screen, pens);
}

void plot_draw(CONTROL *c, PLOT *p, int color, int ground)
{
    int x, y;
    (void)c;
    draw_origin(&x, &y);
    copy(p, x + 1, y + 1, color, ground);
}

void plot_show(CONTROL *c, PLOT *p, int color, PLOT *more, int its_color)
{
    FORM *f = c->form;
    GRECT all, r;
    int what = WF_FIRSTXYWH;
    if (!f || f->win <= 0 || f->iconified)
    {
        return;
    }
    ctl_rect(c, &all);
    all.x++;
    all.y++;
    all.w -= 2;
    all.h -= 2;
    wind_update(BEG_UPDATE);
    graf_mouse(M_OFF, NULL);
    for (;;)
    {
        wind_rect(f->win, what, &r);
        what = WF_NEXTXYWH;
        if (r.w <= 0 || r.h <= 0)
        {
            break;
        }
        if (rc_intersect(&all, &r))
        {
            vs_clip(app_vdi, 1, &r);
            copy(p, all.x, all.y, color, 1);
            if (more)
            {
                copy(more, all.x, all.y, its_color, 0);
            }
        }
    }
    vs_clip(app_vdi, 0, &all);
    graf_mouse(M_ON, NULL);
    wind_update(END_UPDATE);
}
