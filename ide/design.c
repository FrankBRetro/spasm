/* The form designer: a toolbox at the left, the form at the right. Sizes are kept for 8 x 16 characters on a grid of 8. */
#include "ide.h"
#include <image.h>
#define TOOLW 10                                /* width of the toolbox in characters */
static const char *const tools[] = { "Select", "Button", "Check", "Radio", "Label", "Edit", "Box", "List", "Canvas", "Combo", "Spin box", "Slider", "Progress", "Tabs", "Image" };
#define NTOOL 15
static const short defw[] = { 80, 120, 120, 80, 160, 120, 120, 120, 120, 80, 120, 120, 200, 64 }, defh[] = { 16, 16, 16, 16, 16, 64, 64, 64, 16, 16, 16, 16, 120, 64 };
static Ctl board; static int have_board;        /* the designer's own clipboard: one object */

static int px(int v) { return v * app_cw / 8; }
static int py(int v) { return v * app_ch / 16; }
static int ux(int v) { return v * 8 / app_cw; }
static int uy(int v) { return v * 16 / app_ch; }
static int snap(int v) { return (v + 4) & ~7; }
/* one column of tools, two if the window is too low for that */
static int tcols(const Win *w) { return w->work.h + 4 >= NTOOL * app_ch ? 1 : 2; }
static int toolw(const Win *w) { return TOOLW * tcols(w); }
static void origin(Win *w, int *x, int *y) { *x = w->work.x + (toolw(w) + 1 - w->left) * app_cw; *y = w->work.y + app_ch / 2 - w->top * app_ch; }
static void place(Win *w, int i, GRECT *r) { Design *d = w->d; int x, y; origin(w, &x, &y); if (i < 0) { r->x = x; r->y = y; r->w = px(d->f.w); r->h = py(d->f.h); } else { Ctl *c = &d->f.c[i]; r->x = x + px(c->x); r->y = y + py(c->y); r->w = px(c->w); r->h = py(c->h); } }
static void fill(const GRECT *r, int color, int inside, int style) { vsf_color(app_vdi, color); vsf_interior(app_vdi, inside); vsf_style(app_vdi, style); vr_recfl(app_vdi, r); }
static void frame(const GRECT *r) { short p[10]; p[0] = p[6] = p[8] = r->x; p[1] = p[3] = p[9] = r->y; p[2] = p[4] = r->x + r->w - 1; p[5] = p[7] = r->y + r->h - 1; vsl_color(app_vdi, 1); v_pline(app_vdi, 5, p); }
static void text(int x, int y, const char *s, int max) { app_text(x, y, s, max * app_cw); }
static void handle(const GRECT *r) { GRECT h; h.x = r->x + r->w - 6; h.y = r->y + r->h - 6; h.w = h.h = 6; fill(&h, 1, 1, 0); }

