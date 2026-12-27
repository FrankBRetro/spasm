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
typedef const void *PICTURE[4];                 /* .IMG files in the program, each after its length: colour, black and white, low screen; 0: as the first. Then an SVG, or 0 */
extern PICTURE pic_disk, pic_folder, pic_program, pic_file, pic_trash, pic_trash_full;       /* these are always there */
CONTROL *icon_add(CONTROL *pattern, const char *caption, int x, int y);         /* like the pattern, its routines and tag too. x below 0: the next free place. NULL: no memory */
void icon_remove(CONTROL *c);                   /* one that icon_add has made */
CONTROL *icon_next(FORM *f, CONTROL *c);        /* all that can be seen, from NULL */
CONTROL *icon_find(FORM *f, const char *note);  /* the one with that note, or NULL */
int icon_picked(CONTROL *c); void icon_pick(CONTROL *c, int on);
const char *icon_note(CONTROL *c); void icon_set_note(CONTROL *c, const char *note);        /* a text of your own, for example what it stands for. "" if there is none */
void icon_picture(CONTROL *c, const PICTURE *normal, const PICTURE *picked);        /* another picture: &pic_folder. picked may be NULL */
void icons_arrange(FORM *f);                    /* all in columns, from the top left */
/* an .IMG file behind the icons: over and over again, once in the middle, or stretched to the screen's size; + DESK_COLOURS: the screen takes
 * the picture's colours while the program is in front. "": none. 0: it cannot be read, or there is not enough memory */
enum { DESK_TILED, DESK_CENTRED, DESK_STRETCHED, DESK_COLOURS = 4 };
int desk_picture(FORM *f, const char *path, int how);
void desk_colours(FORM *f, const short (*rgb)[3]);        /* the screen's 16 colours while the program is in front: red, green and blue of each pen from DRAW.H, 0 to 1000. NULL: those of the system */
void desk_fill(FORM *f, int color, int pattern);        /* how the background (or a form) is filled: pattern 0 to 7, 7 is solid */
#endif
