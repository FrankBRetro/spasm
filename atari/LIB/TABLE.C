/* see table.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <table.h>
#include <image.h>
#include <drag.h>
#include <tablelow.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define V app_vdi
#define T(c) ((TABLE *)(c)->data)
#define BARW(c) ((c)->flags & CF_BAR ? 0 : 2 * app_cw)       /* its own scroll bar */
static char *copy(const char *s, int n) { char *p = malloc(n + 1); if (p) { memcpy(p, s, n); p[n] = 0; } return p; }
static const char *past(const char *s) { return *s == 1 && s[1] && s[2] ? s + 3 : s; }          /* a coloured box before the text */
/* a number in a cell, 1,234.50 too, and with a pound sign before it. Its digits are compared as they are: no calculation, and so no need for the fractions' library */
typedef struct { int neg, whole; char b[40]; const char *fraction; } AMOUNT;
static void amount(const char *s, AMOUNT *a) {
    int n = 0, dot = 0; a->neg = 0; a->whole = 0; a->fraction = "";
    for (; *s && *s != '\t' && n < 38; s++) {
        if (*s >= '0' && *s <= '9') { if (n || *s != '0') a->b[n++] = *s; if (!(dot & 1)) a->whole = n; dot |= 2; }
        else if (*s == '.' && !(dot & 1)) { a->b[n++] = 0; a->fraction = a->b + n; dot = 3; }
        else if (*s == '-' && !dot) a->neg = 1;
        else if (dot && *s != ',' && *s != '\'') break;
    }
    a->b[n] = 0;
}
static int bigger(const AMOUNT *f, const AMOUNT *g) {         /* without the signs */
    int i, r = f->whole - g->whole; const char *p = f->fraction, *q = g->fraction; if (r) return r;
    for (i = 0; i < f->whole; i++) if ((r = f->b[i] - g->b[i]) != 0) return r;
    while (*p || *q) if ((r = (*p ? *p++ : '0') - (*q ? *q++ : '0')) != 0) return r;
    return 0;
}
static int nothing(const AMOUNT *f) { const char *p = f->fraction; while (*p == '0') p++; return !f->whole && !*p; }
static int by_amount(const char *p, const char *q) {
    AMOUNT f, g; amount(p, &f); amount(q, &g); if (nothing(&f)) f.neg = 0; if (nothing(&g)) g.neg = 0;
    return f.neg != g.neg ? g.neg - f.neg : f.neg ? bigger(&g, &f) : bigger(&f, &g);
}
static const char *cell(const char *s, int k) { while (k-- && s) { s = strchr(s, '\t'); if (s) s++; } return s ? s : ""; }
void table_columns(CONTROL *c, const char *s) {
    TABLE *t = T(c); if (!t) return; t->ncol = 0; while (*s && t->ncol < MAXCOL) { COL *k = &t->col[t->ncol]; int n = strcspn(s, ":\n"), m = n > 23 ? 23 : n; if (!n) break; memcpy(k->name, s, m); k->name[m] = 0; s += n; k->width = 10; k->right = 0; if (*s == ':') { k->width = strtol(s + 1, (char **)&s, 10); if (k->width < 1) k->width = 1; if (*s == '>') { k->right = 1; s++; } } t->ncol++; while (*s && *s != '\n') s++; if (*s) s++; } t->sort = -1; t->first = 0;
}
int table_rows(CONTROL *c) { return T(c) ? T(c)->n : 0; }
int table_add(CONTROL *c, const char *s, int color, long tag) { TABLE *t = T(c); ROW *r; if (!t) return -1; if (t->n == t->cap) { ROW *q = realloc(t->row, (t->cap + t->cap / 2 + 16) * sizeof(ROW)); if (!q) return -1; t->row = q; t->cap += t->cap / 2 + 16; } r = &t->row[t->n]; memset(r, 0, sizeof *r); r->text = copy(s, strlen(s)); if (!r->text) return -1; r->color = color; r->tag = tag; return t->n++; }
void table_delete(CONTROL *c, int i) { TABLE *t = T(c); if (!t || i < 0 || i >= t->n) return; free(t->row[i].text); t->n--; memmove(t->row + i, t->row + i + 1, (t->n - i) * sizeof(ROW)); if (t->last >= t->n) t->last = t->n - 1; if (c->value >= t->n) c->value = -1; }
void table_clear(CONTROL *c) { TABLE *t = T(c); if (!t) return; while (t->n) free(t->row[--t->n].text); t->first = 0; t->last = -1; c->value = -1; }
static ROW *row(CONTROL *c, int i) { TABLE *t = T(c); return t && i >= 0 && i < t->n ? &t->row[i] : NULL; }
char *table_cell(CONTROL *c, int i, int k, char *b, int size) { ROW *r = row(c, i); const char *s = r ? past(cell(r->text, k)) : ""; int n = strcspn(s, "\t"); if (n > size - 1) n = size - 1; memcpy(b, s, n); b[n] = 0; return b; }
void table_set_cell(CONTROL *c, int i, int k, const char *s) {
    ROW *r = row(c, i); const char *p; char *q; int a, n, have = 0, more; if (!r) return; for (p = r->text; *p; p++) if (*p == '\t') have++; more = k > have ? k - have : 0; q = malloc(strlen(r->text) + more + strlen(s) + 1); if (!q) return; strcpy(q, r->text); while (more--) strcat(q, "\t"); p = cell(q, k); a = p - q; n = strcspn(p, "\t"); { char *z = malloc(strlen(q) - n + strlen(s) + 1); if (z) { memcpy(z, q, a); strcpy(z + a, s); strcat(z, q + a + n); free(r->text); r->text = z; } } free(q);
}
long table_tag(CONTROL *c, int i) { ROW *r = row(c, i); return r ? r->tag : 0; }
char *table_swatch(char *s, int color, int pattern) { s[0] = 1; s[1] = 64 | (color & 15); s[2] = 48 | (pattern & 15); s[3] = 0; return s + 3; }
void table_color(CONTROL *c, int i, int color) { ROW *r = row(c, i); if (r) r->color = color; }
void table_icon(CONTROL *c, int i, const PICTURE *p) { ROW *r = row(c, i); if (r) r->picture = p; }
int table_picked(CONTROL *c, int i) { TABLE *t = T(c); if (t) for (i++; i < t->n; i++) if (t->row[i].picked) return i; return -1; }
void table_pick(CONTROL *c, int i, int on) { ROW *r = row(c, i); TABLE *t = T(c); if (r) { r->picked = on != 0; if (on) c->value = i; } else if (i == -1 && t) for (i = 0; i < t->n; i++) t->row[i].picked = on != 0; if (!on && t && c->value >= 0 && !t->row[c->value].picked) c->value = table_picked(c, -1); }
int table_icons(CONTROL *c) { return T(c) && T(c)->icons; }
int table_sorted(CONTROL *c, int *down) { TABLE *t = T(c); if (down) *down = t ? t->down : 0; return t ? t->sort : -1; }
void table_view(CONTROL *c, int icons) { if (T(c) && T(c)->icons != (icons != 0)) { T(c)->icons = icons != 0; T(c)->first = 0; } }

