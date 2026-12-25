/* forms, documents and drawing for BASIC programs: see cc/bas.c */
#ifndef BASFORM_H
#define BASFORM_H
#include <basic.h>
#include <form.h>
extern FORM *b_form; extern CONTROL *b_ctl;     /* what the event is about */
void b_form_say(const char *text); CONTROL *b_c(CONTROL *c); FORM *b_f(FORM *f);
#define ctl_moveto_y(c, y, x) ctl_move(c, x, y)
#define ctl_sizeto_h(c, h, w) ctl_size(c, w, h)
char *b_ctl_line(CONTROL *c); void b_ctl_text(CONTROL *c, const char *s); int b_ctl_on(CONTROL *c, int flag); void b_title(FORM *f, const char *s);
int b_alert(int icon, const char *text, int button, const char *buttons); void b_fileselect(const char *title, const char *path, const char *name, char **to);
void b_box(int x0, int y0, int x1, int y1, int filled); void b_ellipse(int x, int y, int rx, int ry, int filled); void b_text(int x, int y, const char *s); void b_plot(int x, int y);
int b_area(int n); int b_mouse(int n); int b_clicks(void); int b_win(int n); int b_keycode(void); char *b_key(void); void b_keyused(void); int b_dragging(void); int b_textwidth(const char *s); void b_redraw(void); void b_say_(const char *s); int b_yes(const char *s); char *b_asktext(const char *q, const char *s);
#endif
