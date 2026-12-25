/* Tool bars: a strip of buttons, or a grid of tools if the object is higher than one row. Copyright (c) 2026 Francis C Bullen.
 * MIT licence.
 *
 * The object's text has a line for each button (| in the designer):
 *     Save            a button with a text          =SAVE.IMG        with a picture (=*disk is one that is always there)
 *     =SAVE.IMG Save  with a small caption below it
 *     =SAVE.IMG ~Save the file         or one that appears when the mouse rests on the button
 *     Bold!           stays pressed until the next click
 *     Pen?  Fill?     stays pressed until another one beside it with a ? is
 *     Style:Plain;Bold;Italic        opens a menu    -               a gap
 * Its Click routine finds the button's number in ctl_value(c), counted from 0 with the gaps, and toolbar_choice(c) tells the entry
 * of a menu. A bar that is too narrow for its buttons gets two arrows at its right end. ctl_set(c, n) presses a button with ! or ?.
 * Its properties: Columns (max=) puts them below each other, so many beside each other and all as wide; Small shows pictures at
 * half their size and leaves their captions out. */
#ifndef TOOLBAR_H
#define TOOLBAR_H
#include <form.h>
#include <icon.h>
int toolbar_choice(CONTROL *c);                 /* which entry of the menu, from 0; -1: it was a button */
int toolbar_at(CONTROL *c, int x, int y);        /* the button at a place, such as f->x, f->y in a Drop routine; -1: none */
void toolbar_set(CONTROL *c, const char *lines, const PICTURE *const *icons);          /* other buttons, with pictures that are in the program: one for each line, or NULL */
void toolbar_colour(CONTROL *c, int button, int ink, int paper);        /* RED, BLUE... from DRAW.H; paper -1: as usual */
void toolbar_mark(CONTROL *c, int button, int color);           /* a dot at its bottom, for example for what is running; 0: none */
void toolbar_small(CONTROL *c, int on);
int toolbar_width(CONTROL *c, int most);        /* how wide it would have to be, in pixels, for a window that is as wide as its bar */
int toolbar_down(CONTROL *c, int button);       /* is it pressed? */
void toolbar_press(CONTROL *c, int button, int down);           /* the look of a button with ! or ?, without its Click */
void toolbar_enable(CONTROL *c, int button, int on);            /* 0 greys it */
#endif
