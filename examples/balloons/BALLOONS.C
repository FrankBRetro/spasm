/* Balloons: a window before and after the flight. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <blit.h>
#include <form.h>
#include "FORMS.H"
#include "SCENE.H"

void main_open(FORM *f, CONTROL *c)
{
    ctl_set_text(&main_how, blit_can() ? "The blitter draws them." : "No blitter, or it is switched off.");
}
void start(FORM *f, CONTROL *c)
{
    if (!fly())
    {
        app_say("This needs a colour monitor, and 140 KB of memory.");
    }
}
