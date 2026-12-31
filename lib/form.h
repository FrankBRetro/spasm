/* Forms: windows and dialogs drawn in SpIDE, with events. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * Everything is drawn with the VDI and the AES in windows, clipped to what is visible of them, in the system's font and
 * scaled to its size: 8 x 16 units are one letter.
 * What to draw with is in draw.h, documents are in doc.h.
 * Handlers are   void name(FORM *f, CONTROL *c);   in assembly: _name, f at 4(sp), c at 8(sp); d3-d7/a2-a6 must be kept. */
#ifndef FORM_H
#define FORM_H
#include <gem.h>
#include <draw.h>
struct FORM; struct CONTROL;
typedef void (*HANDLER)(struct FORM *f, struct CONTROL *c);
enum { CT_BUTTON, CT_CHECK, CT_RADIO, CT_LABEL, CT_EDIT, CT_BOX, CT_LIST, CT_CANVAS, CT_COMBO, CT_SPIN, CT_SLIDER, CT_PROGRESS, CT_TABS, CT_IMAGE, CT_ICON, CT_TABLE, CT_FILES, CT_TOOLBAR, CT_DATE, CT_GRID, CT_PAGES };
enum { AT_LEFT, AT_CENTRE, AT_RIGHT, WIDER, AT_TOP = 0, AT_MIDDLE = 4, AT_BOTTOM = 8, HIGHER = 12, SHARE_ACROSS = 16, SHARE_DOWN = 32 };       /* layout: one of the first four and one of the others, added. It holds for what the object lies in: a box, tabs, pages, or the form. Share: it takes its part of the new room, beside others that do so too */
enum { CF_DEFAULT = 1, CF_CANCEL = 2, CF_DISABLED = 4, CF_HIDDEN = 8, CF_CHECKED = 16, CF_CLOSE = 32, CF_PICKED = 64, CF_BAR = 128, CF_SMALL = 256, CF_SECRET = 512 };       /* picked: an icon; bar: a table or file list that uses the window's own scroll bar and has none itself; small: a tool bar with small pictures; small: a canvas without a frame, also right below a document's title; secret: a field for a password, that shows stars. ctl_text gives what was typed, but scripts do not get it */
typedef struct CONTROL {
    short type, x, y, w, h, flags, max;         /* pixels for 8 x 16 characters; scaled to the screen's */
    char *text; HANDLER click, change, draw; const char *name;
    long value;                                 /* list, combo, tabs: chosen line, -1 none; check, radio: 0 or 1; spin, slider, progress: the number; image: which of its pictures, from 0 */
    struct FORM *form; short ob, top, page;     /* page: shown only while the tabs are on it (1...); 0 always */
    long low, high, step; char *str;            /* from a text like "0 100 5"; what is typed into a combo box */
    short layout;                               /* where it goes when the window is made bigger */
    long tag;                                   /* a number of your own, from the properties: which of several objects with one routine? */
    const void *picture; struct IMAGE *image;   /* an Image's files, if they are in the program; one that was loaded later */
    void *data;                                 /* what a table or an icon keeps */
    HANDLER over, drop;                         /* the mouse comes (f->over 1) or goes; something is dropped on it: see drag.h */
    const char *hint;                           /* what it is for: shown when the mouse rests on it, see hint.h */
    short glass;                                /* GLASS_...: whether one sees through its background, on SpriNTtoMac */
} CONTROL;
typedef struct FORM {
    const char *name; char *title; short kind, w, h, n; CONTROL *ctl; HANDLER open, close, key, done;     /* done: after it is closed, with f->result */
    short block;                                /* 1: form_show waits like form_modal */
       short win, edit, idx, mx, my, clicks, keycode, modal, result, iconified; long tag;
    OBJECT *tree; TEDINFO *ted; short *owner; char *tmpl;
    HANDLER draw, click, load, save; char *files;       /* documents: see doc.h */
    void *data;                                 /* the program's own */
    long x, y;                                  /* in a Click routine: where, in the document or canvas */
    struct DOC *doc;
    void *basic;                                /* the DOCUMENT variables of a BASIC program */
    short remember;                             /* 1: its window opens where it was the last time; 2: its contents are settings, see easy.h */
    short sizable, ex, ey, fulled;              /* can the user size it? By how much it is bigger than it was drawn, in pixels */
    HANDLER drop; short color, pattern;         /* what it is filled with; 0, 0: as usual */
    const void *palette; short over, copy, tool;      /* an .IMG file whose colours are the screen's while the program is in front (backgrounds). tool: clicks work without bringing the window to the front */
    HANDLER resize, move, front, iconify;       /* something has happened to the window; resize also comes once when it opens */
    short wide, high;                           /* in a Resize routine: the room inside the window, in pixels, without borders and sliders */
    short parts;                                /* what the window has: WP_..., added; 0: the usual */
    short scroll_x, scroll_y;                   /* how far it is scrolled, in pixels: form_scroll changes it */
    short in_front, left, top, was;             /* in_front: 1 while it is the top window. The others are for the library */
    short glass;                                /* GLASS_NO: solid, also if the user wants see-through windows; GLASS_YES: a document's paper too */
    short parts_told;                           /* for glass.c */
} FORM;
enum { WP_TITLE = 1, WP_CLOSE = 2, WP_FULL = 4, WP_SIZE = 8, WP_ICON = 16, WP_RIGHT = 32, WP_BOTTOM = 64, WP_SET = 128 };         /* title bar, boxes to close, enlarge, size and iconify, scroll bars; set: these and no others */
enum { GLASS_USUAL, GLASS_YES, GLASS_NO };       /* usual: the backgrounds of forms, tool bars and pages, but not fields, lists and buttons. 10 to 99: see-through with that much of its own */
enum { FK_WINDOW, FK_DIALOG, FK_DOCUMENT, FK_DESKTOP };
typedef struct MENUITEM { short kind; char *text; HANDLER click; short ob; FORM *opens; short flags; } MENUITEM;     /* 0 title, 1 item, 2 line, 3 end; flags: CF_DISABLED, CF_CHECKED at the start */
enum { MK_TITLE, MK_ITEM, MK_LINE, MK_END };
extern FORM *app_forms[]; extern MENUITEM app_menu[]; extern const char app_name[], app_about[], app_version[]; extern FORM *app_about_form; extern const short app_multitask;     /* the project's setting */

