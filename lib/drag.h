/* Drag and drop. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * Icons, tables and file lists can be dragged; whoever has a Drop routine gets them: an object, or else the form or background.
 * In the routine drop_text() has a line for each thing (a file's whole path), and f->x, f->y is the place. */
#ifndef DRAG_H
#define DRAG_H
#include <form.h>
const char *drop_text(void);                    /* lines with \n between them */
CONTROL *drop_from(void);                       /* the object it was dragged from, or NULL */
int drop_keys(void);                            /* the Shift keys that were down: K_CTRL, K_ALT... */
int drag_start(CONTROL *c, const char *text, const GRECT *box);        /* drags an outline while the button is down, and calls the Drop routine
                                                   there. 1: somebody took it; 0: nobody; -1: the mouse was not moved */
#endif
