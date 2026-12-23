/* Forms: windows and dialogs drawn in SpIDE, with events. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * Everything is drawn with the VDI and the AES in windows, clipped to what is visible of them, in the system's font and
 * scaled to its size: 8 x 16 units are one letter.
 * Handlers are   void name(FORM *f, CONTROL *c);   in assembly: _name, f at 4(sp), c at 8(sp); d3-d7/a2-a6 must be kept. */
#ifndef FORM_H
#define FORM_H
#include <gem.h>
struct FORM; struct CONTROL;
typedef void (*HANDLER)(struct FORM *f, struct CONTROL *c);
enum { CT_BUTTON, CT_CHECK, CT_RADIO, CT_LABEL, CT_EDIT, CT_BOX, CT_LIST, CT_CANVAS, CT_COMBO, CT_SPIN, CT_SLIDER, CT_PROGRESS, CT_TABS };
enum { CF_DEFAULT = 1, CF_CANCEL = 2, CF_DISABLED = 4, CF_HIDDEN = 8, CF_CHECKED = 16, CF_CLOSE = 32 };
typedef struct CONTROL {
    short type, x, y, w, h, flags, max;         /* pixels for 8 x 16 characters; scaled to the screen's */
    char *text; HANDLER click, change, draw; const char *name;
    long value;                                 /* list, combo, tabs: chosen line, -1 none; check, radio: 0 or 1; spin, slider, progress: the number */
    struct FORM *form; short ob, top, page;     /* page: shown only while the tabs are on it (1...); 0 always */
    long low, high, step; char *str;            /* from a text like "0 100 5"; what is typed into a combo box */
} CONTROL;
typedef struct FORM {
    const char *name; char *title; short kind, w, h, n; CONTROL *ctl; HANDLER open, close, key, done;     /* done: after it is closed, with f->result */
    short block;                                /* 1: form_show waits like form_modal */
       short win, edit, idx, mx, my, clicks, keycode, modal, result, iconified; long tag;
    OBJECT *tree; TEDINFO *ted; short *owner; char *tmpl;
} FORM;
enum { FK_WINDOW, FK_DIALOG };
typedef struct MENUITEM { short kind; char *text; HANDLER click; short ob; } MENUITEM;     /* 0 title, 1 item, 2 line, 3 end */
enum { MK_TITLE, MK_ITEM, MK_LINE, MK_END };
extern FORM *app_forms[]; extern MENUITEM app_menu[]; extern const char app_name[], app_about[]; extern const short app_multitask;     /* the project's setting */

int app_run(void);                              /* opens the first form and handles events until app_quit */
void app_quit(void);
void app_suspend(void); void app_resume(void);    /* around Pexec under single-tasking TOS; not with windows open */
int form_show(FORM *f);                         /* opens it, or brings it to the front */
int form_modal(FORM *f);                        /* opens it and waits until it is closed; returns f->result: 0 cancelled, or the
                                                   number of the button from 1. Other programs carry on, this one's other
                                                   windows are redrawn but do not answer */
int app_poll(void);                             /* during long work: deals with what has happened and returns at once;
                                                   0 if the program is to end */
int form_add(FORM *f); void form_drop(FORM *f); /* forms made while the program runs */
void form_close(FORM *f);
void form_redraw(FORM *f);
void form_title(FORM *f, const char *title);
CONTROL *form_control(FORM *f, const char *name);
int app_alert(int button, const char *icon_text_buttons);       /* like form_alert; with the multitasking setting in a window */
/* file selectors. path: where to start, perhaps with a name; mask: "*.TXT" */
int file_pick(char *path, const char *title, const char *mask);        /* waits; 1 and the choice in path (128 letters) */
int file_ask(const char *path, const char *title, const char *mask, void (*done)(const char *path));     /* a window beside the
                                                   others; done gets the choice, or NULL. 0: there is one already */
char *ctl_text(CONTROL *c);
void ctl_set_text(CONTROL *c, const char *s);   /* a list, combo box or tabs: lines with \n between them */
void ctl_set_edit(CONTROL *c, const char *s);   /* a combo box to type in (max > 0): what it shows; ctl_text gives it */
void ctl_range(CONTROL *c, long low, long high, long step);     /* spin box, slider, progress bar */
long ctl_value(CONTROL *c);
void ctl_set(CONTROL *c, long value);
void ctl_enable(CONTROL *c, int on);
void ctl_hide(CONTROL *c, int hide);
void ctl_focus(CONTROL *c);
void ctl_redraw(CONTROL *c);
char *ctl_line(CONTROL *c, char *buf, int size);        /* the chosen line of a list */
/* for driving a program from outside, as strex.c does */
void app_key(int key, int ks);                  /* as if it had been pressed */
FORM *form_waiting(void); FORM *form_top(void); FORM *form_next(FORM *f); void form_front(FORM *f);        /* the modal one; the one in front; all, from NULL */
int ctl_usable(CONTROL *c); void ctl_press(CONTROL *c); int menu_run(MENUITEM *m, int go);          /* go 0: only whether it could be chosen */
/* for canvases: text in the system's font, at most w pixels wide; top left at x, y */
void app_text(int x, int y, const char *s, int w); int app_text_width(const char *s, int n);
void ctl_rect(CONTROL *c, GRECT *r);            /* where a canvas is on the screen */
void menu_enable(MENUITEM *m, int on);
void menu_check(MENUITEM *m, int on);
/* for programs that also have windows of their own: return 1 if the event was yours */
extern int (*hook_message)(short *msg); extern int (*hook_button)(int win, int x, int y, int clicks, int ks); extern int (*hook_key)(int win, int key, int ks); extern void (*hook_timer)(void); extern long hook_ms;
extern int (*hook_first)(short *msg); extern void (*hook_end)(void);    /* sees every message, before anything else and during dialogs; at the program's end */
extern void (*app_init)(void);                  /* the project's init= routine: called instead of opening the first form */
extern int app_tw, app_th;                      /* the size of a letter in app_vdi's own font, which has a fixed width */
extern int app_3d;
extern int app_vdi, app_cw, app_ch, app_colours;             /* for drawing: the VDI handle, the character size */
#endif
