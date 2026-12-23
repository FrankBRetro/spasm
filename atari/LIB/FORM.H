/* Forms: windows and dialogs drawn in SpIDE, with events. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * Handlers are   void name(FORM *f, CONTROL *c);   in assembly: _name, f at 4(sp), c at 8(sp); d3-d7/a2-a6 must be kept. */
#ifndef FORM_H
#define FORM_H
#include <gem.h>
struct FORM; struct CONTROL;
typedef void (*HANDLER)(struct FORM *f, struct CONTROL *c);
enum { CT_BUTTON, CT_CHECK, CT_RADIO, CT_LABEL, CT_EDIT, CT_BOX, CT_LIST, CT_CANVAS };
enum { CF_DEFAULT = 1, CF_CANCEL = 2, CF_DISABLED = 4, CF_HIDDEN = 8, CF_CHECKED = 16, CF_CLOSE = 32 };
typedef struct CONTROL {
    short type, x, y, w, h, flags, max;         /* pixels for 8 x 16 characters; scaled to the screen's */
    char *text; HANDLER click, change, draw; const char *name;
    long value;                                 /* list: chosen line, -1 none; check, radio: 0 or 1 */
    struct FORM *form; short ob, top;
} CONTROL;
typedef struct FORM {
    const char *name; char *title; short kind, w, h, n; CONTROL *ctl; HANDLER open, close, key;
    short win, edit, idx, mx, my, clicks, keycode, modal, result, iconified; long tag;
    OBJECT *tree; TEDINFO *ted; short *owner; char *tmpl;
} FORM;
enum { FK_WINDOW, FK_DIALOG };
typedef struct MENUITEM { short kind; char *text; HANDLER click; short ob; } MENUITEM;     /* 0 title, 1 item, 2 line, 3 end */
enum { MK_TITLE, MK_ITEM, MK_LINE, MK_END };
extern FORM *app_forms[]; extern MENUITEM app_menu[]; extern const char app_name[], app_about[];

int app_run(void);                              /* opens the first form and handles events until app_quit */
void app_quit(void);
void app_suspend(void); void app_resume(void);    /* around Pexec under single-tasking TOS; not with windows open */
int form_show(FORM *f);                         /* opens it, or brings it to the front */
int form_modal(FORM *f);                        /* opens it and waits until it is closed; returns f->result */
void form_close(FORM *f);
void form_redraw(FORM *f);
void form_title(FORM *f, const char *title);
CONTROL *form_control(FORM *f, const char *name);
int app_alert(int button, const char *icon_text_buttons);
char *ctl_text(CONTROL *c);
void ctl_set_text(CONTROL *c, const char *s);   /* a list: lines with \n between them */
long ctl_value(CONTROL *c);
void ctl_set(CONTROL *c, long value);
void ctl_enable(CONTROL *c, int on);
void ctl_hide(CONTROL *c, int hide);
void ctl_focus(CONTROL *c);
void ctl_redraw(CONTROL *c);
char *ctl_line(CONTROL *c, char *buf, int size);        /* the chosen line of a list */
void ctl_rect(CONTROL *c, GRECT *r);            /* where a canvas is on the screen */
void menu_enable(MENUITEM *m, int on);
void menu_check(MENUITEM *m, int on);
/* for programs that also have windows of their own: return 1 if the event was yours */
extern int (*hook_message)(short *msg); extern int (*hook_button)(int win, int x, int y, int clicks, int ks); extern int (*hook_key)(int win, int key, int ks); extern void (*hook_timer)(void); extern long hook_ms;
extern void (*app_init)(void);                  /* the project's init= routine: called instead of opening the first form */
extern int app_vdi, app_cw, app_ch, app_colours;             /* for drawing: the VDI handle, the character size */
#endif