/* ---- sorting ---- */
static CONTROL *sc; static int sk, sd;
static int compare(const void *a, const void *b) {
    const ROW *x = a, *y = b; TABLE *t = T(sc); int r = 0; const char *p, *q; if (t->order) { r = t->order(x, y, sk, sd); return r; } p = past(cell(x->text, sk)); q = past(cell(y->text, sk));
    if (sk < t->ncol && t->col[sk].right) r = by_amount(p, q); else { while (*p && *p != '\t' && toupper_(*p) == toupper_(*q)) p++, q++; r = (*p == '\t' ? 0 : toupper_(*p)) - (*q == '\t' ? 0 : toupper_(*q)); } return sd ? -r : r;
}
void table_sort(CONTROL *c, int k, int down) { TABLE *t = T(c); if (!t || k < 0) return; sc = c; sk = k; sd = down; t->sort = k; t->down = down; if (t->n > 1) qsort(t->row, t->n, sizeof(ROW), compare); if (c->value >= 0) c->value = table_picked(c, -1); t->last = c->value; }

/* ---- drawing: the VDI is clipped and has the system's font ---- */
static void fill(int x, int y, int w, int h, int color, int style) { GRECT r; r.x = x; r.y = y; r.w = w; r.h = h; vswr_mode(V, 1); vsf_perimeter(V, 0); vsf_color(V, color); vsf_interior(V, style ? 2 : 1); if (style) vsf_style(V, style); vr_recfl(V, &r); }
static void caption(const char *s, int n, int x, int y, int w, int lines, int color, int picked);
static void line(int x0, int y0, int x1, int y1) { short p[4]; p[0] = x0; p[1] = y0; p[2] = x1; p[3] = y1; vswr_mode(V, 1); vsl_color(V, 1); v_pline(V, 2, p); }
/* in w pixels: what does not fit is cut, and gets two dots if it is not a number */
static void text(int x, int y, const char *s, int n, int w, int right)
{
    int all = n; char b[160];
    while (n > 0 && vqt_width(V, s, n) > w) n--;
    if (n < all && !right && n > 4 && n < 158) { memcpy(b, s, n - 2); strcpy(b + n - 2, ".."); s = b; }
    if (n > 0) v_gtextn(V, right ? x + w - vqt_width(V, s, n) : x, y, s, n);
}
static void arrow(int x, int y, int up) { int i, n = app_ch / 4 + 1; if (PART(PT_ARROW, x, y, 2 * app_cw, app_ch, up ? PS_UP : 0)) return; x += app_cw; y += (app_ch - n) / 2; for (i = 0; i < n; i++) line(x - i, up ? y + i : y + n - 1 - i, x + i, up ? y + i : y + n - 1 - i); }
/* sizes: r inside, below the head and left of the scroll bar; high, wide: one row or icon; across: icons beside each other */
static void inside(CONTROL *c, GRECT *r, int *high, int *wide, int *across) { TABLE *t = T(c); ctl_rect(c, r); r->x++; r->y++; r->w -= 2 + BARW(c); r->h -= 2; *across = 1; *wide = r->w; *high = app_ch; if (t->icons) { *wide = 13 * app_cw; *high = 32 + app_ch * (t->tall ? 2 : 1) + 6; *across = r->w / *wide; if (*across < 1) *across = 1; } else if (t->ncol) { r->y += app_ch + 1; r->h -= app_ch + 1; } }
static int lines_of(TABLE *t, int across) { return (t->n + across - 1) / across; }
static void hold(CONTROL *c) { TABLE *t = T(c); GRECT r; int h, w, a, most; inside(c, &r, &h, &w, &a); most = lines_of(t, a) - r.h / h; if (t->first > most) t->first = most; if (t->first < 0) t->first = 0; }
/* the window's scroll bar shows what ours would */
static void window_bar(CONTROL *c, int vis, int all) {
    TABLE *t = T(c); int win = c->form ? c->form->win : 0, size = all > vis ? vis * 1000L / all : 1000, at = all > vis ? t->first * 1000L / (all - vis) : 0; if (!win) return; if (size < 1) size = 1; if (win != t->bar_win) t->bar_size = t->bar_at = -1; t->bar_win = win;
    if (size != t->bar_size) { t->bar_size = size; wind_set(win, WF_VSLSIZE, size, 0, 0, 0); } if (at != t->bar_at) { t->bar_at = at; wind_set(win, WF_VSLIDE, at, 0, 0, 0); }
}
/* what each row on the screen looked like when it was drawn: a sum, or 0 for "not known" */
static unsigned long sum(const ROW *w) { unsigned long h = 5381 + w->picked * 7 + w->color; const char *p; for (p = w->text; *p; p++) h = (h << 5) + h + (*p & 255); return h ? h : 1; }
static void forget(TABLE *t) { t->shown = 0; }
static void remember(TABLE *t, int n, int across) { int i; t->shown = 0; if (t->icons || across != 1 || n > ROWS_SEEN) return; for (i = 0; i < n; i++) t->looks[i] = t->first + i < t->n ? sum(&t->row[t->first + i]) : 0; t->shown = n; t->shown_n = t->n; t->shown_first = t->first; }
static int same(TABLE *t, int i) { i -= t->first; return i >= 0 && i < t->shown && t->looks[i] == sum(&t->row[t->first + i]); }
/* the rows from the first one that can be seen; only: those that look different from the last time, on their own paper */
static void rows(CONTROL *c, const GRECT *in, const GRECT *clip, int high, int wide, int across, int only) {
    TABLE *t = T(c); GRECT r = *in, q = *clip; int i, x, k;
        for (i = t->first * across; i < t->n && (i / across - t->first) * high < r.h; i++) {
            ROW *w = &t->row[i]; int y = r.y + (i / across - t->first) * high; if (y + high <= q.y || y >= q.y + q.h || (only && same(t, i))) continue; if (only) fill(r.x, y, r.w, high, app_paper, 0);
            if (t->icons) { IMAGE *im = w->picture ? _picture(w->picture) : NULL; int n = strcspn(w->text, "\t"); x = r.x + i % across * wide; if (im) { _image_outline(im); _image_icon(im, x + (wide - im->w) / 2, y + 2 + (32 - im->h) / 2, w->picked); } caption(w->text, n, x, y + 36, wide, t->tall ? 2 : 1, w->color, w->picked); continue; }
            if (w->picked) fill(r.x, y, r.w, high, app_pick, 0); vswr_mode(V, 2); vst_color(V, w->picked ? app_pickink : w->color ? w->color : 1);
            if (!t->ncol) { text(r.x + app_cw / 2, y, w->text, strcspn(w->text, "\t"), r.w - app_cw, 0); continue; }
            { const char *s = w->text; for (x = r.x, k = 0; k < t->ncol && x < r.x + r.w; k++) { int m = strcspn(s, "\t"), cw = t->col[k].width * app_cw, in = 0, put = -1; if (*s == 1 && m >= 3) { put = s[1] & 15; in = 2 * app_cw; } if (k == t->ncol - 1 && !t->col[k].right) cw = r.x + r.w - x - app_cw; if (cw > r.x + r.w - x - app_cw) cw = r.x + r.w - x - app_cw; if (put >= 0) { int st = s[2] & 15, left = x + app_cw / 2; fill(left, y + 1, app_cw + app_cw / 2, high - 2, 1, 0); fill(left + 1, y + 2, app_cw + app_cw / 2 - 2, high - 4, 0, 0); fill(left + 1, y + 2, app_cw + app_cw / 2 - 2, high - 4, put, st); vswr_mode(V, 2); vst_color(V, w->picked ? app_pickink : w->color ? w->color : 1); s += 3; m -= 3; } text(x + app_cw / 2 + in, y, s, m, cw - in, t->col[k].right); x += cw + app_cw; s += m; if (*s) s++; } }
        }
}
static void draw(CONTROL *c, const GRECT *clip) {
    TABLE *t = T(c); GRECT r, o, q; int high, wide, across, k, vis, all, x, head = app_ch + 1, lined = 1, whole; if (!t) return; hold(c); ctl_rect(c, &o); inside(c, &r, &high, &wide, &across); all = lines_of(t, across); vis = r.h / high; fill(o.x, o.y, o.w, o.h, app_paper, 0);
    if (!t->icons && t->ncol) { if (!PART(PT_HEAD, o.x + 1, o.y + 1, o.w - 2, head - 1, PS_FLAT) && app_face) fill(o.x + 1, o.y + 1, o.w - 2, head - 1, app_face, 0); vswr_mode(V, 2); vst_color(V, app_ink); for (x = r.x, k = 0; k < t->ncol; k++) { int w = t->col[k].width * app_cw + app_cw, last = k == t->ncol - 1; if (last && !t->col[k].right && x + w < r.x + r.w) w = r.x + r.w - x; if (x + w > r.x + r.w) w = r.x + r.w - x; if (w <= 0) break; if (PART(PT_HEAD, x, o.y + 1, w, head - 1, t->sort == k ? PS_ON : 0)) { lined = 0; vswr_mode(V, 2); vst_color(V, app_ink); } vst_effects(V, t->sort == k ? 8 : 0); text(x + app_cw / 2, o.y + 1, t->col[k].name, strlen(t->col[k].name), w - app_cw, t->col[k].right); vst_effects(V, 0); x += w; if (lined) line(x - 1, o.y + 1, x - 1, o.y + head - 1); vswr_mode(V, 2); } line(o.x, o.y + head, o.x + o.w - 1, o.y + head); }
    whole = clip->x <= o.x && clip->y <= o.y && clip->x + clip->w >= o.x + o.w && clip->y + clip->h >= o.y + o.h; if (!whole) forget(t);          /* a part: nobody knows what the others look like */
    q = r; if (rc_intersect(clip, &q)) {
        vs_clip(V, 1, &q); rows(c, &r, &q, high, wide, across, 0); if (whole) remember(t, r.h / high + 1, across);
        vst_color(V, 1); vs_clip(V, 1, clip);
    }
    if (c->flags & CF_BAR) { line(o.x, o.y, o.x + o.w - 1, o.y); return; }
    x = o.x + o.w - 2 * app_cw; if (_theme_bar(x, o.y, 2 * app_cw, o.h, t->first, vis, all)) { arrow(x, o.y + 1, 1); arrow(x, o.y + o.h - app_ch - 1, 0); } else { line(x, o.y, x, o.y + o.h - 1); arrow(x, o.y + 1, 1); arrow(x, o.y + o.h - app_ch - 1, 0); int y = o.y + app_ch + 1, h = o.h - 2 * app_ch - 2, a = all > vis ? h * t->first / all : 0, b = all > vis ? h * vis / all : h; if (b < 6) b = 6; line(x, y, o.x + o.w - 1, y); line(x, y + h, o.x + o.w - 1, y + h); if (all > vis) fill(x + 1, y + 1 + a, 2 * app_cw - 2, b - 1, 1, 4); }
    line(o.x, o.y, o.x + o.w - 1, o.y); line(o.x, o.y + o.h - 1, o.x + o.w - 1, o.y + o.h - 1); line(o.x, o.y, o.x, o.y + o.h - 1); line(o.x + o.w - 1, o.y, o.x + o.w - 1, o.y + o.h - 1);
}

