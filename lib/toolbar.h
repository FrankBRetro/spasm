/* Tool bars: a strip of buttons, or a grid of tools if the object is higher than one row. Copyright (c) 2026 Francis C Bullen.
 * MIT licence.
 *
 * The object's text has a line for each button (| in the designer):
 *     Save            a button with a text          =SAVE.IMG        with a picture (=*disk is one that is always there)
 *     Bold!           stays pressed until the next click
 *     Pen?  Fill?     stays pressed until another one beside it with a ? is
 *     Style:Plain;Bold;Italic        opens a menu    -               a gap
 * Its Click routine finds the button's number in ctl_value(c), counted from 0 with the gaps, and toolbar_choice(c) tells the entry
 * of a menu. ctl_set(c, n) presses a button with ! or ?. */
#ifndef TOOLBAR_H
#define TOOLBAR_H
#include <form.h>
int toolbar_choice(CONTROL *c);                 /* which entry of the menu, from 0; -1: it was a button */
int toolbar_down(CONTROL *c, int button);       /* is it pressed? */
void toolbar_press(CONTROL *c, int button, int down);           /* the look of a button with ! or ?, without its Click */
void toolbar_enable(CONTROL *c, int button, int on);            /* 0 greys it */
#endif
