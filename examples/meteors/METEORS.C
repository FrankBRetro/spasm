/* Meteors: a game with a screen of its own, and a window before and after it. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * The game is in GAME.C. It returns when it is over, and then this program is an ordinary one again. */
#include "FORMS.H"
#include <easy.h>
#include <stdio.h>
#include "GAME.H"

static void show_best(void)
{
    char b[40];
    sprintf(b, "Best so far: %ld", setting_number("best", 0));
    ctl_set_text(&main_best, b);
}

void main_open(FORM *f, CONTROL *c)
{
    show_best();
}

void start(FORM *f, CONTROL *c)
{
    long points = play((int)ctl_value(&main_sound));
    if (points < 0)
    {
        app_say("This needs a colour monitor, and 100 KB of memory.");
        return;
    }
    if (points > setting_number("best", 0))
    {
        set_setting_number("best", points);
    }
    show_best();
}
