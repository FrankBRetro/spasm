/* questions, windows and a timer for programs with forms: see form.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <easy.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* text for an alert: folded into lines of at most 30 letters; a | in it stays */
void _alert_fold(char *o, const char *s, int max) {
    int col = 0, rows = 1, n, most = 30; char *e = o + max; GRECT d; wind_rect(0, WF_CURRXYWH, &d); if (app_cw && d.w / app_cw < 48) most = 27;          /* ST low */
    while (*s && o < e - 32) {
        if (*s == '|' || *s == '\n') { if (rows++ == 5) break; *o++ = '|'; col = 0; s++; continue; } if (*s == ' ' && !col) { s++; continue; }
        for (n = 0; s[n] && s[n] != ' ' && s[n] != '|' && s[n] != '\n' && n < most; n++) ;
        if (col && col + n > most) { if (rows++ == 5) break; if (o[-1] == ' ') o--; *o++ = '|'; col = 0; }
        while (n--) { *o++ = *s == '[' ? '(' : *s == ']' ? ')' : *s; s++; col++; } if (*s == ' ') { *o++ = ' '; col++; s++; }
    }
    *o = 0;
}
static int box(int icon, const char *text, int def, const char *buttons) { char b[330]; sprintf(b, "[%d][", icon); _alert_fold(b + 4, *text ? text : " ", 260); strcat(b, "]["); strcat(b, buttons); strcat(b, "]"); return app_alert(def, b); }
void app_say(const char *text) { box(1, text, 1, " OK "); }
int app_yes(const char *text) { return box(2, text, 1, "Yes|No") == 1; }

/* one line of text */
static FORM af; static CONTROL ac[4];
static void set(int i, int type, int x, int y, int w, char *text, int flags, const char *name) { CONTROL *c = &ac[i]; c->type = type; c->x = x; c->y = y; c->w = w; c->h = 16; c->text = text; c->flags = flags; c->name = name; }
int app_ask(const char *question, char *answer, int size) {
    static int ready; int r; if (af.win) return 0;
    if (!ready) { af.name = "question"; af.title = (char *)app_name; af.kind = FK_DIALOG; af.w = 352; af.h = 104; af.n = 4; af.ctl = ac; set(0, CT_LABEL, 16, 16, 320, "", 0, "text"); set(1, CT_EDIT, 16, 40, 320, "", 0, "answer"); set(2, CT_BUTTON, 80, 72, 80, "OK", CF_DEFAULT | CF_CLOSE, "ok"); set(3, CT_BUTTON, 192, 72, 80, "Cancel", CF_CANCEL, "cancel"); ac[1].max = 40; if (!form_add(&af)) return 0; ready = 1; }
    ctl_set_text(&ac[0], question); ctl_set_text(&ac[1], answer); ctl_focus(&ac[1]); r = form_modal(&af); if (r) { strncpy(answer, ctl_text(&ac[1]), size - 1); answer[size-1] = 0; } return r != 0;
}

/* ---- where windows are ---- */
void form_where(FORM *f, GRECT *r) { r->x = r->y = r->w = r->h = 0; if (f->win) wind_rect(f->win, WF_CURRXYWH, r); }
void form_place(FORM *f, int x, int y, int w, int h) {
    GRECT d, r; short m[8]; if (!f->win) { f->left = x; f->top = y; f->wide = w; f->high = h; f->was = 2; return; } if (f->iconified) return;          /* not open yet: form_show does it */ wind_rect(0, WF_WORKXYWH, &d); form_where(f, &r); if (!f->doc && !f->sizable) { w = r.w; h = r.h; }
    if (w > d.w) w = d.w; if (h > d.h) h = d.h; if (x + w > d.x + d.w) x = d.x + d.w - w; if (x < d.x) x = d.x; if (y + h > d.y + d.h) y = d.y + d.h - h; if (y < d.y) y = d.y;
    memset(m, 0, sizeof m); m[0] = (f->doc || f->sizable) && (w != r.w || h != r.h) ? WM_SIZED : WM_MOVED;          /* only elsewhere: its picture goes along, and nobody has to draw it */
    m[3] = f->win; m[4] = x; m[5] = y; m[6] = w; m[7] = h; _form_message(m);
}
static int count(void) { FORM *f; int n = 0; for (f = form_next(NULL); f; f = form_next(f)) if (f->win && !f->iconified && f->kind != FK_DIALOG && !f->tool) n++; return n; }
void win_tile(void) {                           /* side by side, nothing covered: those that can't be sized only go to their place */
    GRECT d; FORM *f; int n = count(), cols = 1, rows, i = 0; if (!n) return; wind_rect(0, WF_WORKXYWH, &d); while (cols * cols < n) cols++; if (n == 2) cols = d.w > 2 * d.h ? 2 : 1; rows = (n + cols - 1) / cols;
    for (f = form_next(NULL); f; f = form_next(f)) if (f->win && !f->iconified && f->kind != FK_DIALOG && !f->tool) { int w = d.w / cols, h = d.h / rows; form_place(f, d.x + i % cols * w, d.y + i / cols * h, w - 2, h - 2); i++; }
}
void win_cascade(void) { GRECT d; FORM *f; int i = 0; wind_rect(0, WF_WORKXYWH, &d); for (f = form_next(NULL); f; f = form_next(f)) if (f->win && !f->iconified && f->kind != FK_DIALOG && !f->tool) { int k = i++ % 6; form_place(f, d.x + k * 2 * app_cw, d.y + k * (app_ch + 4), d.w * 3 / 4, d.h * 2 / 3); form_front(f); } }
void win_menu_tile(FORM *f, CONTROL *c) { (void)f; (void)c; win_tile(); }
void win_menu_cascade(FORM *f, CONTROL *c) { (void)f; (void)c; win_cascade(); }
void win_menu_next(FORM *f, CONTROL *c) { FORM *t = form_top(), *n; (void)f; (void)c; if (!t) t = form_next(NULL); for (n = t ? form_next(t) : NULL; n != t; n = form_next(n)) if (n && n->win && !n->tool) { form_front(n); return; } }

