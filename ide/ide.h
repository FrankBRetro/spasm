/* SpIDE - a visual development environment for spasm and spcc. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef IDE_H
#define IDE_H
#include <gem.h>
#include <tos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
/* proj.h and form.h share some names with the same values */
#define CT_BUTTON P_BUTTON
#define CT_CHECK P_CHECK
#define CT_RADIO P_RADIO
#define CT_LABEL P_LABEL
#define CT_EDIT P_EDIT
#define CT_BOX P_BOX
#define CT_LIST P_LIST
#define CT_CANVAS P_CANVAS
#define CT_COMBO P_COMBO
#define CT_SPIN P_SPIN
#define CT_SLIDER P_SLIDER
#define CT_PROGRESS P_PROGRESS
#define CT_TABS P_TABS
#define CT_IMAGE P_IMAGE
#define CT_ICON P_ICON
#define CT_TABLE P_TABLE
#define CT_FILES P_FILES
#define CT_TOOLBAR P_TOOLBAR
#define CT_PAGES P_PAGES
#define CT_DATE P_DATE
#define CT_GRID P_GRID
#define CF_DEFAULT P_DEFAULT
#define CF_CANCEL P_CANCEL
#define CF_DISABLED P_DISABLED
#define CF_HIDDEN P_HIDDEN
#define CF_CHECKED P_CHECKED
#define CF_CLOSE P_CLOSE
#define CF_BAR P_BAR
#define CF_SMALL P_SMALL
#define CF_SECRET P_SECRET
#define MK_TITLE P_TITLE
#define MK_ITEM P_ITEM
#define MK_LINE P_LINE
#define MK_END P_END
#include "proj.h"
#undef CT_BUTTON
#undef CT_CHECK
#undef CT_RADIO
#undef CT_LABEL
#undef CT_EDIT
#undef CT_BOX
#undef CT_LIST
#undef CT_CANVAS
#undef CT_COMBO
#undef CT_SPIN
#undef CT_SLIDER
#undef CT_PROGRESS
#undef CT_TABS
#undef CT_IMAGE
#undef CT_ICON
#undef CT_TABLE
#undef CT_FILES
#undef CT_TOOLBAR
#undef CT_PAGES
#undef CT_DATE
#undef CT_GRID
#undef CF_DEFAULT
#undef CF_CANCEL
#undef CF_DISABLED
#undef CF_HIDDEN
#undef CF_CHECKED
#undef CF_CLOSE
#undef CF_BAR
#undef CF_SMALL
#undef CF_SECRET
#undef MK_TITLE
#undef MK_ITEM
#undef MK_LINE
#undef MK_END
#include "FORMS.H"
#include <formlow.h>

enum { W_EDIT, W_FORM, W_PROJ, W_OUT };
typedef struct Win {                            /* a window of ours */
    short h, kind; long top, left; short rows, cols; GRECT work, full; char name[80]; short fulled, icon; void *d; struct Win *next;
} Win;
/* text in lines: editor, output, project list */
typedef struct Step { long y; int oldn, newn; char **old; long cy; short cx; struct Step *next; } Step;
typedef struct Doc { char **l; long n, cap; long cy; short cx; short sel; long ay; short ax; short dirty, readonly, tabs, lf; char path[130]; Step *undo; short typing; char *st; long stn, stcap; } Doc;       /* st: is line n inside a C comment? known for stn lines. lf: the file's lines end with LF alone */
typedef struct Design { Form f; char at[MAXCTL];          /* the page that shows, of tabs and pages */ short dirty, sel, tool; char path[130]; Form *undo; } Design;

