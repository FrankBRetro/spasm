/* The bridge from an old GEM program to forms: for a file that includes the old source, after port.h. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 *     #include <port.h>
 *     #include <portform.h>
 *     #define main old_main
 *     #include "../program.c"
 *
 * Then the old program's alerts and file selectors are those of the forms, and while it waits or looks for events of its own the forms are looked after
 * too. Its menus and windows are not linked as long as nothing calls them. The STREX kit's calls (rxs_...) work on STREX.H's port, so its commands stay. */
#ifndef PORTFORM_H
#define PORTFORM_H

int app_alert(int button, const char *text);
#define form_alert(b, s) app_alert(b, s)

short portform_fsel(char *path, char *name, short *button, const char *title);
#undef fsel_input
#define fsel_input(path, name, button) portform_fsel(path, name, button, "")
#define fsel_exinput portform_fsel

/* a message that a form has dealt with comes back as 0 */
short portform_evnt_multi(int flags, int clicks, int mask, int state, int m1, int x1, int y1, int w1, int h1, int m2, int x2, int y2, int w2, int h2, short *msg, unsigned long ms, short *mx, short *my, short *mb, short *ks, short *key, short *br);
#undef evnt_multi
#define evnt_multi portform_evnt_multi
extern int (*portform_own)(short window);       /* is this window the old source's? NULL: none is */
#endif
