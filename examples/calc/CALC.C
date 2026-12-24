/* A calculator. All buttons share one routine: each has its key as its tag, so that clicks and the keyboard end up in the same place.
   Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "FORMS.H"
#include <draw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char entry[20] = "0";                    /* what the display shows */
static double total; static int waiting;        /* what has been worked out so far, and what is to be done with the next number: + - * / or 0 */
static int fresh = 1;                           /* the next digit begins a new number */
static int given;                               /* there is a number to work with since the last sign */

static void show(double v)
{
    char b[40];
    sprintf(b, "%.10g", v); if (strlen(b) > 17) sprintf(b, "%.6g", v);
    strcpy(entry, b); fresh = 1;
}
static void clear(void)
{
    strcpy(entry, "0"); total = 0; waiting = 0; fresh = 1; given = 0;
}
static void work_out(void)
{
    double v = atof(entry);
    switch (waiting)
    {
    case '+': v = total + v; break;
    case '-': v = total - v; break;
    case '*': v = total * v; break;
    case '/': if (v == 0) { clear(); strcpy(entry, "Error"); return; } v = total / v; break;
    }
    total = v; show(v);
}
static void key(int k)
{
    int n;
    if (!strcmp(entry, "Error") && k != 'C') { if (k < '0' || k > '9') return; clear(); }
    if (k >= '0' && k <= '9' || k == '.')
    {
        if (fresh) { strcpy(entry, k == '.' ? "0" : ""); fresh = 0; }
        n = strlen(entry); if (n > 12 || (k == '.' && strchr(entry, '.'))) return;
        if (n == 1 && entry[0] == '0' && k != '.') n = 0;
        entry[n] = k; entry[n+1] = 0; given = 1;
    }
    else if (k == '+' || k == '-' || k == '*' || k == '/')
    {
        if (given || !waiting) work_out();     /* 2 + 3 + : the first sum; two signs one after the other: the last one counts */
        if (strcmp(entry, "Error")) waiting = k;
        given = 0;
    }
    else if (k == '=') { work_out(); waiting = 0; given = 0; }
    else if (k == '%')                          /* 200 + 10 % is 220 */
    {
        show(waiting == '+' || waiting == '-' ? total * atof(entry) / 100 : atof(entry) / 100); given = 1;
    }
    else if (k == '<') { n = strlen(entry); if (fresh) return; entry[n-1] = 0; if (n == 1 || !strcmp(entry, "-")) strcpy(entry, "0"); }
    else if (k == 'C') clear();
    else return;
    ctl_redraw(&main_display);
}

void any_click(FORM *f, CONTROL *c)
{
    key(c->tag);
}
void main_key(FORM *f, CONTROL *c)
{
    int k = f->keycode & 255;
    if (k == 13) k = '='; if (k == 8) k = '<'; if (k == 27 || k == 'c') k = 'C'; if (k == ',') k = '.';
    if (k && strchr("0123456789.+-*/=%<C", k)) { key(k); f->keycode = 0; }
}
void display_draw(FORM *f, CONTROL *c)
{
    GRECT r; ctl_rect(c, &r);
    draw_color(WHITE); draw_box(0, 0, r.w, r.h); draw_color(BLACK); draw_frame(0, 0, r.w, r.h);
    draw_text(r.w - 6 - draw_text_width(entry), (r.h - draw_text_height()) / 2, entry);
    if (waiting) { char b[2]; b[0] = waiting; b[1] = 0; draw_color(BLUE); draw_text(6, (r.h - draw_text_height()) / 2, b); }
}
