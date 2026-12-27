/* Moving pictures of bars, without flicker: they are made in memory, one dot a bit, and copied into a canvas in one go, between the redraws that
 * the library does. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef PLOT_H
#define PLOT_H
#include <form.h>
typedef struct
{
    MFDB map;                                   /* one plane */
    short w, h;
} PLOT;
int  plot_size(PLOT *p, int w, int h);          /* empty, and so large. 0: not enough memory */
void plot_clear(PLOT *p);
void plot_bar(PLOT *p, int x, int y, int w, int h);
void plot_disc(PLOT *p, int x, int y, int across);              /* x, y: its middle */
void plot_line(PLOT *p, int x1, int y1, int x2, int y2, int thick);
void plot_draw(CONTROL *c, PLOT *p, int color, int ground);    /* in the canvas's Draw routine. ground 0: only the bars, over what is there */
void plot_show(CONTROL *c, PLOT *p, int color, PLOT *more, int its_color);     /* at any time, wherever the canvas can be seen. more: NULL, or a second one over it */
#endif
