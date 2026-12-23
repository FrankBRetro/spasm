#include "FORMS.H"
#include <formlow.h>
#include <easy.h>
#include <text.h>
static int ticks; static Text t;
static void tick(FORM *f, CONTROL *c) { text_format(&t, "Tick %d", ++ticks); ctl_set_text(&main_info, t); if (ticks == 3) app_every(0, NULL); }
void main_start(FORM *f, CONTROL *c) { text_format(&t, "Run %ld", setting_number("runs", 0) + 1); set_setting_number("runs", setting_number("runs", 0) + 1); ctl_set_text(&main_info, t); }
void ask_it(FORM *f, CONTROL *c) { char b[30] = "Atari"; if (app_ask("Which computer?", b, sizeof b)) { text_format(&t, "It is %s", b); ctl_set_text(&main_info, t); } }
void yes_it(FORM *f, CONTROL *c) { ctl_set_text(&main_info, app_yes("Is this a question that is long enough to be folded?") ? "Yes" : "No"); }
void every_it(FORM *f, CONTROL *c) { app_every(100, tick); }
/* the AES and VDI by hand: calls that have no function of their own, and VDI calls inside a Draw routine */
void raw_draw(FORM *f, CONTROL *c) { int x, y; short p[4], in[1]; draw_origin(&x, &y); draw_color(RED); draw_box(0, 0, 10, 10); p[0] = x + 20; p[1] = y + 2; p[2] = x + 60; p[3] = y + 12; in[0] = 3; vdi_call(app_vdi, 25, 0, NULL, 0, in, 1, NULL, 0, NULL, 0); vdi_call(app_vdi, 114, 0, p, 2, NULL, 0, NULL, 0, NULL, 0); draw_color(BLACK); draw_text(4, 14, "Raw"); }
void raw_click(FORM *f, CONTROL *c) { short in[2], out[5]; in[0] = f->win; in[1] = WF_WORKXYWH; aes_call(104, in, 2, NULL, 0, out, 5); text_format(&t, "Work area %d %d", out[3], out[4]); ctl_set_text(&main_info, t); }
void other_show(FORM *f, CONTROL *c) { form_show(&frm_other); }
