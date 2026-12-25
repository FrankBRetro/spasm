/* Drawings as GEM metafiles (.GEM): what desktop publishing and drawing programs of the Atari read. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * Between meta_begin and meta_end the routines of DRAW.H write into the file, instead of on the screen:
 *
 *     if (meta_begin("CHART.GEM", 400, 300)) { my_drawing(400, 300); ok = meta_end(); }
 *
 * In a Draw routine meta_draw shows such a file, at any size. This needs no GDOS. */
#ifndef META_H
#define META_H
#include <draw.h>
int  meta_begin(const char *path, int w, int h);        /* w, h: in dots, of which there are about 90 in an inch. 0: it cannot be written, or there is no memory */
void meta_size(int w, int h);                            /* before meta_begin: how big the page is really, in tenths of a millimetre, if the dots are not 90 to an inch */
int  meta_end(void);                                    /* 1: written */

typedef struct META { short w, h, x0, y0, x1, y1; long size; short *data; } META;        /* w, h: how big it is, in dots. x0...: the coordinates that are used */
META *meta_load(const char *path);                      /* NULL: it cannot be read. meta_free it */
META *meta_make(const void *file, long size);           /* the same, from memory */
void meta_free(META *m);
void meta_draw(META *m, int x, int y, int w, int h);

/* one thing after another, for programs that take drawings apart: start with *at = 0. What the numbers are is in the VDI's manual: op 6 is a line... */
typedef struct METAITEM { short op, sub, npoint, nint; const short *point, *num; } METAITEM;
int  meta_next(META *m, long *at, METAITEM *i);         /* 0: that was all */
#endif