static int page;                                /* of the tabs, from 0: what is shown and where new objects go */
static int other_page(const Form *f, const Ctl *c) { int i; if (!c->page) return 0; for (i = 0; i < f->n; i++) if (f->c[i].type == P_TABS) return c->page != page + 1; return 0; }
static int back(const Ctl *c) { return c->type == P_BOX || c->type == P_TABS; }      /* others lie on it */
/* the pictures that are shown: unpacked once */
#define NPIC 8
static struct { char path[130]; IMAGE *im; } pics[NPIC]; static int npic;
static IMAGE *picture(const char *file) {
    char p[210], n[80]; int i; strcpy(n, file); n[strcspn(n, "\n")] = 0; if (!*n) return NULL; path_of(p, n); if (strlen(p) > 128) return NULL; for (i = 0; i < NPIC; i++) if (!stricmp(pics[i].path, p)) return pics[i].im;
    i = npic++ % NPIC; image_free(pics[i].im); strcpy(pics[i].path, p); graf_mouse(BUSYBEE, NULL); pics[i].im = image_load(p); graf_mouse(ARROW, NULL); return pics[i].im;
}
static void forget(void) { int i; for (i = 0; i < NPIC; i++) { image_free(pics[i].im); pics[i].im = NULL; pics[i].path[0] = 0; } }           /* the file may have changed */
static const GRECT *area;                       /* what is being drawn */
static void ctl_draw(const Ctl *c, GRECT r) {
    GRECT q; int cols = r.w / app_cw, n; const char *s = c->text; int ty = r.y + (r.h - app_ch) / 2;
    switch (c->type) {
    case P_BUTTON: q = r; n = c->flags & P_DEFAULT ? 3 : 2; while (n--) { q.x--; q.y--; q.w += 2; q.h += 2; frame(&q); } n = app_text_width(s, -1); if (n > r.w) n = r.w; text(r.x + (r.w - n) / 2, ty, s, cols); break;
    case P_CHECK: case P_RADIO: q = r; q.w = 2 * app_cw; q.h = app_ch; q.y = ty; if (c->flags & P_CHECKED) { if (c->type == P_RADIO) fill(&q, 1, 1, 0); else { short p[4]; p[0] = q.x; p[1] = q.y; p[2] = q.x + q.w - 1; p[3] = q.y + q.h - 1; v_pline(app_vdi, 2, p); p[1] = p[3]; p[3] = q.y; v_pline(app_vdi, 2, p); } } frame(&q); text(r.x + 3 * app_cw, ty, s, cols - 3); break;
    case P_LABEL: text(r.x, ty, s, cols); break;
    case P_EDIT: frame(&r); text(r.x, ty, *s ? s : "________________________________________________________________________________", cols); break;
    case P_BOX: frame(&r); if (*s) { q = r; q.x += app_cw; q.y -= app_ch / 2; q.w = app_text_width(s, -1); q.h = app_ch; fill(&q, 0, 1, 0); text(q.x, q.y, s, cols - 1); } break;
    case P_LIST: frame(&r); for (n = 0; s && *s && n < r.h / app_ch; n++) { text(r.x + app_cw / 2, r.y + 1 + n * app_ch, s, cols - 3); s = strchr(s, '\n'); if (s) s++; } q = r; q.x = r.x + r.w - 2 * app_cw; q.w = 2 * app_cw; frame(&q); break;
    case P_COMBO: frame(&r); text(r.x + app_cw / 2, ty, s, cols - 3); q = r; q.x = r.x + r.w - 2 * app_cw; q.w = 2 * app_cw; frame(&q); text(q.x + app_cw / 2, ty, "v", 1); break;
    case P_SPIN: frame(&r); text(r.x + app_cw / 2, ty, s, cols - 5); q = r; q.w = 2 * app_cw; q.x = r.x + r.w - 2 * q.w; frame(&q); text(q.x + app_cw / 2, ty, "-", 1); q.x += q.w; frame(&q); text(q.x + app_cw / 2, ty, "+", 1); break;
    case P_SLIDER: q = r; if (r.w >= r.h) { q.y += r.h / 2 - 2; q.h = 4; frame(&q); q = r; q.w = 2 * app_cw; } else { q.x += r.w / 2 - 2; q.w = 4; frame(&q); q = r; q.y += r.h - app_ch; q.h = app_ch; } fill(&q, 0, 1, 0); frame(&q); break;
    case P_PROGRESS: frame(&r); q = r; q.x++; q.y++; q.h -= 2; q.w = r.w / 3; fill(&q, 1, 2, 4); break;
    case P_TABS: { int x = r.x + 2, h = app_ch + app_ch / 4, i; q = r; q.y += h; q.h -= h; frame(&q); for (i = 0; s && *s; i++) { char b[80]; int k = strcspn(s, "\n"); memcpy(b, s, k); b[k] = 0; q.x = x; q.y = r.y; q.h = h + 1; q.w = app_text_width(b, -1) + 2 * app_cw; if (i == page) { fill(&q, 1, 2, 1); } frame(&q); text(x + app_cw, r.y + h / 8, b, 40); x += q.w + 2; s = strchr(s, '\n'); if (s) s++; } break; }
    case P_CANVAS: frame(&r); text(r.x + 4, r.y + 2, c->name, cols - 1); break;
    case P_IMAGE: { IMAGE *im = picture(s); if (!im) { frame(&r); text(r.x + 4, r.y + 2, *s ? s : c->name, cols - 1); break; } q = r; if (!rc_intersect(area, &q)) break; vs_clip(app_vdi, 1, &q); _image_put(im, r.x + (r.w - im->w) / 2, r.y + (r.h - im->h) / 2); vs_clip(app_vdi, 1, area); vswr_mode(app_vdi, 2); break; }
    }
}
void design_draw(Win *w, const GRECT *clip) {
    Design *d = w->d; GRECT r, q; int i, n; area = clip;
    fill(&w->work, 1, 2, 2); vswr_mode(app_vdi, 2); vst_color(app_vdi, 1); vst_effects(app_vdi, 0);
    place(w, -1, &r); fill(&r, 0, 1, 0); frame(&r);
    if (d->f.kind == FM_DOCUMENT) {             /* the objects are a bar at the top, the rest scrolls */
        int b = 0; for (i = 0; i < d->f.n; i++) if (d->f.c[i].y + d->f.c[i].h + 8 > b) b = d->f.c[i].y + d->f.c[i].h + 8;
        q = r; q.y += py(b); q.h -= py(b); if (q.h > app_ch) { frame(&q); q.x += q.w - 2 * app_cw; q.w = 2 * app_cw; frame(&q); text(r.x + app_cw, q.y + app_ch / 2, "The document: drawn by the program", px(d->f.w) / app_cw - 4); }
    }
    for (i = 0; i < d->f.n; i++) if (back(&d->f.c[i]) && !other_page(&d->f, &d->f.c[i])) { place(w, i, &q); ctl_draw(&d->f.c[i], q); }
    for (i = 0; i < d->f.n; i++) if (!back(&d->f.c[i]) && !other_page(&d->f, &d->f.c[i])) { place(w, i, &q); ctl_draw(&d->f.c[i], q); }
    place(w, d->sel, &q); vsl_type(app_vdi, 3); if (d->sel >= 0) { r = q; r.x -= 4; r.y -= 4; r.w += 8; r.h += 8; frame(&r); } vsl_type(app_vdi, 1); handle(&q);
    r = w->work; r.w = toolw(w) * app_cw; fill(&r, 0, 1, 0); frame(&r);
    n = (NTOOL + tcols(w) - 1) / tcols(w);
    for (i = 0; i < NTOOL; i++) { int row = i % n, col = i / n * TOOLW * app_cw; text(w->work.x + app_cw + col, w->work.y + 2 + row * app_ch, tools[i], TOOLW - 1); if (i == d->tool) { q = r; q.x += col; q.w = TOOLW * app_cw; q.y += 2 + row * app_ch; q.h = app_ch; vswr_mode(app_vdi, 3); fill(&q, 1, 1, 0); vswr_mode(app_vdi, 2); } }
    vswr_mode(app_vdi, 1);
}
void design_size(Win *w) { Design *d = w->d; int c = toolw(w) + 3 + px(d->f.w) / app_cw - w->work.w / app_cw, r = 2 + py(d->f.h) / app_ch - w->work.h / app_ch; if (c < 0) c = 0; if (r < 0) r = 0; if (w->left > c) w->left = c; if (w->top > r) w->top = r; }
static void before(Win *w) { Design *d = w->d; if (!d->undo) d->undo = malloc(sizeof(Form)); if (d->undo) *d->undo = d->f; if (!d->dirty) { d->dirty = 1; win_title(w); } menus(); }
void design_undo(Win *w) { Design *d = w->d; Form *t; if (!d->undo || (t = malloc(sizeof(Form))) == NULL) return; *t = d->f; d->f = *d->undo; free(d->undo); d->undo = t; if (d->sel >= d->f.n) d->sel = -1; d->dirty = 1; win_title(w); win_redraw(w); }
static int named(const Form *f, const char *n, int but) { int i; for (i = 0; i < f->n; i++) if (i != but && !strcmp(f->c[i].name, n)) return 1; return 0; }
static void new_name(const Form *f, const char *stem, char *b) { int k = 1; do sprintf(b, "%.20s%d", stem, k++); while (named(f, b, -1)); }
static int add_ctl(Win *w, const Ctl *c) { Design *d = w->d; if (d->f.n == MAXCTL) { cannot("the object cannot be added", "A form has room for 60 objects."); return 0; } before(w); d->f.c[d->f.n] = *c; d->sel = d->f.n++; win_redraw(w); menus(); return 1; }
static void inside(const Form *f, Ctl *c) { if (c->w > f->w) c->w = f->w; if (c->h > f->h) c->h = f->h; if (c->x + c->w > f->w) c->x = f->w - c->w; if (c->y + c->h > f->h) c->y = f->h - c->h; if (c->x < 0) c->x = 0; if (c->y < 0) c->y = 0; }
static int within(const GRECT *r, int x, int y) { return x >= r->x - 3 && y >= r->y - 3 && x < r->x + r->w + 3 && y < r->y + r->h + 3; }
static int hit(Win *w, int x, int y) { Design *d = w->d; GRECT r; int i, pass; for (pass = 0; pass < 2; pass++) for (i = d->f.n - 1; i >= 0; i--) if (back(&d->f.c[i]) == pass && !other_page(&d->f, &d->f.c[i])) { place(w, i, &r); if (within(&r, x, y)) return i; } return -1; }

