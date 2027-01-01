/* The Date object: see date.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <date.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define V app_vdi
typedef struct NOTE { struct NOTE *next; long day; short color; char text[1]; } NOTE;
typedef struct { long shown, day; NOTE *note; char iso[16]; } CAL;             /* shown: the first of the month; day: the chosen one */
#define C(c) ((CAL *)(c)->data)
extern int _date_first; const char *_date_name(int month, int i, int *len);
static long first(long day) { int y, m; date_split(day, &y, &m, NULL); return date_make(y, m, 1); }
static int field(const GRECT *r) { return r->h < 5 * app_ch; }                  /* too low for a month */
static void box(int x, int y, int w, int h, int color) { GRECT r; if (w < 1 || h < 1) return; r.x = x; r.y = y; r.w = w; r.h = h; vswr_mode(V, 1); vsf_perimeter(V, 0); vsf_color(V, color); vsf_interior(V, 1); vr_recfl(V, &r); }
static const GRECT *seen;                       /* lines outside are not worth a call */
static void line(int a, int b, int c, int d) { short p[4]; if (seen && (c < seen->x || a >= seen->x + seen->w || d < seen->y || b >= seen->y + seen->h)) return; p[0] = a; p[1] = b; p[2] = c; p[3] = d; v_pline(V, 2, p); }
static void frame(const GRECT *r) { int x = r->x + r->w - 1, y = r->y + r->h - 1; line(r->x, r->y, x, r->y); line(x, r->y, x, y); line(r->x, y, x, y); line(r->x, r->y, r->x, y); }
static void text(int x, int y, const char *s, int n, int color, int light, int room) { while (n > 0 && _form_measure(s, n) > room) n--; if (n <= 0) return; vswr_mode(V, 2); vst_color(V, color); if (light) vst_effects(V, light); v_gtextn(V, x, y, s, n); if (light) vst_effects(V, 0); }
static void arrow(int x, int y, int dir) { int i, n = app_ch / 4 + 1; if (PART(PT_ARROW, x - app_ch / 2, y - app_ch / 2, app_ch, app_ch, dir < 0 ? PS_LEFT : dir ? PS_RIGHT : 0)) return; for (i = 0; i < n; i++) if (dir) line(x + dir * i, y - (n - 1 - i), x + dir * i, y + (n - 1 - i));          /* 1 points to the right */
     else line(x - i, y + n / 2 - i, x + i, y + n / 2 - i); }
