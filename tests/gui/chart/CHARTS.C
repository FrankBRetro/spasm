/* A test for CHART.H and the coloured boxes of tables */
#include "FORMS.H"
#include <chart.h>
#include <table.h>
#include <stdio.h>
#include <string.h>

static CHART chart;
static CHARTITEM items[] = { { "Rent", 1500000000, 1400000000 }, { "Food", 400000000, 500000000 }, { "Nothing", 0, 10 }, { "Boats", 100000000 } };
static const long line[] = { 90, 20, 70 };

static char *words(long v, int brief, char *b)
{
    sprintf(b, brief ? "%ldM" : "%ld M", v / 1000000);
    return b;
}

static char *plain(long v, int brief, char *b)
{
    sprintf(b, "%ld", v);
    return b;
}

static long cost(int item, int column)
{
    return item * 10 + column * 5;
}

static char *label(int column, char *b)
{
    sprintf(b, "Q%d", column + 1);
    return b;
}

void main_open(FORM *f, CONTROL *c)
{
    static const char *const costs[] = { "\x9c" "1,234.50", "-20", "\x9c" "99.00", "7" };
    char b[60];
    int i;
    for (i = 0; i < 4; i++)
    {
        chart_color(i, &items[i].color, &items[i].pattern);
        sprintf(table_swatch(b, items[i].color, items[i].pattern), "%s\t%s", items[i].name, costs[i]);
        table_add(&main_list, b, BLACK, i);
    }
    table_sort(&main_list, 1, 0);
}

void pie_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    ctl_rect(c, &r);
    chart_pie(&chart, r.w, r.h, items, 4, words);
}

void bars_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    ctl_rect(c, &r);
    chart_bars(NULL, r.w, r.h, items, 4, words);
}

void months_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    ctl_rect(c, &r);
    chart_columns(NULL, r.w, r.h, items, 4, 3, cost, label, line, "Goal", plain);
}

void pie_click(FORM *f, CONTROL *c)
{
    char b[40];
    int i = chart_at(&chart, (int)f->x, (int)f->y);
    sprintf(b, "Slice: %s", i < 0 ? "none" : items[i].name);
    ctl_set_text(&main_said, b);
}

void list_change(FORM *f, CONTROL *c)
{
    char b[60], n[20];
    int down, by = table_sorted(c, &down);
    sprintf(b, "Row %ld: %s, by %d %d", ctl_value(c), table_cell(c, (int)ctl_value(c), 0, n, sizeof n), by, down);
    ctl_set_text(&main_said, b);
}