void design_click(Win *w, int x, int y, int clicks, int ks) {
    Design *d = w->d; GRECT r, b; short a, c, mx, my, mb, k; int i, n; (void)ks;
    if (x < w->work.x + toolw(w) * app_cw) { n = (NTOOL + tcols(w) - 1) / tcols(w); i = (y - w->work.y - 2) / app_ch; if (y < w->work.y + 2 || i >= n) return; i += (x - w->work.x) / (TOOLW * app_cw) * n; if (i >= 0 && i < NTOOL && i != d->tool) { d->tool = i; b = w->work; b.w = toolw(w) * app_cw; win_area(w, &b); } return; }
    place(w, -1, &b);
    if (d->tool) {
        Ctl n; int ty = d->tool - 1; if (!within(&b, x, y)) return; memset(&n, 0, sizeof n); n.type = ty; n.x = ux(x - b.x) & ~7; n.y = uy(y - b.y) & ~7; n.w = defw[ty]; n.h = defh[ty];
        graf_mkstate(&mx, &my, &mb, &k); if (mb & 1) { graf_rubberbox(x, y, 8, 8, &a, &c); if (a > 12 || c > 12) { n.w = snap(ux(a)); n.h = snap(uy(c)); } }
        if (n.w < 16) n.w = 16; if (n.h < 16) n.h = 16; if (ty != P_BOX && ty != P_LIST && ty != P_CANVAS && ty != P_BUTTON && ty != P_TABS && ty != P_SLIDER && ty != P_IMAGE) n.h = 16;
        inside(&d->f, &n); new_name(&d->f, ct_name[ty], n.name); for (i = 0; i < d->f.n && ty != P_TABS; i++) if (d->f.c[i].type == P_TABS) { Ctl *q = &d->f.c[i]; if (n.x >= q->x && n.y >= q->y && n.x < q->x + q->w && n.y < q->y + q->h) n.page = page + 1; }
        if (ty == P_COMBO || ty == P_TABS) strcpy(n.text, "One\nTwo"); else if (ty == P_IMAGE) { d->tool = 0; if (pick_image(n.text)) { IMAGE *im; forget(); im = picture(n.text); if (im) { n.w = (ux(im->w) + 7) & ~7; n.h = (uy(im->h) + 7) & ~7; inside(&d->f, &n); } else if (cannot(leaf(n.text), "It is not a picture that can be read.")) n.text[0] = 0; } } else if (ty >= P_SPIN) strcpy(n.text, "0 100"); else if (ty != P_EDIT && ty != P_CANVAS && ty != P_LIST) { strcpy(n.text, n.name); n.text[0] = toupper(n.text[0]); }
        d->tool = 0; add_ctl(w, &n); return;
    }
    place(w, d->sel, &r); graf_mkstate(&mx, &my, &mb, &k);
    if (x >= r.x + r.w - 8 && x < r.x + r.w + 4 && y >= r.y + r.h - 8 && y < r.y + r.h + 4 && clicks < 2) {     /* the corner: size */
        if (!(mb & 1)) return; graf_rubberbox(r.x, r.y, 8, 8, &a, &c); a = snap(ux(a)); c = snap(uy(c)); before(w);
        if (d->sel < 0) { int mw = 48, mh = 32; for (i = 0; i < d->f.n; i++) { Ctl *q = &d->f.c[i]; if (q->x + q->w > mw) mw = q->x + q->w; if (q->y + q->h > mh) mh = q->y + q->h; } d->f.w = a < mw ? mw : a; d->f.h = c < mh ? mh : c; }
        else { Ctl *q = &d->f.c[d->sel]; q->w = a < 16 ? 16 : a; q->h = c < 16 ? 16 : c; if (q->x + q->w > d->f.w) q->w = d->f.w - q->x; if (q->y + q->h > d->f.h) q->h = d->f.h - q->y; }
        win_sliders(w); win_redraw(w); return;
    }
    i = hit(w, x, y);
    if (i >= 0 && d->f.c[i].type == P_TABS && clicks < 2) {          /* a click on a tab shows its page */
        const char *s = d->f.c[i].text; int tx, k = 0; place(w, i, &r); if (y < r.y + app_ch + app_ch / 4) for (tx = r.x + 2; s && *s; k++) { int l = app_text_width(s, strcspn(s, "\n")) + 2 * app_cw + 2; if (x >= tx && x < tx + l) { if (k != page) { page = k; d->sel = i; win_redraw(w); menus(); return; } break; } tx += l; s = strchr(s, '\n'); if (s) s++; }
    }
    if (i != d->sel) { d->sel = i; win_redraw(w); menus(); }
    if (clicks > 1) { design_code(w); return; }
    if (i >= 0 && mb & 1) { place(w, i, &r); graf_dragbox(r.w, r.h, r.x, r.y, &b, &a, &c); if (abs(a - r.x) > 3 || abs(c - r.y) > 3) { Ctl *q = &d->f.c[i]; before(w); q->x = snap(ux(a - b.x)); q->y = snap(uy(c - b.y)); inside(&d->f, q); win_redraw(w); } }
}
/* arrows and Tab choose, with Control they move the object */
void design_key(Win *w, int key, int ks) {
    Design *d = w->d; int a = key & 255, k = key >> 8 & 255, dx = 0, dy = 0, step = 0;
    if (a == 13) { design_props(w); return; } if (a == 27) { d->tool = 0; d->sel = -1; win_redraw(w); menus(); return; }
    if (a == 8 || a == 127) { design_delete(w); return; }
    if (k == 0x48) { dy = -8; step = -1; } if (k == 0x50) { dy = 8; step = 1; } if (k == 0x4b || k == 0x73) { dx = -8; step = -1; } if (k == 0x4d || k == 0x74) { dx = 8; step = 1; } if (a == 9) step = ks & 3 ? -1 : 1; if (!step || !d->f.n) return;
    if (ks & K_CTRL && a != 9) { if (d->sel < 0) return; before(w); d->f.c[d->sel].x += dx; d->f.c[d->sel].y += dy; inside(&d->f, &d->f.c[d->sel]); } else { d->sel += step; if (d->sel < 0) d->sel = d->f.n - 1; if (d->sel >= d->f.n) d->sel = 0; menus(); }
    win_redraw(w);
}
void design_delete(Win *w) { Design *d = w->d; int i; if (d->sel < 0) return; before(w); for (i = d->sel; i < d->f.n - 1; i++) d->f.c[i] = d->f.c[i+1]; d->f.n--; d->sel = -1; win_redraw(w); menus(); }
void design_copy(Win *w, int cut) { Design *d = w->d; if (d->sel < 0) return; board = d->f.c[d->sel]; have_board = 1; if (cut) design_delete(w); }
void design_paste(Win *w) { Design *d = w->d; Ctl c; char stem[NAMELEN]; int n; if (!have_board) return; c = board; if (named(&d->f, c.name, -1)) { strcpy(stem, c.name); for (n = strlen(stem); n > 1 && isdigit(stem[n-1]); n--) ; stem[n] = 0; new_name(&d->f, stem, c.name); c.x += 16; c.y += 16; } inside(&d->f, &c); add_ctl(w, &c); }

