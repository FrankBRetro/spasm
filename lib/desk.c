/* The background of the screen, and icons: see icon.h. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * A program gives the AES a tree of objects, and the AES draws it, also while other programs run. Pictures are G_IMAGE objects,
 * one on the other for each colour, so that none of our code runs then; only if the form has a Draw routine it is called. */
#include <formlow.h>
#include <icon.h>
#include <image.h>
#include <drag.h>
#include <tos.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
typedef struct { void *data; short wb, hl, x, y, color; } BITBLK_;
typedef struct { long code, parm; } USERBLK_;
#define CAPTION 20
typedef struct ICON { char *caption, *note, shown[CAPTION + 1];         /* shown: a long one is cut */
    const PICTURE *pic, *sel; IMAGE *own, *own_sel; } ICON;
typedef struct MORE { CONTROL c; struct MORE *next; } MORE;       /* icons made while the program runs */
int (*_desk_quick)(void); static MORE *more; static OBJECT *tree; static BITBLK_ *blk; static TEDINFO *ted; static USERBLK_ user; static CONTROL **who; static int dirty, whole, active, shown; static GRECT spoilt;
static short old_pal[16][3]; static int have_pal, pal_on; static int me = -1;
#define EACH_(f, c) for ((c) = first(f); (c); (c) = after((f), (c)))
#define I(c) ((ICON *)(c)->data)
static CONTROL *of_more(FORM *f, MORE *m) { while (m && m->c.form != f) m = m->next; return m ? &m->c : NULL; }
static CONTROL *first(FORM *f) { return f->n ? f->ctl : of_more(f, more); }
static CONTROL *after(FORM *f, CONTROL *c) { if (c >= f->ctl && c < f->ctl + f->n) return c + 1 < f->ctl + f->n ? c + 1 : of_more(f, more); return of_more(f, ((MORE *)c)->next); }
static char *copy(const char *s, int n) { char *p = malloc(n + 1); if (p) { memcpy(p, s, n); p[n] = 0; } return p; }