extern Win *wins; extern Proj prj; extern int have_prj, prj_dirty; extern char prj_path[130], prj_dir[130], tool_dir[130]; extern GRECT desk;
/* ide.c */
Win *win_open(int kind, const char *name, void *d, const GRECT *r); Win *win_find(int h); Win *win_top(void); void win_close(Win *w); void win_title(Win *w); void win_redraw(Win *w); void win_area(Win *w, GRECT *r); void win_sliders(Win *w);
int cannot(const char *what, const char *why); int ask_save(const char *name);          /* 1 save, 2 do not, 3 cancel */
const char *leaf(const char *path); void path_of(char *out, const char *file); int pick(char *path, const char *title, const char *mask); void prj_changed(void); void menus(void); void set_text(CONTROL *c, const char *s);
void open_file(const char *path, long line); void open_handler(const char *name, int lang); void output(const char *s); void output_clear(void); int bp_at(const char *path, long line); void bp_move(const char *path, long from, long delta); int bp_toggle(const char *path, long line);
int ide_busy(void); int ide_build(int dbg); int ide_can_run(void); void ide_run(void); int ide_exists(const char *p); int ide_save(void); void ide_open(const char *p); void win_front(Win *w); void file_quit(void);
/* picture.c, and what design.c does when a file has changed */
void picture_open(const char *name); int picture_leave(void); int picture_top(void); void picture_menu(void); void pictures_again(void);
/* rexx.c */
void rexx_open(void); void rexx_built(int ok); int rexx_cannot(const char *what, const char *why);
/* edit.c */
Doc *doc_new(void); void doc_free(Doc *d); const char *doc_load(Doc *d, const char *path); const char *doc_save(Doc *d); void doc_add(Doc *d, const char *s);
void edit_draw(Win *w, const GRECT *clip); void edit_key(Win *w, int key, int ks); void edit_click(Win *w, int x, int y, int clicks, int ks); void edit_goto(Win *w, long line); void edit_view(Win *w); long edit_height(Win *w);
void edit_cut(Win *w, int copy_only); void edit_paste(Win *w); void edit_undo(Win *w); void edit_all(Win *w); int edit_find(Win *w, const char *s, int word, int from_start); int edit_replace(Win *w, const char *from, const char *to, int all);
int scrap_write(const char *s, long n); char *scrap_read(void);
Win *win_top_edit(void); const char *edit_indent(Win *w); int edit_word(Win *w, char *b, int max); void edit_drop_word(Win *w); void edit_put(Win *w, const char *text, int stay); int edit_braces(Win *w); int edit_rename(Win *w, const char *from, const char *to);
/* braces.c */
int api_wrap(CONTROL *c, const char *s, int bold, int y); void act_insert(void); int form_names(char *all, int max);
/* inspect.c, and what design.c does for it: line i of a page (0 properties, 1 events). 0: not for this object, below 0: no more */
enum { IP_TEXT = 1, IP_NUMBER, IP_YES, IP_CHOICE, IP_EVENT, IP_FILE };
void insp_refresh(Win *w); Win *insp_window(void); void insp_show(void); int design_get(Win *w, int page, int i, char *value, const char **name); void design_set(Win *w, int page, int i, const char *s); void design_choices(Win *w, int i, char *list); void design_items(Win *w, char *b, int max); void design_go(Win *w, int i); int pick_image(char *name); void design_tree(Win *w); void form_mcode(void); void api_look(void); int design_event(const Form *f, const char *routine, int basic, char *text, char *event);          /* action.c, and what it needs */
extern int kr_braces, align_braces; char *braces(const char *s, int kr, int com); int code_end(const char *s, int *com);
/* ide.c: what is written above a new routine */
int pick_image(char *name); extern int describe; void form_names(char *b, int max); void about_edit(void);
void menu_code(int i, int lang); void routine_langs(const char *const *name, int n, char *lang);
/* lookup.c */
enum { S_TEXT, S_COMMENT, S_STRING, S_WORD, S_DIRECTIVE, S_NUMBER };
int is_source(const char *path); int classify(const char *s, int lang, int st, char *k, int max); extern int coloured;
Doc *doc_of(const char *path); Design *design_of(const char *path); void open_object(const char *path, int n); void output_more(const char *s);
/* design.c */
void design_draw(Win *w, const GRECT *clip); void design_click(Win *w, int x, int y, int clicks, int ks); void design_key(Win *w, int key, int ks); void design_size(Win *w); void design_delete(Win *w); void design_copy(Win *w, int cut); void design_paste(Win *w); void design_props(Win *w); void design_code(Win *w); void design_undo(Win *w); void design_events(Win *w); const char *event_text(int lang); void event_of_menu(const Menu *m); const char *design_save(Design *d);
#endif
