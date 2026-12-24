/* the background, icons, tables, tool bars, pages and a tool window. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "FORMS.H"
#include <draw.h>
#include <stdio.h>
#include <string.h>
static void say(const char *how, const char *what, long n) { char b[80]; sprintf(b, "%s %s %ld", how, what, n); ctl_set_text(&main_say, b); }
void back_open(FORM *f, CONTROL *c)
{
    CONTROL *i = icon_add(&back_like, "One", -1, -1); icon_set_note(i, "ONE"); i = icon_add(&back_like, "Two", 200, 250); icon_set_note(i, "TWO");
    icon_set_note(&back_sun, "SUN");  form_show(&frm_main);
}
void back_close(FORM *f, CONTROL *c) { }
void back_draw(FORM *f, CONTROL *c) { draw_color(RED); draw_box(20, 300, 60, 40); draw_color(BLACK); draw_text(100, 320, "Drawn by the program"); }
void back_key(FORM *f, CONTROL *c) { say("Key", "of the background", f->keycode & 255); }
void back_click(FORM *f, CONTROL *c) { say("Back", f->clicks > 1 ? "twice" : "once", f->x); }
void back_drop(FORM *f, CONTROL *c)
{
    CONTROL *i = icon_add(&back_like, "", f->x, f->y); char b[40]; int n = strcspn(drop_text(), "\n"); if (n > 39) n = 39; memcpy(b, drop_text(), n); b[n] = 0; ctl_set_text(i, b); icon_set_note(i, b); say("Dropped", b, drop_from() == &main_table);
}
void sun_click(FORM *f, CONTROL *c) { say("Start", ctl_text(c), c == &back_sun); if (c == &back_sun) ctl_set(c, !ctl_value(c)); }
void sun_change(FORM *f, CONTROL *c) { say("Sun", icon_picked(c) ? "picked" : "not picked", 0); }
void sun_over(FORM *f, CONTROL *c) { }
void bin_drop(FORM *f, CONTROL *c) { CONTROL *i, *n; int k = 0; say("Bin", "got", strlen(drop_text())); if (drop_from() && drop_from()->type == CT_ICON) { for (i = icon_next(f, NULL); i; i = n) { n = icon_next(f, i); if (icon_picked(i) && i != &back_sun && i != c) { icon_remove(i); k++; } } } ctl_set(c, 1); }
void main_open(FORM *f, CONTROL *c)
{
    int i; char b[60]; static const char *const n[] = { "Pear", "Apple", "Cherry", "Banana" }; static const int z[] = { 100, 9, 25, 1000 };
    if (!table_rows(&main_table)) for (i = 0; i < 4; i++) { sprintf(b, "%s\t%d\tfruit", n[i], z[i]); table_add(&main_table, b, i == 1 ? RED : BLACK, 10 + i); }
    toolbar_press(&main_bar, 0, 1); toolbar_enable(&main_bar, 6, 0); form_show(&frm_tools);
}
void main_drop(FORM *f, CONTROL *c) { say("Window got", drop_text(), f->x); }
void bar_click(FORM *f, CONTROL *c)
{
    switch (ctl_value(c))
    {
    case 0: case 1: table_view(&main_table, ctl_value(c)); ctl_redraw(&main_table); break;
    case 3: ctl_set(&main_pages, !ctl_value(&main_pages)); break;
    case 4: say("Fat", "is", toolbar_down(c, 4)); return;
    case 5: say("Type", "entry", toolbar_choice(c)); return;
    }
    say("Button", "number", ctl_value(c));
}
void table_click(FORM *f, CONTROL *c) { char b[20]; say("Row", table_cell(c, ctl_value(c), 0, b, 20), table_tag(c, ctl_value(c))); }
void table_change(FORM *f, CONTROL *c) { int i, n = 0; for (i = table_picked(c, -1); i >= 0; i = table_picked(c, i)) n++; say("Picked", "rows", n); }
void tools_click(FORM *f, CONTROL *c) { say("Tool", "is", ctl_value(c)); }