/* ---- an icon ---- */
static IMAGE *look(CONTROL *c, int picked) {
    ICON *i = I(c); const PICTURE *const *t = c->picture; int v = c->value < 0 ? 0 : c->value; if (!i) return NULL; if (i->own) return picked && i->own_sel ? i->own_sel : i->own; if (i->pic) return picked && i->sel ? _picture(i->sel) : _picture(i->pic);
    if (!t) return NULL; { int n = 0; while (t[n*2]) n++; if (v >= n) v = n ? n - 1 : 0; if (!n) return NULL; } return picked && t[v*2+1] ? _picture(t[v*2+1]) : _picture(t[v*2]);
}
static int has_own(CONTROL *c) { ICON *i = I(c); const PICTURE *const *t = c->picture; int v = c->value < 0 ? 0 : c->value, n = 0; if (i->own) return i->own_sel != NULL; if (i->pic) return i->sel != NULL; if (!t) return 0; while (t[n*2]) n++; if (v >= n) v = n ? n - 1 : 0; return n && t[v*2+1] != NULL; }
/* where it is, below the place that the designer gave it; r: all of it, p: the picture */
static void spot(CONTROL *c, GRECT *r, GRECT *p) {
    IMAGE *im = look(c, 0); int w = im ? im->w : 0, h = im ? im->h : 0, t = I(c) && *I(c)->shown ? strlen(I(c)->shown) * 6 + 4 : 0; GRECT b; ctl_rect(c, &b); r->w = w > t ? w : t; r->h = h + (t ? 10 : 0); r->x = b.x + (b.w - r->w) / 2; r->y = b.y; if (r->w < 8) r->w = 8; if (r->h < 8) r->h = 8; if (c->form->kind == FK_DESKTOP && (c->layout & 12) == AT_BOTTOM && r->h > b.h) r->y = b.y + b.h - r->h; p->x = r->x + (r->w - w) / 2; p->y = r->y; p->w = w; p->h = h;
}
static void cut(ICON *i) { sprintf(i->shown, strlen(i->caption) > CAPTION ? "%.17s..." : "%s", i->caption); }
static void set_text(CONTROL *c, const char *s) {       /* "caption", or "caption\nfile>picked\nfile..." */
    ICON *i = I(c); int n = strcspn(s, "\n"); char *t; if (!i) return; t = copy(s, n); if (t) { free(i->caption); i->caption = t; cut(i); } if (!s[n]) return;
    image_free(i->own); image_free(i->own_sel); i->own = i->own_sel = NULL; i->pic = i->sel = NULL; c->picture = NULL; s += n + 1; n = strcspn(s, ">\n"); i->own = _picture_file(s, n); if (s[n] == '>') { s += n + 1; i->own_sel = _picture_file(s, strcspn(s, "\n")); }
}
static void make(CONTROL *c) { int n = strcspn(c->text, "\n"); ICON *i = calloc(1, sizeof(ICON)); c->data = i; if (i) { i->caption = copy(c->text, n); i->note = copy("", 0); if (!i->caption || !i->note) { free(i); c->data = NULL; } else cut(i); } }
static void unmake(CONTROL *c) { ICON *i = I(c); if (!i) return; free(i->caption); free(i->note); image_free(i->own); image_free(i->own_sel); free(i); c->data = NULL; }
int icon_picked(CONTROL *c) { return (c->flags & CF_PICKED) != 0; }
const char *icon_note(CONTROL *c) { return I(c) ? I(c)->note : ""; }
void icon_set_note(CONTROL *c, const char *s) { char *p; if (!I(c) || (p = copy(s, strlen(s))) == NULL) return; free(I(c)->note); I(c)->note = p; }
void icon_picture(CONTROL *c, const PICTURE *n, const PICTURE *s) { if (!I(c)) return; image_free(I(c)->own); image_free(I(c)->own_sel); I(c)->own = I(c)->own_sel = NULL; I(c)->pic = n; I(c)->sel = s; ctl_redraw(c); }
CONTROL *icon_next(FORM *f, CONTROL *c) { for (c = c ? after(f, c) : first(f); c; c = after(f, c)) if (c->type == CT_ICON && !(c->flags & CF_HIDDEN)) return c; return NULL; }
CONTROL *icon_find(FORM *f, const char *note) { CONTROL *c; for (c = icon_next(f, NULL); c; c = icon_next(f, c)) if (!stricmp(icon_note(c), note)) return c; return NULL; }
static void repaint(const GRECT *r);
void icon_pick(CONTROL *c, int on) {
    GRECT r, p; int o = c->ob; if (icon_picked(c) == (on != 0)) return; if (on) c->flags |= CF_PICKED; else c->flags &= ~CF_PICKED; if (c->form->kind != FK_DESKTOP) { ctl_redraw(c); return; } if (c->form != _desk_form || !tree || !o) return;
    if (has_own(c) || dirty) { ctl_redraw(c); return; } { int k; for (k = tree[o].ob_head; k > 0 && k != o; k = tree[k].ob_next) { if (tree[k].ob_type == G_BOXTEXT) ((TEDINFO *)tree[k].ob_spec)->te_color = on ? 0x01F1 : 0x01F0 | 0x100; else if (tree[k].ob_state & 0x4000) { if (on) tree[k].ob_flags &= ~OF_HIDETREE; else tree[k].ob_flags |= OF_HIDETREE; } } } spot(c, &r, &p); repaint(&r);
}
static void unpick(FORM *f, CONTROL *but) { CONTROL *c; for (c = icon_next(f, NULL); c; c = icon_next(f, c)) if (c != but && icon_picked(c)) { icon_pick(c, 0); if (c->change) c->change(f, c); } }

