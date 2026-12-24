/* Icons, on the background and in windows. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * An Icon object has a picture for each of its states and a caption. You can draw one icon in the designer (hidden, perhaps) and
 * make as many like it as you need while the program runs, on the background:
 *
 *     CONTROL *c = icon_add(&desk_drive, "C:", -1, -1);      icon_set_note(c, "C:\\");
 *
 * Its Click is a double click, its Change says that it was picked or not. Dragged icons take their notes with them: see drag.h. */
#ifndef ICON_H
#define ICON_H
#include <form.h>
typedef const void *PICTURE[3];                 /* .IMG files in the program, each after its length: colour, black and white, low screen; 0: as the first */
extern PICTURE pic_disk, pic_folder, pic_program, pic_file, pic_trash, pic_trash_full;       /* these are always there */
CONTROL *icon_add(CONTROL *pattern, const char *caption, int x, int y);         /* like the pattern, its routines and tag too. x below 0: the next free place. NULL: no memory */
void icon_remove(CONTROL *c);                   /* one that icon_add has made */
CONTROL *icon_next(FORM *f, CONTROL *c);        /* all that can be seen, from NULL */
CONTROL *icon_find(FORM *f, const char *note);  /* the one with that note, or NULL */
int icon_picked(CONTROL *c); void icon_pick(CONTROL *c, int on);
const char *icon_note(CONTROL *c); void icon_set_note(CONTROL *c, const char *note);        /* a text of your own, for example what it stands for. "" if there is none */
void icon_picture(CONTROL *c, const PICTURE *normal, const PICTURE *picked);        /* another picture: &pic_folder. picked may be NULL */
void icons_arrange(FORM *f);                    /* all in columns, from the top left */
void desk_fill(FORM *f, int color, int pattern);        /* how the background (or a form) is filled: pattern 0 to 7, 7 is solid */
#endif
