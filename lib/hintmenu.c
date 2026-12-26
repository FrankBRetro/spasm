/* The menu entry for hints: see hint.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <hint.h>
#include <easy.h>

/* on -1: is it on? 0, 1: from now on. The entry in the menu has a tick */
int _hints_kept(int on)
{
    MENUITEM *m;
    if (on < 0)
    {
        on = (int)setting_number("hints", 1);
    }
    else
    {
        set_setting_number("hints", on);
    }
    for (m = app_menu; m->kind != MK_END; m++)
    {
        if (m->click == hints_menu)
        {
            menu_check(m, on);
        }
    }
    return on;
}

void hints_menu(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    hints_show(!hints_shown());
    _hints_kept(hints_shown());
}
