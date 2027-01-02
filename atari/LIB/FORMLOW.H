/* What is below form.h and draw.h: for the library, SpIDE, and programs that call the VDI or have GEM windows of their
 * own. Other programs do not need it. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef FORMLOW_H
#define FORMLOW_H
#include <form.h>
#include <stdint.h>
extern int app_vdi, app_cw, app_ch, app_colours;             /* the VDI handle, the system font's character size, the number of colours */
extern int app_tw, app_th;                      /* the size of a letter in app_vdi's own font, which has a fixed width */
extern int app_3d;
extern short app_face, app_light, app_dark, app_ink, app_desk;       /* the pens for the background of forms, the edges of things, letters, and what is behind documents: see theme.h */
/* themes: the generator fills it in if a menu entry has theme_choose. _theme_knob: draws buttons in another way */
void vq_extnd(int h, int what, short *out);          /* the VDI call: 57 numbers */
enum { TH_START, TH_LEAVE, TH_PAINT, TH_MESSAGE, TH_SET, TH_NAME, TH_FILES, TH_WINDOW, TH_AGAIN };
extern long (*theme_hook)(int what, void *p, const GRECT *clip); 
/* a theme can draw all these its own way: 1 if it has. x, y, w, h: pixels on the screen; the VDI is clipped already */
enum { PT_BUTTON, PT_KNOB, PT_TOOL, PT_FIELD, PT_CHECK, PT_RADIO, PT_FRAME, PT_TAB, PT_TRACK, PT_THUMB, PT_HEAD, PT_BAR, PT_GROOVE, PT_FILL, PT_FOCUS, PT_PANEL, PT_FOLDER, PT_ARROW };        /* knob: with an arrow on it, or a slider's; track, thumb: scroll bars; head: above a table's columns; bar: behind a tool bar; groove: below a slider; fill: how far a progress bar is; 2: no number on it, 3: a white one; panel: the background of a form; folder: in front of its name in a list */
enum { PS_ON = 1, PS_DEFAULT = 2, PS_OFF = 4, PS_FLAT = 8, PS_FIRST = 16, PS_UP = 32, PS_LEFT = 64, PS_RIGHT = 128 };          /* on: pressed, ticked, chosen; off: greyed; flat: a scroll bar that lies; first: the first tab */
extern int (*_theme_part)(int part, int x, int y, int w, int h, int state);
#define PART(p, x, y, w, h, s) (_theme_part && _theme_part(p, x, y, w, h, s))
extern short _panel_y;                          /* where the form begins: for stripes */
extern short app_pick, app_pickink;             /* what is chosen in a list: behind it, and its letters */
/* filesel.c: the parts of its window. A look can place them in its own way: struct PLACE has what, x, y, w, h, text; y from 900 on is below the list */
enum { FS_DIR, FS_LIST, FS_L1, FS_NAME, FS_L2, FS_MASK, FS_OK, FS_CANCEL, FS_L3, FS_PATH, FS_UP, FS_DISKS, FS_LEFT, FS_PARTS, FS_SIZE = 100 };
extern int _by_key;                             /* 1 while a Change comes from the keyboard */
struct PLACE { short what, x, y, w, h; const char *text; };
/* looks.c: the looks of other systems. theme.c asks it if the project has them */
/* fine.c: the same with shapes, on SpriNTtoMac */ enum { FINE_NOT, FINE_HAIKU, FINE_PLATINUM, FINE_AQUA, FINE_MAC, FINE_WINDOWS, FINE_AMIGA, FINE_NEXT, FINE_RISCOS, FINE_MAGIC };
struct LOOK_ { const char *name; short least; unsigned char rgb[6][3], more[4][3]; short pen[6], morepen[4], pick, pickink, on; char off; int (*part)(int part, int x, int y, int w, int h, int state); const struct PLACE *files; char fine_kind; int (*fine)(const struct LOOK_ *l, int part, int x, int y, int w, int h, int state); };        /* least: so many colours are needed; rgb: face, light, dark, ink, margin, desk; pen: instead of them if there are fewer than 256 colours; pick, pickink: a colour, or -1 to -10, one of the ten; on: the letters of a pressed button; off: how greyed letters are drawn, 1: pressed in */
extern const struct LOOK_ *const _looks[], *const *const looks_list; extern short _look_pen[10];         /* looks_list: _looks, if the project has them, or NULL */
int _form_away(CONTROL *c);
/* glass.c: see-through backgrounds, if the project has them. solid: 100 to 30 */
enum { GL_START, GL_THEME, GL_WINDOW, GL_BEGIN, GL_END, GL_ON, GL_LEAVE, GL_BACK, GL_SYSTEM, GL_PARTS, GL_SOLID };
/* for a program that draws a part of a window in colours of its own, such as the text of a terminal: how solid that is, 10 to 100, or 0: nothing special. r: where on the screen, at first the whole
 * object; rgb: its background, 0 to 255; blur: 1, or 0. glass_hook(GL_PARTS, form) asks again when something has changed without a drawing. GL_SOLID: what the user has set, 100: solid */
extern int (*glass_own)(CONTROL *c, GRECT *r, short *rgb, int *blur);
 extern long (*glass_hook)(int what, void *p); extern short app_solid, app_blur, app_as_system, app_paper;        /* paper: behind lists, canvases and the like: white, or see-through */
