/* A grid: cells in rows and columns, as in a spreadsheet, a timetable or a data sheet. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * The object keeps no texts: it asks your routine for each cell that it draws, so a grid can have thousands of rows. Its text in the
 * designer says how big it is: "100 26 9" is 100 rows and 26 columns of 9 letters, called 1, 2, 3 and A, B, C. Or it names the
 * columns, as a table does: "Name:14\nPrice:8>"; > puts a column to the right.
 *
 *     void cell(CONTROL *c, int row, int col, GRIDCELL *g) { sprintf(g->text, "%d", row * col); }
 *     int store(CONTROL *c, int row, int col, const char *text) { ...; return 1; }
 *     grid_source(&main_grid1, cell, store);
 *
 * With a store routine cells can be changed: typing replaces one, F2 or a double click changes what is there, Esc leaves it as it
 * was. The scroll bars are the window's own (Window's bar, in the properties). Change: another cell or range was chosen, or
 * something was typed. Click: a double click, if there is no store routine. ctl_value(c) is the row. */
#ifndef GRID_H
#define GRID_H
#include <form.h>
#define GRID_TEXT 256
enum { GRID_LEFT, GRID_RIGHT, GRID_CENTRE };
typedef struct GRIDCELL
{
    char text[GRID_TEXT];
    short align, color, paper, style;           /* paper: what is behind the text. style: BOLD, ITALIC... from DRAW.H */
    short editing;                              /* 1: the user is going to change it: give the formula, not its result */
} GRIDCELL;
typedef void (*GRID_GET)(CONTROL *c, int row, int col, GRIDCELL *g);        /* row -1: the head of a column; col -1: that of a row. They have a text already */
typedef int (*GRID_PUT)(CONTROL *c, int row, int col, const char *text);    /* 0: it is not allowed, and stays open */

void grid_source(CONTROL *c, GRID_GET get, GRID_PUT put);
void grid_size(CONTROL *c, int rows, int cols);
void grid_set_width(CONTROL *c, int col, int letters);          /* col -1: that of the row heads; 0 letters: none */
int  grid_width(CONTROL *c, int col);
void grid_goto(CONTROL *c, int row, int col);                   /* chooses it, and scrolls until it can be seen */
void grid_select(CONTROL *c, int row0, int col0, int row1, int col1);
void grid_where(CONTROL *c, int *row, int *col);                /* the cell that was chosen */
void grid_range(CONTROL *c, int *row0, int *col0, int *row1, int *col1);    /* all that are */
int  grid_at(CONTROL *c, int x, int y, int *row, int *col);     /* 1: there is a cell, at f->x, f->y for example. Heads are -1 */
void grid_redraw(CONTROL *c, int row0, int col0, int row1, int col1);       /* only these; ctl_redraw(c) for all */

int  grid_edit(CONTROL *c, const char *text);                   /* as if the user had typed that; NULL: changes what is there */
const char *grid_typed(CONTROL *c);                             /* what is being typed now, or NULL */
int  grid_stop(CONTROL *c, int keep);                           /* ends it; keep: stores it. 0: it was not allowed */
/* for formulas: asked when another cell or range is clicked while one is typed. Puts what to insert into text; 0: nothing */
extern int (*grid_point)(CONTROL *c, const char *typed, int row0, int col0, int row1, int col1, char *text);
#endif
