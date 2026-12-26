/* one of each object, with hints, for the keyboard and for the looks of other systems */
#include "FORMS.H"
#include <strex.h>
#include <stdlib.h>
void go_it(FORM *f, CONTROL *c)
{
    (void)c;
    form_title(f, "Played");
}
static long none(char *cmd, char *arg)
{
    (void)cmd;
    (void)arg;
    return STREX_UNKNOWN;
}
void begin(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    static const char *const rows[] = { "Nocturne\t4:30", "Clair de lune\t5:02", "Arabesque\t3:41", "Reverie\t4:15", "Golliwogg\t2:50", "La mer\t23:10" };
    int i;
    for (i = 0; i < 6; i++)
    {
        table_add(&main_words, rows[i], 0, i);
    }
    table_pick(&main_words, 1, 1);
    ctl_set(&main_li, 2);
    ctl_set(&main_s, 40);
    ctl_set(&main_p, 65);
    toolbar_press(&main_bar, 4, 1);
    strex_open("LOOK", none);
}
void open_it(FORM *f, CONTROL *c)
{
    static char p[140] = "C:\\DEMO\\";
    (void)f;
    (void)c;
    if (file_pick(p, "Open", "*.*"))
    {
        app_say(p);
    }
}