/* keys.c: everything with the keyboard, if the project has that */
enum { KH_KEY, KH_DRAW, KH_MENU }; extern int (*keys_hook)(int what, FORM *f, int key, int ks, const GRECT *clip);
CONTROL *_form_focus(FORM *f); int _menu_where(int n, GRECT *r, MENUITEM **first); void _menu_title(int ob, int on); void _menu_about(void); CONTROL *_form_group(CONTROL *c); int _theme_bar(int x, int y, int w, int h, int from, int seen, int count); int _theme_drag(CONTROL *c, int y, int top, int room, int from, int seen, int count, void (*go)(CONTROL *c, int line)); extern int _popup_ends;       /* a popup menu: left and right end it too, with -3 and -4 */
/* hint.c; keep: hints_menu remembers whether they are wanted */
int _hint_over(CONTROL *c, int x, int y); extern int (*hint_keep)(int on);

/* for programs that also have windows of their own: return 1 if the event was yours */
extern int (*hook_message)(short *msg); extern int (*hook_button)(int win, int x, int y, int clicks, int ks); extern int (*hook_key)(int win, int key, int ks); extern void (*hook_timer)(void); extern long hook_ms;
extern int (*hook_keys)(int key, int ks);       /* every key before anything else, but not while a dialog waits. 1: it was yours */
extern int (*hook_first)(short *msg); extern void (*hook_end)(void);    /* sees every message, before anything else and during dialogs; at the program's end */
extern void (*app_init)(void);                  /* the project's init= routine: called instead of opening the first form */
void _vdi_play(int h, int op, int sub, int np, const short *points, int ni, const short *nums);       /* any VDI call, as metafiles have them */
/* between form.c, draw.c and doc.c */
void _draw_begin(int x, int y, const GRECT *clip); void _draw_end(void); extern int _draw_patterned; int _draw_active(void); void _app_leave(void);           /* gives everything back to the AES, before exit() */
          /* x, y: where 0,0 is on the screen */
void _form_font(int on); int _form_measure(const char *s, int n); void _form_paint(FORM *f, const GRECT *area); extern int _form_bare; extern FORM **_form_all;
void _form_layout(FORM *f, int ex, int ey); void _form_message(short *m); void _alert_fold(char *out, const char *text, int max); extern int (*place_hook)(FORM *f, GRECT *r, int open);
enum { DOC_NEW, DOC_OPENED, DOC_DRAW, DOC_CLICK, DOC_KEY, DOC_MESSAGE, DOC_WHERE, DOC_CLOSE, DOC_QUIT };
extern int (*doc_hook)(int what, FORM *f, void *p);          /* the generator fills it in if the project has documents */
/* objects that are only in programs which use them: one routine for each type from CT_IMAGE on, filled in by the generator */
enum { O_DRAW, O_TEXT, O_FREE, O_VALUE, O_CLICK, O_KEY, O_MAKE, O_GET, O_DROP, O_SCROLL, O_PART };        /* part: which part of it is at r.x, r.y of the screen, or has the keys? p is a struct PARTOF, 1: there is one */      /* text: p is the new one; make: before the program starts; get: the text, as the result; scroll: p is WM_ARROWED or WM_VSLID and its number, as shorts */
struct PARTOF { int keys; int n; GRECT r; const char *hint; int len; };        /* keys: ask for the one that has the keys, not for the one below the mouse */
typedef long (*OBJECT_HOOK)(CONTROL *c, int what, void *p); extern OBJECT_HOOK object_hook[];
struct IMAGE; typedef const void *PICTURE_[4]; extern int (*svg_hook)(const int32_t *svg, int x, int y, int w, int h, int how); void _image_put(struct IMAGE *im, int x, int y);      /* on the screen */
long _image_object(CONTROL *c, int what, void *p); long _icon_object(CONTROL *c, int what, void *p); long _table_object(CONTROL *c, int what, void *p); long _files_object(CONTROL *c, int what, void *p);
/* the background: desk.c */
enum { DESK_SHOW, DESK_CLOSE, DESK_CHANGED, DESK_CLICK, DESK_RECT, DESK_LOOK, DESK_RUN };
extern int (*desk_hook)(int what, FORM *f, CONTROL *c, void *p); int _file_kind(const char *path); int _fits(const char *mask, const char *name);          /* *.TXT, ?A*.* */
extern FORM *_desk_form; extern short _click_x, _click_y; void _form_snap(FORM *f, GRECT *r);           /* r: a whole window, moved to where its inside begins at a multiple of 8 */
extern short _mouse_b;                          /* the buttons as the last event had them: in a timer's routine that saves a call of the AES */
extern short _click_b, _buttons[3];             /* the mouse button of the last click: 1 left, 2 right; what evnt_multi is asked for: { 2, 1, 1 }. A drawing program sets { 0x101, 3, 0 } while the pointer is over its picture: either button, at once. Only canvases get the right one */
extern int (*_hint_look)(CONTROL *c, int x, int y);         /* ten times a second; NULL: something has happened; -1, -1: show it now. 1: there was one */ void _form_again(const GRECT *r);        /* what lay there is drawn again */ extern void (*_bury)(void); extern int _form_shift;          /* the Shift keys of the last click */ void _form_windows(int open); CONTROL *_form_at(FORM *f, int x, int y); FORM *_form_window(int w);
void _pictures_again(void);          /* the colours are others now: those in the program are made again when they are needed */ struct IMAGE *_picture(const PICTURE_ *t); struct IMAGE *_picture_file(const char *s, int len); struct IMAGE *_image_of(CONTROL *c); void _image_outline(struct IMAGE *im); void _image_icon(struct IMAGE *im, int x, int y, int dark);
int _popup(const GRECT *at, char *lines, int chosen); long _toolbar_object(CONTROL *c, int what, void *p); long _date_object(CONTROL *c, int what, void *p); long _grid_object(CONTROL *c, int what, void *p); int _desk_event(int what, FORM *f, CONTROL *c, void *p);          /* a menu below a place: the line, or -1 */
#endif