/* a form whose contents are settings: "FORM.OBJECT" for each. Kept unless it is cancelled */
static void contents(FORM *f, int open) {
    int i; for (i = 0; i < f->n; i++) {
        CONTROL *c = &f->ctl[i]; char n[70]; const char *t; int text = c->type == CT_EDIT || (c->type == CT_COMBO && c->max); if (!text && c->type != CT_CHECK && c->type != CT_RADIO && c->type != CT_LIST && c->type != CT_COMBO && c->type != CT_SPIN && c->type != CT_SLIDER) continue; if (text && c->flags & CF_SECRET) continue; sprintf(n, "%.31s.%.31s", f->name, c->name);
        if (!open) { if (text) set_setting_text(n, ctl_text(c)); else set_setting_number(n, ctl_value(c)); continue; }
        t = setting_text(n, NULL); if (!t) continue; if (text) ctl_set_edit(c, t); else if (c->type != CT_RADIO || atol(t)) ctl_set(c, atol(t));
    }
}
/* a form that remembers its place: "remember" in its properties. open: r is where it would go, and may be changed */
int _place_form(FORM *f, GRECT *r, int open) {
    char n[44]; FORM *g; if (f->remember & 2 && !f->doc && (open || f->result || f->kind != FK_DIALOG && !f->tool)) contents(f, open); if (!(f->remember & 1)) return 0; sprintf(n, "window %.30s", f->name); for (g = form_next(NULL); g; g = form_next(g)) if (g != f && g->win && !strcmp(g->name, f->name)) return 0;        /* only the first of several */
    if (open) { GRECT d; char *s; long v[4]; int i; const char *t = setting_text(n, NULL); if (!t) return 0; for (s = (char *)t, i = 0; i < 4; i++) v[i] = strtol(s, &s, 10); wind_rect(0, WF_WORKXYWH, &d); if ((f->doc && v[2] > 60 && v[3] > 60) || (f->sizable && (v[2] >= r->w || f->parts & WP_BOTTOM) && (v[3] >= r->h || f->parts & WP_RIGHT))) { r->w = v[2] > d.w ? d.w : v[2]; r->h = v[3] > d.h ? d.h : v[3]; } r->x = v[0]; r->y = v[1]; if (r->x + r->w > d.x + d.w) r->x = d.x + d.w - r->w; if (r->x < d.x) r->x = d.x; if (r->y + r->h > d.y + d.h) r->y = d.y + d.h - r->h; if (r->y < d.y) r->y = d.y; return 1; }
    if (!f->iconified) { char b[40]; form_where(f, r); sprintf(b, "%d %d %d %d", r->x, r->y, r->w, r->h); set_setting_text(n, b); } return 1;
}

/* ---- every so often ---- */
static HANDLER tick;
static void timer(void) { if (tick) tick(NULL, NULL); }
void app_every(long ms, HANDLER routine) { tick = ms > 0 ? routine : NULL; hook_timer = tick ? timer : NULL; hook_ms = tick ? ms : 0; }
