/* What is below form.h and draw.h: for the library, SpIDE, and programs that call the VDI or have GEM windows of their
 * own. Other programs do not need it. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef FORMLOW_H
#define FORMLOW_H
#include <form.h>
extern int app_vdi, app_cw, app_ch, app_colours;             /* the VDI handle, the system font's character size, the number of colours */
extern int app_tw, app_th;                      /* the size of a letter in app_vdi's own font, which has a fixed width */
extern int app_3d;
extern short app_face, app_light, app_dark, app_ink, app_desk;       /* the pens for the background of forms, the edges of things, letters, and what is behind documents: see theme.h */
/* themes: the generator fills it in if a menu entry has theme_choose. _theme_knob: draws buttons in another way */
void vq_extnd(int h, int what, short *out);          /* the VDI call: 57 numbers */
enum { TH_START, TH_LEAVE, TH_PAINT, TH_MESSAGE, TH_SET, TH_NAME };
extern long (*theme_hook)(int what, void *p, const GRECT *clip); extern void (*_theme_knob)(int x, int y, int w, int h, int on);
/* for programs that also have windows of their own: return 1 if the event was yours */
extern int (*hook_message)(short *msg); extern int (*hook_button)(int win, int x, int y, int clicks, int ks); extern int (*hook_key)(int win, int key, int ks); extern void (*hook_timer)(void); extern long hook_ms;
extern int (*hook_keys)(int key, int ks);       /* every key before anything else, but not while a dialog waits. 1: it was yours */
extern int (*hook_first)(short *msg); extern void (*hook_end)(void);    /* sees every message, before anything else and during dialogs; at the program's end */
extern void (*app_init)(void);                  /* the project's init= routine: called instead of opening the first form */
void _vdi_play(int h, int op, int sub, int np, const short *points, int ni, const short *nums);       /* any VDI call, as metafiles have them */
/* between form.c, draw.c and doc.c */
void _draw_begin(int x, int y, const GRECT *clip); void _draw_end(void); extern int _draw_patterned; int _draw_active(void); void _app_leave(void);           /* gives everything back to the AES, before exit() */
          /* x, y: where 0,0 is on the screen */
void _form_font(int on); int _form_measure(const char *s, int n); void _form_paint(FORM *f, const GRECT *area); extern FORM **_form_all;
void _form_layout(FORM *f, int ex, int ey); void _form_message(short *m); void _alert_fold(char *out, const char *text, int max); extern int (*place_hook)(FORM *f, GRECT *r, int open);
enum { DOC_NEW, DOC_OPENED, DOC_DRAW, DOC_CLICK, DOC_KEY, DOC_MESSAGE, DOC_WHERE, DOC_CLOSE, DOC_QUIT };
extern int (*doc_hook)(int what, FORM *f, void *p);          /* the generator fills it in if the project has documents */
/* objects that are only in programs which use them: one routine for each type from CT_IMAGE on, filled in by the generator */
enum { O_DRAW, O_TEXT, O_FREE, O_VALUE, O_CLICK, O_KEY, O_MAKE, O_GET, O_DROP, O_SCROLL };      /* text: p is the new one; make: before the program starts; get: the text, as the result; scroll: p is WM_ARROWED or WM_VSLID and its number, as shorts */
typedef long (*OBJECT_HOOK)(CONTROL *c, int what, void *p); extern OBJECT_HOOK object_hook[];
struct IMAGE; typedef const void *PICTURE_[3]; void _image_put(struct IMAGE *im, int x, int y);      /* on the screen */
long _image_object(CONTROL *c, int what, void *p); long _icon_object(CONTROL *c, int what, void *p); long _table_object(CONTROL *c, int what, void *p); long _files_object(CONTROL *c, int what, void *p);
/* the background: desk.c */
enum { DESK_SHOW, DESK_CLOSE, DESK_CHANGED, DESK_CLICK, DESK_RECT, DESK_LOOK, DESK_RUN };
extern int (*desk_hook)(int what, FORM *f, CONTROL *c, void *p); int _file_kind(const char *path); int _fits(const char *mask, const char *name);          /* *.TXT, ?A*.* */
extern FORM *_desk_form; extern short _click_x, _click_y;
extern void (*_hint_look)(CONTROL *c, int x, int y); void _form_again(const GRECT *r);        /* what lay there is drawn again */ extern void (*_bury)(void); extern int _form_shift;          /* the Shift keys of the last click */ void _form_windows(int open); CONTROL *_form_at(FORM *f, int x, int y); FORM *_form_window(int w);
void _pictures_again(void);          /* the colours are others now: those in the program are made again when they are needed */ struct IMAGE *_picture(const PICTURE_ *t); struct IMAGE *_picture_file(const char *s, int len); struct IMAGE *_image_of(CONTROL *c); void _image_outline(struct IMAGE *im); void _image_icon(struct IMAGE *im, int x, int y, int dark);
int _popup(const GRECT *at, char *lines, int chosen); long _toolbar_object(CONTROL *c, int what, void *p); long _date_object(CONTROL *c, int what, void *p); long _grid_object(CONTROL *c, int what, void *p); int _desk_event(int what, FORM *f, CONTROL *c, void *p);          /* a menu below a place: the line, or -1 */
#endif
