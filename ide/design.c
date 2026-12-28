/* The form designer: a toolbox at the left, the form at the right. Sizes are kept for 8 x 16 characters on a grid of 8. */
#include "ide.h"
#include <image.h>
#include <icon.h>
#define TOOLW 10                                /* width of the toolbox in characters */
static const char *const tools[] = { "Select", "Button", "Check", "Radio", "Label", "Edit", "Box", "List", "Canvas", "Combo", "Spin box", "Slider", "Progress", "Tabs", "Image", "Icon", "Table", "Files", "Toolbar", "Date", "Grid", "Pages" };
#define NTOOL 22
static const short defw[] = { 80, 120, 120, 80, 160, 120, 120, 120, 120, 80, 120, 120, 200, 64, 72, 240, 240, 320, 176, 320, 240 }, defh[] = { 16, 16, 16, 16, 16, 64, 64, 64, 16, 16, 16, 16, 120, 64, 48, 112, 112, 24, 152, 144, 144 };
static Ctl board; static int have_board;        /* the designer's own clipboard: one object */

static int px(int v) { return v * app_cw / 8; }
static int py(int v) { return v * app_ch / 16; }
static int ux(int v) { return v * 8 / app_cw; }
static int uy(int v) { return v * 16 / app_ch; }
static int snap(int v) { return (v + 4) & ~7; }
/* one column of tools, two if the window is too low for that */
static int tcols(const Win *w) { int r = (w->work.h + 4) / app_ch; if (r < 1) r = 1; r = (NTOOL + r - 1) / r; return r > 3 ? 3 : r; }
static int toolw(const Win *w) { return TOOLW * tcols(w); }
static void origin(Win *w, int *x, int *y) { *x = w->work.x + (toolw(w) + 1 - w->left) * app_cw; *y = w->work.y + app_ch / 2 - w->top * app_ch + (((Design *)w->d)->f.kind == FM_DESKTOP ? 0 : app_ch); }          /* the window's title has its place above */
static void place(Win *w, int i, GRECT *r) { Design *d = w->d; int x, y; origin(w, &x, &y); if (i < 0) { r->x = x; r->y = y; r->w = px(d->f.w); r->h = py(d->f.h); } else { Ctl *c = &d->f.c[i]; r->x = x + px(c->x); r->y = y + py(c->y); r->w = px(c->w); r->h = py(c->h); } }
static void grey(const GRECT *r);
static void fill(const GRECT *r, int color, int inside, int style) { vsf_color(app_vdi, color); vsf_interior(app_vdi, inside); vsf_style(app_vdi, style); vr_recfl(app_vdi, r); }
static void grey(const GRECT *r) { fill(r, app_colours >= 16 ? 8 : 0, 1, 0); }
static void frame(const GRECT *r) { short p[10]; p[0] = p[6] = p[8] = r->x; p[1] = p[3] = p[9] = r->y; p[2] = p[4] = r->x + r->w - 1; p[5] = p[7] = r->y + r->h - 1; vsl_color(app_vdi, 1); v_pline(app_vdi, 5, p); }
static void text(int x, int y, const char *s, int max) { app_text(x, y, s, max * app_cw); }
static void handle(const GRECT *r) { GRECT h; h.x = r->x + r->w - 6; h.y = r->y + r->h - 6; h.w = h.h = 6; fill(&h, 1, 1, 0); }

