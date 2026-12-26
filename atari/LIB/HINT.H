/* Hints: a few words about an object, shown when the mouse rests on it. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * The words are the object's property Hint; those of a tool bar's buttons are in its lines ("=SAVE.IMG ~Save"). The project's setting
 * "Hints" puts them into the program. With one menu entry the user decides:   item "Show hints" click=hints_menu
 * The Help key shows the hint at once, for the object that has the keys or the one below the mouse, also if they are off. */
#ifndef HINT_H
#define HINT_H
#include <form.h>
void hints_menu(FORM *f, CONTROL *c);           /* for the menu: on or off, with a tick; it is remembered in the program's settings */
void hints_show(int on);
int  hints_shown(void);
void ctl_hint(CONTROL *c, const char *text);    /* another hint; the text is not copied. NULL: none */
#endif
