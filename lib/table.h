/* Tables: rows with columns that can be sorted, or the same rows as icons. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * The columns are in the object's text, one line for each: "Name:14\nSize:8>\nDate:10". The number is the width in letters; > puts
 * it to the right and sorts it as a number. Without a text it is a plain list, of which several lines can be picked.
 * ctl_set_text(c, "a\tb\tc\nd\te\tf") puts in all rows at once. After any of the calls below: ctl_redraw(c). */
#ifndef TABLE_H
#define TABLE_H
#include <form.h>
#include <icon.h>
void table_columns(CONTROL *c, const char *columns);
int table_add(CONTROL *c, const char *cells, int color, long tag);              /* a row: cells with \t between them. Its number, from 0; -1: no memory */
void table_delete(CONTROL *c, int row); void table_clear(CONTROL *c);
int table_rows(CONTROL *c); int table_at(CONTROL *c, int x, int y);     /* the row at a place, such as f->x, f->y in a Drop routine; -1: none */
char *table_cell(CONTROL *c, int row, int column, char *buf, int size); void table_set_cell(CONTROL *c, int row, int column, const char *text);
long table_tag(CONTROL *c, int row);
char *table_swatch(char *cell, int color, int pattern);         /* a coloured box at the beginning of a cell: writes three letters, and tells where the text goes on */
void table_color(CONTROL *c, int row, int color); void table_icon(CONTROL *c, int row, const PICTURE *picture);
int table_picked(CONTROL *c, int after);        /* the next picked row after this one: start with -1. -1: no more */
void table_pick(CONTROL *c, int row, int on);   /* row -1: all */
void table_sort(CONTROL *c, int column, int down);              /* a click on a column's head does it too */
int table_sorted(CONTROL *c, int *down);         /* by which column it is sorted, or -1: to sort new rows in the same way */
void table_refresh(CONTROL *c);                 /* in place of ctl_redraw after cells have changed: only draws the rows that look different */
void table_view(CONTROL *c, int icons);         /* 1: as icons, 0: as rows */
int table_icons(CONTROL *c);                    /* which of them it is now */
#endif
