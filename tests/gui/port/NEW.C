#include "FORMS.H"
#include <stdio.h>
int old_main(void);
void old_end(void);
extern char told[];

void go_it(FORM *f, CONTROL *c)
{
    if (old_main())
    {
        ctl_set_text(&main_l1, told);
        old_end();
    }
}
