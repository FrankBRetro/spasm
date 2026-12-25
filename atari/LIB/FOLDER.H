/* Folders and files, and the Files object that shows them. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef FOLDER_H
#define FOLDER_H
#include <form.h>
#include <icon.h>
typedef struct FILEINFO { const char *name; short folder, attr; long size; unsigned short date, time; } FILEINFO;        /* attr: 1 read-only, 2 hidden, 4 system */
int folder_read(const char *path, FILEINFO **list);             /* "C:\\TEXTS\\*.TXT": how many; free(*list) afterwards, the names go with it. Names can be long: up to 120 letters, with spaces, several dots or none. -1: there is no such folder */
char *file_date(const FILEINFO *f, char *buf); char *file_time(const FILEINFO *f, char *buf);          /* 2026-12-24 and 09:46; buf: 12 letters */
int drive_there(int drive);                     /* 0 is A: */
/* these return 1 if it worked. A folder is done with all that is in it */
int file_copy(const char *from, const char *to); int file_move(const char *from, const char *to); int file_delete(const char *path); int file_rename(const char *path, const char *name); int folder_make(const char *path);
int file_is_program(const char *path);           /* by its name: .PRG, .TOS... */
int file_is_folder(const char *path);           /* "C:\\" is one too */
const char *file_name(const char *path);        /* the last part */
int file_name_max(const char *path);            /* how long a name can be where that path is: 12 for 8.3 names, or more */
void file_name_fit(char *path);                 /* turns the name into an 8.3 one if the drive has no others. The file selector does it already */
/* paths, a line for each; folder: with a \ at the end. They ask before a file is replaced, and say what went wrong. How many were done */
int files_copy(const char *paths, const char *folder); int files_move(const char *paths, const char *folder); int files_delete(const char *paths);
/* for desktops and the like: NULL, or your own routines. files_look is asked about each file that a Files object is going to show, and can give
 * it another picture; 0: leave it out; FILES_PEN(BLUE): show it in that colour, or 1. folder_step comes before each file that is copied, moved or deleted, also in folders; 0: stop there */
#define FILES_PEN(color) (16 + (color))
extern int (*files_look)(const char *folder, const FILEINFO *f, const PICTURE **icon); extern int (*folder_step)(const char *path);
int program_run(const char *path, const char *tail);            /* starts it, beside this one if the system can. In programs with forms */

/* the Files object: a table with the files of a folder. It opens folders by itself; its Click is a double click on a file, its Change
 * another folder or another choice. What is dropped on it is copied, if it has no Drop routine of its own */
void files_show(CONTROL *c, const char *path);  /* "C:\\" or "C:\\TEXTS\\*.TXT" */
void files_refresh(CONTROL *c); void files_up(CONTROL *c);     /* above C:\ is the list of the disks */
void files_disks(CONTROL *c);                   /* shows that list */
const char *files_folder(CONTROL *c);           /* with a \ at the end; "" for the list of the disks */
char *files_path(CONTROL *c, int row, char *buf);               /* the whole path of a row; buf: 140 letters */
const char *files_picked(CONTROL *c);           /* the paths of all that are picked, a line for each; "" if there are none. Until the next call */
void files_view(CONTROL *c, int icons);         /* 1: as icons, 0: with size and date */
#endif
