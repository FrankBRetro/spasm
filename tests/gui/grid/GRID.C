/* A grid, drawings in files, and the clipboard. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "FORMS.H"
#include <draw.h>
#include <meta.h>
#include <share.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char text[60][30][12];
static META *file;

static void cell(CONTROL *c, int row, int col, GRIDCELL *g)
{
    (void)c;
    if (row >= 0 && col >= 0)
    {
        strcpy(g->text, text[row][col]);
        g->align = isdigit(*g->text) ? GRID_RIGHT : GRID_LEFT;
    }
}

static int store(CONTROL *c, int row, int col, const char *s)
{
    (void)c;
    if (*s == '?')
    {
        return 0;
    }
    sprintf(text[row][col], "%.11s", s);
    return 1;
}

static void given(const char *path)
{
    char b[80];
    sprintf(b, "Given %.60s", path);
    ctl_set_text(&main_what, b);
}

void main_open(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    grid_source(&main_cells, cell, store);
    share_files(given);
}

void moved(FORM *f, CONTROL *c)
{
    char b[80];
    int r0, c0, r1, c1;
    (void)f;
    grid_range(c, &r0, &c0, &r1, &c1);
    sprintf(b, "%d,%d to %d,%d %s", r0, c0, r1, c1, grid_typed(c) ? grid_typed(c) : "");
    ctl_set_text(&main_what, b);
}

static void picture(void)
{
    draw_color(RED);
    draw_slice(4, 4, 50, 50, 0, 120);
    draw_color(BLUE);
    draw_box(70, 10, 30, 40);
    draw_color(BLACK);
    draw_line(110, 10, 150, 50);
    draw_text(160, 20, "Drawn");
}

void chart_draw(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (file)
    {
        meta_draw(file, 0, 0, 360, 60);
    }
    else
    {
        picture();
    }
}

void save_it(FORM *f, CONTROL *c)
{
    char p[140];
    (void)f;
    (void)c;
    clip_clear();
    clip_put("TXT", "words", 5);
    if (meta_begin(clip_path("GEM", p), 360, 60))
    {
        picture();
        meta_end();
    }
    file = meta_load(p);
    ctl_redraw(&main_chart);
}
