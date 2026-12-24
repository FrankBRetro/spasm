/* Folders and files, and the Files object that shows them. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef FOLDER_H
#define FOLDER_H
#include <form.h>
typedef struct FILEINFO { char name[14]; short folder, attr; long size; unsigned short date, time; } FILEINFO;        /* attr: 1 read-only, 2 hidden, 4 system */
int folder_read(const char *path, FILEINFO **list);             /* "C:\\TEXTS\\*.TXT": how many; free(*list) afterwards. -1: there is no such folder */
char *file_date(const FILEINFO *f, char *buf); char *file_time(const FILEINFO *f, char *buf);          /* 2026-12-24 and 09:46; buf: 12 letters */
int drive_there(int drive);                     /* 0 is A: */
/* these return 1 if it worked. A folder is done with all that is in it */
int file_copy(const char *from, const char *to); int file_move(const char *from, const char *to); int file_delete(const char *path); int file_rename(const char *path, const char *name); int folder_make(const char *path);
int file_is_program(const char *path);           /* by its name: .PRG, .TOS... */
int file_is_folder(const char *path);           /* "C:\\" is one too */
const char *file_name(const char *path);        /* the last part */
/* paths, a line for each; folder: with a \ at the end. They ask before a file is replaced, and say what went wrong. How many were done */
int files_copy(const char *paths, const char *folder); int files_move(const char *paths, const char *folder); int files_delete(const char *paths);
int program_run(const char *path, const char *tail);            /* starts it, beside this one if the system can. In programs with forms */

/* the Files object: a table with the files of a folder. It opens folders by itself; its Click is a double click on a file, its Change
 * another folder or another choice. What is dropped on it is copied, if it has no Drop routine of its own */
void files_show(CONTROL *c, const char *path);  /* "C:\\" or "C:\\TEXTS\\*.TXT" */
void files_refresh(CONTROL *c); void files_up(CONTROL *c);
const char *files_folder(CONTROL *c);           /* with a \ at the end */
char *files_path(CONTROL *c, int row, char *buf);               /* the whole path of a row; buf: 140 letters */
const char *files_picked(CONTROL *c);           /* the paths of all that are picked, a line for each; "" if there are none. Until the next call */
void files_view(CONTROL *c, int icons);         /* 1: as icons, 0: with size and date */
#endif
