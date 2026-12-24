/* Common jobs in one call. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef EASY_H
#define EASY_H
#include <stddef.h>
/* ---- files: these work in every program ---- */
char *file_read(const char *path, long *size);  /* the whole file, with a 0 behind it; free() it. NULL: not there, or too big. size may be NULL */
int file_write(const char *path, const void *data, long size);          /* 1: done. The old file is only replaced once the new one is complete */
int file_exists(const char *path);
/* ---- settings: kept in NAME.INF beside the program. NAME is the project's, or that of the first source file. A form that keeps
 * its contents has one for each object, called "form.object" ---- */
const char *setting_text(const char *name, const char *otherwise);        /* up to 199 letters. Copy it if you keep it: the fifth call uses the first one's place again */
long setting_number(const char *name, long otherwise);
int set_setting_text(const char *name, const char *value); int set_setting_number(const char *name, long value);        /* 1: written */
#endif
