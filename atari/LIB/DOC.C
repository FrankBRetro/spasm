/* see doc.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <doc.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <tos.h>
struct DOC { long w, h, left, top; int sx, sy, dirty, fulled, failed; char path[130], title[60]; };
extern const short app_multidoc;                /* the project: one window for each document, or one for all */
static FORM *dead;                              /* closed ones: whoever called us may still look at them */
static int asking;
int _doc_event(int what, FORM *f, void *p);

FORM *doc_next(FORM *f) { do f = form_next(f); while (f && !f->doc); return f; }
FORM *doc_top(void) { FORM *f = form_top(); return f && f->doc ? f : NULL; }
const char *doc_path(FORM *f) { return f->doc->path; }
static const char *leaf(const char *p) { const char *q = p; for (; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') q = p + 1; return q; }
static void menus(void) { MENUITEM *m; FORM *f = doc_top(); if (!f) f = doc_next(NULL); for (m = app_menu; m->kind != MK_END; m++) if (m->kind == MK_ITEM && (m->click == doc_menu_save || m->click == doc_menu_save_as || m->click == doc_menu_close)) menu_enable(m, f != NULL); }
static void title(FORM *f) { struct DOC *d = f->doc; sprintf(d->title, "%s%.50s ", d->dirty ? "*" : " ", *d->path ? leaf(d->path) : "Untitled"); f->title = d->title; if (f->win) wind_str(f->win, WF_NAME, f->title); }
void doc_changed(FORM *f) { if (!f->doc->dirty) { f->doc->dirty = 1; title(f); } }
void doc_saved(FORM *f, const char *path) { if (*path && path != f->doc->path) sprintf(f->doc->path, "%.129s", path); f->doc->dirty = 0; title(f); }

/* ---- the part that shows ---- */
static void view(FORM *f, GRECT *r) { int bar = f->tree ? f->tree->ob_height : 0; wind_rect(f->win, WF_WORKXYWH, r); r->y += bar; r->h -= bar; if (r->h < 0) r->h = 0; }
static long most(long all, long seen) { return all > seen ? all - seen : 0; }
static int part(long a, long all) { while (all > 2000000) { all >>= 1; a >>= 1; } return all ? a * 1000 / all : 0; }
static void sliders(FORM *f) {
    struct DOC *d = f->doc; GRECT r; view(f, &r);
    wind_set(f->win, WF_VSLSIZE, d->h > r.h ? part(r.h, d->h) + 1 : 1000, 0, 0, 0); wind_set(f->win, WF_VSLIDE, part(d->top, most(d->h, r.h)), 0, 0, 0);
    wind_set(f->win, WF_HSLSIZE, d->w > r.w ? part(r.w, d->w) + 1 : 1000, 0, 0, 0); wind_set(f->win, WF_HSLIDE, part(d->left, most(d->w, r.w)), 0, 0, 0);
}
static void paint(FORM *f, int x, int y, int w, int h) { GRECT r; if (w <= 0 || h <= 0) return; r.x = x; r.y = y; r.w = w; r.h = h; _form_paint(f, &r); }
void (*doc_moves)(FORM *f, int over);
int doc_fine;
static int scroll(FORM *f, long left, long top) {       /* 1: it moved */
    struct DOC *d = f->doc; GRECT r, q; long dx, dy;
    if (!f->win) { d->left = left; d->top = top; return 0; } view(f, &r);
    if (left > most(d->w, r.w)) left = most(d->w, r.w); if (left < 0) left = 0; if (top > most(d->h, r.h)) top = most(d->h, r.h); if (top < 0) top = 0;
    dx = d->left - left; dy = d->top - top; if (!dx && !dy) return 0; if (doc_moves) doc_moves(f, 0); d->left = left; d->top = top; sliders(f); if (f->iconified) { if (doc_moves) doc_moves(f, 1); return 1; }
    /* what stays in sight is moved if the whole window can be seen, and only the rest is drawn */
    wind_update(BEG_UPDATE); wind_rect(f->win, WF_FIRSTXYWH, &q); view(f, &r); { GRECT k; wind_rect(0, WF_WORKXYWH, &k); rc_intersect(&k, &q); }
    if (form_top() == f && !(_draw_patterned && (dx | dy) & 15) && q.x <= r.x && q.y <= r.y && q.x + q.w >= r.x + r.w && q.y + q.h >= r.y + r.h && dx < r.w && -dx < r.w && dy < r.h && -dy < r.h) {
        int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy; q = r; q.w -= ax; q.h -= ay; if (dx < 0) q.x += ax; if (dy < 0) q.y += ay;
        graf_mouse(M_OFF, NULL); vs_clip(app_vdi, 0, &r); vro_scroll(app_vdi, &q, dx, dy); graf_mouse(M_ON, NULL);
        paint(f, r.x, dy > 0 ? r.y : r.y + r.h - ay, r.w, ay); paint(f, dx > 0 ? r.x : r.x + r.w - ax, dy > 0 ? r.y + ay : r.y, ax, r.h - ay);
    } else paint(f, r.x, r.y, r.w, r.h);
    if (doc_moves) doc_moves(f, 1);
    wind_update(END_UPDATE); return 1;
}
static void fit(FORM *f) { GRECT r; if (!f->win) return; if (f->tree) { wind_rect(f->win, WF_WORKXYWH, &r); f->tree->ob_x = r.x; f->tree->ob_y = r.y; _form_layout(f, r.w - f->w * app_cw / 8, 0); f->tree->ob_width = r.w; } scroll(f, f->doc->left, f->doc->top); sliders(f); }
void doc_size(FORM *f, long w, long h) { struct DOC *d = f->doc; if (d->w == w && d->h == h) return; d->w = w; d->h = h; if (f->win) { scroll(f, d->left, d->top); sliders(f); } }
void doc_step(FORM *f, int w, int h) { f->doc->sx = w; f->doc->sy = h; }
void doc_area(FORM *f, long *x, long *y, int *w, int *h) { GRECT r; r.w = r.h = 0; if (f->win) view(f, &r); *x = f->doc->left; *y = f->doc->top; *w = r.w; *h = r.h; }
void doc_show(FORM *f, long x, long y, int w, int h) {
    struct DOC *d = f->doc; GRECT r; long l = d->left, t = d->top; if (!f->win) return; view(f, &r);
    if (x + w > l + r.w) l = x + w - r.w; if (x < l) l = x; if (y + h > t + r.h) { t = y + h - r.h; if (d->sy > 1) t += d->sy - 1 - (t + d->sy - 1) % d->sy; } if (y < t) t = y; scroll(f, l, t);
}
void doc_redraw(FORM *f, long x, long y, long w, long h) {
    GRECT r; long e, b; if (!f->win || f->iconified) return; view(f, &r); x -= f->doc->left; y -= f->doc->top; e = x + w; b = y + h; if (x < 0) x = 0; if (y < 0) y = 0; if (e > r.w) e = r.w; if (b > r.h) b = r.h; if (e > x && b > y) paint(f, r.x + x, r.y + y, e - x, b - y);
}

/* ---- opening ---- */
static void bury(void) { while (dead) { FORM *f = dead; dead = (FORM *)f->tag; free(f->ctl); free(f->doc); free(f); } }
static void kill_(FORM *f) { HANDLER h = f->close; f->close = NULL; if (h) h(f, NULL); form_drop(f); f->tag = (long)dead; dead = f; menus(); }
void doc_error(FORM *f, const char *why) { static char b[200]; char t[90]; int i; f->doc->failed = 1; strncpy(t, why, 80); t[80] = 0; for (i = 0; t[i]; i++) if (t[i] == '[' || t[i] == ']' || t[i] == '|') t[i] = ' '; if (i > 34) { int k = 34; while (k && t[k] != ' ') k--; if (k) t[k] = '|'; if (i - k > 38) t[k + 38] = 0; } sprintf(b, "[3][%.30s:|%s][ OK ]", *f->doc->path ? leaf(f->doc->path) : "Untitled", t); app_alert(1, b); }
static int begun; extern char *_argv[];         /* the words of the command line, from start.s */
static int there(const char *p);
static FORM *make(FORM *kind, const char *path) {
    FORM *f, *old = doc_next(NULL); struct DOC *d; int i; HANDLER h; begun = 1; if (!asking) bury();
    if (app_multidoc) { old = path ? doc_top() : NULL; if (old && (old->doc->dirty || *old->doc->path)) old = NULL; }        /* an untouched new one makes room */
    if (!kind) { for (i = 0; app_forms[i] && app_forms[i]->kind != FK_DOCUMENT; i++) ; kind = app_forms[i]; if (!kind) return NULL; }
    f = malloc(sizeof(FORM)); d = calloc(1, sizeof(struct DOC)); if (f) { *f = *kind; f->ctl = malloc(f->n * sizeof(CONTROL) + 1); } if (!f || !d || !f->ctl) { app_alert(1, "[3][There is not enough memory|for this document.][Cancel]"); return NULL; }
    memcpy(f->ctl, kind->ctl, f->n * sizeof(CONTROL)); for (i = 0; i < f->n; i++) f->ctl[i].flags &= ~0x4000;       /* the texts are the pattern's */
    f->tree = NULL; f->ted = NULL; f->owner = NULL; f->tmpl = NULL; f->win = f->iconified = 0; f->doc = d; f->data = NULL; f->done = NULL; f->block = 0; d->sx = app_tw; d->sy = app_ch; d->w = d->h = 1; if (path) strcpy(d->path, path); title(f);
    if (!form_add(f)) return NULL; h = f->open; f->open = NULL; if (h) h(f, NULL);
    if (path && !d->failed) { graf_mouse(BUSYBEE, NULL); if (f->load) f->load(f, NULL); graf_mouse(ARROW, NULL); }
    if (d->failed) { kill_(f); return NULL; }
    if (old) { if (!doc_close(old)) { kill_(f); return NULL; } }        /* the only one is replaced, once we know that the new one is there */
    d->dirty = 0; title(f); if (!form_show(f)) { kill_(f); return NULL; } menus(); if (path && there(path)) app_recent(path); return f;
}
FORM *doc_new(FORM *kind) { return make(kind, NULL); }
FORM *doc_open(FORM *kind, const char *path) { FORM *f; for (f = doc_next(NULL); f; f = doc_next(f)) if (!stricmp(f->doc->path, path)) { form_show(f); return f; } return make(kind, path); }

static void ask_path(char *p, const char *old, const char *name) { if (*old) { strcpy(p, old); if (!name) *(char *)leaf(p) = 0; return; } p[0] = 'A' + Dgetdrv(); p[1] = ':'; Dgetpath(p + 2, 0); if (p[strlen(p)-1] != '\\') strcat(p, "\\"); if (name) strcat(p, name); }
static int there(const char *p)               /* a file, not a folder */
{ long h = Fopen(p, 0); if (h < 0) return 0; Fclose(h); return 1; }
/* the files whose names the program was started with: the desktop gives them when they are dropped on its icon. 0: none could be opened */
static int given(FORM *kind)
{
    char p[140], b[120], *a; int i, k, n = 0;
    for (i = 1; (a = _argv[i]) != NULL && (app_multidoc || !n); i++)
    {
        p[0] = 0;
        if (a[0] != '\\' && a[1] != ':') ask_path(p, "", "");         /* from the current folder */
        else if (a[1] != ':') sprintf(p, "%c:", 'A' + Dgetdrv());
        k = strlen(p); if (k + strlen(a) > 126) continue;
        strcpy(p + k, a);
        if (there(p)) n += doc_open(kind, p) != NULL;
        else { sprintf(b, "[1][%.30s|cannot be opened.][ OK ]", leaf(p)); app_alert(1, b); }
    }
    return n;
}

/* ---- saving and closing ---- */
static const char *mask(FORM *f) { return f && f->files && *f->files ? f->files : "*.*"; }
int doc_save(FORM *f) {
    struct DOC *d = f->doc; if (!*d->path) return doc_save_as(f); if (!f->save) return 1;
    d->failed = 0; graf_mouse(BUSYBEE, NULL); f->save(f, NULL); graf_mouse(ARROW, NULL); if (d->failed) return 0; d->dirty = 0; title(f); app_recent(d->path); return 1;
}
int doc_save_as(FORM *f) {
    struct DOC *d = f->doc; char p[140], old[130]; ask_path(p, d->path, ""); if (!file_pick(p, "Save as", mask(f)) || !*leaf(p)) return 0;
    if (stricmp(p, d->path) && there(p) && app_alert(2, "[2][This file exists already.|Replace it?][Replace|Cancel]") == 2) return 0;
    strcpy(old, d->path); strcpy(d->path, p); if (doc_save(f)) return 1; strcpy(d->path, old); title(f); return 0;
}
static int settle(FORM *f) {                    /* 0: stay */
    char b[120]; int r; if (!f->doc->dirty) return 1; if (form_top() != f) { form_show(f); form_redraw(f); } asking++; sprintf(b, "[2][Save the changes to|%.26s?][Save|Discard|Cancel]", *f->doc->path ? leaf(f->doc->path) : "Untitled"); r = app_alert(1, b); r = r == 2 || (r == 1 && doc_save(f)); asking--; return r;
}
int doc_close(FORM *f) { if (!settle(f)) return 0; kill_(f); return 1; }
void doc_menu_new(FORM *f, CONTROL *c) { (void)f; (void)c; doc_new(NULL); }
void doc_menu_open(FORM *f, CONTROL *c) { char p[140]; int i; (void)f; (void)c; f = doc_top(); for (i = 0; app_forms[i] && app_forms[i]->kind != FK_DOCUMENT; i++) ; ask_path(p, f ? f->doc->path : "", NULL); if (file_pick(p, "Open", mask(app_forms[i])) && *leaf(p)) doc_open(NULL, p); }
static FORM *which(void) { FORM *f = doc_top(); return f ? f : doc_next(NULL); }
void doc_menu_save(FORM *f, CONTROL *c) { (void)c; if ((f = which()) != NULL) doc_save(f); }
void doc_menu_save_as(FORM *f, CONTROL *c) { (void)c; if ((f = which()) != NULL) doc_save_as(f); }
void doc_menu_close(FORM *f, CONTROL *c) { (void)c; if ((f = which()) != NULL) _doc_event(DOC_CLOSE, f, NULL); }

/* ---- events, from form.c ---- */
static void bar(FORM *f) { GRECT r; int i; for (i = 0; i < f->n && !f->ctl[i].layout; i++) ; if (i == f->n) return; wind_rect(f->win, WF_WORKXYWH, &r); r.h = f->tree->ob_height; _form_paint(f, &r); }          /* the objects at the top may have moved */
static int message(FORM *f, short *m) {
    struct DOC *d = f->doc; GRECT r, v; view(f, &v); r.x = m[4]; r.y = m[5]; r.w = m[6]; r.h = m[7];
    switch (m[0]) {
    case WM_FULLED: d->fulled = !d->fulled; wind_rect(f->win, d->fulled ? WF_FULLXYWH : WF_PREVXYWH, &r); _form_snap(f, &r); wind_set(f->win, WF_CURRXYWH, r.x, r.y, r.w, r.h); fit(f); bar(f); return 1;
    case WM_SIZED: if (r.w < 16 * app_cw) r.w = 16 * app_cw; if (r.h < f->tree->ob_height + 6 * app_ch) r.h = f->tree->ob_height + 6 * app_ch; d->fulled = 0; _form_snap(f, &r); wind_set(f->win, WF_CURRXYWH, r.x, r.y, r.w, r.h); fit(f); bar(f); return 1;
    case WM_VSLID: { long a = most(d->h, v.h), t = a / 1000 * m[4] + a % 1000 * m[4] / 1000; if (m[4] < 1000 && !doc_fine) t -= t % d->sy; scroll(f, d->left, t); return 1; }
    case WM_HSLID: { long a = most(d->w, v.w), t = a / 1000 * m[4] + a % 1000 * m[4] / 1000; if (m[4] < 1000 && !doc_fine) t -= t % d->sx; scroll(f, t, d->top); return 1; }
    case WM_ARROWED: {
        int pw = v.w - v.w % d->sx - d->sx, ph = v.h - v.h % d->sy - d->sy; if (pw < d->sx) pw = d->sx; if (ph < d->sy) ph = d->sy;
        switch (m[4]) { case WA_UPPAGE: scroll(f, d->left, d->top - ph); break; case WA_DNPAGE: scroll(f, d->left, d->top + ph); break; case WA_UPLINE: scroll(f, d->left, d->top - d->sy); break; case WA_DNLINE: scroll(f, d->left, d->top + d->sy); break; case WA_LFPAGE: scroll(f, d->left - pw, d->top); break; case WA_RTPAGE: scroll(f, d->left + pw, d->top); break; case WA_LFLINE: scroll(f, d->left - d->sx, d->top); break; case WA_RTLINE: scroll(f, d->left + d->sx, d->top); break; } return 1; }
    }
    return 0;
}
int _doc_event(int what, FORM *f, void *p) {
    struct DOC *d = f ? f->doc : NULL; GRECT r, *q; short m[8];
    switch (what) {
    case DOC_NEW: if (!begun) { begun = 1; if (given(f)) return 1; } return doc_new(f) != NULL;
    case DOC_OPENED: { long l = d->left, t = d->top; d->left = d->top = 0; fit(f); scroll(f, l, t); return 1; }
    case DOC_DRAW: view(f, &r); q = p; { GRECT c; c = r; if (!rc_intersect(q, &c)) return 1; _draw_begin(r.x, r.y, &c); draw_color(f->glass == GLASS_YES && glass_hook && glass_hook(GL_ON, NULL) ? 245 : WHITE); draw_box(0, 0, r.w, r.h); if (f->draw) { _draw_begin(r.x - d->left, r.y - d->top, &c); f->draw(f, NULL); } _draw_end(); } return 1;
    case DOC_WHERE: {                           /* the mouse is dragged: 1 if the document scrolled because it is outside */
        int dx, dy, moved = 0; view(f, &r); dx = f->x < r.x ? -d->sx : f->x >= r.x + r.w ? d->sx : 0; dy = f->y < r.y ? -d->sy : f->y >= r.y + r.h ? d->sy : 0; if (dx || dy) moved = scroll(f, d->left + dx, d->top + dy);
        f->x += d->left - r.x; f->y += d->top - r.y; return moved; }
    case DOC_CLICK: view(f, &r); f->x += d->left - r.x; f->y += d->top - r.y; if (f->click) f->click(f, NULL); return 1;
    case DOC_KEY: {
        int k = f->keycode >> 8 & 255, a = f->keycode & 255, s = *(int *)p & 3; m[0] = WM_ARROWED;
        if (k == 0x48) m[4] = s || a == '8' ? WA_UPPAGE : WA_UPLINE; else if (k == 0x50) m[4] = s || a == '2' ? WA_DNPAGE : WA_DNLINE; else if (k == 0x4b) m[4] = s ? WA_LFPAGE : WA_LFLINE; else if (k == 0x4d) m[4] = s ? WA_RTPAGE : WA_RTLINE; else if (k == 0x47) { scroll(f, 0, s || a ? d->h : 0); return 1; } else return 0; message(f, m); return 1; }
    case DOC_MESSAGE: { int r_ = message(f, p); short k = *(short *)p; if (k == WM_TOPPED || k == WM_ONTOP || k == WM_NEWTOP) menus(); return r_; }
    case DOC_CLOSE: if (!doc_close(f)) return 0; if (!app_multidoc) app_quit(); return 1;
    case DOC_QUIT: for (f = doc_next(NULL); f; f = doc_next(f)) if (!settle(f)) return 0; while ((f = doc_next(NULL)) != NULL) kill_(f); return 1;
    }
    return 0;
}
