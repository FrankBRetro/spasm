/* the events of windows. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "FORMS.H"
#include <stdio.h>
static int sizes, moves, icons;
static void say(CONTROL *c, const char *how, int a, int b) { char t[40]; sprintf(t, how, a, b); ctl_set_text(c, t); }
void main_open(FORM *f, CONTROL *c) { form_show(&frm_other); }
void main_resize(FORM *f, CONTROL *c) { char t[40]; sprintf(t, "%d x %d, %d", f->wide, f->high, ++sizes); ctl_set_text(&main_size, t); }
void main_move(FORM *f, CONTROL *c) { say(&main_where, "Moves %d", ++moves, 0); }
void main_front(FORM *f, CONTROL *c) { say(&main_top, "Front %d", f->in_front, 0); }
void main_iconify(FORM *f, CONTROL *c) { say(&main_icon, "Icons %d, now %d", ++icons, f->iconified); }
