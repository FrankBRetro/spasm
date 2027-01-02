/* Pictures: GEM's .IMG files, black and white or with up to 256 colours. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * An Image object in a form needs none of this. It is for pictures that you draw yourself.
 *
 *     IMAGE *cat = image_load("CAT.IMG");      once, for example in the Open routine; NULL: it cannot be read
 *     draw_image(10, 10, cat);                 in a Draw routine
 *     image_free(cat);                         when it is no longer needed
 *
 * The colours are the nearest that the screen has at that time; with only two, greys are made of dots. */
#ifndef IMAGE_H
#define IMAGE_H
#include <stdint.h>
typedef struct IMAGE { short w, h, words, n; short pen[16]; short *bits[16], *mask, *dark; const int32_t *svg; } IMAGE;       /* one mask for each colour that is used; for icons: all of it, and what makes it dark */
IMAGE *image_load(const char *path);
IMAGE *image_make(const void *file, long size);         /* from an .IMG file in memory */
void image_free(IMAGE *im);
IMAGE *image_half(const IMAGE *im);                     /* a small version of it, half as wide and high; free it too */
IMAGE *image_flat(const IMAGE *im);                     /* only half as high, for ST medium, where dots are twice as high as wide */
int image_width(IMAGE *im); int image_height(IMAGE *im);        /* in pixels; 0 for NULL */
/* as dots, for programs that change pictures: a colour from 0 to 15 (WHITE, BLACK, RED...) for each, line after line */
char *image_read(const char *path, int *w, int *h);     /* free it. NULL: it cannot be read */
IMAGE *image_scaled(const char *path, int w, int h);     /* a file, at another size */
int image_write(const char *path, const char *dots, int w, int h);      /* 0: it cannot be written. Black and white alone make a small file */
void draw_image(int x, int y, IMAGE *im);               /* x, y: the top left corner. Nothing happens for NULL */
#endif