#define PAGED(ty) ((ty) == P_TABS || (ty) == P_PAGES)
/* the tabs or pages that an object lies on, as in the library; and whether its page is not the one that shows. f is the first thing in a Design */
static int holder(const Form *f, const Ctl *c) { int i, h = -1; for (i = 0; i < f->n; i++) { const Ctl *t = &f->c[i]; if (PAGED(t->type) && t != c && c->x >= t->x && c->y >= t->y && c->x + c->w <= t->x + t->w && c->y + c->h <= t->y + t->h && (c->type != t->type || c->w < t->w || c->h < t->h || c->page) && (h < 0 || t->w < f->c[h].w || t->h < f->c[h].h)) h = i; } return h; }
static int other_page(const Form *f, const Ctl *c) { int deep = 0; while (c->page && deep++ < 8) { int h = holder(f, c); if (h < 0) return 0; if (((const Design *)f)->at[h] + 1 != c->page) return 1; c = &f->c[h]; } return 0; }
static int page;                                /* while tabs are drawn */
static int back(const Ctl *c) { return c->type == P_BOX || PAGED(c->type); }      /* others lie on it */
/* the pictures that are shown: unpacked once */
#define NPIC 8
static struct { char path[130]; IMAGE *im; } pics[NPIC]; static int npic;
static IMAGE *own(const char *n) { static const struct { const char *n; const PICTURE *p; } k[] = { {"disk",&pic_disk},{"folder",&pic_folder},{"program",&pic_program},{"file",&pic_file},{"trash",&pic_trash},{"trash_full",&pic_trash_full} }; int i; for (i = 0; i < 6; i++) if (!strcmp(k[i].n, n)) return _picture(k[i].p); return NULL; }
static IMAGE *picture(const char *file) {
    char p[210], n[240]; int i; strcpy(n, file); for (i = 0; n[i] && !strchr("\n>/", n[i]) && !(n[i] == ':' && (i != 1 || n[2] != '\\')) && !(n[i] == ' ' && i > 3 && n[i-4] == '.'); i++) ; n[i] = 0; { int k = strlen(n); if (k > 1 && (n[k-1] == '!' || n[k-1] == '?')) n[k-1] = 0; } if (*n == '*') return own(n + 1); if (!*n || strlen(n) > 78) return NULL; path_of(p, n); if (strlen(p) > 128) return NULL; for (i = 0; i < NPIC; i++) if (!stricmp(pics[i].path, p)) return pics[i].im;
    i = npic++ % NPIC; image_free(pics[i].im); strcpy(pics[i].path, p); graf_mouse(BUSYBEE, NULL); pics[i].im = image_load(p); graf_mouse(ARROW, NULL); return pics[i].im;
}
static void forget(void);
void pictures_again(void) { Win *w; forget(); for (w = wins; w; w = w->next) if (w->kind == W_FORM) win_redraw(w); }
static void forget(void) { int i; for (i = 0; i < NPIC; i++) { image_free(pics[i].im); pics[i].im = NULL; pics[i].path[0] = 0; } }           /* the file may have changed */
static const GRECT *area;                       /* what is being drawn */
static void ctl_draw(const Ctl *c, GRECT r) {
    GRECT q; int cols = r.w / app_cw, n; const char *s = c->text; int ty = r.y + (r.h - app_ch) / 2;
    switch (c->type) {
    case P_BUTTON: q = r; n = c->flags & P_DEFAULT ? 3 : 2; while (n--) { q.x--; q.y--; q.w += 2; q.h += 2; frame(&q); } if (*s == '=' && s[1]) { char t[240]; IMAGE *im; int below; n = strcspn(s, " "); memcpy(t, s + 1, n); t[n-1] = 0; im = picture(t); s += n; while (*s == ' ') s++; if (im) { n = *s ? app_text_width(s, -1) : 0; below = *s && r.h >= im->h + app_ch + 2; q.x = below ? r.x + (r.w - im->w) / 2 : r.x + (r.w - im->w - (n ? n + app_cw : 0)) / 2; q.y = r.y + (r.h - im->h - (below ? app_ch + 1 : 0)) / 2; _image_outline(im); _image_icon(im, q.x, q.y, 0); vswr_mode(app_vdi, 2); text(below ? r.x + (r.w - n) / 2 : q.x + im->w + app_cw, below ? q.y + im->h + 1 : ty, s, cols); break; } if (!*s) s = t; } n = app_text_width(s, -1); if (n > r.w) n = r.w; text(r.x + (r.w - n) / 2, ty, s, cols); break;
    case P_CHECK: case P_RADIO: q = r; q.w = 2 * app_cw; q.h = app_ch; q.y = ty; if (c->flags & P_CHECKED) { if (c->type == P_RADIO) fill(&q, 1, 1, 0); else { short p[4]; p[0] = q.x; p[1] = q.y; p[2] = q.x + q.w - 1; p[3] = q.y + q.h - 1; v_pline(app_vdi, 2, p); p[1] = p[3]; p[3] = q.y; v_pline(app_vdi, 2, p); } } frame(&q); text(r.x + 3 * app_cw, ty, s, cols - 3); break;
    case P_LABEL: text(r.x, ty, s, cols); break;
    case P_EDIT: frame(&r); text(r.x, ty, *s ? s : "________________________________________________________________________________", cols); break;
    case P_BOX: frame(&r); if (*s) { q = r; q.x += app_cw; q.y -= app_ch / 2; q.w = app_text_width(s, -1); q.h = app_ch; fill(&q, 0, 1, 0); text(q.x, q.y, s, cols - 1); } break;
    case P_LIST: frame(&r); for (n = 0; s && *s && n < r.h / app_ch; n++) { text(r.x + app_cw / 2, r.y + 1 + n * app_ch, s, cols - 3); s = strchr(s, '\n'); if (s) s++; } q = r; q.x = r.x + r.w - 2 * app_cw; q.w = 2 * app_cw; frame(&q); break;
    case P_COMBO: frame(&r); text(r.x + app_cw / 2, ty, s, cols - 3); q = r; q.x = r.x + r.w - 2 * app_cw; q.w = 2 * app_cw; frame(&q); text(q.x + app_cw / 2, ty, "v", 1); break;
    case P_SPIN: frame(&r); text(r.x + app_cw / 2, ty, s, cols - 5); q = r; q.w = 2 * app_cw; q.x = r.x + r.w - 2 * q.w; frame(&q); text(q.x + app_cw / 2, ty, "-", 1); q.x += q.w; frame(&q); text(q.x + app_cw / 2, ty, "+", 1); break;
    case P_SLIDER: q = r; if (r.w >= r.h) { q.y += r.h / 2 - 2; q.h = 4; frame(&q); q = r; q.w = 2 * app_cw; } else { q.x += r.w / 2 - 2; q.w = 4; frame(&q); q = r; q.y += r.h - app_ch; q.h = app_ch; } fill(&q, 0, 1, 0); frame(&q); break;
    case P_PROGRESS: frame(&r); q = r; q.x++; q.y++; q.h -= 2; q.w = r.w / 3; fill(&q, 1, 2, 4); break;
    case P_PAGES: case P_TABS: { if (c->type == P_PAGES) vsl_type(app_vdi, 3); int x = r.x + 2, h = app_ch + app_ch / 4, i; q = r; q.y += h; q.h -= h; frame(&q); for (i = 0; s && *s; i++) { char b[240]; int k = strcspn(s, "\n"); memcpy(b, s, k); b[k] = 0; q.x = x; q.y = r.y; q.h = h + 1; q.w = app_text_width(b, -1) + 2 * app_cw; if (i == page) { fill(&q, 1, 2, 1); } frame(&q); text(x + app_cw, r.y + h / 8, b, 40); x += q.w + 2; s = strchr(s, '\n'); if (s) s++; } vsl_type(app_vdi, 1); break; }
    case P_CANVAS: frame(&r); text(r.x + 4, r.y + 2, c->name, cols - 1); break;
    case P_ICON: { IMAGE *im = strchr(s, '\n') ? picture(strchr(s, '\n') + 1) : NULL; char t[40]; n = strcspn(s, "\n"); if (n > 39) n = 39; memcpy(t, s, n); t[n] = 0; if (im) { _image_outline(im); _image_icon(im, r.x + (r.w - im->w) / 2, r.y, 0); vswr_mode(app_vdi, 2); } else { q = r; q.x += (r.w - 32) / 2; q.w = q.h = 32; frame(&q); } n = app_text_width(t, -1); text(r.x + (r.w - n) / 2, r.y + 32, t, cols + 2); break; }
    case P_GRID: { int x, w = 9, k = 0, named = strchr(s, ':') != NULL; const char *e = s; frame(&r); q = r; q.h = app_ch + 4; grey(&q); frame(&q); if (!named) { if ((e = strchr(s, ' ')) != NULL && (e = strchr(e + 1, ' ')) != NULL) w = atoi(e); q.h = r.h; q.w = 4 * app_cw; grey(&q); frame(&q); e = s; } if (w < 1) w = 9;
        for (x = r.x + (named ? 0 : 4 * app_cw); e && *e && x < r.x + r.w - 2 * app_cw; k++) { char t[40]; if (named) { n = strcspn(e, ":\n"); if (n > 30) n = 30; memcpy(t, e, n); t[n] = 0; w = e[n] == ':' ? atoi(e + n + 1) : 10; e = strchr(e, '\n'); if (e) e++; } else { t[0] = 'A' + k % 26; t[1] = 0; } text(x + app_cw / 2, r.y + 2, t, (r.x + r.w - x) / app_cw - 1); x += (w + 1) * app_cw; q.x = x; q.y = r.y; q.w = 1; q.h = r.h; if (x < r.x + r.w) fill(&q, 1, 1, 0); }
        for (n = r.y + app_ch + 4, k = 1; n < r.y + r.h - app_ch; n += app_ch + 2, k++) { char t[8]; q.x = r.x; q.y = n + app_ch + 1; q.w = r.w; q.h = 1; fill(&q, 1, 1, 0); if (!named) { sprintf(t, "%d", k); text(r.x + app_cw, n, t, 2); } } break; }
    case P_TABLE: case P_FILES: { int x = r.x; if (c->type == P_FILES) s = "Name:13\nSize:9\nDate:10\nTime:5"; frame(&r); if (*s) { q = r; q.h = app_ch + 2; grey(&q); frame(&q); while (s && *s && x < r.x + r.w - 4 * app_cw) { char t[40]; n = strcspn(s, ":\n"); if (n > 30) n = 30; memcpy(t, s, n); t[n] = 0; text(x + app_cw / 2, r.y + 1, t, (r.x + r.w - x) / app_cw - 3); x += ((s[n] == ':' ? atoi(s + n + 1) : 10) + 1) * app_cw; s = strchr(s, '\n'); if (s) s++; } } text(r.x + app_cw / 2, r.y + app_ch * 2, c->type == P_FILES ? *c->text ? c->text : "The files of a folder" : c->name, cols - 3); q = r; q.x = r.x + r.w - 2 * app_cw; q.w = 2 * app_cw; frame(&q); break; }
    case P_TOOLBAR: { int x = 2, y = 2, high = app_ch + 6, rows = r.h - 4 >= 2 * high; if (!rows) high = r.h - 4; grey(&r); frame(&r); while (s && *s) { char t[240]; IMAGE *im = *s == '=' ? picture(s + 1) : NULL; int w, menu; n = strcspn(s, "\n"); if (n > 79) n = 79; memcpy(t, s, n); t[n] = 0; menu = strchr(t, ':') != NULL; t[strcspn(t, "!?:")] = 0; if (!strcmp(t, "-")) { if (rows) { x = 2; y += high + 6; } else x += app_cw; } else { w = (im ? im->w : app_text_width(t, -1)) + 8 + (menu ? 2 * app_cw : 0); if (c->max > 0) { rows = 1; high = app_ch + app_ch / 8 - 2; w = r.w / c->max - 2; }  if (rows && x > 2 && x + w > r.w - 2) { x = 2; y += high + 2; } q.x = r.x + x; q.y = r.y + y; q.w = w; q.h = high; if (x + w < r.w && y + high <= r.h) { fill(&q, 0, 1, 0); frame(&q); if (im) { _image_outline(im); _image_icon(im, q.x + 4, q.y + (high - im->h) / 2, 0); vswr_mode(app_vdi, 2); } else text(q.x + 4, q.y + (high - app_ch) / 2, t, 40); if (menu) text(q.x + w - 2 * app_cw, q.y + (high - app_ch) / 2, "v", 1); } x += w + 2; } s = strchr(s, '\n'); if (s) s++; } break; }
    case P_DATE: { int i; static const char days[] = "Mo\0Tu\0We\0Th\0Fr\0Sa\0Su"; q = r; fill(&r, 0, 1, 0); frame(&r); if (r.h < 5 * app_ch) { q.x = r.x + r.w - 2 * app_cw - 2; q.w = 2 * app_cw + 2; frame(&q); text(r.x + app_cw / 2, r.y + (r.h - app_ch) / 2, *s ? s : "Today", cols - 3); text(q.x + app_cw / 2 + 1, r.y + (r.h - app_ch) / 2, "v", 1); break; } q.h = app_ch + 4; grey(&q); frame(&q); text(r.x + app_cw, r.y + 2, "<", 1); text(r.x + (r.w - 5 * app_cw) / 2, r.y + 2, "Month", 5); text(r.x + r.w - 2 * app_cw, r.y + 2, ">", 1); for (i = 0; i < 38; i++) { char b[4]; int w = (r.w - 1) / 7, h = (r.h - 2 * app_ch - 9) / 6; if (i < 7) text(r.x + i * w + (w - 2 * app_cw) / 2, r.y + app_ch + 6, days + i * 3, 2); else { sprintf(b, "%d", i - 6); text(r.x + (i - 7) % 7 * w + (w - 2 * app_cw) / 2, r.y + 2 * app_ch + 8 + (i - 7) / 7 * h + (h - app_ch) / 2, b, 2); } } break; }
    case P_IMAGE: { IMAGE *im = picture(s); if (!im) { frame(&r); text(r.x + 4, r.y + 2, *s ? s : c->name, cols - 1); break; } q = r; if (!rc_intersect(area, &q)) break; vs_clip(app_vdi, 1, &q); _image_put(im, r.x + (r.w - im->w) / 2, r.y + (r.h - im->h) / 2); vs_clip(app_vdi, 1, area); vswr_mode(app_vdi, 2); break; }
    }
}
static void inside(const Form *f, Ctl *c) { if (c->w > f->w) c->w = f->w; if (c->h > f->h) c->h = f->h; if (c->x + c->w > f->w) c->x = f->w - c->w; if (c->y + c->h > f->h) c->y = f->h - c->h; if (c->x < 0) c->x = 0; if (c->y < 0) c->y = 0; }
/* what lies in what goes by the place: the smallest box, tabs or pages around an object, -1 the form itself */
static int lies_in(const Ctl *c, const Ctl *t) { return c != t && back(t) && (long)t->w * t->h > (long)c->w * c->h && c->x >= t->x && c->y >= t->y && c->x + c->w <= t->x + t->w && c->y + c->h <= t->y + t->h; }
static int lies_on(const Form *f, int k) { int i, h = -1; for (i = 0; i < f->n; i++) if (lies_in(&f->c[k], &f->c[i]) && (h < 0 || (long)f->c[i].w * f->c[i].h < (long)f->c[h].w * f->c[h].h)) h = i; return h; }
/* moves an object, and what is in it */
static void shift(Design *d, int k, int x, int y) {
    Ctl *c = &d->f.c[k], was = *c; int i, h; c->x = x; c->y = y; inside(&d->f, c); if (back(c)) for (i = 0; i < d->f.n; i++) if (i != k && lies_in(&d->f.c[i], &was)) { d->f.c[i].x += c->x - was.x; d->f.c[i].y += c->y - was.y; }
    h = holder(&d->f, c); if (h < 0) c->page = 0; else if (!c->page || holder(&d->f, &was) != h) c->page = d->at[h] + 1;          /* onto the page that shows */
}
/* what the window will have around it, r: the form */
static void furniture(const Form *f, GRECT r) {
    int p = form_parts(f), cw = 2 * app_cw + 2, n; GRECT q; if (!p) return; for (n = 0; n < f->n; n++) if (f->c[n].flags & P_BAR && (f->c[n].type == P_TABLE || f->c[n].type == P_FILES || f->c[n].type == P_GRID)) p |= PT_RIGHT;
    if (p & PT_TITLE) { q = r; q.y -= app_ch; q.h = app_ch + 1; if (p & PT_RIGHT) q.w += cw - 1; grey(&q); frame(&q); n = strlen(f->title); if (n > (q.w - 3 * cw) / app_cw) n = (q.w - 3 * cw) / app_cw; if (n > 0) text(q.x + (q.w - n * app_cw) / 2, q.y, f->title, n);
        if (p & PT_CLOSE) { q.w = cw; fill(&q, 0, 1, 0); frame(&q); text(q.x + app_cw / 2 + 1, q.y, "x", 1); } q.x = r.x + r.w + (p & PT_RIGHT ? cw - 1 : 0); if (p & PT_FULL) { q.x -= cw; q.w = cw; fill(&q, 0, 1, 0); frame(&q); text(q.x + app_cw / 2 + 1, q.y, "#", 1); } if (p & PT_ICON) { q.x -= cw - 1; q.w = cw; fill(&q, 0, 1, 0); frame(&q); text(q.x + app_cw / 2 + 1, q.y, "_", 1); } }
    if (p & PT_RIGHT) { q.x = r.x + r.w - 1; q.y = r.y; q.w = cw; q.h = r.h; grey(&q); frame(&q); q.h = app_ch; fill(&q, 0, 1, 0); frame(&q); text(q.x + app_cw / 2 + 1, q.y, "^", 1); q.y += app_ch; q.h = r.h / 2; fill(&q, 0, 1, 0); frame(&q); q.y = r.y + r.h - app_ch; q.h = app_ch; fill(&q, 0, 1, 0); frame(&q); text(q.x + app_cw / 2 + 1, q.y, "v", 1); }
    if (p & PT_BOTTOM) { q.x = r.x; q.y = r.y + r.h - 1; q.w = r.w; q.h = app_ch; grey(&q); frame(&q); q.w = cw; fill(&q, 0, 1, 0); frame(&q); text(q.x + app_cw / 2 + 1, q.y, "<", 1); q.x += cw - 1; q.w = r.w / 2; fill(&q, 0, 1, 0); frame(&q); q.x = r.x + r.w - cw; q.w = cw; fill(&q, 0, 1, 0); frame(&q); text(q.x + app_cw / 2 + 1, q.y, ">", 1); }
    if (p & PT_SIZE) { q.x = r.x + r.w - 1; q.y = r.y + r.h - 1; q.w = cw; q.h = app_ch; fill(&q, 0, 1, 0); frame(&q); q.x += 4; q.y += 3; q.w -= 8; q.h -= 6; frame(&q); }
}
/* dotted lines from the chosen object to the sides that it keeps to */
static void anchors(Win *w) {
    Design *d = w->d; const Ctl *c = &d->f.c[d->sel]; GRECT q, r; int h, l = (c->layout & 16 ? 3 : c->layout & 3) | (c->layout & 32 ? 12 : c->layout & 12); if (!l) return; h = lies_on(&d->f, d->sel);
    place(w, h, &r); place(w, d->sel, &q); vsl_type(app_vdi, 3); vswr_mode(app_vdi, 2); { short p[4]; p[1] = p[3] = q.y + q.h / 2; if ((l & 3) == 0 || (l & 3) == 3) { p[0] = r.x; p[2] = q.x; v_pline(app_vdi, 2, p); } if ((l & 3) >= 2) { p[0] = q.x + q.w; p[2] = r.x + r.w - 1; v_pline(app_vdi, 2, p); } p[0] = p[2] = q.x + q.w / 2; if (l >> 2 == 0 || l >> 2 == 3) { p[1] = r.y; p[3] = q.y; v_pline(app_vdi, 2, p); } if (l >> 2 >= 2) { p[1] = q.y + q.h; p[3] = r.y + r.h - 1; v_pline(app_vdi, 2, p); } } vsl_type(app_vdi, 1);
}
void design_draw(Win *w, const GRECT *clip) {
    Design *d = w->d; GRECT r, q; int i, n; area = clip;
    fill(&w->work, 1, 2, 2); vswr_mode(app_vdi, 2); vst_color(app_vdi, 1); vst_effects(app_vdi, 0);
    place(w, -1, &r); fill(&r, 0, 1, 0); frame(&r);
    furniture(&d->f, r);
    if (d->f.kind == FM_DOCUMENT) {             /* the objects are a bar at the top, the rest scrolls */
        int b = 0; for (i = 0; i < d->f.n; i++) if (d->f.c[i].y + d->f.c[i].h + 8 > b) b = d->f.c[i].y + d->f.c[i].h + 8;
        q = r; q.y += py(b); q.h -= py(b); if (q.h > app_ch) { frame(&q); text(r.x + app_cw, q.y + app_ch / 2, "The document: drawn by the program", px(d->f.w) / app_cw - 4); }
    }
    for (i = 0; i < d->f.n; i++) if (back(&d->f.c[i]) && !other_page(&d->f, &d->f.c[i])) { place(w, i, &q); page = d->at[i]; ctl_draw(&d->f.c[i], q); }
    for (i = 0; i < d->f.n; i++) if (!back(&d->f.c[i]) && !other_page(&d->f, &d->f.c[i])) { place(w, i, &q); ctl_draw(&d->f.c[i], q); }
    if (d->sel >= 0) anchors(w); place(w, d->sel, &q); vsl_type(app_vdi, 3); if (d->sel >= 0) { r = q; r.x -= 4; r.y -= 4; r.w += 8; r.h += 8; frame(&r); } vsl_type(app_vdi, 1); handle(&q);
    r = w->work; r.w = toolw(w) * app_cw; fill(&r, 0, 1, 0); frame(&r);
    n = (NTOOL + tcols(w) - 1) / tcols(w);
    for (i = 0; i < NTOOL; i++) { int row = i % n, col = i / n * TOOLW * app_cw; text(w->work.x + app_cw + col, w->work.y + 2 + row * app_ch, tools[i], TOOLW - 1); if (i == d->tool) { q = r; q.x += col; q.w = TOOLW * app_cw; q.y += 2 + row * app_ch; q.h = app_ch; vswr_mode(app_vdi, 3); fill(&q, 1, 1, 0); vswr_mode(app_vdi, 2); } }
    vswr_mode(app_vdi, 1);
}
void design_size(Win *w) { Design *d = w->d; int c = toolw(w) + 5 + px(d->f.w) / app_cw - w->work.w / app_cw, r = 4 + py(d->f.h) / app_ch - w->work.h / app_ch; if (c < 0) c = 0; if (r < 0) r = 0; if (w->left > c) w->left = c; if (w->top > r) w->top = r; }
/* a copy of a form that has only the room it needs */
#define USED(f) (sizeof(Form) - (MAXCTL - (f)->n) * sizeof(Ctl))
static Form *copy_of(const Form *f) { Form *t = malloc(USED(f)); if (t) memcpy(t, f, USED(f)); return t; }
static void before(Win *w) { Design *d = w->d; free(d->undo); d->undo = copy_of(&d->f); if (!d->dirty) { d->dirty = 1; win_title(w); } menus(); }
void design_undo(Win *w) { Design *d = w->d; Form *t; if (!d->undo || (t = copy_of(&d->f)) == NULL) return; memcpy(&d->f, d->undo, USED(d->undo)); free(d->undo); d->undo = t; if (d->sel >= d->f.n) d->sel = -1; d->dirty = 1; win_title(w); win_redraw(w); }
static int named(const Form *f, const char *n, int but) { int i; for (i = 0; i < f->n; i++) if (i != but && !strcmp(f->c[i].name, n)) return 1; return 0; }
static void new_name(const Form *f, const char *stem, char *b) { int k = 1; do sprintf(b, "%.20s%d", stem, k++); while (named(f, b, -1)); }
static int add_ctl(Win *w, const Ctl *c) { Design *d = w->d; if (d->f.n == MAXCTL) { cannot("the object cannot be added", "A form has room for 60 objects."); return 0; } before(w); d->f.c[d->f.n] = *c; d->sel = d->f.n++; win_redraw(w); menus(); return 1; }
static int within(const GRECT *r, int x, int y) { return x >= r->x - 3 && y >= r->y - 3 && x < r->x + r->w + 3 && y < r->y + r->h + 3; }
static int hit(Win *w, int x, int y) { Design *d = w->d; GRECT r; int i, pass; for (pass = 0; pass < 2; pass++) for (i = d->f.n - 1; i >= 0; i--) if (back(&d->f.c[i]) == pass && !other_page(&d->f, &d->f.c[i])) { place(w, i, &r); if (within(&r, x, y)) return i; } return -1; }