/* dragging takes all that are picked */
static void dragged(CONTROL *c) {
    FORM *f = c->form; CONTROL *i; GRECT r, p, all; int n = 0, len = 1; short x0, y0, x, y, b, k; char *t, *q; for (i = icon_next(f, NULL); i; i = icon_next(f, i)) if (icon_picked(i)) { const char *s = *icon_note(i) ? icon_note(i) : I(i)->caption; len += strlen(s) + 1; spot(i, &r, &p); if (!n++) all = r; else { int x2 = all.x + all.w > r.x + r.w ? all.x + all.w : r.x + r.w, y2 = all.y + all.h > r.y + r.h ? all.y + all.h : r.y + r.h; if (r.x < all.x) all.x = r.x; if (r.y < all.y) all.y = r.y; all.w = x2 - all.x; all.h = y2 - all.y; } }
    if (!n || (t = q = malloc(len)) == NULL) return; *q = 0; for (i = icon_next(f, NULL); i; i = icon_next(f, i)) if (icon_picked(i)) { if (q > t) *q++ = '\n'; strcpy(q, *icon_note(i) ? icon_note(i) : I(i)->caption); q += strlen(q); }
    x0 = _click_x; y0 = _click_y; { HANDLER h = f->drop; int r_; if (f->kind == FK_DESKTOP) f->drop = NULL; r_ = drag_start(c, t, &all); if (f->kind == FK_DESKTOP) f->drop = h; free(t); if (r_ != 0) return; } graf_mkstate(&x, &y, &b, &k); if (f->kind != FK_DESKTOP || wind_find(x, y)) return;
    { CONTROL *on = NULL; desk_hook(DESK_LOOK, f, NULL, &on); if (on && on != c && !icon_picked(on)) return; } for (i = icon_next(f, NULL); i; i = icon_next(f, i)) if (icon_picked(i)) ctl_move(i, i->x + (x - x0) * 8 / app_cw, i->y + (y - y0) * 16 / app_ch);        /* moved on the background */
}
static void clicked(CONTROL *c, int n, int ks) {
    FORM *f = c->form; short x, y, b, k; int was = icon_picked(c); if (ks & 3) icon_pick(c, !was); else if (!was) { unpick(f, c); icon_pick(c, 1); } if (icon_picked(c) != was && c->change) c->change(f, c); if (n > 1) { if (!icon_picked(c)) icon_pick(c, 1); if (c->click) c->click(f, c); return; }
    graf_mkstate(&x, &y, &b, &k); if (b & 1 && icon_picked(c)) dragged(c);
}
long _icon_object(CONTROL *c, int what, void *p) {
    GRECT r, q; ICON *i = I(c); IMAGE *im; int on = icon_picked(c); (void)p;
    switch (what) {
    case O_MAKE: make(c); break; case O_FREE: unmake(c); break; case O_TEXT: set_text(c, p); break; case O_GET: return (long)(i ? i->caption : ""); case O_CLICK: clicked(c, c->form->clicks, _form_shift); break;
    case O_DRAW: if (!i) break; spot(c, &r, &q); im = look(c, on); if (im) { _image_outline(im); _image_icon(im, q.x, q.y, on && !has_own(c)); }
        if (*i->caption) { short cw, ch, bw, bh; int w = strlen(i->caption) * 6; q.x = r.x + (r.w - w) / 2 - 2; q.y = r.y + r.h - 9; q.w = w + 4; q.h = 9; if (on) { vsf_color(app_vdi, 1); vsf_interior(app_vdi, 1); vr_recfl(app_vdi, &q); } vst_font(app_vdi, 1); vst_height(app_vdi, 4, &cw, &ch, &bw, &bh); vswr_mode(app_vdi, 2); vst_color(app_vdi, on ? 0 : 1); v_gtextn(app_vdi, q.x + 2, q.y + 1, i->caption, strlen(i->caption)); vst_color(app_vdi, 1); vst_height(app_vdi, app_th == 8 ? 6 : app_th * 13 / 16, NULL, NULL, NULL, NULL); } break;
    }
    return 0;
}

