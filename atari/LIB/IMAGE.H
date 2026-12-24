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
typedef struct IMAGE { short w, h, words, n; short pen[16]; short *bits[16], *mask, *dark; } IMAGE;       /* one mask for each colour that is used; for icons: all of it, and what makes it dark */
IMAGE *image_load(const char *path);
IMAGE *image_make(const void *file, long size);         /* from an .IMG file in memory */
void image_free(IMAGE *im);
int image_width(IMAGE *im); int image_height(IMAGE *im);        /* in pixels; 0 for NULL */
void draw_image(int x, int y, IMAGE *im);               /* x, y: the top left corner. Nothing happens for NULL */
#endif
