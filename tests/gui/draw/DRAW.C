/* draws many things. Whatever way one gets to a place, by scrolling, moving windows or at once, it must look the same */
#include "FORMS.H"
#include <stdio.h>
void pic_open(FORM *f, CONTROL *c) { doc_size(f, 1500, 100000); doc_step(f, 10, 13); }
void pic_draw(FORM *f, CONTROL *c)
{
    static const int house[] = { 40, 60, 90, 20, 140, 60, 140, 110, 40, 110 };
    int x, y, w, h, i, k, p[10]; char b[40]; draw_area(&x, &y, &w, &h);
    draw_line(1200, -70000, 1200, 200000); draw_line(-90000, 98100, 90000, 98100);          /* far beyond what the VDI can take */
    for (i = y / 200; i * 200 < y + h; i++) {
        int t = i * 200; sprintf(b, "Row %d", i); draw_text(4, t, b);
        draw_color(RED); draw_oval(200, t + 10, 81, 61); draw_color(BLUE); draw_pattern(3); draw_box(300, t + 10, 90, 50); draw_pattern(SOLID);
        draw_color(BLACK); draw_frame(300, t + 10, 90, 50); for (k = 0; k < 10; k++) p[k] = house[k] + (k & 1 ? t : 0); draw_color(YELLOW); draw_shape(5, p); draw_color(BLACK); draw_lines(5, p);
        draw_font(FIXED_FONT); draw_style(BOLD); draw_text(420, t + 30, "bold, and a long line that goes on and on to the right, further than any window can show, because lines may be long"); draw_style(PLAIN); draw_invert(420, t + 30, 40, draw_text_height()); draw_font(SYSTEM_FONT);
        draw_line(200, t + 190, 1400, t + 120);
    }
}
void pic_click(FORM *f, CONTROL *c) { char b[60]; int x0 = f->x, y0 = f->y; while (form_drag(f)) ; sprintf(b, "%d %d to %ld %ld", x0, y0, f->x, f->y); ctl_set_text(form_control(f, "info"), b); }
void go_click(FORM *f, CONTROL *c) { doc_show(f, 0, 98000, 10, 10); }
void redraw(FORM *f, CONTROL *c) { form_redraw(doc_top()); }
