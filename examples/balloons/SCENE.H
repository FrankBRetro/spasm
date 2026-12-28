/* Balloons: what its files know of each other. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef SCENE_H
#define SCENE_H
enum { GROUND = 192, KINDS = 4 };               /* the picture has so many lines; under it is one of text */
extern const short palette[16];
extern short large[KINDS][32 * 10], small[KINDS][16 * 5];      /* balloons, as BLIT.H wants them */
void scene_paint(short *page);                  /* an evening by a lake */
void balloons_make(void);
int  fly(void);                                 /* FLY.C. 0: there is no such screen */
#endif