/* the parts of a month in r: a row with the name and arrows, one with the days of the week, six weeks */
static void parts(const GRECT *r, int *top, int *w, int *h) { *top = 2 * app_ch + 8; *w = (r->w - 1) / 7; *h = (r->h - *top - 1) / 6; }
static long corner(long shown) { return shown - (date_weekday(shown) - _date_first + 7) % 7; }
/* day i of the 42, with the lines at its left and above it */
static void cell(const GRECT *r, int top, int i, GRECT *c) { c->x = r->x + (r->w - 1) * (i % 7) / 7; c->w = r->x + (r->w - 1) * (i % 7 + 1) / 7 - c->x; c->y = r->y + top + (r->h - top - 1) * (i / 7) / 6; c->h = r->y + top + (r->h - top - 1) * (i / 7 + 1) / 6 - c->y; }
/* clip: what is to be seen now. On an 8 MHz machine a month takes long, so nothing outside is drawn */
static void month(const GRECT *r, long shown, long day, NOTE *notes, int off, const GRECT *clip) {
    int top, w, h, i, l, x, y, m, big, xs[8], ys[7], today_ = date_today(); long d = corner(shown); char t[40]; const char *s; parts(r, &top, &w, &h); big = h >= 2 * app_ch; date_split(shown, NULL, &m, NULL);
    box(r->x, r->y, r->w, r->h, app_paper); vsl_color(V, 1); seen = clip; if (clip->y < r->y + top) { box(r->x, r->y, r->w, app_ch + 4, app_face); date_format(shown, "%B %y", t, 40); l = strlen(t); text(r->x + (r->w - _form_measure(t, l)) / 2, r->y + 2, t, l, app_ink, off, r->w - 5 * app_cw); arrow(r->x + app_cw, r->y + app_ch / 2 + 2, -1); arrow(r->x + r->w - 1 - app_cw, r->y + app_ch / 2 + 2, 1); line(r->x, r->y + app_ch + 4, r->x + r->w - 1, r->y + app_ch + 4);
    for (i = 0; i < 7; i++) { s = _date_name(0, (i + _date_first) % 7, &l); if (_form_measure(s, l) > w - 4) l = l > 3 && w >= 4 * app_cw ? 3 : l > 2 ? 2 : l; x = r->x + (r->w - 1) * i / 7; text(x + (w - _form_measure(s, l)) / 2 + 1, r->y + app_ch + 6, s, l, 1, off, w); } line(r->x, r->y + top - 1, r->x + r->w - 1, r->y + top - 1); }
    for (i = 0; i < 8; i++) xs[i] = r->x + (r->w - 1) * i / 7; for (i = 0; i < 7; i++) ys[i] = r->y + top + (r->h - top - 1) * i / 6;
    if (big) { for (i = 1; i < 7; i++) line(xs[i], r->y + top, xs[i], r->y + r->h - 1); for (i = 1; i < 6; i++) line(r->x, ys[i], r->x + r->w - 1, ys[i]); }
    for (i = 0; i < 42; i++, d++) {
        int dm, dd, on = d == day, ink, row = 0; NOTE *n; { int c = i % 7, l = i / 7; x = xs[c]; w = xs[c+1] - x; y = ys[l]; h = ys[l+1] - y; } if (x + w <= clip->x || y + h <= clip->y || x > clip->x + clip->w || y > clip->y + clip->h) continue; date_split(d, NULL, &dm, &dd);
        if (on) box(x + 1, y + 1, w - 1, big ? app_ch : h - 1, 1); l = sprintf(t, "%d", dd); ink = on ? 0 : 1; text(big ? x + 3 : x + (w - _form_measure(t, l)) / 2 + 1, big ? y + 1 : y + (h - app_ch) / 2 + 1, t, l, ink, off || dm != m ? 2 : d == today_ ? 1 : 0, w);
        if (d == today_ && !on) { if (big) line(x + 3, y + app_ch, x + 2 + 2 * app_cw, y + app_ch); else { GRECT q; q.x = x + 1; q.y = y; q.w = w - 1; q.h = h; frame(&q); } }
        for (n = notes; n; n = n->next) if (n->day == d) { int color = app_colours < 16 && n->color ? 1 : n->color; if (!big || !*n->text) { box(x + w - app_cw / 2 - 2, y + 3 + row * 6, app_cw / 2, 4, on && color == 1 ? 0 : color); row++; if (row > 2) break; } else { if (1 + (row + 2) * app_ch > h) { text(x + w - 2 * app_cw, y + 1, "+", 1, ink, 0, app_cw * 2); break; } text(x + 3, y + 1 + (row + 1) * app_ch, n->text, strlen(n->text), color, dm != m ? 2 : 0, w - 5); row++; } }
    }
    frame(r); seen = NULL;
}
/* what is at a place: 0 nothing, 1 a day, 2 the month before, 3 the next one */
static int hit(const GRECT *r, long shown, int x, int y, long *day) { int top, w, h; parts(r, &top, &w, &h); x -= r->x; y -= r->y; if (x < 0 || y < 0 || x >= r->w || y >= r->h) return 0; if (y < app_ch + 4) return x < 3 * app_cw ? 2 : x >= r->w - 3 * app_cw ? 3 : 0; if (y < top || x >= r->w - 1 || y >= r->h - 1) return 0; *day = corner(shown) + ((y - top) * 6 + 5) / (r->h - top - 1) * 7 + (x * 7 + 6) / (r->w - 1); return 1; }
static int moved(int key, int ks, long *d) {    /* the cursor keys */
    int k = key >> 8 & 255; long old = *d; if (k == 0x4b || k == 0x73) *d -= 1; else if (k == 0x4d || k == 0x74) *d += 1; else if (k == 0x48) *d = ks & 3 ? date_add_months(*d, -1) : *d - 7; else if (k == 0x50) *d = ks & 3 ? date_add_months(*d, 1) : *d + 7; else if (k == 0x47) *d = date_today(); return *d != old;
}
/* a month below a field, until a day is chosen. The screen is ours meanwhile, as with a menu */
static long pick(const GRECT *at, long day) {
    GRECT r, d, q; long shown = first(day), now = day, on, res = DATE_NONE; short x, y, b, ks, key, n, msg[8]; int e, again = 1, k, held; wind_rect(0, WF_WORKXYWH, &d); r.w = 7 * 3 * app_cw + 1; r.h = 2 * app_ch + 9 + 6 * (app_ch + 1); r.x = at->x; r.y = at->y + at->h + 1;
    if (r.y + r.h > d.y + d.h - 2) r.y = at->y - r.h - 1; if (r.y < d.y) r.y = d.y; if (r.x + r.w > d.x + d.w) r.x = d.x + d.w - r.w; q = r; q.x--; q.y--; q.w += 2; q.h += 2;
    wind_update(BEG_UPDATE); wind_update(BEG_MCTRL); form_dial(FMD_START, &q); graf_mkstate(&x, &y, &b, &ks); held = b & 1;
    for (;;) {
        if (again) { graf_mouse(M_OFF, NULL); vs_clip(V, 1, &r); month(&r, shown, now, NULL, 0, &r); vs_clip(V, 0, &r); graf_mouse(M_ON, NULL); again = 0; }
        if (held) { evnt_button(1, 1, 0, &x, &y, &b, &ks); held = 0; }
        e = evnt_multi(MU_KEYBD | MU_BUTTON | MU_TIMER, 1, 1, 1, 0, NULL, 0, NULL, msg, 100, &x, &y, &b, &ks, &key, &n);
        if (e & MU_KEYBD) { int a = key & 255; if (a == 13) { res = now; break; } if (a == 27 || (key >> 8 & 255) == 0x61) break; if (moved(key, ks, &now)) { shown = first(now); again = 1; } }
        if (e & MU_BUTTON) { k = hit(&r, shown, x, y, &on); evnt_button(1, 1, 0, &x, &y, &b, &ks); if (k == 1) { res = on; break; } if (k) { shown = date_add_months(shown, k == 2 ? -1 : 1); again = 1; } else if (x < r.x || y < r.y || x >= r.x + r.w || y >= r.y + r.h) break; }
    }
    form_dial(FMD_FINISH, &q); wind_update(END_MCTRL); wind_update(END_UPDATE); return res;
}
static void again(CONTROL *c, const GRECT *r, long day) { CAL *a = C(c); GRECT q; int top, w, h, i = (int)(day - corner(a->shown)); if (i < 0 || i > 41 || !c->form->win) return; parts(r, &top, &w, &h); cell(r, top, i, &q); _form_paint(c->form, &q); }
/* in the same month only two days look different */
static void choose(CONTROL *c, long day) { CAL *a = C(c); GRECT r; long old = a->day; int other = day != old || first(day) != a->shown, same = first(day) == a->shown; a->day = c->value = day; a->shown = first(day); ctl_rect(c, &r); if (!same || field(&r)) ctl_redraw(c); else if (other) { again(c, &r, old); again(c, &r, day); } if (other && c->change) c->change(c->form, c); }
static void draw(CONTROL *c, const GRECT *clip) {
    CAL *a = C(c); GRECT r; char t[40]; int off = c->flags & CF_DISABLED ? 2 : 0, w = 2 * app_cw + 2; ctl_rect(c, &r); vsl_type(V, 1); vsl_width(V, 1); if (!field(&r)) { month(&r, a->shown, a->day, a->note, off, clip); return; }
    vsl_color(V, 1); box(r.x, r.y, r.w, r.h, app_paper); frame(&r); { static const char *const how[] = { "%A %d %B %y", "%a %d %B %y", "%a %d %b %y", "%d %b %y", "%y-%m-%D" }; int i; for (i = 0; i < 5; i++) { date_format(a->day, how[i], t, 40); if (_form_measure(t, strlen(t)) <= r.w - w - app_cw) break; } } text(r.x + app_cw / 2, r.y + (r.h - app_ch) / 2, t, strlen(t), 1, off, r.w - w - app_cw);
    if (!PART(PT_KNOB, r.x + r.w - w, r.y, w, r.h, 0)) { box(r.x + r.w - w, r.y + 1, w - 1, r.h - 2, app_face); line(r.x + r.w - w, r.y, r.x + r.w - w, r.y + r.h - 1); } arrow(r.x + r.w - w / 2, r.y + r.h / 2, 0);
}
static void click(CONTROL *c) {
    CAL *a = C(c); FORM *f = c->form; GRECT r; long day; int k; if (c->flags & CF_DISABLED) return; ctl_rect(c, &r); if (field(&r)) { day = pick(&r, a->day); if (day != DATE_NONE) choose(c, day); return; }
    k = hit(&r, a->shown, r.x + f->x, r.y + f->y, &day); if (k == 1) { int n = f->clicks; choose(c, day); if (n > 1 && c->click) c->click(f, c); } else if (k) { a->shown = date_add_months(a->shown, k == 2 ? -1 : 1); ctl_redraw(c); if (c->change) c->change(f, c); }
}
long calendar_shown(CONTROL *c) { return C(c) ? C(c)->shown : 0; }
void calendar_show(CONTROL *c, long day) { if (!C(c) || C(c)->shown == first(day)) return; C(c)->shown = first(day); ctl_redraw(c); }
int calendar_note(CONTROL *c, long day, const char *s, int color) { CAL *a = C(c); NOTE *n, **p; if (!a || (n = malloc(sizeof(NOTE) + strlen(s))) == NULL) return 0; n->next = NULL; n->day = day; n->color = color; strcpy(n->text, s); for (p = &a->note; *p; p = &(*p)->next) ; *p = n; return 1; }
void calendar_clear(CONTROL *c, long day) { NOTE **p, *n; if (!C(c)) return; for (p = &C(c)->note; (n = *p) != NULL; ) if (day == DATE_NONE || n->day == day) { *p = n->next; free(n); } else p = &n->next; }
char *calendar_notes(CONTROL *c, long day, char *b, int size) { NOTE *n; int k = 0, l; if (size > 0) *b = 0; if (!C(c)) return b; for (n = C(c)->note; n; n = n->next) if (n->day == day) { l = strlen(n->text); if (k + l + 2 > size) break; if (k) b[k++] = '\n'; strcpy(b + k, n->text); k += l; } return b; }
long calendar_at(CONTROL *c) { GRECT r; long d; if (!C(c)) return DATE_NONE; ctl_rect(c, &r); if (field(&r)) return C(c)->day; return hit(&r, C(c)->shown, r.x + c->form->x, r.y + c->form->y, &d) == 1 ? d : DATE_NONE; }
long _date_object(CONTROL *c, int what, void *p) {
    CAL *a = C(c); long d;
    switch (what) {
    case O_MAKE: c->data = a = calloc(1, sizeof(CAL)); if (!a) break; p = c->text;
    case O_TEXT: if (!a) break; d = *(char *)p ? date_parse(p) : date_today(); if (d == DATE_NONE) { if (what == O_TEXT) break; d = date_today(); } a->day = c->value = d; a->shown = first(d); break;
    case O_FREE: if (a) { calendar_clear(c, DATE_NONE); free(a); c->data = NULL; } break;
    case O_VALUE: if (a) { a->day = c->value; a->shown = first(a->day); } break;
    case O_GET: if (!a) return (long)""; return (long)date_format(a->day, "%y-%m-%D", a->iso, 16);
    case O_DRAW: if (a) draw(c, p); break; case O_CLICK: if (a) click(c); break;
    case O_KEY: if (a) { d = a->day; if (c->form->keycode >> 8 & 255 && moved(c->form->keycode, *(int *)p, &d)) choose(c, d); else if ((c->form->keycode & 255) == 13 && c->click) c->click(c->form, c); } break;
    }
    return 0;
}
