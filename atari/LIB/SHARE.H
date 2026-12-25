/* Working together with other programs: the clipboard, "open this in that program", files that others send, and drag and drop
 * between programs. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * The clipboard is a folder, with one file for each form in which the same thing is there: SCRAP.TXT for a text, SCRAP.CSV for a table, SCRAP.GEM for
 * a drawing, SCRAP.IMG for a picture, SCRAP.WAV for a sound. A program that copies clears it, and puts in all the forms that it can make:
 *
 *     clip_clear(); clip_put("CSV", table, size); clip_put("TXT", text, size);
 *
 * One that pastes looks for those that it likes, the best one first: s = clip_get("CSV", &size). */
#ifndef SHARE_H
#define SHARE_H
#include <form.h>
int   clip_clear(void);                                 /* 0: there is no clipboard, and none can be made */
int   clip_put(const char *kind, const void *data, long size);
char *clip_get(const char *kind, long *size);           /* free() it; there is a 0 behind it. NULL: nothing of this kind. size may be NULL */
int   clip_has(const char *kind);
char *clip_path(const char *kind, char *buf);           /* the file's name, for routines that write files themselves; buf: 140 letters */

/* files for us: those on the command line, and those that other programs send later (VA_START, as desktops do under MultiTOS). Call it in the first Open routine,
 * or in the project's init routine. The routine gets one path at a time */
void share_files(void (*open)(const char *path));
void share_listen(void (*open)(const char *path));     /* only those that are sent later: for programs with documents, which open the others by themselves */
/* opens a file in another program: the one that is running already, or else it is started. program: "FSHEET", looked for in the folder of the
 * programs (C:\APPS\FSHEET\FSHEET.PRG), or a whole path. 0: it was not found */
int share_open(const char *program, const char *file);
int share_running(const char *program);                 /* its number, or -1 */

void share_changed(const char *path);                   /* tells the desktop that files on this path's drive have changed, so that it looks again */

/* drag and drop between programs, under MultiTOS: after share_files, things that are dragged out of our windows go to the program under the mouse, and what others drop on
 * us comes to the Drop routines, as if it were our own. drop_kind tells what it is */
const char *drop_kind(void);                            /* "" from ourselves; "ARGS": files; ".TXT", ".CSV"...: drop_text is the text itself */
#endif
