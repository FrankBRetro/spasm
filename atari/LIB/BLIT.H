/* Sprites in the ST's low resolution, with the blitter where there is one and it is switched on, and with the processor elsewhere: the
 * pictures are the same. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 *     BLIT list[20];
 *     n = blit_wipe(list, 0, page, 100, 50, 16, 16);           first all old places...
 *     n = blit_sprite(list, n, page, 104, 51, ship, 16, 16);   ...then the new ones
 *     blit_run(list, n);                       does them all, in this order
 *
 * One list for each picture is best: to begin takes longer than a sprite does. Only for pages of your own (full.h), never for the screen
 * that the windows are on. The program needs no supervisor mode, and need not know who else uses the blitter. */
#ifndef BLIT_H
#define BLIT_H
typedef struct { short *to; const short *picture; short lines, shift, kind, width; } BLIT;      /* made by those below */
/* pictures: for each line first the mask (1: the sprite is here), then the four planes. 16 dots wide: 5 words a line; 32: 10, two for each.
 * x from 0 to 319: what is too far to the right or left is not cut, so keep x + width within 320. y and lines must fit, too */
int blit_sprite(BLIT *list, int n, short *page, int x, int y, const short *picture, int width, int lines);     /* returns n + 1 */
int blit_wipe(BLIT *list, int n, short *page, int x, int y, int width, int lines);       /* colour 0 where such a sprite was: whole words, so a little more */
int blit_back(BLIT *list, int n, short *page, const short *background, int x, int y, int width, int lines);       /* the same, but the piece comes out of another page, that has only the background */
int blit_fill(BLIT *list, int n, short *page, int x, int y, int width, int lines, int colour);       /* a rectangle, 1 to 320 dots wide; colour 0 to 15: the bits in the screen's memory */
void blit_run(const BLIT *list, int n);
int blit_can(void);                             /* 1: the blitter is used */
void blit_use(int on);                          /* 0: the processor, to compare them; 1: the blitter if there is one */
#endif
