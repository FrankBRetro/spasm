/* forms, documents and drawing for BASIC programs. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <basform.h>
#include <stdio.h>
#include <string.h>
#include <tos.h>
FORM *b_form; CONTROL *b_ctl;

static void alert_text(char *o, const char *s, int max) {      /* lines of at most 30 letters; the program's own | stay */
    int col = 0, rows = 1, n; char *e = o + max;
    while (*s && o < e - 32) {
        if (*s == '|') { if (rows++ == 5) break; *o++ = '|'; col = 0; s++; continue; } if (*s == ' ' && !col) { s++; continue; }
        for (n = 0; s[n] && s[n] != ' ' && s[n] != '|' && n < 30; n++) ;
        if (col && col + n > 30) { if (rows++ == 5) break; if (o[-1] == ' ') o--; *o++ = '|'; col = 0; }
        while (n--) { *o++ = *s == '[' ? '(' : *s == ']' ? ')' : *s; s++; col++; } if (*s == ' ') { *o++ = ' '; col++; s++; }
    }
    *o = 0;
}
void b_form_say(const char *text) { char b[330]; strcpy(b, "[3]["); alert_text(b + 4, text, 260); strcat(b, "][ Stop ]"); graf_mouse(M_ON, NULL); if (_draw_active()) { _draw_end(); form_alert(1, b); } else app_alert(1, b); _app_leave(); }
int b_alert(int icon, const char *text, int button, const char *buttons) { char b[400]; sprintf(b, "[%d][", icon < 0 || icon > 3 ? 1 : icon); alert_text(b + 4, text ? text : " ", 260); if (!b[4]) strcpy(b + 4, " "); strcat(b, "]["); strncat(b, b_length(buttons) ? buttons : " OK ", 60); strcat(b, "]"); return app_alert(button < 1 ? 1 : button, b); }
void b_fileselect(const char *title, const char *path, const char *name, char **to) {
    char p[140], m[20]; const char *q = path ? strrchr(path, '\\') : NULL; if (path && !q) { q = strrchr(path, ':'); } q = q ? q + 1 : path ? path : "";
    strncpy(m, *q ? q : "*.*", 19); m[19] = 0; if (path && q > path) { int n = q - path; if (n > 120) n = 120; memcpy(p, path, n); p[n] = 0; } else { p[0] = 'A' + Dgetdrv(); p[1] = ':'; Dgetpath(p + 2, 0); if (p[strlen(p)-1] != '\\') strcat(p, "\\"); }
    if (name) strncat(p, name, 13); if (file_pick(p, title ? title : "Choose a file", m)) b_set(to, b_new(p)); else b_drop(to);
}
/* every open document has its own copy of the form's objects: the one that the program means is in the document it is working on */
CONTROL *b_c(CONTROL *c) { if (!c) b_error("ME is only known in the routine of an object"); if (b_form && b_form->doc && c->form && c->form != b_form && !c->form->doc && !strcmp(c->form->name, b_form->name)) return &b_form->ctl[c - c->form->ctl]; return c; }
FORM *b_f(FORM *f) { return b_form && b_form->doc && f->kind == FK_DOCUMENT && !strcmp(f->name, b_form->name) ? b_form : f; }
char *b_ctl_line(CONTROL *c) { char b[200]; return b_new(ctl_line(c, b, sizeof b)); }
void b_ctl_text(CONTROL *c, const char *s) { ctl_set_text(c, s ? s : ""); }
int b_ctl_on(CONTROL *c, int flag) { return c->flags & flag ? 0 : -1; }
void b_title(FORM *f, const char *s) { form_title(f, s ? s : ""); }
void b_box(int x0, int y0, int x1, int y1, int filled) { int t; if (x1 < x0) { t = x0; x0 = x1; x1 = t; } if (y1 < y0) { t = y0; y0 = y1; y1 = t; } if (filled) draw_box(x0, y0, x1 - x0 + 1, y1 - y0 + 1); else draw_frame(x0, y0, x1 - x0 + 1, y1 - y0 + 1); }
void b_ellipse(int x, int y, int rx, int ry, int filled) { if (filled) draw_oval(x - rx, y - ry, 2 * rx + 1, 2 * ry + 1); else draw_ring(x - rx, y - ry, 2 * rx + 1, 2 * ry + 1); }
void b_text(int x, int y, const char *s) { if (s) draw_text(x, y, s); }
void b_plot(int x, int y) { draw_box(x, y, 1, 1); }
int b_area(int n) { int a[4]; draw_area(a, a + 1, a + 2, a + 3); return a[n]; }
int b_mouse(int n) { return !b_form ? 0 : n ? b_form->y : b_form->x; }
int b_clicks(void) { return b_form ? b_form->clicks : 0; }
int b_keycode(void) { return b_form ? b_form->keycode & 0xffff : 0; }
char *b_key(void) { int k = b_keycode(); return k & 255 ? b_chr(k & 255) : NULL; }
void b_keyused(void) { if (b_form) b_form->keycode = 0; }
int b_dragging(void) { return b_form && form_drag(b_form) ? -1 : 0; }
int b_textwidth(const char *s) { return s ? draw_text_width(s) : 0; }
void b_redraw(void) { if (b_form) form_redraw(b_form); }
