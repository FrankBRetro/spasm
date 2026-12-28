/* between table.c and folder.c. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef TABLELOW_H
#define TABLELOW_H
#include <table.h>
#include <ctype.h>
#define toupper_(c) toupper((c) & 255)
#define MAXCOL 12
typedef struct { char name[24]; short width, right; } COL;
typedef struct { char *text; short color, picked; long tag; const PICTURE *picture; } ROW;
#define ROWS_SEEN 64
typedef struct TABLE {
    unsigned long looks[ROWS_SEEN]; int shown, shown_n, shown_first;             /* see table_refresh */
    ROW *row; int n, cap; COL col[MAXCOL]; int ncol, sort, down, icons, first, last, tall; short bar_win, bar_size, bar_at;         /* tall: captions of icons have two lines. bar_: what the window's scroll bar shows now */
    char *result; void *more;
    int (*order)(const ROW *a, const ROW *b, int column, int down); int (*open)(CONTROL *c, int row); void (*path)(CONTROL *c, int row, char *buf);     /* what a file list does its own way */
} TABLE;
#endif
