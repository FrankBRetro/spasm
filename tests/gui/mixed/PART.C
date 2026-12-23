#include "FORMS.H"
#include <text.h>
/* shout is called from BASIC; triple and Praise are BASIC routines, declared in EXPORTS.H */
void shout(const char *s) { ctl_set_text(&main_info, s); }
void big_click(FORM *f, CONTROL *c)
{
    Text t = NULL;
    text_format(&t, "%d %s", triple(14), Praise("C", 2.5));
    ctl_set_text(&main_info, t); text_free(&t);
}
