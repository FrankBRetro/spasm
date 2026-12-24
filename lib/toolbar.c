/* see toolbar.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <toolbar.h>
#include <image.h>
#include <stdlib.h>
#include <string.h>
#define V app_vdi
#define MAXB 40
typedef struct { const char *s; short n, x, y, w, h, kind, down, grey; const char *menu; IMAGE *own; } BUTTON;         /* kind: 0 plain, 1 !, 2 ?, 3 menu, 4 gap */
typedef struct { BUTTON b[MAXB]; int n, choice, w, h; char *text; } BAR;
#define B(c) ((BAR *)(c)->data)
static IMAGE *look(CONTROL *c, int i) { const PICTURE_ *const *t = c->picture; return B(c)->b[i].own ? B(c)->b[i].own : t && B(c)->text == c->text ? _picture(t[i]) : NULL; }
static void parse(CONTROL *c, char *s) {
    BAR *b = B(c); int i; for (i = 0; i < b->n; i++) image_free(b->b[i].own); memset(b->b, 0, sizeof b->b); b->n = 0; b->w = -1; b->choice = -1; b->text = s;
    while (*s && b->n < MAXB) { BUTTON *k = &b->b[b->n++]; int n = strcspn(s, "\n"), m; k->s = s; for (m = 0; m < n && s[m] != ':'; m++) ; if (m < n && m) { k->kind = 3; k->menu = s + m + 1; } k->n = m; if (!k->menu && m > 1 && (s[m-1] == '!' || s[m-1] == '?')) { k->kind = s[m-1] == '!' ? 1 : 2; k->n--; } if (n == 1 && *s == '-') { k->kind = 4; k->n = 0; } s += n; if (*s) s++; }
}
static void place(CONTROL *c, const GRECT *r) {         /* from left to right, and in rows if there is room for more than one */
    BAR *b = B(c); int i, x = 2, y = 2, high = app_ch + 6, rows; if (b->w == r->w && b->h == r->h) return; b->w = r->w; b->h = r->h;
    for (i = 0; i < b->n; i++) { IMAGE *im = look(c, i); if (im && im->h + 6 > high) high = im->h + 6; } rows = r->h - 4 >= 2 * high; if (!rows) high = r->h - 4;
    for (i = 0; i < b->n; i++) { BUTTON *k = &b->b[i]; IMAGE *im = look(c, i); int w = k->kind == 4 ? app_cw : (im ? im->w : app_text_width(k->s, k->n)) + 8 + (k->kind == 3 ? 2 * app_cw : 0); if (rows && k->kind == 4) { if (x > 2) { x = 2; y += high + 2; } y += 4; k->x = k->y = k->w = k->h = 0; continue; } if (rows && x > 2 && x + w > r->w - 2) { x = 2; y += high + 2; } k->x = x; k->y = y; k->w = w; k->h = high; x += w + 2; }
}
static void box(int x, int y, int w, int h, int color) { GRECT r; r.x = x; r.y = y; r.w = w; r.h = h; vswr_mode(V, 1); vsf_perimeter(V, 0); vsf_color(V, color); vsf_interior(V, 1); vr_recfl(V, &r); }
static void edge(int x, int y, int w, int h, int light, int dark) { short p[6]; vsl_color(V, light); p[0] = x; p[1] = y + h - 1; p[2] = x; p[3] = y; p[4] = x + w - 1; p[5] = y; v_pline(V, 3, p); vsl_color(V, dark); p[0] = x + w - 1; p[1] = y; p[2] = x + w - 1; p[3] = y + h - 1; p[4] = x; p[5] = y + h - 1; v_pline(V, 3, p); }
static void button(CONTROL *c, int i, const GRECT *r, int in) {
    BUTTON *k = &B(c)->b[i]; IMAGE *im = look(c, i); int x = r->x + k->x, y = r->y + k->y, on = k->down || in, tx; if (!k->w) return; if (k->kind == 4) { edge(x + k->w / 2, y + 1, 1, k->h - 2, 1, 1); return; }
    box(x, y, k->w, k->h, on ? app_3d ? 0 : 1 : app_3d ? 8 : 0); edge(x, y, k->w, k->h, 1, 1); if (app_3d) edge(x + 1, y + 1, k->w - 2, k->h - 2, on ? 9 : 0, on ? 0 : 9); tx = x + 4 + (on && app_3d);
    if (im) { int iy = y + (k->h - im->h) / 2 + (on && app_3d); if (on && !app_3d) box(x + 1, y + 1, k->w - 2, k->h - 2, 0); _image_outline(im); _image_icon(im, tx, iy, k->grey || (on && !app_3d)); tx += im->w; } else { int n = k->n; vswr_mode(V, 2); vst_color(V, on && !app_3d ? 0 : 1); vst_effects(V, k->grey || c->flags & CF_DISABLED ? 2 : 0); v_gtextn(V, tx, y + (k->h - app_ch) / 2 + (on && app_3d), k->s, n); tx += vqt_width(V, k->s, n); vst_effects(V, 0); vst_color(V, 1); }
    if (k->kind == 3) { int j, n = app_ch / 4 + 1, ax = tx + app_cw + app_cw / 2, ay = y + (k->h - n) / 2; short p[4]; vsl_color(V, on && !app_3d ? 0 : 1); for (j = 0; j < n; j++) { p[0] = ax - j; p[2] = ax + j; p[1] = p[3] = ay + n - 1 - j; v_pline(V, 2, p); } }
}
int toolbar_choice(CONTROL *c) { return B(c) ? B(c)->choice : -1; }
int toolbar_down(CONTROL *c, int i) { return B(c) && i >= 0 && i < B(c)->n && B(c)->b[i].down; }
static void press(CONTROL *c, int i, int down) { BAR *b = B(c); int j; if (!b || i < 0 || i >= b->n) return; if (b->b[i].kind == 2 && down) { for (j = i - 1; j >= 0 && b->b[j].kind == 2; j--) b->b[j].down = 0; for (j = i + 1; j < b->n && b->b[j].kind == 2; j++) b->b[j].down = 0; } if (b->b[i].kind == 1 || b->b[i].kind == 2) b->b[i].down = down != 0; }
void toolbar_press(CONTROL *c, int i, int down) { press(c, i, down); ctl_redraw(c); }
void toolbar_enable(CONTROL *c, int i, int on) { if (B(c) && i >= 0 && i < B(c)->n) { B(c)->b[i].grey = !on; ctl_redraw(c); } }
static void click(CONTROL *c) {
    BAR *b = B(c); FORM *f = c->form; GRECT r; int i, in, was = 1; short x, y, mb, ks; if (!b || c->flags & CF_DISABLED) return; ctl_rect(c, &r); place(c, &r);
    for (i = 0; i < b->n; i++) { BUTTON *k = &b->b[i]; if (k->kind != 4 && f->x >= k->x && f->x < k->x + k->w && f->y >= k->y && f->y < k->y + k->h) break; } if (i == b->n || b->b[i].grey) return;
    { int old = b->b[i].down; b->b[i].down = 1; ctl_redraw(c); b->b[i].down = old; }
    if (b->b[i].kind == 3) { char t[400]; const char *s = b->b[i].menu; int n = strcspn(s, "\n"), k; if (n > 399) n = 399; memcpy(t, s, n); t[n] = 0; for (k = 0; k < n; k++) if (t[k] == ';') t[k] = '\n'; r.x += b->b[i].x; r.y += b->b[i].y; r.w = b->b[i].w; r.h = b->b[i].h; k = _popup(&r, t, -1); ctl_redraw(c); if (k < 0) return; b->choice = k; c->value = i; if (c->click) c->click(f, c); return; }
    wind_update(BEG_MCTRL); do { graf_mkstate(&x, &y, &mb, &ks); in = x >= r.x + b->b[i].x && x < r.x + b->b[i].x + b->b[i].w && y >= r.y + b->b[i].y && y < r.y + b->b[i].y + b->b[i].h; if (in != was) { int old = b->b[i].down; b->b[i].down = in; ctl_redraw(c); b->b[i].down = old; was = in; } } while (mb & 1); wind_update(END_MCTRL);
    if (in) press(c, i, b->b[i].kind == 2 ? 1 : !b->b[i].down); ctl_redraw(c); if (!in) return; b->choice = -1; c->value = i; if (c->click) c->click(f, c);
}
long _toolbar_object(CONTROL *c, int what, void *p) {
    BAR *b = B(c); GRECT r; int i;
    switch (what) {
    case O_MAKE: c->data = calloc(1, sizeof(BAR)); if (c->data) parse(c, c->text); break; case O_FREE: if (b) { for (i = 0; i < b->n; i++) image_free(b->b[i].own); if (b->text != c->text) free(b->text); free(b); c->data = NULL; } break;
    case O_DRAW: if (!b) break; ctl_rect(c, &r); place(c, &r); box(r.x, r.y, r.w, r.h, app_3d ? 8 : 0); edge(r.x, r.y, r.w, r.h, app_3d ? 0 : 1, app_3d ? 9 : 1); for (i = 0; i < b->n; i++) button(c, i, &r, 0); break;
    case O_CLICK: click(c); break; case O_VALUE: press(c, c->value, 1); break; case O_GET: return (long)(b ? b->text : "");
    case O_TEXT: { const char *s = p; char *t; if (!b || (t = malloc(strlen(s) + 1)) == NULL) break; strcpy(t, s); if (b->text != c->text) free(b->text); parse(c, t); for (i = 0; i < b->n; i++) if (*b->b[i].s == '=' && b->b[i].n > 1) b->b[i].own = _picture_file(b->b[i].s + 1, b->b[i].n - 1); break; }
    }
    return 0;
}