/* ---- properties ---- */
static void put(CONTROL *c, int v) { char b[12]; sprintf(b, "%d", v); ctl_set_text(c, b); }
static int num(CONTROL *c, int least) { int v = atoi(ctl_text(c)); return v < least ? least : v > 2000 ? 2000 : v; }
static void bars(char *s, int from, int to) { for (; *s; s++) if (*s == from) *s = to; }
static int bad_name(CONTROL *c, int need) { const char *s = ctl_text(c); if (!*s && !need) return 0; if (is_name(s)) return 0; app_alert(1, "[1][A name is made of letters,|digits and _ and starts with|a letter.][OK]"); ctl_focus(c); return 1; }
static int ok_props(FORM *f) { return form_modal(f); }
static void form_props(Win *w) {
    Design *d = w->d; Form *f = &d->f; int i, doc, r; CONTROL *k[8]; char *n[8];
    k[0] = &fprop_open; k[1] = &fprop_close; k[2] = &fprop_key; k[3] = &fprop_done; k[4] = &fprop_draw; k[5] = &fprop_click; k[6] = &fprop_load; k[7] = &fprop_save; n[0] = f->open; n[1] = f->close; n[2] = f->key; n[3] = f->done; n[4] = f->draw; n[5] = f->click; n[6] = f->load; n[7] = f->save;
    ctl_set_text(&fprop_name, f->name); ctl_set_text(&fprop_title, f->title); put(&fprop_w, f->w); put(&fprop_h, f->h); ctl_set_text(&fprop_files, f->files); ctl_set(f->kind == FM_DOCUMENT ? &fprop_document : f->kind ? &fprop_dialog : &fprop_window, 1); for (i = 0; i < 8; i++) ctl_set_text(k[i], n[i]); ctl_set(&fprop_block, f->block); ctl_set(&fprop_sizable, f->sizable); ctl_set(&fprop_remember, f->remember & 1); ctl_set(&fprop_contents, f->remember >> 1);
    for (;;) { r = ok_props(&frm_fprop); if (!r) return; if (bad_name(&fprop_name, 1)) continue; for (i = 0; i < 8 && !bad_name(k[i], 0); i++) ; if (i == 8) break; }
    before(w); strcpy(f->name, ctl_text(&fprop_name)); strcpy(f->title, ctl_text(&fprop_title)); f->w = snap(num(&fprop_w, 48)); f->h = snap(num(&fprop_h, 32)); strcpy(f->files, ctl_text(&fprop_files)); f->files[strcspn(f->files, " ")] = 0; f->kind = ctl_value(&fprop_document) ? FM_DOCUMENT : ctl_value(&fprop_dialog) ? FM_DIALOG : FM_WINDOW; doc = f->kind == FM_DOCUMENT; for (i = 0; i < 8; i++) strcpy(n[i], ctl_text(k[i])); f->block = ctl_value(&fprop_block) && !doc; f->sizable = ctl_value(&fprop_sizable) && !doc; f->remember = ctl_value(&fprop_remember) | ctl_value(&fprop_contents) << 1;
    for (i = 0; i < f->n; i++) inside(f, &f->c[i]); win_title(w); win_sliders(w); win_redraw(w); if (r == &fprop_events - frm_fprop.ctl + 1) design_events(w);
}
void design_props(Win *w) {
    Design *d = w->d; Ctl *c, n; char t[80]; int ty, r;
    if (d->sel < 0) { form_props(w); return; } c = &d->f.c[d->sel]; ty = c->type;
    strcpy(t, c->text); bars(t, '\n', '|'); ctl_set_text(&prop_name, c->name); ctl_set_text(&prop_text, t); put(&prop_x, c->x); put(&prop_y, c->y); put(&prop_w, c->w); put(&prop_h, c->h); put(&prop_max, c->max); put(&prop_page, c->page); { char b[14]; sprintf(b, "%ld", c->tag); ctl_set_text(&prop_tag, b); } ctl_set(&prop_across, c->layout & 3); ctl_set(&prop_down, c->layout >> 2); ctl_set_text(&prop_l2, ty == P_IMAGE ? "Files:" : "Text:");
    ctl_set_text(&prop_click, c->click); ctl_set_text(&prop_change, c->change); ctl_set_text(&prop_draw, c->draw);
    ctl_set(&prop_def, (c->flags & P_DEFAULT) != 0); ctl_set(&prop_can, (c->flags & P_CANCEL) != 0); ctl_set(&prop_clo, (c->flags & P_CLOSE) != 0); ctl_set(&prop_dis, (c->flags & P_DISABLED) != 0); ctl_set(&prop_hid, (c->flags & P_HIDDEN) != 0); ctl_set(&prop_chk, (c->flags & P_CHECKED) != 0);
    ctl_enable(&prop_def, ty == P_BUTTON); ctl_enable(&prop_can, ty == P_BUTTON); ctl_enable(&prop_clo, ty == P_BUTTON); ctl_enable(&prop_chk, ty == P_CHECK || ty == P_RADIO); ctl_enable(&prop_max, ty == P_EDIT || ty == P_COMBO); ctl_enable(&prop_change, ty == P_EDIT || ty == P_LIST || (ty >= P_COMBO && ty != P_PROGRESS && ty != P_IMAGE)); ctl_enable(&prop_draw, ty == P_CANVAS); ctl_enable(&prop_click, ty == P_IMAGE || (ty != P_BOX && ty != P_EDIT && ty < P_COMBO));
    sprintf(t, "%s properties", tools[ty+1]); form_title(&frm_prop, t);
    for (;;) { r = ok_props(&frm_prop); if (!r) return; if (bad_name(&prop_name, 1) || bad_name(&prop_click, 0) || bad_name(&prop_change, 0) || bad_name(&prop_draw, 0)) continue; if (named(&d->f, ctl_text(&prop_name), d->sel)) { app_alert(1, "[1][Another object of this form|has that name.][OK]"); continue; } break; }
    n = *c; strcpy(n.name, ctl_text(&prop_name)); strcpy(n.text, ctl_text(&prop_text)); if (ty == P_LIST || ty == P_COMBO || ty == P_TABS || ty == P_IMAGE) bars(n.text, '|', '\n'); n.x = num(&prop_x, 0); n.y = num(&prop_y, 0); n.w = num(&prop_w, 8); n.h = num(&prop_h, 8); n.max = num(&prop_max, 0); n.page = num(&prop_page, 0); n.tag = atol(ctl_text(&prop_tag)); n.layout = ctl_value(&prop_across) | ctl_value(&prop_down) << 2; if (ty == P_IMAGE) forget(); strcpy(n.click, ctl_text(&prop_click)); strcpy(n.change, ctl_text(&prop_change)); strcpy(n.draw, ctl_text(&prop_draw));
    n.flags = (ctl_value(&prop_def) ? P_DEFAULT : 0) | (ctl_value(&prop_can) ? P_CANCEL : 0) | (ctl_value(&prop_clo) ? P_CLOSE : 0) | (ctl_value(&prop_dis) ? P_DISABLED : 0) | (ctl_value(&prop_hid) ? P_HIDDEN : 0) | (ctl_value(&prop_chk) ? P_CHECKED : 0);
    inside(&d->f, &n); before(w); if (n.flags & P_DEFAULT) for (ty = 0; ty < d->f.n; ty++) d->f.c[ty].flags &= ~P_DEFAULT; *c = n; win_redraw(w); if (r == &prop_events - frm_prop.ctl + 1) design_events(w);
}
/* ---- events ---- */
enum { ON_FORM = 1 << 16, ON_DOC = 1 << 17 };
#define B(t) (1 << P_ ## t)
static const struct { long on; short slot; const char *name, *when, *c, *basic; } ev[] = {       /* c, basic: what the routine finds there */
    { B(BUTTON), 0, "Click", "it is pressed", "", "" }, { B(CHECK), 0, "Click", "it is ticked or cleared", "ctl_value(c) is 1 if it is ticked", "ME.value% is 1 if it is ticked" }, { B(RADIO), 0, "Click", "it is chosen", "", "" }, { B(LABEL), 0, "Click", "it is clicked", "", "" }, { B(IMAGE), 0, "Click", "it is clicked", "f->x, f->y are the place in it", "MOUSEX, MOUSEY are the place in it" },
    { B(LIST), 0, "Click", "a line is double-clicked", "ctl_value(c) is the line, from 0", "ME.value% is the line, from 0" }, { B(CANVAS), 0, "Click", "the mouse button goes down", "f->x, f->y are the place in it; f->clicks is 2 for a double click", "MOUSEX, MOUSEY are the place in it; CLICKS is 2 for a double click" },
    { B(EDIT), 1, "Change", "something is typed", "ctl_text(c) is the text", "ME.text$ is the text" }, { B(LIST) | B(COMBO), 1, "Change", "a line is chosen", "ctl_value(c) is the line, from 0", "ME.value% is the line, from 0" }, { B(SPIN) | B(SLIDER), 1, "Change", "the number changes", "ctl_value(c) is the number", "ME.value% is the number" }, { B(TABS), 1, "Change", "another page is shown", "ctl_value(c) is the page, from 0", "ME.value% is the page, from 0" },
    { B(CANVAS), 2, "Draw", "it has to be drawn", "draw with the draw_ routines; 0, 0 is its top left corner", "draw with LINE, BOX, TEXT...; 0,0 is its top left corner" },
    { ON_FORM, 0, "Open", "it has been opened", "", "" }, { ON_DOC, 0, "Open", "a document is made", "set up f->data, your own data, here", "DIM the document's arrays here" },
    { ON_FORM, 1, "Close", "its close box is clicked", "f->tag = -1 keeps it open", "" }, { ON_DOC, 1, "Close", "a document goes", "free f->data here", "" },
    { ON_FORM | ON_DOC, 2, "Key", "a key is pressed", "f->keycode is the key; set it to 0 if you have used it", "KEY$ and KEYCODE are the key; KEYUSED says that it was yours" },
    { ON_FORM, 3, "Done", "it has been closed", "f->result is the number of the button, 0 for Cancel", "" },
    { ON_DOC, 4, "Draw", "it has to be drawn", "draw with the draw_ routines; 0, 0 is the document's top left corner", "draw with LINE, BOX, TEXT...; 0,0 is the document's top left corner" },
    { ON_DOC, 5, "Click", "the mouse button goes down", "f->x, f->y are the place in the document; f->clicks is 2 for a double click", "MOUSEX, MOUSEY are the place in the document; CLICKS is 2 for a double click" },
    { ON_DOC, 6, "Load", "a file is to be read", "doc_path(f) is the file; doc_error(f, \"why\") if it fails", "DOCPATH$ is the file; DOCERROR \"why\" if it fails" }, { ON_DOC, 7, "Save", "a file is to be written", "doc_path(f) is the file; doc_error(f, \"why\") if it fails", "DOCPATH$ is the file; DOCERROR \"why\" if it fails" } };
