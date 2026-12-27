/* Shapes with all pixels of the Mac's display, on SpriNTtoMac: round boxes, circles, paths, gradients, soft shadows and SVG. Copyright (c) 2026
 * Francis C Bullen. MIT licence.
 *
 *     static SHAPES s;
 *     shp_begin(&s, x, y);                     x, y: a pixel of the screen, the origin of all that follows
 *     shp_pen(&s, BLUE);
 *     shp_round(&s, 0, 0, SHP(90), SHP(24), SHP(6));
 *     if (!shp_draw(vdi, &s)) ...              0: nothing has been drawn. Use the VDI's boxes
 *
 * On an ST, STE, TT, Falcon, and where there are fewer than 32 bits for a pixel, shp_there() says 0, and a program draws as it always did.
 * All numbers but those of shp_begin() are 16ths of a pixel. The clipping and the pens are those of the VDI's workstation. The looks of other
 * systems in SpIDE's library use this by themselves. */
#ifndef SHAPES_H
#define SHAPES_H
#define SHP_MOST 500                            /* words */
#define SHP(n) ((int)((n) * 16))                /* pixels, also 0.5 */
#define SHP_PEN(pen) (0x80000000L | (pen))      /* a pen as a colour for shp_stop() */
typedef struct { short x, y, n, part, full; short w[SHP_MOST]; } SHAPES;
enum { SHP_POINTED, SHP_ROUND, SHP_CUT };       /* corners of outlines */
int  shp_there(int vdi);                        /* 1: this screen has them. Ask once for each workstation */
void shp_begin(SHAPES *s, int x, int y);
int  shp_draw(int vdi, SHAPES *s);              /* 1: done */
/* the colour of what comes next */
void shp_pen(SHAPES *s, int pen);
void shp_rgb(SHAPES *s, long rgb);              /* 0xRRGGBB */
void shp_alpha(SHAPES *s, int part);            /* how much of it, 0 to 256, until the next one */
void shp_linear(SHAPES *s, int x1, int y1, int x2, int y2);     /* a gradient, with 2 to 16 of these: */
void shp_radial(SHAPES *s, int cx, int cy, int r);
void shp_stop(SHAPES *s, int at, int alpha, long rgb);          /* at: 0 to 256 */
/* filled, or an outline */
void shp_fill(SHAPES *s);
void shp_stroke(SHAPES *s, int width, int corners);
void shp_rule(SHAPES *s, int evenodd);          /* 1: holes where a path crosses itself */
void shp_box(SHAPES *s, int x, int y, int w, int h);
void shp_round(SHAPES *s, int x, int y, int w, int h, int r);
void shp_corners(SHAPES *s, int x, int y, int w, int h, int r1, int r2, int r3, int r4);        /* from the upper left one, clockwise */
void shp_ellipse(SHAPES *s, int x, int y, int w, int h);
void shp_shadow(SHAPES *s, int x, int y, int w, int h, int r, int blur);
void shp_svg(SHAPES *s, int x, int y, int w, int h, const char *text, long len);
void shp_path(SHAPES *s);                       /* then these, and shp_done() */
void shp_to(SHAPES *s, int x, int y);
void shp_line(SHAPES *s, int x, int y);
void shp_curve(SHAPES *s, int x1, int y1, int x2, int y2, int x, int y);
void shp_close(SHAPES *s);
void shp_done(SHAPES *s);
#endif