/* ---- the tree that the AES draws ---- */
void _desk_paint(short *pb) { FORM *f = _desk_form; GRECT c; if (!f || !f->draw) return; c.x = pb[9]; c.y = pb[10]; c.w = pb[11]; c.h = pb[12]; if (c.w <= 0 || c.h <= 0) return; _draw_begin(pb[5], pb[6], &c); f->draw(f, NULL); _draw_end(); }
void _desk_glue(void);
static void obj(int o, int type, int flags, long spec, int x, int y, int w, int h) { OBJECT *t = &tree[o]; t->ob_next = t->ob_head = t->ob_tail = -1; t->ob_type = type; t->ob_flags = flags; t->ob_state = 0; t->ob_spec = spec; t->ob_x = x; t->ob_y = y; t->ob_width = w; t->ob_height = h; }
static void add(int parent, int o) { tree[o].ob_next = parent; if (tree[parent].ob_tail < 0) tree[parent].ob_head = o; else tree[tree[parent].ob_tail].ob_next = o; tree[parent].ob_tail = o; }
static int layers(IMAGE *im, int parent, int o, int x, int y, int *b, int dark) {
    int i; _image_outline(im); for (i = -1; i < im->n + dark; i++) { BITBLK_ *k = &blk[(*b)++]; k->data = i < 0 ? im->mask : i == im->n ? im->dark : im->bits[i]; k->wb = im->words * 2; k->hl = im->h; k->x = k->y = 0; k->color = i < 0 ? 0 : i == im->n ? 1 : im->pen[i]; if (!k->data) continue; obj(o, G_IMAGE, 0, (long)k, x, y, im->words * 16, im->h); add(parent, o); if (i == im->n) tree[o].ob_state = 0x4000; o++; } return o;
}
/* ---- a picture behind everything ---- made as wide as the screen, so that the AES has few objects to draw */
static IMAGE *wall; static int wall_how; static void *wall_pal; static void palette(FORM *f, int on);
static IMAGE *fitted(const IMAGE *s, int w, int h, int stretch) {
    IMAGE *d = calloc(1, sizeof(IMAGE)); int k, x, y, *from; if (!d) return NULL; d->w = w; d->h = h; d->words = (w + 15) / 16; d->n = s->n; from = malloc(w * sizeof(int));
    for (k = 0; k < s->n; k++) { d->pen[k] = s->pen[k]; d->bits[k] = calloc(h, d->words * 2L); if (!d->bits[k] || !from) { free(from); image_free(d); return NULL; } }
    for (x = 0; x < w; x++) from[x] = stretch ? (int)((long)x * s->w / w) : x % s->w;
    for (k = 0; k < s->n; k++) for (y = 0; y < h; y++) {
        const unsigned char *a = (const unsigned char *)s->bits[k] + (stretch ? (long)y * s->h / h : y % s->h) * s->words * 2; unsigned char *b = (unsigned char *)d->bits[k] + (long)y * d->words * 2;
        if (!stretch && !(s->w & 7)) { int n = s->w >> 3; for (x = 0; x < (w + 7) >> 3; x++) b[x] = a[x % n]; } else for (x = 0; x < w; x++) if (a[from[x] >> 3] & 128 >> (from[x] & 7)) b[x >> 3] |= 128 >> (x & 7);
    }
    free(from); return d;
}
int desk_picture(FORM *f, const char *path, int how) {
    IMAGE *im = NULL, *d; GRECT r; long *pal = NULL; if (*path) {
        im = image_load(path); if (!im) return 0; wind_rect(0, WF_WORKXYWH, &r); 
        if ((how & 3) == DESK_CENTRED) d = im; else { int all = (how & 3) == DESK_STRETCHED, h = all ? r.h : im->h; while (!all && h < 64) h += im->h; d = fitted(im, r.w, h, all); image_free(im); if (!d) return 0; }
        im = d;
    }
    if (*path && how & DESK_COLOURS) { long h = Fopen(path, 0), n; if (h >= 0) { n = Fseek(0, h, 2); Fseek(0, h, 0); pal = calloc(1, n + 5); if (pal && Fread(h, n, pal + 1) == n) *pal = n; Fclose(h); } }
    if (wall_pal) { palette(f, 0); f->palette = NULL; free(wall_pal); wall_pal = NULL; } if (pal) { wall_pal = pal; f->palette = pal; palette(f, active); }
    image_free(wall); wall = im; wall_how = how & 3; form_redraw(f); return 1;
}
static void area(FORM *f, GRECT *d) { wind_rect(0, WF_WORKXYWH, d); f->ex = d->w - f->w * app_cw / 8; f->ey = d->h - f->h * app_ch / 16; if (f->ex < 0) f->ex = 0; if (f->ey < 0) f->ey = 0; }
static void place(CONTROL *c, GRECT *r) {                /* on the screen */
    FORM *f = c->form; GRECT d; int l = c->layout; area(f, &d); r->x = d.x + c->x * app_cw / 8; r->y = d.y + c->y * app_ch / 16; r->w = c->w * app_cw / 8; r->h = c->h * app_ch / 16;
    switch (l & 3) { case AT_CENTRE: r->x += f->ex / 2; break; case AT_RIGHT: r->x += f->ex; break; case WIDER: r->w += f->ex; } switch (l & 12) { case AT_MIDDLE: r->y += f->ey / 2; break; case AT_BOTTOM: r->y += f->ey; break; case HIGHER: r->h += f->ey; }
}
static int build(FORM *f) {
    CONTROL *c; int n = 2, nb = 1, nt = 1, o, b = 0, t = 0; GRECT d, r, p; OBJECT *ot = tree; BITBLK_ *ob = blk; TEDINFO *ote = ted; CONTROL **ow = who; int color = f->color, pat = f->pattern;
    EACH_(f, c) { IMAGE *im = c->type == CT_IMAGE ? _image_of(c) : c->type == CT_ICON ? look(c, icon_picked(c)) : NULL; n += 3; nt++; if (im) { n += im->n + 3; nb += im->n + 3; } }
    if (wall) { int m = (wall->n + 2) * (wall_how == DESK_TILED ? 1 + 2000 / wall->h : 1); n += m; nb += m; }
    tree = calloc(n, sizeof(OBJECT)); blk = calloc(nb, sizeof(BITBLK_)); ted = calloc(nt, sizeof(TEDINFO)); who = calloc(n, sizeof(CONTROL *)); if (!tree || !blk || !ted || !who) { free(tree); free(blk); free(ted); free(who); tree = ot; blk = ob; ted = ote; who = ow; return 0; }
    area(f, &d); if (!color && !pat) { color = app_colours >= 16 ? 3 : 1; pat = 4; } obj(0, G_BOX, 0, 0x1100L | (pat && pat < 8 ? pat : 7) << 4 | color, d.x, d.y, d.w, d.h); o = 1;
    if (wall) {
        int mid = wall_how == DESK_CENTRED, x = mid ? (d.w - wall->w) / 2 : 0, y = mid ? (d.h - wall->h) / 2 : 0, k; if (!mid) tree->ob_spec = 0x1170;
        else { obj(o, G_BOX, 0, 0x1170, x < 0 ? 0 : x, y < 0 ? 0 : y, x < 0 ? d.w : wall->w, y < 0 ? d.h : wall->h); add(0, o); o++; }
        do { for (k = 0; k < wall->n; k++) { BITBLK_ *q = &blk[b++]; q->data = wall->bits[k]; q->wb = wall->words * 2; q->hl = wall->h; if (y + q->hl > d.h && !mid) q->hl = d.h - y; q->color = wall->pen[k]; obj(o, G_IMAGE, 0, (long)q, x, y, wall->words * 16, q->hl); add(0, o); o++; } y += wall->h; } while (wall_how == DESK_TILED && y < d.h);
    }
    if (f->draw) { user.code = (long)_desk_glue; user.parm = 0; obj(o, G_USERDEF, 0, (long)&user, 0, 0, d.w, d.h); add(0, o); o++; }
    EACH_(f, c) {
        IMAGE *im; c->ob = 0; if (c->flags & CF_HIDDEN || c->page) continue;
        if (c->type == CT_LABEL) { place(c, &r); obj(o, G_STRING, 0, (long)c->text, r.x - d.x, r.y - d.y, r.w, r.h); add(0, o); who[o] = c; c->ob = o++; }
        if (c->type == CT_IMAGE && (im = _image_of(c)) != NULL) { int top = o; place(c, &r); obj(o, G_IBOX, 0, 0, r.x - d.x + (r.w - im->w) / 2, r.y - d.y + (r.h - im->h) / 2, im->w, im->h); add(0, o); c->ob = o++; if (o) { obj(o, G_BOX, 0, 0x1170, 0, 0, im->w, im->h); add(top, o); o++; } o = layers(im, top, o, 0, 0, &b, 0); }
        if (c->type == CT_ICON && I(c)) {
            int top = o, on = icon_picked(c), own = has_own(c); TEDINFO *e; spot(c, &r, &p); im = look(c, on); obj(o, G_IBOX, 0, 0, r.x - d.x, r.y - d.y, r.w, r.h); add(0, o); c->ob = o++; if (im) { o = layers(im, top, o, p.x - r.x, 0, &b, !own); if (!own && !on && tree[o-1].ob_state & 0x4000) tree[o-1].ob_flags |= OF_HIDETREE; }
            if (*I(c)->shown) { int w = strlen(I(c)->shown) * 6 + 4; e = &ted[t++]; e->te_ptext = I(c)->shown; e->te_ptmplt = e->te_pvalid = ""; e->te_font = 5; e->te_just = 2; e->te_color = on ? 0x01F1 : 0x01F0 | 0x100; e->te_thickness = 0; e->te_txtlen = strlen(I(c)->shown) + 1; e->te_tmplen = 1; obj(o, G_BOXTEXT, 0, (long)e, (r.w - w) / 2, r.h - 9, w, 9); add(top, o); o++; }
        }
    }
    tree[o-1].ob_flags |= OF_LASTOB; f->tree = tree; wind_set(0, WF_NEWDESK, (long)tree >> 16, (int)((long)tree & 0xffff), 0, 0); free(ot); free(ob); free(ote); free(ow); return 1;
}
/* now, where no window is in front; only if the background is ours at the moment */
static void repaint(const GRECT *a) { GRECT r; if (!active || !tree) return; wind_update(BEG_UPDATE); graf_mouse(M_OFF, NULL); wind_rect(0, WF_FIRSTXYWH, &r); while (r.w && r.h) { if (rc_intersect(a, &r)) objc_draw(tree, 0, 8, &r); wind_rect(0, WF_NEXTXYWH, &r); } graf_mouse(M_ON, NULL); wind_update(END_UPDATE); }
static void spoil(const GRECT *r) { int x2, y2; if (!dirty) { spoilt = *r; dirty = 1; return; } x2 = spoilt.x + spoilt.w > r->x + r->w ? spoilt.x + spoilt.w : r->x + r->w; y2 = spoilt.y + spoilt.h > r->y + r->h ? spoilt.y + spoilt.h : r->y + r->h; if (r->x < spoilt.x) spoilt.x = r->x; if (r->y < spoilt.y) spoilt.y = r->y; spoilt.w = x2 - spoilt.x; spoilt.h = y2 - spoilt.y; }
static void changed(CONTROL *c) {                /* where it was, and where it is; done before the next event */
    GRECT r, p; if (!c) { whole = dirty = 1; return; } if (tree && c->ob) { OBJECT *o = &tree[c->ob]; r.x = tree->ob_x + o->ob_x - 1; r.y = tree->ob_y + o->ob_y - 1; r.w = o->ob_width + 2; r.h = o->ob_height + 2; spoil(&r); } if (c->type == CT_ICON && I(c)) spot(c, &r, &p); else ctl_rect(c, &r); r.x--; r.y--; r.w += 2; r.h += 2; spoil(&r);
}