int app_run(void);                              /* opens the first form and handles events until app_quit */
void app_quit(void);
void app_suspend(void); void app_resume(void);    /* around Pexec under single-tasking TOS; not with windows open */
void form_scroll(FORM *f, int x, int y);        /* a form that is bigger than its window: what is at its top left corner, in pixels */
int form_show(FORM *f);                         /* opens it, or brings it to the front */
int form_modal(FORM *f);                        /* opens it and waits until it is closed; returns f->result: 0 cancelled, or the
                                                   number of the button from 1. Other programs carry on, this one's other
                                                   windows are redrawn but do not answer */
int form_wait(FORM *f);                         /* waits for it as well, but everything else goes on: other windows, the menu bar, other dialogs. 0 at once if it is open already */
void app_recent(const char *path);              /* a document has been opened or written: for the list of recent ones that SpriNT's desktop has. Documents of doc.h do it themselves */
int app_poll(void);                             /* during long work: deals with what has happened and returns at once;
                                                   0 if the program is to end */
int app_waiting(void);                          /* while a lot is drawn: 1 if a key, a click or a message waits. Then stop, mark what is left and draw it later.
                                                   Ask as often as you like: it only looks ten times a second. The event is not lost */
FORM *form_new(FORM *pattern);                  /* another window like this one, not open yet; it is gone when it is closed. Use c and form_control(f, "name") in its routines */
int form_add(FORM *f); void form_drop(FORM *f); /* forms made while the program runs */
void form_close(FORM *f);
void form_redraw(FORM *f);
void form_title(FORM *f, const char *title);
void form_where(FORM *f, GRECT *r); void form_place(FORM *f, int x, int y, int w, int h);        /* the whole window, on the screen; only documents and forms that can be sized change their size. Before form_show: where it will open */
void win_tile(void); void win_cascade(void);    /* all windows but dialogs. For the menu: click=win_menu_tile, win_menu_cascade, win_menu_next */
void win_menu_tile(FORM *f, CONTROL *c); void win_menu_cascade(FORM *f, CONTROL *c); void win_menu_next(FORM *f, CONTROL *c);
int form_drag(FORM *f);                         /* in a Click routine: while (form_drag(f)) ... waits until the mouse has moved,
                                                   to f->x, f->y; 0 when the button is let go */
CONTROL *form_control(FORM *f, const char *name);
int app_alert(int button, const char *icon_text_buttons);       /* like form_alert; with the multitasking setting in a window */
void app_say(const char *text);                 /* a message: the text is folded to fit */
int app_yes(const char *text);                  /* a question: 1 for Yes */
int app_ask(const char *question, char *answer, int size);      /* a line of text; answer: in the suggestion, out what was typed. 0: Cancel */
void app_every(long ms, HANDLER routine);       /* calls routine(NULL, NULL) again and again, about so many thousandths of a second apart; 0, NULL stops it */
/* file selectors. path: where to start, perhaps with a name; mask: "*.TXT" */
int file_pick(char *path, const char *title, const char *mask);        /* waits; 1 and the choice in path (128 letters) */
extern int file_or_folder;                      /* 1 before file_pick: OK without a name gives the folder that is shown, with a \ at its end. Only for that call */
int folder_pick(char *path, const char *title);          /* the same for a folder: the path ends with a \\, before and after */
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
void ctl_move(CONTROL *c, int x, int y); void ctl_size(CONTROL *c, int w, int h);         /* as in the designer: 8 x 16 is a letter. c->x, c->y, c->w, c->h tell */
void ctl_focus(CONTROL *c);
void ctl_glass(CONTROL *c, int how);            /* GLASS_YES, GLASS_NO, GLASS_USUAL or 10 to 99 per cent; only with the option "glass" */
int  app_glass(int percent);                     /* how solid this program's windows are, 10 to 100, whatever the user has set for all; 0: as set; -1: only asks. 1: this system shows it. Also only with that option */
void ctl_redraw(CONTROL *c);
char *ctl_line(CONTROL *c, char *buf, int size);        /* the chosen line of a list or table; of a Files object its path */
/* for driving a program from outside, as strex.c does */
void app_key(int key, int ks);                  /* as if it had been pressed */
FORM *form_waiting(void); FORM *form_top(void); FORM *form_next(FORM *f); void form_front(FORM *f);        /* the modal one; the one in front; all, from NULL */
int ctl_usable(CONTROL *c); void ctl_press(CONTROL *c); int menu_run(MENUITEM *m, int go);          /* go 0: only whether it could be chosen */
/* text on the screen, in the system's font, at most w pixels wide; in a Draw routine draw_text is simpler */
void app_text(int x, int y, const char *s, int w); int app_text_width(const char *s, int n);
void ctl_rect(CONTROL *c, GRECT *r);            /* where a canvas is on the screen */
void menu_enable(MENUITEM *m, int on);
void menu_check(MENUITEM *m, int on);
void menu_label(MENUITEM *m, const char *text);  /* another text, perhaps with another shortcut behind a \t: ^A to ^Z, F1 to F10. "": the entry is left out */
#endif
