#include "FORMS.H"
#include <stdio.h>
#include <string.h>
static int number = 100;
void main_open(FORM *f, CONTROL *c) { ctl_set_text(&main_info, "Opened"); }
void name_change(FORM *f, CONTROL *c) { ctl_set_text(&main_echo, ctl_text(c)); }
void big_click(FORM *f, CONTROL *c) { char b[40]; sprintf(b, "Big: %ld", ctl_value(c)); ctl_set_text(&main_info, b); }
void colour_click(FORM *f, CONTROL *c) { ctl_set_text(&main_info, ctl_value(&main_red) ? "Red" : "Green"); ctl_redraw(&main_area); }
void item_change(FORM *f, CONTROL *c) { char b[40], l[20]; sprintf(b, "Item %ld: %s", ctl_value(c), ctl_line(c, l, 20)); ctl_set_text(&main_info, b); }
void area_draw(FORM *f, CONTROL *c)
{
    static const int hat[] = { 20, 14, 30, 2, 40, 14 };
    draw_color(ctl_value(&main_red) ? RED : GREEN); draw_oval(10, 12, 60, 36);
    draw_color(BLACK); draw_shape(3, hat); draw_width(3); draw_line(75, 10, 95, 50); draw_text(100, 4, "Hat");
}
void area_click(FORM *f, CONTROL *c) { char b[40]; sprintf(b, "At %d,%d", f->mx, f->my); ctl_set_text(&main_info, b); }
int half(int n);
void half_click(FORM *f, CONTROL *c) { char b[40]; number = half(number); sprintf(b, "Half is %d", number); ctl_set_text(&main_info, b); }
void ask_name(FORM *f, CONTROL *c) { if (form_modal(&frm_ask)) { char b[60]; sprintf(b, "Hello %s!", ctl_text(&ask_answer)); ctl_set_text(&main_info, b); } else ctl_set_text(&main_info, "Cancelled"); }
void toggle_sound(FORM *f, CONTROL *c) { static int on; on = !on; menu_check(&menu_toggle_sound, on); }
