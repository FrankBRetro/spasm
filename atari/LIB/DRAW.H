/* Drawing in a canvas or document. No handles, no arrays, nothing to set up. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * Call these in a Draw routine. 0,0 is the top left corner of the canvas or document: scrolling, clipping, the parts that
 * other windows cover and the mouse pointer are taken care of. Draw everything, or ask draw_area which part is needed.
 * Each Draw routine starts with black, thin lines, solid areas and the system's font. Outside one nothing is drawn: call
 * ctl_redraw or doc_redraw, and Draw is called. */
#ifndef DRAW_H
#define DRAW_H
enum { WHITE, BLACK, RED, GREEN, BLUE, CYAN, YELLOW, MAGENTA, LIGHT_GREY, DARK_GREY, DARK_RED, DARK_GREEN, DARK_BLUE, DARK_CYAN, DARK_YELLOW, DARK_MAGENTA };
#if !defined(__LP64__) || !defined(PORT_H)
enum { SOLID = 0 };                             /* draw_pattern: or 1 (light) to 8 (dark) */
#endif
enum { PLAIN = 0, BOLD = 1, LIGHT = 2, ITALIC = 4, UNDERLINED = 8 };                /* draw_style: may be added */
enum { SYSTEM_FONT, FIXED_FONT };               /* the system's may be proportional; in the other all letters are as wide */

void draw_color(int c);                         /* with only 2 or 4 colours, those that are missing are black */
void draw_width(int pixels); void draw_pattern(int p); void draw_style(int s); void draw_font(int font);

void draw_size(int pixels);                     /* letters of another size, of the fixed font; 0: as usual */
void draw_dash(int kind);                       /* lines: 0 as usual, 1 long dashes, 2 dots, 3 dash and dot, 4 dashes */

void draw_line(int x0, int y0, int x1, int y1);
void draw_frame(int x, int y, int w, int h);    /* the outline */
void draw_box(int x, int y, int w, int h);      /* filled */
void draw_oval(int x, int y, int w, int h);     /* filled, inside that box */
void draw_ring(int x, int y, int w, int h);     /* its outline */
void draw_slice(int x, int y, int w, int h, int from, int to);          /* a part of an oval, filled, as in a pie chart: degrees, clockwise from the top */
void draw_lines(int n, const int *xy);          /* from point to point: x, y, x, y... up to 128 of them */
void draw_shape(int n, const int *xy);          /* the same, closed and filled */
void draw_invert(int x, int y, int w, int h);   /* black and white exchanged: selections, cursors. Twice: as before */
void draw_text(int x, int y, const char *s);    /* x, y: the top left corner of the text; it ends at a \n */
void draw_textn(int x, int y, const char *s, int n);        /* at most n letters */

void draw_area(int *x, int *y, int *w, int *h);             /* what has to be drawn this time */
void draw_origin(int *x, int *y);               /* where 0,0 is on the screen: for VDI calls of your own in a Draw routine (formlow.h has app_vdi).
                                                   The clipping is set; what you change is put right for the next draw_ call */
/* these work anywhere */
int draw_text_width(const char *s); int draw_textn_width(const char *s, int n); int draw_text_height(void);        /* in the font that is set */
int draw_colours(void);                         /* how many the screen has: 2, 4, 16... */
#endif