void design_click(Win *w, int x, int y, int clicks, int ks) {
    Design *d = w->d; GRECT r, b; short a, c, mx, my, mb, k; int i, n; (void)ks;
    if (x < w->work.x + toolw(w) * app_cw) { n = (NTOOL + tcols(w) - 1) / tcols(w); i = (y - w->work.y - 2) / app_ch; if (y < w->work.y + 2 || i >= n) return; i += (x - w->work.x) / (TOOLW * app_cw) * n; if (i >= 0 && i < NTOOL && i != d->tool) { d->tool = i; b = w->work; b.w = toolw(w) * app_cw; win_area(w, &b); } return; }
    place(w, -1, &b);
    if (d->tool && d->f.kind == FM_DESKTOP && within(&b, x, y) && d->tool - 1 != P_ICON && d->tool - 1 != P_IMAGE && d->tool - 1 != P_LABEL) { app_alert(1, "[1][Only icons, images and labels|can be on a background. Put the|others in a window.][ OK ]"); d->tool = 0; win_area(w, &w->work); return; }
    if (d->tool) {
        Ctl n; int ty = d->tool - 1; if (!within(&b, x, y)) return; memset(&n, 0, sizeof n); n.type = ty; n.x = ux(x - b.x) & ~7; n.y = uy(y - b.y) & ~7; n.w = defw[ty]; n.h = defh[ty];
        graf_mkstate(&mx, &my, &mb, &k); if (mb & 1) { graf_rubberbox(x, y, 8, 8, &a, &c); if (a > 12 || c > 12) { n.w = snap(ux(a)); n.h = snap(uy(c)); } }
        if (n.w < 16) n.w = 16; if (n.h < 16) n.h = 16; if (ty != P_BOX && ty != P_LIST && ty != P_CANVAS && ty != P_BUTTON && ty != P_TABS && ty != P_SLIDER && ty < P_IMAGE) n.h = 16; if (ty == P_ICON) { n.w = 72; n.h = 48; }
        if (ty == P_TOOLBAR && n.h < 32) { n.x = 0; if (n.y < 16) n.y = 0; n.w = d->f.w; n.h = 24; n.layout = 3; }
        { Ctl q = n; q.w = q.h = 8; i = holder(&d->f, &q); if (i >= 0) { const Ctl *t = &d->f.c[i]; int top = t->type == P_TABS ? 24 : 0; if (n.y < t->y + top) n.y = t->y + top; if (n.x + n.w > t->x + t->w) { n.x = t->x; if (n.w > t->w) n.w = t->w; } if (n.y + n.h > t->y + t->h) { n.y = t->y + top; if (n.h > t->h - top) n.h = t->h - top; } } }          /* into the tabs or pages that it is put on */
        inside(&d->f, &n); new_name(&d->f, ct_name[ty], n.name); i = holder(&d->f, &n); if (i >= 0) n.page = d->at[i] + 1;
        if (ty == P_COMBO || PAGED(ty)) strcpy(n.text, "One\nTwo"); else if (ty == P_ICON) sprintf(n.text, "%s\n*file", n.name); else if (ty == P_TABLE) strcpy(n.text, "Name:14\nSize:8>"); else if (ty == P_FILES || ty == P_DATE) n.text[0] = 0; else if (ty == P_GRID) { strcpy(n.text, "100 26 9"); n.flags |= P_BAR; } else if (ty == P_TOOLBAR) strcpy(n.text, "New\nOpen\n-\nBold!\nStyle:Plain;Big"); else if (ty == P_IMAGE) { d->tool = 0; if (pick_image(n.text)) { IMAGE *im; forget(); im = picture(n.text); if (im) { n.w = (ux(im->w) + 7) & ~7; n.h = (uy(im->h) + 7) & ~7; inside(&d->f, &n); } else if (cannot(leaf(n.text), "It is not a picture that can be read.")) n.text[0] = 0; } } else if (ty >= P_SPIN) strcpy(n.text, "0 100"); else if (ty != P_EDIT && ty != P_CANVAS && ty != P_LIST) { strcpy(n.text, n.name); n.text[0] = toupper(n.text[0]); }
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
    if (i >= 0 && PAGED(d->f.c[i].type) && clicks < 2) {          /* a click on a tab shows its page */
        const char *s = d->f.c[i].text; int tx, k = 0; place(w, i, &r); if (y < r.y + app_ch + app_ch / 4) for (tx = r.x + 2; s && *s; k++) { int l = app_text_width(s, strcspn(s, "\n")) + 2 * app_cw + 2; if (x >= tx && x < tx + l) { if (k != d->at[i]) { d->at[i] = k; d->sel = i; win_redraw(w); menus(); return; } break; } tx += l; s = strchr(s, '\n'); if (s) s++; }
    }
    if (i != d->sel) { d->sel = i; win_redraw(w); menus(); }
    if (clicks > 1) { design_code(w); return; }
    if (i >= 0 && mb & 1) { place(w, i, &r); graf_dragbox(r.w, r.h, r.x, r.y, &b, &a, &c); if (abs(a - r.x) > 3 || abs(c - r.y) > 3) { Ctl *q = &d->f.c[i]; (void)q; before(w); shift(d, i, snap(ux(a - b.x)), snap(uy(c - b.y))); win_redraw(w); } }
}
/* arrows and Tab choose, with Control they move the object */
void design_key(Win *w, int key, int ks) {
    Design *d = w->d; int a = key & 255, k = key >> 8 & 255, dx = 0, dy = 0, step = 0;
    if (a == 13) { design_props(w); return; } if (a == 27) { d->tool = 0; d->sel = -1; win_redraw(w); menus(); return; }
    if (a == 8 || a == 127) { design_delete(w); return; }
    if (k == 0x48) { dy = -8; step = -1; } if (k == 0x50) { dy = 8; step = 1; } if (k == 0x4b || k == 0x73) { dx = -8; step = -1; } if (k == 0x4d || k == 0x74) { dx = 8; step = 1; } if (a == 9) step = ks & 3 ? -1 : 1; if (!step || !d->f.n) return;
    if (ks & K_CTRL && a != 9) { if (d->sel < 0) return; before(w); shift(d, d->sel, d->f.c[d->sel].x + dx, d->f.c[d->sel].y + dy); } else { d->sel += step; if (d->sel < 0) d->sel = d->f.n - 1; if (d->sel >= d->f.n) d->sel = 0; menus(); }
    win_redraw(w);
}
void design_delete(Win *w) { Design *d = w->d; int i; if (d->sel < 0) return; before(w); for (i = d->sel; i < d->f.n - 1; i++) { d->f.c[i] = d->f.c[i+1]; d->at[i] = d->at[i+1]; } d->f.n--; d->sel = -1; win_redraw(w); menus(); }
void design_copy(Win *w, int cut) { Design *d = w->d; if (d->sel < 0) return; board = d->f.c[d->sel]; have_board = 1; if (cut) design_delete(w); }
void design_paste(Win *w) { Design *d = w->d; Ctl c; char stem[NAMELEN]; int n; if (!have_board) return; c = board; if (named(&d->f, c.name, -1)) { strcpy(stem, c.name); for (n = strlen(stem); n > 1 && isdigit(stem[n-1]); n--) ; stem[n] = 0; new_name(&d->f, stem, c.name); c.x += 16; c.y += 16; } inside(&d->f, &c); add_ctl(w, &c); }

/* ---- properties ---- */
static void put(CONTROL *c, int v) { char b[12]; sprintf(b, "%d", v); ctl_set_text(c, b); }
static int num(CONTROL *c, int least) { int v = atoi(ctl_text(c)); return v < least ? least : v > 2000 ? 2000 : v; }
static int is_number(const char *s, int need, int minus) { if (!*s) return !need; if (minus && *s == '-') s++; if (!*s) return 0; for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0; return 1; }
static int is_fill(const char *s) { char b[10]; const char *z = strchr(s, ','); if (!z) return is_number(s, 0, 0); if (z - s > 8) return 0; sprintf(b, "%.*s", (int)(z - s), s); return is_number(b, 1, 0) && is_number(z + 1, 1, 0); }          /* a colour, or a colour and a pattern */
static void wrong_number(const char *what) { char b[120]; sprintf(b, "[1][%s has to be a number.][OK]", what); app_alert(1, b); }
static int bad_number(CONTROL *c, const char *what, int need, int minus) { if (is_number(ctl_text(c), need, minus)) return 0; wrong_number(what); ctl_focus(c); return 1; }
static void bars(char *s, int from, int to) { for (; *s; s++) if (*s == from) *s = to; }
static int bad_name(CONTROL *c, int need) { const char *s = ctl_text(c); if (!*s && !need) return 0; if (is_name(s)) return 0; app_alert(1, "[1][A name is made of letters,|digits and _ and starts with|a letter.][OK]"); ctl_focus(c); return 1; }
static int ok_props(FORM *f) { return form_modal(f); }
static void form_props(Win *w) {
    Design *d = w->d; Form *f = &d->f; int i, doc, r; CONTROL *k[8]; char *n[8];
    k[0] = &fprop_open; k[1] = &fprop_close; k[2] = &fprop_key; k[3] = &fprop_done; k[4] = &fprop_draw; k[5] = &fprop_click; k[6] = &fprop_load; k[7] = &fprop_save; n[0] = f->open; n[1] = f->close; n[2] = f->key; n[3] = f->done; n[4] = f->draw; n[5] = f->click; n[6] = f->load; n[7] = f->save;
    ctl_set_text(&fprop_name, f->name); ctl_set_text(&fprop_title, f->title); put(&fprop_w, f->w); put(&fprop_h, f->h); { char b[14]; sprintf(b, f->color || f->pattern ? "%d,%d" : "", f->color, f->pattern); ctl_set_text(&fprop_fill, b); } ctl_set_text(&fprop_palette, f->palette); ctl_set(&fprop_tool, f->tool); ctl_set_text(&fprop_files, f->files); ctl_set(f->kind == FM_DOCUMENT ? &fprop_document : f->kind == FM_DESKTOP ? &fprop_desktop : f->kind ? &fprop_dialog : &fprop_window, 1); for (i = 0; i < 8; i++) ctl_set_text(k[i], n[i]); ctl_set(&fprop_block, f->block); { int p = form_parts(f); ctl_set(&fprop_title_, (p & PT_TITLE) != 0); ctl_set(&fprop_closer, (p & PT_CLOSE) != 0); ctl_set(&fprop_fuller, (p & PT_FULL) != 0); ctl_set(&fprop_sizable, (p & PT_SIZE) != 0); ctl_set(&fprop_icon, (p & PT_ICON) != 0); ctl_set(&fprop_right, (p & PT_RIGHT) != 0); ctl_set(&fprop_bottom, (p & PT_BOTTOM) != 0); } ctl_set(&fprop_remember, f->remember & 1); ctl_set(&fprop_contents, f->remember >> 1);
    for (;;) { r = ok_props(&frm_fprop); if (!r) return; if (bad_name(&fprop_name, 1) || bad_number(&fprop_w, "Width", 1, 0) || bad_number(&fprop_h, "Height", 1, 0)) continue; if (!is_fill(ctl_text(&fprop_fill))) { app_alert(1, "[1][Fill is a colour and a pattern,|for example  11,7][OK]"); ctl_focus(&fprop_fill); continue; } for (i = 0; i < 8 && !bad_name(k[i], 0); i++) ; if (i == 8) break; }
    before(w); strcpy(f->name, ctl_text(&fprop_name)); strcpy(f->title, ctl_text(&fprop_title)); f->w = snap(num(&fprop_w, 48)); f->h = snap(num(&fprop_h, 32)); strcpy(f->files, ctl_text(&fprop_files)); f->files[strcspn(f->files, " ")] = 0; { const char *q = ctl_text(&fprop_fill), *z = strchr(q, ','); f->color = atoi(q) & 15; f->pattern = z ? atoi(z + 1) & 7 : *q ? 7 : 0; } strcpy(f->palette, ctl_text(&fprop_palette)); f->palette[strcspn(f->palette, " ")] = 0; f->tool = ctl_value(&fprop_tool); f->kind = ctl_value(&fprop_document) ? FM_DOCUMENT : ctl_value(&fprop_desktop) ? FM_DESKTOP : ctl_value(&fprop_dialog) ? FM_DIALOG : FM_WINDOW; doc = f->kind == FM_DOCUMENT; for (i = 0; i < 8; i++) strcpy(n[i], ctl_text(k[i])); f->block = ctl_value(&fprop_block) && !doc; f->sizable = ctl_value(&fprop_sizable) && !doc;
    { int p = (ctl_value(&fprop_title_) ? PT_TITLE : 0) | (ctl_value(&fprop_closer) ? PT_CLOSE : 0) | (ctl_value(&fprop_fuller) ? PT_FULL : 0) | (ctl_value(&fprop_sizable) ? PT_SIZE : 0) | (ctl_value(&fprop_icon) ? PT_ICON : 0) | (ctl_value(&fprop_right) ? PT_RIGHT : 0) | (ctl_value(&fprop_bottom) ? PT_BOTTOM : 0); if (p & (PT_CLOSE | PT_FULL | PT_ICON)) p |= PT_TITLE; f->parts = 0; if (!doc && f->kind != FM_DESKTOP && p != form_parts(f)) f->parts = p | PT_SET; }          /* only what is not usual is written down */ f->remember = ctl_value(&fprop_remember) | ctl_value(&fprop_contents) << 1;
    for (i = 0; i < f->n; i++) inside(f, &f->c[i]); win_title(w); win_sliders(w); win_redraw(w); if (r == &fprop_events - frm_fprop.ctl + 1) design_events(w);
}
/* the picture of an object in what it lies in: a line to each side that it keeps to. Both sides: it grows with it */
static int anchor;
static void anchor_say(void) {
    static const char *const a[] = { "Stays at the left", "Stays in the middle", "Stays at the right", "Grows across" }, *const b[] = { "Stays at the top", "Stays halfway down", "Stays at the bottom", "Grows down" }; ctl_set_text(&prop_a1, anchor & 16 ? "Takes its part" : a[anchor & 3]); ctl_set_text(&prop_a2, anchor & 32 ? "Takes its part" : b[anchor >> 2 & 3]); ctl_set(&prop_sharex, anchor >> 4 & 1); ctl_set(&prop_sharey, anchor >> 5 & 1); ctl_redraw(&prop_anchor);
}
void anchor_draw(FORM *f, CONTROL *c) {
    GRECT r; int x, y, w, h, i, on[4]; (void)f; ctl_rect(c, &r); w = r.w / 3; h = r.h / 3; x = w; y = h; { int a = anchor & 16 ? 3 : anchor & 3, b = anchor & 32 ? 3 : anchor >> 2 & 3; on[0] = a == 0 || a == 3; on[1] = a >= 2; on[2] = b == 0 || b == 3; on[3] = b >= 2; }
    draw_color(WHITE); draw_box(0, 0, r.w, r.h); draw_color(app_colours >= 16 ? LIGHT_GREY : WHITE); draw_box(x, y, w, h); draw_color(BLACK); draw_frame(x, y, w, h);
    for (i = 0; i < 4; i++) { draw_color(on[i] ? app_colours >= 16 ? BLUE : BLACK : app_colours >= 16 ? LIGHT_GREY : BLACK); if (!on[i] && app_colours < 16) continue; draw_width(on[i] ? 3 : 1); if (i == 0) draw_line(2, y + h / 2, x - 2, y + h / 2); if (i == 1) draw_line(x + w + 1, y + h / 2, r.w - 5, y + h / 2); if (i == 2) draw_line(x + w / 2, 2, x + w / 2, y - 2); if (i == 3) draw_line(x + w / 2, y + h + 1, x + w / 2, r.h - 5); }
}
void anchor_share(FORM *f, CONTROL *c) { (void)f; (void)c; anchor = (ctl_value(&prop_sharex) ? 16 : anchor & 3) | (ctl_value(&prop_sharey) ? 32 : anchor & 12); anchor_say(); }
void anchor_click(FORM *f, CONTROL *c) {        /* 0 one side, 1 none, 2 the other, 3 both */
    static const char first[] = { 1, 0, 3, 2 }, second[] = { 3, 2, 1, 0 }; GRECT r; int a = anchor & 3, b = anchor >> 2 & 3, x, y; ctl_rect(c, &r); x = (int)(f->x * 100 / r.w) - 50; y = (int)(f->y * 100 / r.h) - 50;
    if (abs(x) > abs(y)) a = x < 0 ? first[a] : second[a]; else b = y < 0 ? first[b] : second[b]; anchor = (abs(x) > abs(y) ? a | (anchor & 44) : (anchor & 19) | b << 2); anchor_say();
}
void design_props(Win *w) {
    Design *d = w->d; Ctl *c, n; char t[240]; int ty, r;
    if (d->sel < 0) { form_props(w); return; } c = &d->f.c[d->sel]; ty = c->type;
    strcpy(t, c->text); bars(t, '\n', '|'); ctl_set_text(&prop_name, c->name); ctl_enable(&prop_text, strlen(t) <= 78); if (strlen(t) > 78) t[78] = 0; ctl_set_text(&prop_text, t); put(&prop_x, c->x); put(&prop_y, c->y); put(&prop_w, c->w); put(&prop_h, c->h); put(&prop_max, c->max); put(&prop_page, c->page); { char b[14]; sprintf(b, "%ld", c->tag); ctl_set_text(&prop_tag, b); } anchor = c->layout; anchor_say(); ctl_set_text(&prop_l2, ty == P_IMAGE ? "Files:" : "Text:");
    ctl_set_text(&prop_click, c->click); ctl_set_text(&prop_change, c->change); ctl_set_text(&prop_draw, c->draw);
    ctl_set(&prop_def, (c->flags & P_DEFAULT) != 0); ctl_set(&prop_can, (c->flags & P_CANCEL) != 0); ctl_set(&prop_clo, (c->flags & P_CLOSE) != 0); ctl_set(&prop_dis, (c->flags & P_DISABLED) != 0); ctl_set(&prop_hid, (c->flags & P_HIDDEN) != 0); ctl_set(&prop_chk, (c->flags & P_CHECKED) != 0); ctl_set(&prop_bar, (c->flags & P_BAR) != 0); ctl_enable(&prop_bar, ty == P_TABLE || ty == P_FILES || ty == P_GRID); ctl_set(&prop_small, (c->flags & P_SMALL) != 0); ctl_enable(&prop_small, ty == P_TOOLBAR);
    ctl_enable(&prop_def, ty == P_BUTTON); ctl_enable(&prop_can, ty == P_BUTTON); ctl_enable(&prop_clo, ty == P_BUTTON); ctl_enable(&prop_chk, ty == P_CHECK || ty == P_RADIO); ctl_enable(&prop_max, ty == P_EDIT || ty == P_COMBO || ty == P_TOOLBAR); ctl_set_text(&prop_l7, ty == P_TOOLBAR ? "Cols:" : "Max.:"); ctl_enable(&prop_change, ty == P_EDIT || ty == P_LIST || (ty >= P_COMBO && ty != P_PROGRESS && ty != P_IMAGE && ty < P_TOOLBAR)); ctl_enable(&prop_draw, ty == P_CANVAS); ctl_enable(&prop_click, (ty >= P_IMAGE && ty != P_PAGES) || (ty != P_BOX && ty != P_EDIT && ty < P_COMBO));
    sprintf(t, "%s properties", tools[ty+1]); form_title(&frm_prop, t);
    for (;;) { r = ok_props(&frm_prop); if (!r) return; if (bad_name(&prop_name, 1) || bad_number(&prop_x, "X", 1, 0) || bad_number(&prop_y, "Y", 1, 0) || bad_number(&prop_w, "Width", 1, 0) || bad_number(&prop_h, "Height", 1, 0) || bad_number(&prop_max, "Max.", 0, 0) || bad_number(&prop_page, "Page", 0, 0) || bad_number(&prop_tag, "Tag", 0, 1) || bad_name(&prop_click, 0) || bad_name(&prop_change, 0) || bad_name(&prop_draw, 0)) continue; if (named(&d->f, ctl_text(&prop_name), d->sel)) { app_alert(1, "[1][Another object of this form|has that name.][OK]"); continue; } break; }
    n = *c; strcpy(n.name, ctl_text(&prop_name)); if (strlen(c->text) <= 78) strcpy(n.text, ctl_text(&prop_text)); if (ty == P_LIST || ty == P_COMBO || PAGED(ty) || ty >= P_IMAGE) bars(n.text, '|', '\n'); n.x = num(&prop_x, 0); n.y = num(&prop_y, 0); n.w = num(&prop_w, 8); n.h = num(&prop_h, 8); n.max = num(&prop_max, 0); n.page = num(&prop_page, 0); n.tag = atol(ctl_text(&prop_tag)); n.layout = anchor; if (ty == P_IMAGE) forget(); strcpy(n.click, ctl_text(&prop_click)); strcpy(n.change, ctl_text(&prop_change)); strcpy(n.draw, ctl_text(&prop_draw));
    n.flags = (ctl_value(&prop_def) ? P_DEFAULT : 0) | (ctl_value(&prop_can) ? P_CANCEL : 0) | (ctl_value(&prop_clo) ? P_CLOSE : 0) | (ctl_value(&prop_dis) ? P_DISABLED : 0) | (ctl_value(&prop_hid) ? P_HIDDEN : 0) | (ctl_value(&prop_chk) ? P_CHECKED : 0) | (ctl_value(&prop_bar) ? P_BAR : 0) | (ctl_value(&prop_small) ? P_SMALL : 0) | (c->flags & P_SECRET);
    inside(&d->f, &n); before(w); if (n.flags & P_DEFAULT) for (ty = 0; ty < d->f.n; ty++) d->f.c[ty].flags &= ~P_DEFAULT; *c = n; win_redraw(w); if (r == &prop_events - frm_prop.ctl + 1) design_events(w);
}
/* ---- events ---- */
enum { ON_FORM = 1 << 24, ON_DOC = 1 << 25, ON_DESK = 1 << 26, ANY = (1 << 21) - 1 };
#define B(t) (1 << P_ ## t)
static const struct { long on; short slot; const char *name, *when, *c, *basic; } ev[] = {       /* c, basic: what the routine finds there */
    { B(BUTTON), 0, "Click", "it is pressed", "", "" }, { B(CHECK), 0, "Click", "it is ticked or cleared", "ctl_value(c) is 1 if it is ticked", "ME.value% is 1 if it is ticked" }, { B(RADIO), 0, "Click", "it is chosen", "", "" }, { B(LABEL), 0, "Click", "it is clicked", "", "" }, { B(IMAGE), 0, "Click", "it is clicked", "f->x, f->y are the place in it", "MOUSEX, MOUSEY are the place in it" },
    { B(LIST), 0, "Click", "a line is double-clicked", "ctl_value(c) is the line, from 0", "ME.value% is the line, from 0" }, { B(CANVAS), 0, "Click", "the mouse button goes down", "f->x, f->y are the place in it; f->clicks is 2 for a double click", "MOUSEX, MOUSEY are the place in it; CLICKS is 2 for a double click" },
    { B(EDIT), 1, "Change", "something is typed", "ctl_text(c) is the text", "ME.text$ is the text" }, { B(LIST) | B(COMBO), 1, "Change", "a line is chosen", "ctl_value(c) is the line, from 0", "ME.value% is the line, from 0" }, { B(SPIN) | B(SLIDER), 1, "Change", "the number changes", "ctl_value(c) is the number", "ME.value% is the number" }, { B(TABS), 1, "Change", "another page is shown", "ctl_value(c) is the page, from 0", "ME.value% is the page, from 0" },
    { B(CANVAS), 2, "Draw", "it has to be drawn", "draw with the draw_ routines; 0, 0 is its top left corner", "draw with LINE, BOX, TEXT...; 0,0 is its top left corner" },
    { B(ICON), 0, "Click", "it is double-clicked", "icon_note(c) is the note that you gave it", "ME.text$ is its caption" }, { B(ICON), 1, "Change", "it is picked or not", "icon_picked(c) tells", "ME.text$ is its caption" },
    { B(TABLE), 0, "Click", "a row is double-clicked", "ctl_value(c) is the row, from 0; table_cell and table_tag tell what is in it", "ME.value% is the row, from 0" }, { B(TABLE), 1, "Change", "rows are picked", "table_picked(c, -1) is the first one", "ME.value% is the row, from 0" },
    { B(GRID), 0, "Click", "a cell is double-clicked and cannot be changed", "grid_where(c, &row, &col) is the cell", "" }, { B(GRID), 1, "Change", "another cell is chosen, or something is typed", "grid_range(c, &r0, &c0, &r1, &c1) are the chosen ones, grid_typed(c) what is typed", "" },
    { B(FILES), 0, "Click", "a file is double-clicked", "files_path(c, ctl_value(c), buf) is its path; buf: 140 letters", "" }, { B(FILES), 1, "Change", "the folder or choice changes", "files_folder(c) is the folder, files_picked(c) what is picked", "ME.text$ is the folder" }, { B(DATE), 0, "Click", "a day is double-clicked", "ctl_value(c) is the day; date_format writes it", "ME.text$ is the day, as 2026-12-24" }, { B(DATE), 1, "Change", "another day or month shows", "ctl_value(c) is the day, calendar_shown(c) the month's first one", "ME.text$ is the day, as 2026-12-24" }, { B(TOOLBAR), 0, "Click", "a button is pressed", "ctl_value(c) is the button, from 0; toolbar_choice(c) the entry of its menu", "ME.value% is the button, from 0" },
    { ANY & ~B(BOX) & ~B(PAGES), 3, "Over", "the mouse comes or goes", "f->over is 1 when it comes, 0 when it goes", "" }, { ANY & ~B(BOX) & ~B(PAGES) & ~B(TABS), 4, "Drop", "something is dropped on it", "drop_text() has a line for each thing, a file's path; see drag.h", "" },
    { ON_DESK, 0, "Open", "the background appears", "", "" }, { ON_DESK, 1, "Close", "the background goes", "", "" }, { ON_DESK, 2, "Key", "a key is pressed", "f->keycode is the key", "" }, { ON_DESK, 4, "Draw", "it has to be drawn", "draw with the draw_ routines; keep it short: the system calls this, also while other programs run", "draw with LINE, BOX, TEXT...; keep it short: the system calls this, also while other programs run" }, { ON_DESK, 5, "Click", "an empty place is clicked", "f->x, f->y are the place; f->clicks is 2 for a double click", "" },
    { ON_FORM | ON_DOC | ON_DESK, 8, "Drop", "something is dropped on it", "drop_text() has a line for each thing, a file's path; f->x, f->y are the place", "" },
    { ON_FORM, 0, "Open", "it has been opened", "", "" }, { ON_DOC, 0, "Open", "a document is made", "set up f->data, your own data, here", "DIM the document's arrays here" },
    { ON_FORM, 1, "Close", "its close box is clicked", "f->tag = -1 keeps it open", "" }, { ON_DOC, 1, "Close", "a document goes", "free f->data here", "" },
    { ON_FORM | ON_DOC, 2, "Key", "a key is pressed", "f->keycode is the key; set it to 0 if you have used it", "KEY$ and KEYCODE are the key; KEYUSED says that it was yours" },
    { ON_FORM | ON_DOC, 9, "Resize", "opened, or its size changed", "f->wide, f->high are the room inside it, in pixels", "WINWIDTH, WINHEIGHT are the room inside it, in pixels" }, { ON_FORM | ON_DOC, 10, "Move", "it has been moved", "form_where(f, &r) tells where it is", "" },
    { ON_FORM | ON_DOC, 11, "Front", "it comes to front or leaves", "f->in_front is 1 when it comes to the front, 0 when another window does", "WINFRONT is 1 when it comes to the front, 0 when another window does" }, { ON_FORM | ON_DOC, 12, "Iconify", "it becomes an icon, or back", "f->iconified is 1 while it is an icon", "WINICON is 1 while it is an icon" },
    { ON_FORM, 3, "Done", "it has been closed", "f->result is the number of the button, 0 for Cancel", "" },
    { ON_DOC, 4, "Draw", "it has to be drawn", "draw with the draw_ routines; 0, 0 is the document's top left corner", "draw with LINE, BOX, TEXT...; 0,0 is the document's top left corner" },
    { ON_DOC, 5, "Click", "the mouse button goes down", "f->x, f->y are the place in the document; f->clicks is 2 for a double click", "MOUSEX, MOUSEY are the place in the document; CLICKS is 2 for a double click" },
    { ON_DOC, 6, "Load", "a file is to be read", "doc_path(f) is the file; doc_error(f, \"why\") if it fails", "DOCPATH$ is the file; DOCERROR \"why\" if it fails" }, { ON_DOC, 7, "Save", "a file is to be written", "doc_path(f) is the file; doc_error(f, \"why\") if it fails", "DOCPATH$ is the file; DOCERROR \"why\" if it fails" } };
#define NEV (sizeof ev / sizeof *ev)
static long kind_of(const Form *f, const Ctl *c) { return c ? 1L << c->type : f->kind == FM_DOCUMENT ? ON_DOC : f->kind == FM_DESKTOP ? ON_DESK : ON_FORM; }
static char *slot(Form *f, Ctl *c, int i) { if (c) return i == 0 ? c->click : i == 1 ? c->change : i == 2 ? c->draw : i == 3 ? c->over : c->drop; switch (i) { case 8: return f->drop; case 9: return f->resize; case 10: return f->move; case 11: return f->front; case 12: return f->iconify; case 0: return f->open; case 1: return f->close; case 2: return f->key; case 3: return f->done; case 4: return f->draw; case 5: return f->click; case 6: return f->load; } return f->save; }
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
    if (!*e) { strcpy(n, ev[i].name); for (k = 0; n[k]; k++) n[k] = tolower(n[k]); if (ev[i].on == ON_FORM && !ev[i].slot) strcpy(n, "opened"); if (c) sprintf(b, "%s_%s", d->f.name, c->name); else strcpy(b, d->f.name); b[NAMELEN - 9] = 0; strcat(b, "_"); strcat(b, n); before(w); strcpy(e, b); }
    about_f = &d->f; about_c = c; about_ev = i; about_m = NULL; open_handler(e, lang); about_f = NULL;
}
/* is this routine called by the form or one of its objects? Then what happens, in words, and the name of the event */
int design_event(const Form *f, const char *routine, int basic, char *text, char *event) {
    int k, i; for (k = -1; k < f->n; k++) { Ctl *c = k < 0 ? NULL : (Ctl *)&f->c[k]; for (i = 0; i < NEV; i++) if (ev[i].on & kind_of(f, c) && !strcmp(slot((Form *)f, c, ev[i].slot), routine)) {
        const char *x = basic ? ev[i].basic : ev[i].c; strcpy(event, ev[i].name); if (c) sprintf(text, "%s of %s_%s (%s): when %s.", ev[i].name, f->name, c->name, ct_name[c->type], ev[i].when); else sprintf(text, "%s of the form %s: when %s.", ev[i].name, f->name, ev[i].when); if (*x) sprintf(text + strlen(text), " Here %s.", x); return 1; } } return 0;
}
static Win *ev_win; static int ev_at[16], ev_n, ev_go;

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
    Design *d = w->d; char *b = malloc((MAXCTL + 2) * 50), *o = b; int i, k; if (!b) return; ev_win = w; o += sprintf(o, "The %s %s", d->f.kind == FM_DOCUMENT ? "document" : d->f.kind == FM_DESKTOP ? "background" : d->f.kind ? "dialog" : "window", d->f.name); for (i = 0; i < d->f.n; i++) o += sprintf(o, "\n%s (%s)", d->f.c[i].name, ct_name[d->f.c[i].type]); if (prj.nmenu) strcpy(o, "\nThe menu bar");
    ctl_set_text(&events_item, b); free(b); ctl_set(&events_item, d->sel + 1); ctl_set(&events_lang, 0); graf_mouse(BUSYBEE, NULL); ev_show(); graf_mouse(ARROW, NULL); ev_go = -1; form_modal(&frm_events); if (ev_go < 0) return; k = ctl_value(&events_item);
    if (k > d->f.n) { for (i = 0; i < prj.nmenu; i++) if (prj.menu[i].kind == P_ITEM && !ev_go--) { menu_code(i, ctl_value(&events_lang)); return; } return; } if (ev_go >= ev_n) return; if (d->sel != k - 1) { d->sel = k - 1; win_redraw(w); menus(); } go_event(w, ev_at[ev_go], ctl_value(&events_lang));
}
/* the routine for the object's main event: made if there is none yet */
void design_code(Win *w) {
    Design *d = w->d; Ctl *c = d->sel < 0 ? NULL : &d->f.c[d->sel]; int i, want = !c ? d->f.kind == FM_DOCUMENT ? 4 : 0 : c->type == P_CANVAS ? 2 : c->type == P_EDIT || c->type == P_LIST || (c->type >= P_COMBO && c->type < P_IMAGE);
    for (i = 0; i < NEV; i++) if (ev[i].on & kind_of(&d->f, c) && ev[i].slot == want) { go_event(w, i, 0); return; } design_props(w);
}
const char *design_save(Design *d) { const char *e = frm_save(&d->f, d->path); if (!e) d->dirty = 0; return e; }
/* ---- the structure: a line for each object, further in for what it lies in ---- */
static short tree_at[MAXCTL + 1]; static int ntree;
static void branch(const Design *d, int in, int deep, char **o) { int i; for (i = 0; i < d->f.n; i++) if (lies_on(&d->f, i) == in) { const Ctl *c = &d->f.c[i]; *o += sprintf(*o, "\n%*s%s (%s)", deep * 3, "", c->name, ct_name[c->type]); if (c->page) *o += sprintf(*o, ", page %d", c->page); tree_at[ntree++] = i; if (back(c) && deep < 10) branch(d, i, deep + 1, o); } }
void tree_twice(FORM *f, CONTROL *c) { (void)c; ctl_press(&tree_ok); (void)f; }
void design_tree(Win *w) {
    Design *d = w->d; char *b = malloc((MAXCTL + 1) * 90), *o = b; int r, i; if (!b) return; o += sprintf(o, "%s (%s)", d->f.name, d->f.kind == FM_DESKTOP ? "background" : d->f.kind == FM_DOCUMENT ? "document" : d->f.kind == FM_DIALOG ? "dialog" : "window"); tree_at[0] = -1; ntree = 1; branch(d, -1, 1, &o);
    ctl_set_text(&tree_list, b); free(b); for (i = 0; i < ntree; i++) if (tree_at[i] == d->sel) ctl_set(&tree_list, i); r = form_modal(&frm_tree); i = ctl_value(&tree_list); if (!r || i < 0 || i >= ntree) return;
    d->sel = tree_at[i]; if (d->sel >= 0 && d->f.c[d->sel].page) { int h = holder(&d->f, &d->f.c[d->sel]); if (h >= 0) d->at[h] = d->f.c[d->sel].page - 1; } win_redraw(w); menus(); if (r == &tree_props - frm_tree.ctl + 1) design_props(w);
}

