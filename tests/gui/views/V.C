/* a box with two lists that share the room, and a form that scrolls. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "FORMS.H"
#include <stdio.h>
void main_resize(FORM *f, CONTROL *c) { GRECT a, b, o; char t[60]; ctl_rect(&main_left, &a); ctl_rect(&main_right, &b); ctl_rect(&main_box, &o); sprintf(t, "%d %d %d", a.w, b.w, b.x - a.x); ctl_set_text(&main_say, t); }
void main_toggle(FORM *f, CONTROL *c) { static int h; h = !h; ctl_hide(&main_box, h); }
void main_open(FORM *f, CONTROL *c) { form_show(&frm_long); }
