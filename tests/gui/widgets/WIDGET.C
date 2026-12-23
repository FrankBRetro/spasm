#include "FORMS.H"
#include <stdio.h>
#include <string.h>
#include <strex.h>
static char b[200]; static void say(const char *s) { ctl_set_text(&main_info, s); }
void main_opened(FORM *f, CONTROL *c) { ctl_set(&main_done, 50); strex_open("WIDGET", NULL); }
void colour_change(FORM *f, CONTROL *c) { char t[40]; sprintf(b, "Colour %ld: %s", ctl_value(c), ctl_line(c, t, 40)); say(b); }
void kind_change(FORM *f, CONTROL *c) { sprintf(b, "Type %s.", ctl_text(c)); say(b); }
void number_change(FORM *f, CONTROL *c) { sprintf(b, "Number %ld", ctl_value(c)); say(b); }
void volume_change(FORM *f, CONTROL *c) { sprintf(b, "Volume %ld", ctl_value(c)); say(b); ctl_set(&main_done, ctl_value(c) * 2); }
void page_change(FORM *f, CONTROL *c) { sprintf(b, "Page %ld", ctl_value(c) + 1); say(b); }
void ask_click(FORM *f, CONTROL *c) { form_show(&frm_ask); }
void ask_done(FORM *f, CONTROL *c) { sprintf(b, "The answer is %d", f->result); say(b); }
static void got(const char *path) { sprintf(b, "File: %s", path ? path : "none"); say(b); }
void open_file(FORM *f, CONTROL *c) { if (!file_ask("C:\\FILES\\", "Open a file", "*.TXT", got)) say("Busy"); }
void an_alert(FORM *f, CONTROL *c) { sprintf(b, "Button %d", app_alert(2, "[2][This alert is a window.|Others carry on.][Yes|No|Maybe]")); say(b); }
void work_click(FORM *f, CONTROL *c) { int i; for (i = 0; i <= 200; i += 20) { ctl_set(&main_done, i); if (!app_poll()) return; } say("Worked"); }