/* ---- for the Inspector ---- */
enum { PR_NAME, PR_TEXT, PR_HINT, PR_GLASS, PR_X, PR_Y, PR_W, PR_H, PR_ACROSS, PR_DOWN, PR_TAG, PR_PAGE, PR_MAX, PR_DEFAULT, PR_CANCEL, PR_CLOSE, PR_DISABLED, PR_HIDDEN, PR_CHECKED, PR_BAR, PR_SMALL, PR_BARE, PR_SECRET, PR_N };
static const char *const pr_name[] = { "Name", "Text", "Hint", "See-through", "X", "Y", "Width", "Height", "Across", "Down", "Tag", "Page", "Max. letters", "Default", "Cancel", "Closes form", "Disabled", "Hidden", "Checked", "Window's bar", "Small pictures", "No frame", "For a password" };
enum { FR_NAME, FR_TITLE, FR_W, FR_H, FR_KIND, FR_TITLEBAR, FR_CLOSER, FR_FULL, FR_SIZE, FR_ICON, FR_RIGHT, FR_BOTTOM, FR_MODAL, FR_TOOL, FR_PLACE, FR_KEEP, FR_FILL, FR_PALETTE, FR_FILES, FR_GLASS, FR_N };
static const char *const fr_name[] = { "Name", "Title", "Width", "Height", "Kind", "Title bar", "Close box", "Full box", "Can be sized", "Icon box", "Scrolls down", "Scrolls across", "Modal", "Tool window", "Keeps place", "Keeps contents", "Fill", "Palette", "Files", "See-through" };
static const char *const kinds[] = { "window", "dialog", "document", "background" }, *const across_[] = { "left", "centre", "right", "stretch", "share" }, *const glass_[] = { "as usual", "yes", "no", "85 %", "70 %", "55 %", "40 %" }, *const down_[] = { "top", "middle", "bottom", "stretch", "share" };
static void see_through(int g, char *b) { if (g) { glass_say(g, b); if (g >= 10) strcat(b, " %"); } else strcpy(b, "as usual"); }
static int yes(char *v, int on) { strcpy(v, on ? "yes" : "no"); return IP_YES; }
int design_get(Win *w, int page, int i, char *v, const char **name) {
    Design *d = w->d; Form *f = &d->f; Ctl *c = d->sel < 0 ? NULL : &f->c[d->sel]; int ty = c ? c->type : 0; const char *dummy; if (!name) name = &dummy; *v = 0; if (i < 0) return 0;
    if (page) { if (i >= NEV) return -1; if (!(ev[i].on & kind_of(f, c))) return 0; *name = ev[i].name; strcpy(v, slot(f, c, ev[i].slot)); return IP_EVENT; }
    if (!c) {
        int p = form_parts(f), win = f->kind == FM_WINDOW || f->kind == FM_DIALOG; if (i >= FR_N) return -1; *name = fr_name[i];
        switch (i) {
        case FR_NAME: strcpy(v, f->name); return IP_TEXT; case FR_TITLE: strcpy(v, f->title); return f->kind == FM_DESKTOP ? 0 : IP_TEXT; case FR_W: sprintf(v, "%d", f->w); return IP_NUMBER; case FR_H: sprintf(v, "%d", f->h); return IP_NUMBER; case FR_KIND: strcpy(v, kinds[f->kind]); return IP_CHOICE;
        case FR_TITLEBAR: case FR_CLOSER: case FR_FULL: case FR_SIZE: case FR_ICON: case FR_RIGHT: case FR_BOTTOM: yes(v, p >> (i - FR_TITLEBAR) & 1); return win ? IP_YES : 0;
        case FR_MODAL: yes(v, f->block); return win ? IP_YES : 0; case FR_TOOL: yes(v, f->tool); return win ? IP_YES : 0; case FR_PLACE: yes(v, f->remember & 1); return f->kind == FM_DESKTOP ? 0 : IP_YES; case FR_KEEP: yes(v, f->remember & 2); return win ? IP_YES : 0;
        case FR_FILL: if (f->color || f->pattern) sprintf(v, "%d,%d", f->color, f->pattern); return IP_TEXT; case FR_PALETTE: strcpy(v, f->palette); return IP_TEXT; case FR_GLASS: see_through(f->glass, v); return f->kind == FM_DESKTOP ? 0 : IP_CHOICE; default: strcpy(v, f->files); return f->kind == FM_DOCUMENT ? IP_TEXT : 0;
        }
    }
    if (i >= PR_N) return -1; *name = pr_name[i];
    switch (i) {
    case PR_NAME: strcpy(v, c->name); return IP_TEXT; case PR_TEXT: sprintf(v, "%.90s", c->text); bars(v, '\n', '|'); if (ty == P_IMAGE) { *name = "Files"; return IP_FILE; } return IP_TEXT; case PR_HINT: strcpy(v, c->hint); return ty == P_BOX || ty == P_PAGES ? 0 : IP_TEXT; case PR_GLASS: see_through(c->glass, v); return ty == P_PAGES ? 0 : IP_CHOICE; case PR_X: sprintf(v, "%d", c->x); return IP_NUMBER; case PR_Y: sprintf(v, "%d", c->y); return IP_NUMBER; case PR_W: sprintf(v, "%d", c->w); return IP_NUMBER; case PR_H: sprintf(v, "%d", c->h); return IP_NUMBER;
    case PR_ACROSS: strcpy(v, across_[c->layout & 16 ? 4 : c->layout & 3]); return IP_CHOICE; case PR_DOWN: strcpy(v, down_[c->layout & 32 ? 4 : c->layout >> 2 & 3]); return IP_CHOICE; case PR_TAG: sprintf(v, "%ld", c->tag); return IP_NUMBER;
    case PR_PAGE: sprintf(v, "%d", c->page); return holder(f, c) >= 0 ? IP_NUMBER : 0; case PR_MAX: sprintf(v, "%d", c->max); if (ty == P_TOOLBAR) *name = "Columns"; return ty == P_EDIT || ty == P_COMBO || ty == P_TOOLBAR ? IP_NUMBER : 0;
    case PR_DEFAULT: yes(v, c->flags & P_DEFAULT); return ty == P_BUTTON ? IP_YES : 0; case PR_CANCEL: yes(v, c->flags & P_CANCEL); return ty == P_BUTTON ? IP_YES : 0; case PR_CLOSE: yes(v, c->flags & P_CLOSE); return ty == P_BUTTON ? IP_YES : 0;
    case PR_DISABLED: return yes(v, c->flags & P_DISABLED); case PR_HIDDEN: return yes(v, c->flags & P_HIDDEN); case PR_BAR: yes(v, c->flags & P_BAR); return ty == P_TABLE || ty == P_FILES || ty == P_GRID ? IP_YES : 0; case PR_SMALL: yes(v, c->flags & P_SMALL); return ty == P_TOOLBAR ? IP_YES : 0; case PR_BARE: yes(v, c->flags & P_SMALL); return ty == P_CANVAS ? IP_YES : 0; case PR_SECRET: yes(v, c->flags & P_SECRET); return ty == P_EDIT ? IP_YES : 0; default: yes(v, c->flags & P_CHECKED); return ty == P_CHECK || ty == P_RADIO ? IP_YES : 0;
    }
}
void design_choices(Win *w, int i, char *b) { const char *const *l = ((Design *)w->d)->sel < 0 ? i == FR_GLASS ? glass_ : kinds : i == PR_GLASS ? glass_ : i == PR_ACROSS ? across_ : down_; int k, n = l == kinds ? 4 : l == glass_ ? 7 : 5; *b = 0; for (k = 0; k < n; k++) { if (k) strcat(b, "\n"); strcat(b, l[k]); } }
static int which(const char *const *l, int n, const char *s) { int i; for (i = 0; i < n && strcmp(l[i], s); i++) ; return i < n ? i : 0; }
static void wants_glass(int g) { if (g && !(prj_has(&prj) & OP_GLASS)) { prj_want(&prj, OP_THEMES, 1); prj_want(&prj, OP_GLASS, 1); prj_dirty = 1; } }
static int wrong_name(void) { app_alert(1, "[1][A name is made of letters,|digits and _ and starts with|a letter.][ OK ]"); return 1; }
void design_set(Win *w, int page, int i, const char *s) {
    Design *d = w->d; Form *f = &d->f; Ctl *c = d->sel < 0 ? NULL : &f->c[d->sel]; char old[100]; int k = design_get(w, page, i, old, NULL), n = atoi(s), on = !strcmp(s, "yes"), z; if (k <= 0 || !strcmp(old, s)) return; if (n < 0) n = 0; if (n > 2000) n = 2000;
    if (page) { if (*s && !is_name(s) && wrong_name()) return; before(w); strcpy(slot(f, c, ev[i].slot), s); win_redraw(w); return; }
    if (i == 0 && !is_name(s) && wrong_name()) return; if (c && i == PR_NAME && named(f, s, d->sel)) { app_alert(1, "[1][Another object of this form|has that name.][OK]"); return; }
    if (c ? i == PR_X || i == PR_Y || i == PR_W || i == PR_H || i == PR_TAG || i == PR_PAGE || i == PR_MAX : i == FR_W || i == FR_H) if (!is_number(s, !c || i < PR_TAG, c && i == PR_TAG)) { wrong_number(c ? pr_name[i] : fr_name[i]); return; }
    if (!c && i == FR_FILL && !is_fill(s)) { app_alert(1, "[1][Fill is a colour and a pattern,|for example  11,7][OK]"); return; }
    before(w);
    if (!c) switch (i) {
    case FR_NAME: sprintf(f->name, "%.8s", s); break; case FR_TITLE: sprintf(f->title, "%.39s", s); break; case FR_W: f->w = snap(n < 48 ? 48 : n); for (z = 0; z < f->n; z++) inside(f, &f->c[z]); break; case FR_H: f->h = snap(n < 32 ? 32 : n); for (z = 0; z < f->n; z++) inside(f, &f->c[z]); break;
    case FR_KIND: f->kind = which(kinds, 4, s); if (f->kind > FM_DIALOG) f->parts = f->block = 0; break; case FR_TITLEBAR: case FR_CLOSER: case FR_FULL: case FR_SIZE: case FR_ICON: case FR_RIGHT: case FR_BOTTOM: { int p = form_parts(f), bit = 1 << (i - FR_TITLEBAR); if (bit == PT_SIZE) bit |= PT_FULL; p = on ? p | bit : p & ~bit; if (bit == PT_TITLE && !on) p &= ~(PT_CLOSE | PT_FULL | PT_ICON); if (p & (PT_CLOSE | PT_FULL | PT_ICON)) p |= PT_TITLE; f->sizable = (p & PT_SIZE) != 0; f->parts = 0; if (p != form_parts(f)) f->parts = p | PT_SET; break; }
    case FR_MODAL: f->block = on; break; case FR_TOOL: f->tool = on; break; case FR_PLACE: f->remember = (f->remember & 2) | on; break; case FR_KEEP: f->remember = (f->remember & 1) | on << 1; break;
    case FR_FILL: { const char *q = strchr(s, ','); f->color = n & 15; f->pattern = q ? atoi(q + 1) & 7 : *s ? 7 : 0; break; } case FR_PALETTE: sprintf(f->palette, "%.13s", s); break; case FR_FILES: sprintf(f->files, "%.13s", s); break; case FR_GLASS: f->glass = glass_of(s); wants_glass(f->glass); break;
    } else switch (i) {
    case PR_NAME: strcpy(c->name, s); break; case PR_TEXT: if (strlen(c->text) > 78) { app_say("This text is longer than there is room for here. Please change it in the .FRM file, with another editor."); break; } sprintf(c->text, "%.78s", s); if (c->type == P_LIST || c->type == P_COMBO || PAGED(c->type) || c->type >= P_IMAGE) bars(c->text, '|', '\n'); if (c->type == P_IMAGE) forget(); break;
    case PR_GLASS: c->glass = glass_of(s); wants_glass(c->glass); break;
    case PR_HINT: sprintf(c->hint, "%.90s", s); if (*s && !(prj_has(&prj) & OP_HINTS)) { prj_want(&prj, OP_HINTS, 1); prj_dirty = 1; } break;
    case PR_X: shift(d, d->sel, n, c->y); break; case PR_Y: shift(d, d->sel, c->x, n); break; case PR_W: c->w = n < 8 ? 8 : n; inside(f, c); break; case PR_H: c->h = n < 8 ? 8 : n; inside(f, c); break;
    case PR_ACROSS: z = which(across_, 5, s); c->layout = (c->layout & 44) | (z == 4 ? 16 : z); break; case PR_DOWN: z = which(down_, 5, s); c->layout = (c->layout & 19) | (z == 4 ? 32 : z << 2); break; case PR_TAG: c->tag = atol(s); break; case PR_PAGE: c->page = n; break; case PR_MAX: c->max = n; break;
    default: { static const short bit[] = { P_DEFAULT, P_CANCEL, P_CLOSE, P_DISABLED, P_HIDDEN, P_CHECKED, P_BAR, P_SMALL, P_SMALL, P_SECRET }; int b = bit[i - PR_DEFAULT]; if (b == P_DEFAULT && on) for (z = 0; z < f->n; z++) f->c[z].flags &= ~P_DEFAULT; c->flags = on ? c->flags | b : c->flags & ~b; }
    }
    win_title(w); win_sliders(w); win_redraw(w);
}
void design_go(Win *w, int i) { go_event(w, i, 0); }
void design_items(Win *w, char *b, int max) { Design *d = w->d; char *o = b; int i; o += sprintf(o, "%s: the form", d->f.name); for (i = 0; i < d->f.n && o - b < max - 60; i++) o += sprintf(o, "\n%s: %s", d->f.c[i].name, ct_name[d->f.c[i].type]); }
