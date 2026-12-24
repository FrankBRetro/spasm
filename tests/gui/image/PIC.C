#include "FORMS.H"
#include <image.h>
#include <stdio.h>

void sun_click(FORM *f, CONTROL *c)
{
    char b[40];
    sprintf(b, "%ld %ld", f->x, f->y);
    ctl_set_text(&main_l1, b);
    ctl_set_text(&main_other, "MONO.IMG");
}
void view_draw(FORM *f, CONTROL *c)
{
    static IMAGE *im;
    if (!im) im = image_load("SUN.IMG");
    draw_image(0, 0, im); draw_image(60, 10, im);
    draw_text(4, 50, "w");
}
void ok_click(FORM *f, CONTROL *c)
{
    GRECT r;
    form_where(f, &r); form_place(f, r.x, r.y, 100, 100);
}
/* a routine changes objects: the picture that shows, places, sizes, what can be seen */
void mid_click(FORM *f, CONTROL *c)
{
    ctl_set(&main_mono, ctl_value(&main_mono) + 1);
    ctl_move(&main_name, main_name.x + 40, main_name.y);
    ctl_size(&main_name, 80, 16);
    ctl_hide(&main_on, 1);
    ctl_move(c, c->x - 24, c->y);
    ctl_size(&main_list, 200, 32);
}
