/* A clock with hands. Its window can have any size. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "FORMS.H"
#include <draw.h>
#include <date.h>

static const short sine[16] = { 0, 105, 208, 309, 407, 500, 588, 669, 743, 809, 866, 914, 951, 978, 995, 1000 };         /* a quarter of the way round, times 1000 */
static int seconds = 1; static long shown = -1;

/* how far to the right somebody is after n of 60 steps round the clock; 15 steps on, it is how far down */
static int across(int n)
{
    n = (n % 60 + 60) % 60;
    if (n > 30) return -across(60 - n);
    return sine[n > 15 ? 30 - n : n];
}
static void hand(int cx, int cy, int n, int length, int width, int color)
{
    draw_color(color); draw_width(width);
    draw_line(cx, cy, cx + across(n) * length / 1000, cy - across(n + 15) * length / 1000);
}
void face_draw(FORM *f, CONTROL *c)
{
    GRECT r; int cx, cy, size, i, dot; long t = time_now();
    ctl_rect(c, &r); cx = r.w / 2; cy = r.h / 2; size = (r.w < r.h ? r.w : r.h) / 2 - 4;
    draw_color(WHITE); draw_oval(cx - size, cy - size, 2 * size, 2 * size);
    draw_color(BLACK); draw_ring(cx - size, cy - size, 2 * size, 2 * size);
    for (i = 0; i < 60; i += 5)                 /* the hours */
    {
        dot = i % 15 ? 1 : 3;
        draw_box(cx + across(i) * (size - 8) / 1000 - dot, cy - across(i + 15) * (size - 8) / 1000 - dot, 2 * dot + 1, 2 * dot + 1);
    }
    hand(cx, cy, t / 720 % 60, size * 5 / 9, 5, BLACK);          /* the hour hand goes on a step every 12 minutes */
    hand(cx, cy, t / 60 % 60, size * 7 / 9, 3, BLACK);
    if (seconds) hand(cx, cy, t % 60, size * 7 / 9, 1, RED);
}
/* called twice a second: draws only when there is something new */
static void tick(FORM *f, CONTROL *c)
{
    static long day = -1; long now = seconds ? time_now() : time_now() / 60; char b[40];
    if (now != shown) { shown = now; ctl_redraw(&main_face); }
    if (date_today() != day) { day = date_today(); ctl_set_text(&main_day, date_format(day, "%a %d %B %y", b, 40)); }
}
void main_open(FORM *f, CONTROL *c)
{
    tick(f, c); app_every(500, tick);
}
void toggle_seconds(FORM *f, CONTROL *c)
{
    seconds = !seconds; menu_check((MENUITEM *)c, seconds); ctl_redraw(&main_face);
}