/* ---- colours: those of a picture, while the program is in front ---- */
static const short (*own_rgb)[3];
static void palette(FORM *f, int on) {
    const unsigned char *p = f->palette; int i, k, n, light = 0, dark = 0; long l = -1, m = 0x7fffffff; if (!p && own_rgb && on != pal_on && app_colours >= 4 && app_colours <= 256) { short v[3]; n = app_colours < 16 ? app_colours : 16; for (i = 0; i < n; i++) { if (on && !have_pal) vq_color(app_vdi, i, 0, old_pal[i]); for (k = 0; k < 3; k++) v[k] = on ? own_rgb[i][k] : old_pal[i][k]; vs_color(app_vdi, i, v); } if (on) have_pal = 1; pal_on = on; return; } if (!p || on == pal_on || app_colours < 4 || app_colours > 256) return; n = app_colours < 16 ? app_colours : 16;
    if (on) { short c[16][3], v[3]; int head = p[6] << 8 | p[7], np = 1 << (p[8] << 8 | p[9]), pen = 2; p += 4; if (memcmp(p + 16, "XIMG", 4) || head < 11 + 3 * np) return; if (np > n) np = n; for (i = 0; i < np; i++) { long s; for (k = 0; k < 3; k++) c[i][k] = p[22+i*6+k*2] << 8 | p[23+i*6+k*2]; s = c[i][0] * 3L + c[i][1] * 5L + c[i][2] * 2L; if (s > l) { l = s; light = i; } if (s < m) { m = s; dark = i; } }
        if (!have_pal) { have_pal = 1; for (i = 0; i < n; i++) vq_color(app_vdi, i, 0, old_pal[i]); } for (i = 0; i < np; i++) { for (k = 0; k < 3; k++) v[k] = c[i][k]; vs_color(app_vdi, i == light ? 0 : i == dark ? 1 : pen++, v); } }
    else for (i = 0; i < n && have_pal; i++) vs_color(app_vdi, i, old_pal[i]);
    pal_on = on;
}
static int in_front(void) { if (aes_version < 0x400 || aes_count == 1) return 1; if (me < 0) me = aes_info(2); { int id = menu_bar(NULL, -1); return id < 0 || id == me; } }