/* the caption of an icon, in the middle of w pixels: one line, or two if the list has long names */
static void caption(const char *s, int n, int x, int y, int w, int lines, int color, int picked)
{
    while (n > 0 && lines--)
    {
        char b[160]; int m = n, k, l;
        while (m && vqt_width(V, s, m) > w - 4) m--;
        if (!m) return;
        if (m < n && lines)                     /* better after a space, a point or the like, if there is one */
        {
            for (k = m; k > m / 2 && !strchr(" ._-", s[k-1]); k--) ;
            if (k > m / 2) m = k;
        }
        memcpy(b, s, m > 158 ? 158 : m); if (m > 158) m = 158; b[m] = 0;
        if (m < n && !lines && m > 4) strcpy(b + m - 2, "..");
        s += m; n -= m; k = strlen(b); while (k > 1 && b[k-1] == ' ') k--;
        l = vqt_width(V, b, k); if (picked) fill(x + (w - l) / 2 - 2, y, l + 4, app_ch, app_pick, 0);
        vswr_mode(V, 2); vst_color(V, picked ? app_pickink : color ? color : 1); v_gtextn(V, x + (w - l) / 2, y, b, k); y += app_ch;
    }
}

/* after table_set_cell, table_color and table_pick: only the rows that look different now are drawn */
void table_refresh(CONTROL *c) {
    TABLE *t = T(c); FORM *f = c->form; GRECT r, q, desk; int high, wide, across; if (!t || !f || !f->win || f->iconified || _form_away(c)) return;
    if (!t->shown || t->shown_n != t->n || t->shown_first != t->first || (glass_hook && glass_hook(GL_ON, NULL))) { ctl_redraw(c); return; }
    inside(c, &r, &high, &wide, &across); wind_rect(0, WF_WORKXYWH, &desk); wind_update(BEG_UPDATE); graf_mouse(M_OFF, NULL);
    for (wind_rect(f->win, WF_FIRSTXYWH, &q); q.w && q.h; wind_rect(f->win, WF_NEXTXYWH, &q)) if (rc_intersect(&desk, &q) && rc_intersect(&r, &q)) { vs_clip(V, 1, &q); _form_font(1); rows(c, &r, &q, high, wide, across, 1); _form_font(0); vs_clip(V, 0, &q); }
    remember(t, r.h / high + 1, across); vst_color(V, 1); vswr_mode(V, 1); graf_mouse(M_ON, NULL); wind_update(END_UPDATE);
}

