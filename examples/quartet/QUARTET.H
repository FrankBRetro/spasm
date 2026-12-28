/* Quartet: what its files know of each other. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef QUARTET_H
#define QUARTET_H

/* a quarter of the screen, without its line of text, in cells of 2 x 2 dots */
enum { WIDE = 80, HIGH = 44, CELLS = WIDE * HIGH, PARTS = 4 };

/* EFFECTS.C: four pictures, and the order in which their cells come. They only read tables, so any number of threads may ask at once,
 * and one cell is as much work as any other in all four of them */
typedef struct
{
    const char *name;
    unsigned char (*colour)(int cell, int time);                /* 0 to 255 */
} EFFECT;
extern const EFFECT effect[PARTS];
extern const short palette[16];                                 /* 0: empty */
extern short order[PARTS][CELLS];
void tables_make(void);

/* SHOW.C */
int show(int processors);                                       /* 1: a processor for each thread. Returns 0 if there is no such screen */
#endif
