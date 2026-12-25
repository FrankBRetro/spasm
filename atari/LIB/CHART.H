/* Charts for Draw routines: a pie, bars with a mark such as a budget, and months or the like that are made of parts. They can be as big as the money
 * in a year of pennies: nothing overflows. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 *     static CHART chart;
 *     void pie_draw(FORM *f, CONTROL *c) { GRECT r; ctl_rect(c, &r); chart_pie(&chart, r.w, r.h, items, n, money); }
 *     void pie_click(FORM *f, CONTROL *c) { int i = chart_at(&chart, f->x, f->y); ... }
 */
#ifndef CHART_H
#define CHART_H
#include <draw.h>
typedef struct CHARTITEM
{
    const char *name;
    long value, mark;                           /* mark: for bars, 0 is none */
    short color, pattern;                       /* as for draw_color and draw_pattern; chart_color(i) gives one that differs from its neighbours */
} CHARTITEM;
typedef char *(*CHARTTEXT)(long value, int brief, char *buf);          /* how a value is written, in 24 letters; brief: for the scale. NULL: as a number */
typedef struct CHART
{
    short n;
    struct { short x, y, w, h, item; } hit[80];
} CHART;                                        /* where things are, for chart_at: one for each chart */

void chart_pie(CHART *t, int w, int h, const CHARTITEM *i, int n, CHARTTEXT text);          /* with a list beside or below it. t may be NULL */
void chart_bars(CHART *t, int w, int h, const CHARTITEM *i, int n, CHARTTEXT text);         /* one below the other. A value above its mark is red */
/* columns that are made of the items, as months are of what was bought: value tells how much of an item is in a column, label writes below it, line
 * (or NULL) has a value for each column, which a line goes through, with that name */
void chart_columns(CHART *t, int w, int h, const CHARTITEM *i, int n, int columns, long (*value)(int item, int column), char *(*label)(int column, char *buf), const long *line, const char *line_name, CHARTTEXT text);
int  chart_at(CHART *t, int x, int y);          /* the item (or column) there, or -1 */
void chart_color(int i, short *color, short *pattern);          /* the look of number i: a colour, or a pattern too if the screen has few */
void chart_swatch(int x, int y, int w, int h, int color, int pattern);
#endif
