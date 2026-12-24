/* A small calendar: a month with entries, which are kept in CALENDAR.TXT, a line for each: 2026-12-24 r What.
   Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "FORMS.H"
#include <draw.h>
#include <drag.h>
#include <easy.h>
#include <text.h>
#include <stdlib.h>
#include <string.h>

#define FILENAME "CALENDAR.TXT"
static Text entries = NULL;                     /* what is in the file */

/* writes the entries into the object */
static void show(void)
{
    const char *p = text_c(entries); char line[80]; int n; long day;
    calendar_clear(&main_month, DATE_NONE);
    while (*p)
    {
        n = strcspn(p, "\r\n");
        if (n > 13 && n < 80)
        {
            memcpy(line, p, n); line[n] = 0; line[10] = 0; day = date_parse(line);
            if (day != DATE_NONE) calendar_note(&main_month, day, line + 13, line[11] == 'r' ? RED : BLACK);
        }
        p += n; while (*p == '\r' || *p == '\n') p++;
    }
    ctl_redraw(&main_month);
}
static void save(void)
{
    if (!file_write(FILENAME, text_c(entries), text_length(entries))) app_say("The entries could not be saved.");
}

void main_open(FORM *f, CONTROL *c)
{
    char *b = file_read(FILENAME, NULL);
    if (b) { text_set(&entries, b); free(b); }
    show(); month_change(f, &main_month);
}
/* the line below the month */
void month_change(FORM *f, CONTROL *c)
{
    char b[60];
    ctl_set_text(&main_day, date_format(ctl_value(c), "%A %d %B %y, week %W", b, 60));
}
void go_today(FORM *f, CONTROL *c)
{
    ctl_set(&main_month, date_today()); month_change(&frm_main, &main_month);
}
void new_entry(FORM *f, CONTROL *c)
{
    ctl_set(&entry_day, ctl_value(&main_month)); ctl_set_text(&entry_what, ""); ctl_set(&entry_red, 0); form_show(&frm_entry);
}
void entry_done(FORM *f, CONTROL *c)
{
    if (!f->result || !*ctl_text(&entry_what)) return;
    text_add_format(&entries, "%s %c %s\n", ctl_text(&entry_day), ctl_value(&entry_red) ? 'r' : '-', ctl_text(&entry_what));
    save(); show(); ctl_set(&main_month, ctl_value(&entry_day)); month_change(&frm_main, &main_month);
}
void delete_entries(FORM *f, CONTROL *c)
{
    char day[12]; Text rest = NULL; const char *p = text_c(entries); int n;
    strcpy(day, ctl_text(&main_month));
    while (*p)
    {
        n = strcspn(p, "\n"); if (p[n]) n++;
        if (strncmp(p, day, 10)) text_add_part(&rest, p, n);
        p += n;
    }
    text_free(&entries); entries = rest; save(); show();
}
/* a text dropped on a day becomes an entry */
void month_drop(FORM *f, CONTROL *c)
{
    char b[12]; long day = calendar_at(c);
    if (day == DATE_NONE) return;
    text_add_format(&entries, "%s - %.40s\n", date_format(day, "%y-%m-%D", b, 12), drop_text()); save(); show();
}
