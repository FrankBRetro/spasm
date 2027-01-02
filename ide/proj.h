/* Projects (.PRJ) and forms (.FRM): text files, read, written and turned into program data. Shared by SpIDE and spform.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef PROJ_H
#define PROJ_H
#include <stdio.h>
#define NAMELEN 32
/* what a window has, as WP_... in FORM.H; without PT_SET it is the usual: title, close, icon, and with sizable full and size */
#define PT_TITLE 1
#define PT_CLOSE 2
#define PT_FULL 4
#define PT_SIZE 8
#define PT_ICON 16
#define PT_RIGHT 32
#define PT_BOTTOM 64
#define PT_SET 128
#define MAXCTL 60
#define MAXFILE 60
#define MAXMENU 150
enum { CT_BUTTON, CT_CHECK, CT_RADIO, CT_LABEL, CT_EDIT, CT_BOX, CT_LIST, CT_CANVAS, CT_COMBO, CT_SPIN, CT_SLIDER, CT_PROGRESS, CT_TABS, CT_IMAGE, CT_ICON, CT_TABLE, CT_FILES, CT_TOOLBAR, CT_DATE, CT_GRID, CT_PAGES, CT_KINDS };
enum { CF_DEFAULT = 1, CF_CANCEL = 2, CF_DISABLED = 4, CF_HIDDEN = 8, CF_CHECKED = 16, CF_CLOSE = 32, CF_BAR = 128, CF_SMALL = 256, CF_SECRET = 512 };
enum { MK_TITLE, MK_ITEM, MK_LINE, MK_END };
enum { PT_ASM, PT_C, PT_MIXED, PT_BASIC };
enum { PK_FORM, PK_DOCUMENT, PK_DOCUMENTS, PK_ACCESSORY, PK_GEM, PK_BACKGROUND, PK_KINDS };       /* what a program with forms is: a document window, one for each document... */
enum { FM_WINDOW, FM_DIALOG, FM_DOCUMENT, FM_DESKTOP, FM_KINDS };        /* the last is a background */
enum { CPU_68000, CPU_68030, CPU_68882, CPU_68040, CPU_8086, CPU_386, CPU_387, CPU_NATIVE, CPU_KINDS };         /* 68882: with a 68030. From the 8086 on: a PC with DOS, or with PC GEM; the 386 in protected mode, by DPMI. Native: a program for the 68000, and behind it one for the computer that SpriNTtoMac runs on: ../docs/NATIVE.md */
#define PC_(cpu) ((cpu) >= CPU_8086 && (cpu) <= CPU_387)
int prj_cpu(const char *name);                           /* the number of a target by its name in a project, or -1 */
void prj_pc_lib(const char *lib, char *pc);             /* the folder of the PC's library, beside the other one */
/* parts of the library that a program can have or not. Themes: also without "with" if the menu has theme_choose; "without" takes that out */
enum { OP_HINTS = 1, OP_KEYS = 2, OP_THEMES = 4, OP_LOOKS = 8, OP_GLASS = 16, OP_SVG = 32, OP_KINDS = 6 };          /* looks and glass need themes */
typedef struct { short type, x, y, w, h, flags, max, page, layout /* 0-3 left, centre, right, stretch; + 4 * top, middle, bottom, stretch */; long tag; char name[NAMELEN], text[240], click[NAMELEN], change[NAMELEN], draw[NAMELEN], over[NAMELEN], drop[NAMELEN], hint[96]; short glass /* 0 as usual, 1 see-through, 2 solid */; } Ctl;
typedef struct { char name[NAMELEN], title[64], open[NAMELEN], close[NAMELEN], key[NAMELEN], done[NAMELEN], draw[NAMELEN], click[NAMELEN], load[NAMELEN], save[NAMELEN], drop[NAMELEN], resize[NAMELEN], move[NAMELEN], front[NAMELEN], iconify[NAMELEN], files[14], palette[14]; short color, pattern, tool, parts, glass; short block, sizable, remember /* 1 its place, 2 its contents */, kind, w, h, n; Ctl c[MAXCTL]; } Form;
typedef struct { short kind; char text[40], click[NAMELEN], opens[NAMELEN]; short flags; } Menu;      /* opens: a form; flags: CF_DISABLED, CF_CHECKED at the start */
typedef struct { char name[NAMELEN], version[14], about[160], init[NAMELEN], early[NAMELEN]; short type, forms, kind, cpu, multitask, with, without /* OP_... */; short nfile; char file[MAXFILE][64]; short nmenu; Menu menu[MAXMENU]; } Proj;
extern const char *const ct_name[CT_KINDS];
const char *prj_load(Proj *p, const char *path);        /* NULL, or what is wrong */
const char *prj_save(const Proj *p, const char *path);
void prj_new(Proj *p, const char *name, int type, int forms, int kind);
int glass_of(const char *s); void glass_say(int g, char *b);     /* yes, no or 70: 1, 2, 70; 0: none of them */
int prj_options(const char *list);                       /* "hints,themes": OP_..., or -1 */
int prj_has(const Proj *p);                              /* the ones it gets, OP_... */
void prj_want(Proj *p, int option, int on);
const char *prj_ext(const Proj *p);                      /* PRG, TOS or ACC */
int in_library(const char *click);                       /* a routine for a menu that is there already */
const char *frm_load(Form *f, const char *path);
const char *frm_save(const Form *f, const char *path);
void frm_new(Form *f, const char *name, int kind);
void about_form(Form *f, const Proj *p);                 /* the About box: from the text of older projects, or a new one */
void prefs_form(Form *f);                                /* a dialog whose contents are settings */
void tool_form(Form *f, const char *name);         /* a tool window */
int form_parts(const Form *f);          /* PT_..., also if they are the usual ones */
int menu_add(Proj *p, const char *text, const char *opens);     /* an entry that opens a form, before Quit; 0: no room or no menu */
int is_name(const char *s);                             /* fit for a C and assembler name? */
int has_ext(const char *file, const char *ext);
extern int prj_native;                                   /* 1: a native version as well, whatever the target. Then prj_generate writes FORMS.C and NATIVE.TXT, the list of its C files, too */
/* FORMS.S and FORMS.H, and the file of arguments for spcc, all in the project's folder */
const char *prj_generate(const Proj *p, const char *dir, const char *lib, int debug);
/* appends an empty routine for an event to a source file, if it is not there */
const char *add_handler(const char *path, const char *name, const char *about);        /* about: lines of comment, or NULL */
int find_handler(const char *path, const char *name);   /* line number from 1, 0 if none */
int lang_of(const char *file);                          /* 1 C, 2 BASIC, 0 assembler */
int find_in_line(const char *line, const char *name, int lang);
#endif
