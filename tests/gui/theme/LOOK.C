/* the test of themes, and of asking another program through STREX */
#include "FORMS.H"
#include <strex.h>
#include <stdlib.h>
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
    strex_open("LOOK", none);
}
void ask_it(FORM *f, CONTROL *c)
{
    char *a;
    int rc = strex_ask("FRIEND", "ADDRESS Ann", &a);
    (void)f;
    (void)c;
    ctl_set_text(&main_name, rc ? "nobody" : a ? a : "nothing");
    free(a);
}