int _desk_event(int what, FORM *f, CONTROL *c, void *p) {
    GRECT r, d, q;
    switch (what) {
    case DESK_SHOW: if (_desk_form == f) { changed(NULL); return 1; } if (_desk_form) desk_hook(DESK_CLOSE, _desk_form, NULL, NULL); _desk_form = f; active = in_front(); palette(f, active); if (!build(f)) { _desk_form = NULL; return 0; } shown = 1; whole = dirty = 1; if (f->open) f->open(f, NULL); return 1;
    case DESK_CLOSE: if (f->close) { HANDLER h = f->close; f->tag = 0; h(f, NULL); } palette(f, 0); have_pal = 0; _desk_form = NULL; wind_set(0, WF_NEWDESK, 0, 0, 0, 0); wind_rect(0, WF_WORKXYWH, &d); form_dial(FMD_FINISH, &d); free(tree); free(blk); free(ted); free(who); tree = NULL; blk = NULL; ted = NULL; who = NULL; f->tree = NULL; dirty = whole = 0; return 1;
    case DESK_CHANGED: changed(c); return 1;
    case DESK_RECT: place(c, p); return 1;
    case DESK_LOOK: { short x, y, b, k; CONTROL *hit = NULL; graf_mkstate(&x, &y, &b, &k); r.x = x; r.y = y; r.w = r.h = 1; EACH_(f, c) { if (c->flags & CF_HIDDEN || !c->ob) continue; if (c->type == CT_ICON) spot(c, &q, &d); else ctl_rect(c, &q); d = r; if (rc_intersect(&q, &d)) hit = c; } *(CONTROL **)p = hit; return 1; }
    case DESK_RUN: { int now = in_front(); if (now != active) { active = now; palette(f, now); } if (dirty) { d = spoilt; if (whole) wind_rect(0, WF_WORKXYWH, &d); wind_rect(0, WF_WORKXYWH, &r); if (build(f) && active && rc_intersect(&r, &d)) form_dial(FMD_FINISH, &d); dirty = whole = 0; } return 1; }
    case DESK_CLICK: { short *at = p, x, y, b, k, w, h; GRECT s; CONTROL *hit = NULL; s.x = at[0]; s.y = at[1]; s.w = s.h = 1; EACH_(f, c) { if (c->flags & CF_HIDDEN || !c->ob) continue; if (c->type == CT_ICON) spot(c, &q, &d); else ctl_rect(c, &q); d = s; if (rc_intersect(&q, &d)) hit = c; }
        wind_rect(0, WF_WORKXYWH, &d); f->clicks = at[2]; f->x = at[0] - d.x; f->y = at[1] - d.y; if (hit && hit->type == CT_ICON) { clicked(hit, at[2], at[3]); return 1; } if (hit && hit->click) { ctl_rect(hit, &q); f->x = at[0] - q.x; f->y = at[1] - q.y; hit->click(f, hit); return 1; }
        if (!(at[3] & 3)) unpick(f, NULL); graf_mkstate(&x, &y, &b, &k); if (b & 1 && at[2] == 1 && icon_next(f, NULL)) { wind_update(BEG_MCTRL); graf_rubberbox(at[0], at[1], 1, 1, &w, &h); wind_update(END_MCTRL); if (w > 3 || h > 3) { s.w = w; s.h = h; for (c = icon_next(f, NULL); c; c = icon_next(f, c)) { spot(c, &q, &d); d = s; if (rc_intersect(&q, &d) && !icon_picked(c)) { icon_pick(c, 1); if (c->change) c->change(f, c); } } return 1; } }
        if (f->click) f->click(f, NULL); return 1; }
    }
    return 0;
}
void desk_colours(FORM *f, const short (*rgb)[3]) { palette(f, 0); own_rgb = rgb; have_pal = 0; palette(f, in_front()); _pictures_again(); if (f == _desk_form) form_redraw(f); }
void desk_fill(FORM *f, int color, int pattern) { f->color = color; f->pattern = pattern; form_redraw(f); }