#define NEV (sizeof ev / sizeof *ev)
static long kind_of(const Form *f, const Ctl *c) { return c ? 1L << c->type : f->kind == FM_DOCUMENT ? ON_DOC : ON_FORM; }
static char *slot(Form *f, Ctl *c, int i) { if (c) return i == 0 ? c->click : i == 1 ? c->change : c->draw; switch (i) { case 0: return f->open; case 1: return f->close; case 2: return f->key; case 3: return f->done; case 4: return f->draw; case 5: return f->click; case 6: return f->load; } return f->save; }
static const Form *about_f; static const Ctl *about_c; static const Menu *about_m; static int about_ev;
void event_of_menu(const Menu *m) { about_m = m; about_f = NULL; }
/* the comment above a new routine: lines with \n between them */
const char *event_text(int lang) {
    static char b[600]; char *o = b, t[42]; const char *x; if (!describe || (!about_f && !about_m)) return NULL;
    if (about_m) {
        strcpy(t, about_m->text); t[strcspn(t, "\t")] = 0; o += sprintf(o, "Menu entry \"%s\": when it is chosen", t); if (*about_m->opens) o += sprintf(o, ", after it has opened the form %s", about_m->opens);
        if (lang == 1) sprintf(o, "\nf: %s\nc: the entry (a MENUITEM)", *about_m->opens ? "the form; f->result is the button that closed it, 0 for Cancel" : "NULL"); else if (!lang) sprintf(o, "\n4(sp) = f: %s, 8(sp) = c: the entry, a MENUITEM\nKeep d3-d7/a2-a6", *about_m->opens ? "the form" : "0"); return b;
    }
    x = lang == 2 ? ev[about_ev].basic : ev[about_ev].c;
    if (about_c) o += sprintf(o, "%s of %s_%s (%s): when %s", ev[about_ev].name, about_f->name, about_c->name, ct_name[about_c->type], ev[about_ev].when); else o += sprintf(o, "%s of the form %s: when %s", ev[about_ev].name, about_f->name, ev[about_ev].when);
    if (lang == 1) o += sprintf(o, about_c ? "\nf: the form it belongs to\nc: the %s, here &%s_%s" : about_f->kind == FM_DOCUMENT ? "\nf: the document\nc: NULL" : "\nf: the form\nc: NULL", about_c ? ct_name[about_c->type] : "", about_f->name, about_c ? about_c->name : "");
    else if (!lang) o += sprintf(o, "\n4(sp) = f: the form, 8(sp) = c: %s\nKeep d3-d7/a2-a6", about_c ? "the object" : "0"); if (*x) sprintf(o, "\n%s", x); return b;
}
static void go_event(Win *w, int i, int lang) {           /* to the event's routine; it gets a name if it has none */
    Design *d = w->d; Ctl *c = d->sel < 0 ? NULL : &d->f.c[d->sel]; char *e = slot(&d->f, c, ev[i].slot), b[80], n[8]; int k;
    if (!*e) { strcpy(n, ev[i].name); for (k = 0; n[k]; k++) n[k] = tolower(n[k]); if (ev[i].on == ON_FORM && !ev[i].slot) strcpy(n, "opened"); if (c) sprintf(b, "%s_%s", d->f.name, c->name); else strcpy(b, d->f.name); b[NAMELEN - 8] = 0; strcat(b, "_"); strcat(b, n); before(w); strcpy(e, b); }
    about_f = &d->f; about_c = c; about_ev = i; about_m = NULL; open_handler(e, lang); about_f = NULL;
}
static Win *ev_win; static int ev_at[12], ev_n, ev_go;

