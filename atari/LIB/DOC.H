/* Documents: windows with scroll bars, one for each open file. A form of the kind "Document" is the pattern that every
 * new window is copied from. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * The form's routines, all  void name(FORM *f, CONTROL *c)  with f the document and c NULL:
 *   Open   a new, empty document: set up f->data, your own data. Before Load, and before there is a window
 *   Load   read the file doc_path(f)            Save  write it. If either fails: doc_error(f, "why")
 *   Draw   draw it, with draw.h                 Click the mouse button was pressed at f->x, f->y; f->clicks is 2 for a double click
 *   Key    f->keycode; set it to 0 if you have used it. Otherwise the arrows and page keys scroll
 *   Close  the document is going: free f->data
 * Objects of the form are a tool bar at the top. They are copies too: use c, or form_control(f, "name"). */
#ifndef DOC_H
#define DOC_H
#include <form.h>
void doc_size(FORM *f, long w, long h);         /* how big the whole document is, in pixels: the scroll bars follow */
void doc_step(FORM *f, int w, int h);           /* how far an arrow scrolls: a letter and a line unless you say otherwise */
void doc_changed(FORM *f);                      /* there is something to save. The title gets a *, and closing asks first */
void doc_saved(FORM *f, const char *path);      /* it was written some other way than with Save, as a script does: no * any more, and this is its name now */
void doc_redraw(FORM *f, long x, long y, long w, long h);       /* calls Draw for a part; form_redraw(f) for all of it */
void doc_show(FORM *f, long x, long y, int w, int h);           /* scrolls until this can be seen */
void doc_area(FORM *f, long *x, long *y, int *w, int *h);       /* what the window shows now */
extern int doc_fine;                            /* 1: who drags a slider moves by single pixels, and not by the steps of the arrows: for pictures and pages */
extern void (*doc_moves)(FORM *f, int over);     /* a document is being scrolled: called before (over 0) and after it, for what lies on top of it or shows where it is */
const char *doc_path(FORM *f);                  /* "" as long as it has no name */
void doc_error(FORM *f, const char *why);       /* in Load and Save */

FORM *doc_new(FORM *pattern);                   /* &frm_name, or NULL for the project's first */
FORM *doc_open(FORM *pattern, const char *path);        /* NULL: it can't be loaded, or the user wants to keep the old one */
int doc_save(FORM *f); int doc_save_as(FORM *f); int doc_close(FORM *f);         /* 0: not done */
FORM *doc_top(void); FORM *doc_next(FORM *f);   /* the one in front, or NULL; all of them, from NULL */

/* for the menu, as they are: click=doc_menu_open */
void doc_menu_new(FORM *f, CONTROL *c); void doc_menu_open(FORM *f, CONTROL *c); void doc_menu_save(FORM *f, CONTROL *c); void doc_menu_save_as(FORM *f, CONTROL *c); void doc_menu_close(FORM *f, CONTROL *c);
#endif