/* ---- the mouse and the keys ---- */
static void scroll(CONTROL *c, int by) { TABLE *t = T(c); int old = t->first; t->first += by; hold(c); if (t->first != old) ctl_redraw(c); }
static void show(CONTROL *c, int i) { TABLE *t = T(c); GRECT r; int h, w, a; inside(c, &r, &h, &w, &a); i /= a; if (i < t->first) t->first = i; if (i >= t->first + r.h / h) t->first = i - r.h / h + 1; hold(c); }
int table_at(CONTROL *c, int x, int y)
{
    TABLE *t = T(c); GRECT o, r; int high, wide, across, i;
    if (!t) return -1;
    ctl_rect(c, &o); inside(c, &r, &high, &wide, &across); x += o.x - r.x; y += o.y - r.y;
    if (x < 0 || y < 0 || x >= wide * across || y >= r.h) return -1;
    i = (y / high + t->first) * across + (t->icons ? x / wide : 0); return i < t->n ? i : -1;
}
static void drag(CONTROL *c, int i) { TABLE *t = T(c); GRECT r; int h, w, a, n = 0, j, len = 1; char *b, *q; inside(c, &r, &h, &w, &a); for (j = 0; j < t->n; j++) if (t->row[j].picked) { n++; len += 142; } b = q = malloc(len); if (!b) return; *b = 0; for (j = 0; j < t->n; j++) if (t->row[j].picked) { if (q > b) *q++ = '\n'; if (t->path) t->path(c, j, q); else table_cell(c, j, 0, q, 140); q += strlen(q); } r.x += t->icons ? i % a * w : 0; r.y += (i / a - t->first) * h; r.w = t->icons ? w : 14 * app_cw; r.h = t->icons ? h : app_ch * (n > 4 ? 4 : n); drag_start(c, b, &r); free(b); }
static void from_line(CONTROL *c, int line) { scroll(c, line - T(c)->first); }
static void click(CONTROL *c) {
    TABLE *t = T(c); FORM *f = c->form; GRECT o, r; int high, wide, across, i, x, y, n = f->clicks, ks = _form_shift; short mx, my, mb, k; if (!t) return; ctl_rect(c, &o); inside(c, &r, &high, &wide, &across); x = o.x + f->x; y = o.y + f->y;
    if (BARW(c) && x >= o.x + o.w - BARW(c)) { int d = y < o.y + app_ch + 1 ? -1 : y >= o.y + o.h - app_ch - 1 ? 1 : 0, vis = r.h / high, all = lines_of(t, across), wait = 250; if (!d && _theme_drag(c, y, o.y + app_ch, o.h - 2 * app_ch, t->first, vis, all, from_line)) return; if (!d) d = y - o.y - app_ch < (o.h - 2 * app_ch) * t->first / (all ? all : 1) ? 1 - vis : vis - 1; if (!d) d = 1; wind_update(BEG_MCTRL); do { int old = t->first; scroll(c, d); if (old == t->first) break; evnt_timer(wait); wait = 60; graf_mkstate(&mx, &my, &mb, &k); } while (mb & 1); wind_update(END_MCTRL); return; }
    if (y < r.y) { for (x -= r.x, i = 0; i < t->ncol; i++) { x -= t->col[i].width * app_cw + app_cw; if (x < 0 || i == t->ncol - 1) { table_sort(c, i, t->sort == i && !t->down); ctl_redraw(c); return; } } return; }
    i = ((y - r.y) / high + t->first) * across + (t->icons ? (x - r.x) / wide : 0); if (t->icons && (x - r.x) / wide >= across) i = t->n; if (i >= t->n) { if (!(ks & 3) && table_picked(c, -1) >= 0) { table_pick(c, -1, 0); c->value = -1; ctl_redraw(c); if (c->change) c->change(f, c); } return; }
    { ROW *w = &t->row[i]; int was = w->picked; if (ks & 3 && !t->icons && t->last >= 0) { int a = t->last < i ? t->last : i, b = t->last < i ? i : t->last; while (a <= b) t->row[a++].picked = 1; } else if (ks & (3 | K_CTRL)) { w->picked = !was; t->last = i; } else { if (!was) { table_pick(c, -1, 0); w->picked = 1; } t->last = i; } c->value = w->picked ? i : table_picked(c, -1);
      if (!was || ks & 7) { ctl_redraw(c); if (c->change) c->change(f, c); } if (n > 1) { if (t->open && t->open(c, i)) return; if (c->click) c->click(f, c); return; }
      graf_mkstate(&mx, &my, &mb, &k); if (mb & 1 && w->picked) { drag(c, i); return; } if (was && !(ks & 7) && table_picked(c, table_picked(c, -1)) >= 0) { table_pick(c, -1, 0); table_pick(c, i, 1); ctl_redraw(c); if (c->change) c->change(f, c); } }
}
static int begins(const char *s) { while (*s == ' ' || *s == 7) s++; return toupper_(*s); }         /* a file list has a folder's sign or a space in front */
static void key(CONTROL *c, int ks) {
    TABLE *t = T(c); FORM *f = c->form; GRECT r; int h, w, a, k = f->keycode >> 8 & 255, ch = f->keycode & 255, i = c->value, page; if (!t || !t->n) return; inside(c, &r, &h, &w, &a); page = r.h / h * a; if (page < 1) page = 1;
    if (ch == 13) { if (i >= 0) { if (t->open && t->open(c, i)) return; if (c->click) c->click(f, c); } return; }
    if (k == 0x48) i = i < 0 ? t->n - 1 : i - (ks & 3 ? page : a); else if (k == 0x50) i = i < 0 ? 0 : i + (ks & 3 ? page : a); else if (k == 0x4b && t->icons) i--; else if (k == 0x4d && t->icons) i++; else if (k == 0x47) i = ks & 3 || ch ? t->n - 1 : 0; else if (!ch && k >= 0x78 && k <= 0x80 && k - 0x78 < t->ncol && !t->icons) { k -= 0x78; table_sort(c, k, t->sort == k && !t->down); if (c->value >= 0) show(c, c->value); ctl_redraw(c); return; }
    else if (ch > 32 && ch < 127) { int j, from = i; for (j = 1; j <= t->n; j++) if (begins(t->row[(from + j) % t->n].text) == toupper_(ch)) break; if (j > t->n) return; i = (from + j) % t->n; } else return;
    if (i < 0) i = 0; if (i >= t->n) i = t->n - 1; table_pick(c, -1, 0); table_pick(c, i, 1); t->last = i; show(c, i); ctl_redraw(c); if (c->change) c->change(f, c);
}
long _table_object(CONTROL *c, int what, void *p) {
    TABLE *t = T(c);
    switch (what) {
    case O_MAKE: c->data = t = calloc(1, sizeof(TABLE)); c->value = -1; if (t) { t->last = -1; table_columns(c, c->text); } break;
    case O_FREE: if (t) { table_clear(c); free(t->row); free(t->result); free(t); c->data = NULL; } break;
    case O_SCROLL: if (t) { const short *m = p; GRECT r; int high, wide, across, vis, all; inside(c, &r, &high, &wide, &across); vis = r.h / high; all = lines_of(t, across); if (m[0] == WM_VSLID) scroll(c, all > vis ? (int)((long)(all - vis) * m[1] / 1000) - t->first : 0); else if (m[1] < 4) scroll(c, m[1] == 0 ? 1 - vis : m[1] == 1 ? vis - 1 : m[1] == 2 ? -1 : 1); } break;
    case O_DRAW: draw(c, p); if (t && c->flags & CF_BAR) { GRECT r; int high, wide, across; inside(c, &r, &high, &wide, &across); window_bar(c, r.h / high, lines_of(t, across)); } break; case O_CLICK: click(c); break; case O_KEY: key(c, *(int *)p); break;
    case O_VALUE: { int v = c->value; if (t) { table_pick(c, -1, 0); c->value = v < t->n ? v : -1; if (c->value >= 0) { t->row[v].picked = 1; t->last = v; show(c, v); } } break; }
    case O_TEXT: { const char *s = p; table_clear(c); while (*s) { int n = strcspn(s, "\n"); char *l = copy(s, n); if (!l) break; table_add(c, l, 0, 0); free(l); s += n; if (*s) s++; } if (t && t->sort >= 0) table_sort(c, t->sort, t->down); break; }
    case O_GET: { long n = 1; int i; char *q; if (!t) return (long)""; for (i = 0; i < t->n; i++) n += strlen(t->row[i].text) + 1; free(t->result); t->result = q = malloc(n); if (!q) return (long)""; *q = 0; for (i = 0; i < t->n; i++) { if (i) *q++ = '\n'; strcpy(q, t->row[i].text); q += strlen(q); } return (long)t->result; }
    }
    return 0;
}