static void ev_show(void) {
    Design *d = ev_win->d; int k = ctl_value(&events_item), i; char *b = malloc(MAXMENU * 80), *o = b; static const char *h[MAXMENU]; static char in[MAXMENU], of[MAXMENU]; static const char *const ln[] = { "", "C", "Asm", "BASIC" }; int n = 0; Ctl *c = k > 0 && k <= d->f.n ? &d->f.c[k-1] : NULL; if (!b) return; *o = 0; ev_n = 0;
    if (k > d->f.n) { for (i = 0; i < prj.nmenu; i++) if (prj.menu[i].kind == P_ITEM) { of[n] = i; h[n++] = prj.menu[i].click; } routine_langs(h, n, in); for (k = 0; k < n; k++) { char t[42]; i = of[k]; strcpy(t, prj.menu[i].text); t[strcspn(t, "\t")] = 0; o += sprintf(o, "%s%-40s %-5s  %s", k ? "\n" : "", t, ln[in[k]], *prj.menu[i].click ? prj.menu[i].click : *prj.menu[i].opens ? "(only opens a form)" : "-"); } }
    else for (i = 0; i < NEV; i++) if (ev[i].on & kind_of(&d->f, c)) { h[ev_n] = slot(&d->f, c, ev[i].slot); ev_at[ev_n++] = i; }
    if (ev_n) { routine_langs(h, ev_n, in); for (i = 0; i < ev_n; i++) o += sprintf(o, "%s%-7s when %-27s %-5s  %s", i ? "\n" : "", ev[ev_at[i]].name, ev[ev_at[i]].when, ln[in[i]], *h[i] ? h[i] : "-"); }
    ctl_set_text(&events_list, *b ? b : "It has no events."); free(b);
}
void ev_item(FORM *f, CONTROL *c) { (void)f; (void)c; ev_show(); }
void ev_pick(FORM *f, CONTROL *c) { ev_go = ctl_value(&events_list); (void)c; form_close(f); }
void design_events(Win *w) {
    Design *d = w->d; char *b = malloc((MAXCTL + 2) * 50), *o = b; int i, k; if (!b) return; ev_win = w; o += sprintf(o, "The %s %s", d->f.kind == FM_DOCUMENT ? "document" : d->f.kind ? "dialog" : "window", d->f.name); for (i = 0; i < d->f.n; i++) o += sprintf(o, "\n%s (%s)", d->f.c[i].name, ct_name[d->f.c[i].type]); if (prj.nmenu) strcpy(o, "\nThe menu bar");
    ctl_set_text(&events_item, b); free(b); ctl_set(&events_item, d->sel + 1); ctl_set(&events_lang, 0); graf_mouse(BUSYBEE, NULL); ev_show(); graf_mouse(ARROW, NULL); ev_go = -1; form_modal(&frm_events); if (ev_go < 0) return; k = ctl_value(&events_item);
    if (k > d->f.n) { for (i = 0; i < prj.nmenu; i++) if (prj.menu[i].kind == P_ITEM && !ev_go--) { menu_code(i, ctl_value(&events_lang)); return; } return; } if (ev_go >= ev_n) return; if (d->sel != k - 1) { d->sel = k - 1; win_redraw(w); menus(); } go_event(w, ev_at[ev_go], ctl_value(&events_lang));
}
/* the routine for the object's main event: made if there is none yet */
void design_code(Win *w) {
    Design *d = w->d; Ctl *c = d->sel < 0 ? NULL : &d->f.c[d->sel]; int i, want = !c ? d->f.kind == FM_DOCUMENT ? 4 : 0 : c->type == P_CANVAS ? 2 : c->type == P_EDIT || c->type == P_LIST || (c->type >= P_COMBO && c->type != P_IMAGE);
    for (i = 0; i < NEV; i++) if (ev[i].on & kind_of(&d->f, c) && ev[i].slot == want) { go_event(w, i, 0); return; } design_props(w);
}
const char *design_save(Design *d) { const char *e = frm_save(&d->f, d->path); if (!e) d->dirty = 0; return e; }
