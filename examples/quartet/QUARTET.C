/* Quartet: a window before and after the show. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <stdio.h>
#include <form.h>
#include <sprthrd.h>
#include <work.h>
#include "FORMS.H"
#include "QUARTET.H"

void main_open(FORM *f, CONTROL *c)
{
    char s[60];
    int n = work_processors();
    sprintf(s, thr_there() ? "This computer has %d processor%s." : "Without SpriNT they take turns.", n, n == 1 ? "" : "s");
    ctl_set_text(&main_how, s);
    ctl_enable(&main_many, n > 1);
}
void start(FORM *f, CONTROL *c)
{
    int many = (int)ctl_value(&main_many);
    if (!show(many))
    {
        app_say("This needs a colour monitor, and 100 KB of memory.");
        return;
    }
    if (many)
    {
        ctl_enable(&main_many, 0);              /* SpriNT remembers that about a program until it ends */
    }
}