/* ---- icons made by the program ---- */
/* icons are always 32 pixels high, so with a low font they need more of the font's lines */
static int apart(void) { int n = (48 * 16 + app_ch - 1) / app_ch; return n < 64 ? 64 : n; }
static int free_at(FORM *f, CONTROL *me_, int x, int y) { CONTROL *c; for (c = icon_next(f, NULL); c; c = icon_next(f, c)) if (c != me_ && abs(c->x - x) < 80 && abs(c->y - y) < apart() - 8) return 0; return 1; }
static void settle(FORM *f, CONTROL *c) { GRECT d; int x, y, h, w; wind_rect(0, WF_WORKXYWH, &d); w = d.w * 8 / app_cw; h = d.h * 16 / app_ch; for (x = 8; x < w - 72; x += 88) for (y = 8; y < h - apart() + 8; y += apart()) if (free_at(f, c, x, y)) { c->x = x; c->y = y; return; } c->x = c->y = 8; }
CONTROL *icon_add(CONTROL *like, const char *caption, int x, int y) {
    MORE *m = calloc(1, sizeof(MORE)), **p; CONTROL *c; if (!m) return NULL; c = &m->c; *c = *like; c->flags &= ~(CF_HIDDEN | CF_PICKED); c->flags &= 0x3fff; c->layout = 0; c->data = NULL; c->ob = 0; make(c); if (!I(c)) { free(m); return NULL; } if (I(like)) { I(c)->pic = I(like)->pic; I(c)->sel = I(like)->sel; } set_text(c, caption); c->w = 72; c->h = 48; c->x = x; c->y = y; if (x < 0 || y < 0) settle(c->form, c); for (p = &more; *p; p = &(*p)->next) ; *p = m; changed(c); return c;
}
void icon_remove(CONTROL *c) { MORE **p, *m; for (p = &more; (m = *p) != NULL && &m->c != c; p = &m->next) ; if (!m) { ctl_hide(c, 1); return; } changed(c); *p = m->next; if (tree && who) { int o = c->ob; if (o) tree[o].ob_flags |= OF_HIDETREE; } unmake(c); free(m); }
void icons_arrange(FORM *f) { CONTROL *c, *k; int n = 0, i; for (c = icon_next(f, NULL); c; c = icon_next(f, c)) { c->x = -1000; n++; } for (c = icon_next(f, NULL), i = 0; c && i < n; c = icon_next(f, c), i++) { k = c; settle(f, k); k->layout = 0; } form_redraw(f); }
