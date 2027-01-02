/* Themes: EdWord's colours, and other looks for buttons and the like. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * A program gets them with one menu entry:  item "Theme..." click=theme_choose     Nothing else is needed, and programs without it do not grow.
 * The choice is for all programs that have such an entry: it is kept in THEME.INF in the folder that their folders are in, and those that run
 * change at once.
 *
 * The colours need a screen with 256 colours or more: they are put into the pens 250 to 255, as EdWord does. The looks work everywhere. */
#ifndef THEME_H
#define THEME_H
#include <form.h>
void theme_choose(FORM *f, CONTROL *c);         /* for the menu: a window to choose from */
int  theme_set(const char *name, int look);     /* "Atari", "Dune"...; look 0: the system's, 1 bevelled, 2 flat, 3 round, -1: as it is. 0: there is no such theme */
#ifndef __LP64__                                /* (a program may have its own) */
const char *theme_name(void);
#endif
/* the pens to draw with, for routines of your own: with every theme and on every screen */
extern short app_face, app_light, app_dark, app_ink, app_desk;       /* behind things; the edges; letters on the face; behind documents */
#endif
