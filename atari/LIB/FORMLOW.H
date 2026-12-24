/* What is below form.h and draw.h: for the library, SpIDE, and programs that call the VDI or have GEM windows of their
 * own. Other programs do not need it. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef FORMLOW_H
#define FORMLOW_H
#include <form.h>
extern int app_vdi, app_cw, app_ch, app_colours;             /* the VDI handle, the system font's character size, the number of colours */
extern int app_tw, app_th;                      /* the size of a letter in app_vdi's own font, which has a fixed width */
extern int app_3d;
/* for programs that also have windows of their own: return 1 if the event was yours */
extern int (*hook_message)(short *msg); extern int (*hook_button)(int win, int x, int y, int clicks, int ks); extern int (*hook_key)(int win, int key, int ks); extern void (*hook_timer)(void); extern long hook_ms;
extern int (*hook_first)(short *msg); extern void (*hook_end)(void);    /* sees every message, before anything else and during dialogs; at the program's end */
extern void (*app_init)(void);                  /* the project's init= routine: called instead of opening the first form */
/* between form.c, draw.c and doc.c */
void _draw_begin(int x, int y, const GRECT *clip); void _draw_end(void); extern int _draw_patterned; int _draw_active(void); void _app_leave(void);           /* gives everything back to the AES, before exit() */
          /* x, y: where 0,0 is on the screen */
void _form_font(int on); int _form_measure(const char *s, int n); void _form_paint(FORM *f, const GRECT *area); extern FORM **_form_all;
void _form_layout(FORM *f, int ex, int ey); void _form_message(short *m); void _alert_fold(char *out, const char *text, int max); extern int (*place_hook)(FORM *f, GRECT *r, int open);
enum { DOC_NEW, DOC_OPENED, DOC_DRAW, DOC_CLICK, DOC_KEY, DOC_MESSAGE, DOC_WHERE, DOC_CLOSE, DOC_QUIT };
extern int (*doc_hook)(int what, FORM *f, void *p);          /* the generator fills it in if the project has documents */
extern void (*image_hook)(CONTROL *c, int what); struct IMAGE; void _image_put(struct IMAGE *im, int x, int y);      /* on the screen */
#endif
