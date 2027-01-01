#include <formlow.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
int (*hook_message)(short *msg); int (*hook_button)(int win, int x, int y, int clicks, int ks); int (*hook_key)(int win, int key, int ks); void (*hook_timer)(void); long hook_ms; int (*hook_first)(short *msg); void (*hook_end)(void); int (*hook_keys)(int key, int ks);
int app_vdi, app_cw, app_ch, app_tw, app_th, app_colours, app_3d; short app_face, app_light, app_dark, app_ink = 1, app_desk = 9; int (*_theme_part)(int part, int x, int y, int w, int h, int state); short app_pick = 1, app_pickink, _panel_y, app_paper; static short bw, bh; static int quit;
extern void (*widget_draw)(CONTROL *c, const GRECT *clip); extern void (*widget_click)(CONTROL *c, int x, int y); extern int (*alert_hook)(int b, const char *s);      /* the generator fills them in if they are needed */
static short apid; static OBJECT *menu_tree; static short *menu_owner; static char *about_line; static FORM *modal; static GRECT desk;
int _form_shift, _by_key;
#define shift _form_shift
extern short _isacc; extern int _heap_fixed; static int nforms; FORM **_form_all = app_forms; static CONTROL *drag_c; FORM *_desk_form; void (*_bury)(void);
#define CLASS(c) ((c)->type >= CT_IMAGE && (c)->type < CT_PAGES ? object_hook[(c)->type - CT_IMAGE] : NULL)
#define all _form_all
#define font _form_font
#define measure _form_measure
#define CF_OWNED 0x4000                         /* the text was allocated here */
#define EACH(f) FORM **pf_, *f; for (pf_ = all; (f = *pf_) != NULL; pf_++)

static int sx(int x) { return x * app_cw / 8; }
static int sy(int y) { return y * app_ch / 16; }
/* With letters of 8 lines a form is half as high as it was drawn, and a tool bar at its top has 12 lines: too few for its pictures.
 * It gets more, and all below it moves down: in ST low as many as whole pictures need, where the dots are as wide as they are high */
static int taller(FORM *f) { int i; if (app_ch > 8 || f->kind == FK_DESKTOP) return 0; for (i = 0; i < f->n; i++) { CONTROL *c = &f->ctl[i]; if (c->type == CT_TOOLBAR && c->y <= 0 && !(c->flags & CF_SMALL) && c->max <= 0 && c->h >= 20 && c->h < 32) return desk.w < 500 ? c->h - sy(c->h) : 2; } return 0; }
static int fh(FORM *f) { return sy(f->h) + taller(f); }
static int cy(CONTROL *c) { int by = c->y > 0 ? taller(c->form) : 0; return sy(c->y) + (c->y + c->h <= 24 ? by / 2 : by); }         /* what is beside the bar stays in its middle */
static int ch(CONTROL *c) { return sy(c->h) + (c->type == CT_TOOLBAR && c->y <= 0 ? taller(c->form) : 0); }
static char *copy(const char *s, int room) { int n = strlen(s); char *p = malloc((n > room ? n : room) + 1); if (p) strcpy(p, s); return p; }

/* ---- the font ---- the AES's own, which may be proportional and need a GDOS; app_vdi's is otherwise the fixed one */
static int ui_id, ui_size, fonts; void font(int on);
static void find_font(void) {
    short h = 0, id = 1, t, d, w, c; vqt_cell(app_vdi, &w, &c); app_tw = w; app_th = c; ui_id = 0;
    if (aes_version >= 0x400 || appl_find("?AGI") >= 0) { appl_getinfo(0, &h, &id, &t, &d); if (h > 0) { ui_id = id; ui_size = h; } }
    if (ui_id > 1) { if (!vq_gdos()) ui_id = 0; else { if (!fonts) fonts = vst_load_fonts(app_vdi) + 1; if (vst_font(app_vdi, ui_id) != ui_id) ui_id = 0; vst_font(app_vdi, 1); } }
    if (ui_id == 1) { short x, y, cw = 0, ch = 0; vst_height(app_vdi, ui_size, &x, &y, &cw, &ch); if (cw == app_tw && ch == app_th && app_cw == cw) ui_id = 0; else font(0); }          /* the one that app_vdi has anyway: nothing to switch */
    if (!ui_id && app_ch != c) { ui_id = 1; ui_size = app_ch == 8 ? 6 : app_ch * 13 / 16; }
}
void font(int on) { if (!ui_id) return; vst_font(app_vdi, on ? ui_id : 1); vst_height(app_vdi, on ? ui_size : app_th == 8 ? 6 : app_th * 13 / 16, NULL, NULL, NULL, NULL); }
int measure(const char *s, int n) { return ui_id ? vqt_width(app_vdi, s, n) : n * app_cw; }
int app_text_width(const char *s, int n) { int w; int l = strlen(s); if (n < 0 || n > l) n = l; font(1); w = measure(s, n); font(0); return w; }
static void text_n(int x, int y, const char *s, int n, int w) { while (n > 0 && measure(s, n) > w) n--; if (n > 0) v_gtextn(app_vdi, x, y, s, n); }
void app_text(int x, int y, const char *s, int w) { font(1); text_n(x, y, s, strcspn(s, "\n"), w); font(0); }

/* ---- object trees ---- */
static void add(OBJECT *t, int parent, int o) { t[o].ob_next = parent; t[o].ob_head = t[o].ob_tail = -1; if (t[parent].ob_tail < 0) t[parent].ob_head = o; else t[t[parent].ob_tail].ob_next = o; t[parent].ob_tail = o; }
static void obj(OBJECT *o, int type, int flags, int state, long spec, int x, int y, int w, int h) { o->ob_type = type; o->ob_flags = flags; o->ob_state = state; o->ob_spec = spec; o->ob_x = x; o->ob_y = y; o->ob_width = w; o->ob_height = h; }
static int field(CONTROL *c) { return c->type == CT_EDIT || (c->type == CT_COMBO && c->max); }       /* can one type in it? */
static int rows(CONTROL *c); static int lines(CONTROL *c);
static char *face(CONTROL *c) { return c->type == CT_BUTTON && *c->text == '=' && c->text[1] && object_hook[0] ? "" : c->text; }          /* a button with a picture: "=SAVE.IMG Save" */
static int fob(CONTROL *c) { return c->type == CT_COMBO ? c->ob + 1 : c->ob; }
static char *etext(CONTROL *c) { return c->type == CT_COMBO ? c->str : c->text; }
/* a field for a password: text has stars, str what was typed */
#define SECRET(c) ((c)->type == CT_EDIT && (c)->flags & CF_SECRET)
static void secret_set(CONTROL *c)
{
    if (!c->str)
    {
        c->str = calloc(1, 82);
    }
    if (c->str)
    {
        strncpy(c->str, c->text, 80);
    }
    memset(c->text, '*', strlen(c->text));
}
static void secret_key(CONTROL *c, int key, int at, int had)    /* the AES has changed the stars: do the same to the text */
{
    char *t = c->str;
    int now = strlen(c->text), n = strlen(t), a = key & 255;
    if (now > had && at <= n && n < 80)
    {
        memmove(t + at + 1, t + at, n - at + 1);
        t[at] = a;
    }
    else if (!now)
    {
        *t = 0;
    }
    else if (now < had)
    {
        at -= a == 8;
        if (at >= 0 && at < n)
        {
            memmove(t + at, t + at + 1, n - at);
        }
    }
    memset(c->text, '*', now);
}
/* the tabs or pages that an object lies on: the smallest ones around it */
static CONTROL *holder(CONTROL *c) { FORM *f = c->form; CONTROL *h = NULL, *t; int i; for (i = 0; i < f->n; i++) { t = &f->ctl[i]; if ((t->type == CT_TABS || t->type == CT_PAGES) && t != c && c->x >= t->x && c->y >= t->y && c->x + c->w <= t->x + t->w && c->y + c->h <= t->y + t->h && (c->type != t->type || c->w < t->w || c->h < t->h || c->page) && (!h || t->w < h->w || t->h < h->h)) h = t; } return h; }
#define HOLDS(t) ((t)->type == CT_BOX || (t)->type == CT_TABS || (t)->type == CT_PAGES)
static int lies_in(CONTROL *c, CONTROL *t) { return c != t && HOLDS(t) && (long)t->w * t->h > (long)c->w * c->h && c->x >= t->x && c->y >= t->y && c->x + c->w <= t->x + t->w && c->y + c->h <= t->y + t->h; }
static int away(CONTROL *c) { int deep = 0, i; FORM *f = c->form; if (c->flags & CF_HIDDEN) return 1; for (i = 0; i < f->n; i++) if (f->ctl[i].flags & CF_HIDDEN && lies_in(c, &f->ctl[i])) return 1;         /* what is in a hidden box is hidden too */
    while (c && c->page && deep++ < 8) { CONTROL *h = holder(c); if (h && h->value + 1 != c->page) return 1; if (h && h->flags & CF_HIDDEN) return 1; c = h; } return 0; }
static void pages(FORM *f) {                    /* what is on another page of the tabs is hidden */
    int i; CONTROL *c; for (i = 0; i < f->n; i++) { OBJECT *o = &f->tree[f->ctl[i].ob]; if (away(&f->ctl[i])) o->ob_flags |= OF_HIDETREE; else o->ob_flags &= ~OF_HIDETREE; }
    if (f->edit && !away(&f->ctl[f->owner[f->edit]])) return; if (keys_hook && !f->edit && _form_focus(f)) return;
    for (i = f->edit = 0; i < f->n; i++) { c = &f->ctl[i]; if (field(c) && !away(c) && !(c->flags & CF_DISABLED)) { f->edit = fob(c); f->idx = strlen(etext(c)); break; } }
}
/* the object that has the keys: a text field, or another one that has been given them; NULL: none in particular */
CONTROL *_form_focus(FORM *f) { CONTROL *c; if (!f->tree) return NULL; if (f->edit) return &f->ctl[f->owner[f->edit]]; if (f->idx >= 0 || -1 - f->idx >= f->n) return NULL; c = &f->ctl[-1 - f->idx]; return away(c) || c->flags & CF_DISABLED ? NULL : c; }
/* the box, tabs or pages that an object lies in: the smallest one that is bigger than it */
static CONTROL *around_it(CONTROL *c) { FORM *f = c->form; CONTROL *h = NULL, *t; int i; long size = (long)c->w * c->h, best = 0; for (i = 0; i < f->n; i++) { long z; t = &f->ctl[i]; z = (long)t->w * t->h; if ((t->type == CT_BOX || t->type == CT_TABS || t->type == CT_PAGES) && z > size && c->x >= t->x && c->y >= t->y && c->x + c->w <= t->x + t->w && c->y + c->h <= t->y + t->h && (!h || z < best)) { h = t; best = z; } } return h; }
/* how far it moves and grows with what it lies in: the window is bigger than the form was drawn */
static void more_room(CONTROL *c, int *dx, int *dw, int *dy, int *dh) {
    CONTROL *h = around_it(c); int x = 0, w = c->form->ex, y = 0, v = c->form->ey, l = c->layout; if (h) more_room(h, &x, &w, &y, &v);
    *dx = x; *dw = 0; *dy = y; *dh = 0; switch (l & 3) { case AT_CENTRE: *dx += w / 2; break; case AT_RIGHT: *dx += w; break; case WIDER: *dw = w; } switch (l & 12) { case AT_MIDDLE: *dy += v / 2; break; case AT_BOTTOM: *dy += v; break; case HIGHER: *dh = v; }
    if (l & SHARE_ACROSS) { int x0 = h ? h->x : 0, w0 = h ? h->w : c->form->w; *dx = x + (long)w * (c->x - x0) / w0; *dw = (long)w * (c->x - x0 + c->w) / w0 - (*dx - x); }
    if (l & SHARE_DOWN) { int y0 = h ? h->y : 0, h0 = h ? h->h : c->form->h; *dy = y + (long)v * (c->y - y0) / h0; *dh = (long)v * (c->y - y0 + c->h) / h0 - (*dy - y); }
}
/* where an object is, in pixels, in a window that is bigger than the form was drawn */
static void spot(CONTROL *c, int *x, int *y, int *w, int *h) {
    int dx = 0, dw = 0, dy = 0, dh = 0; if (c->form->ex || c->form->ey) more_room(c, &dx, &dw, &dy, &dh); *x = sx(c->x) + dx; *y = cy(c) + dy; *w = sx(c->w) + dw; *h = ch(c) + dh;
    if ((c->type == CT_COMBO || c->type == CT_SPIN) && *h < app_ch + 2 && c->h >= 16) { *y -= (app_ch + 2 - *h) / 2; *h = app_ch + 2; }          /* with 8 lines for 16 its frame would lie on the letters */
}
static void slot(FORM *f, TEDINFO *e, int k) { if (k > 78) k = 78; if (k < e->te_txtlen - 1) k = e->te_txtlen - 1; e->te_ptmplt = f->tmpl + 80 - k; e->te_tmplen = k + 1; }        /* the line under a text to edit */
static void put_there(CONTROL *c) {             /* the tree is as spot says */
    FORM *f = c->form; OBJECT *o = &f->tree[c->ob]; int x, y, w, h; spot(c, &x, &y, &w, &h); o->ob_x = x; o->ob_y = y; o->ob_width = w; o->ob_height = h;
    switch (c->type) {
    case CT_CHECK: case CT_RADIO: o[1].ob_y = o[2].ob_y = (h - app_ch) / 2; o[2].ob_width = w - 3 * app_cw; break;
    case CT_LIST: o[1].ob_x = o[2].ob_x = w - 2 * app_cw; o[2].ob_y = h - app_ch; if (c->top + rows(c) > lines(c)) { c->top = lines(c) - rows(c); if (c->top < 0) c->top = 0; } break;
    case CT_EDIT: slot(f, (TEDINFO *)o->ob_spec, w / app_cw); break;
    case CT_COMBO: if (c->max) { o[1].ob_width = w - 2 * app_cw - 2; o[1].ob_height = h; slot(f, (TEDINFO *)o[1].ob_spec, w / app_cw - 3); } break;
    }
}
/* On a screen that is smaller than the form (ST low), a form that can be sized gets smaller than it was drawn: what goes with the
 * edges gives way. By how much at most, as a negative number; 0: not at all. down & 2: the window is that small already */
static int squeeze(FORM *f, int down) {
    int i, k, most = down ? down & 2 || fh(f) + 3 * app_ch + 10 > desk.h : sx(f->w) + 2 * app_cw + 6 > desk.w; if (!f->sizable || f->doc || !most) return 0; most = down ? -fh(f) : -sx(f->w);
    for (i = 0; i < f->n; i++) {
        CONTROL *c = &f->ctl[i], *d, *in; int l = c->layout, how = down ? (l & 12) >> 2 : l & 3, at = down ? cy(c) : sx(c->x), size = down ? ch(c) : sx(c->w), room = 0; if (away(c)) continue;
        in = around_it(c); if (in && !(how == WIDER && (down ? (in->layout & 12) >> 2 : in->layout & 3) == WIDER)) return 0;          /* a table in tabs, and both grow */
        if (how == AT_CENTRE || l & (down ? SHARE_DOWN : SHARE_ACROSS)) return 0;
        if (how == 0) room = at + size - (down ? fh(f) : sx(f->w));
        else if (how == WIDER) { room = down ? 4 * app_ch : c->type == CT_LABEL || c->type == CT_EDIT ? 8 * app_cw : 20 * app_cw; if (down && c->type == CT_DATE) room = 14 * app_ch; room -= size; }
        else { room = -at; for (k = 0; k < f->n; k++) { d = &f->ctl[k]; if (d == c || away(d) || (down ? (d->layout & 12) : (d->layout & 3))) continue; if (down ? c->x < d->x + d->w && d->x < c->x + c->w && d->y < c->y : c->y < d->y + d->h && d->y < c->y + c->h && d->x < c->x) { int q = (down ? (cy(d) + ch(d)) : sx(d->x + d->w)) - at; if (q > room) room = q; } } }
        if (room > most) most = room; if (most >= 0) return 0;
    }
    return most;
}
void _form_layout(FORM *f, int ex, int ey) {
    int i, lx, ly; if (!f->tree) return; lx = ex < 0 ? squeeze(f, 0) : 0; ly = ey < 0 ? squeeze(f, f->parts & WP_RIGHT ? 1 : 3) : 0; f->ex = ex > lx ? ex : lx; f->ey = ey > ly ? ey : ly; f->tree->ob_width = sx(f->w) + f->ex; if (!f->doc) f->tree->ob_height = fh(f) + f->ey; for (i = 0; i < f->n; i++) put_there(&f->ctl[i]);
}
static int state_of(CONTROL *c) { int s = c->flags & CF_DISABLED ? OS_DISABLED : 0; if (c->value && c->type == CT_RADIO) s |= OS_SELECTED; return s; }
static int build(FORM *f) {
    OBJECT *t; TEDINFO *e; int i, n = 1; CONTROL *c;
    if (f->tree) return 1; f->ex = f->ey = 0;
    f->tree = t = calloc(3 * f->n + 2, sizeof(OBJECT)); f->ted = e = calloc(f->n + 1, sizeof(TEDINFO)); f->owner = calloc(3 * f->n + 2, sizeof(short)); f->tmpl = malloc(82);
    if (!t || !e || !f->owner || !f->tmpl) { app_alert(1, "[3][There is not enough memory|for this form.][Cancel]"); return 0; }
    memset(f->tmpl, '_', 80); f->tmpl[80] = 0; f->edit = 0;
    obj(t, G_BOX, 0, 0, f->color || f->pattern ? 0x1100 | (f->pattern && f->pattern < 8 ? f->pattern : 7) << 4 | f->color : app_3d ? 0x1178 : 0x1170, 0, 0, sx(f->w), fh(f)); t->ob_next = t->ob_head = t->ob_tail = -1; if (app_3d && !f->color && !f->pattern) t->ob_flags = OF_FL3DBAK;
    if (f->kind == FK_DOCUMENT) { int b = 0, strip = 0, e; for (i = 0; i < f->n; i++) if (f->ctl[i].type == CT_TOOLBAR && f->ctl[i].y <= 0) strip = 1; for (i = 0; i < f->n; i++) { CONTROL *c = &f->ctl[i]; e = c->y + c->h + (c->type == CT_CANVAS && c->flags & CF_SMALL ? 0 : !strip ? 8 : c->type == CT_TOOLBAR && c->y <= 0 ? 0 : 4); if (e > b) b = e; } t->ob_height = sy(b) + taller(f); }       /* only a bar at the top: a tool bar needs no room below it */
    for (i = 0; i < f->n; i++) {
        int x, y, w, h, hid; c = &f->ctl[i]; c->form = f; c->ob = n; spot(c, &x, &y, &w, &h); hid = c->flags & CF_HIDDEN ? OF_HIDETREE : 0; add(t, 0, n); f->owner[n] = i;
        if (c->flags & CF_CHECKED) { c->value = 1; c->flags &= ~CF_CHECKED; }
        switch (c->type) {
        case CT_BUTTON: obj(&t[n], G_BUTTON, OF_SELECTABLE | OF_EXIT | (c->flags & CF_DEFAULT ? OF_DEFAULT : 0) | (app_3d ? OF_FL3DACT : 0) | hid, state_of(c), (long)face(c), x, y, w, h); break;
        case CT_CHECK: case CT_RADIO:
            obj(&t[n], G_IBOX, hid, 0, 0, x, y, w, h); add(t, n, n + 1); f->owner[n+1] = i; obj(&t[n+1], G_BOX, OF_SELECTABLE | (c->type == CT_RADIO ? OF_RBUTTON : 0), state_of(c), 0x11170, 0, (h - app_ch) / 2, 2 * app_cw, app_ch);
            add(t, n, n + 2); f->owner[n+2] = i; obj(&t[n+2], G_STRING, 0, c->flags & CF_DISABLED ? OS_DISABLED : 0, (long)c->text, 3 * app_cw, (h - app_ch) / 2, w - 3 * app_cw, app_ch); n += 2; break;
        case CT_LABEL: obj(&t[n], G_STRING, hid, state_of(c), (long)c->text, x, y, w, h); break;
        case CT_EDIT: {
            int k = c->w / 8; if (k > 78) k = 78; if (!c->max || c->max > k) c->max = k; if (strlen(c->text) > c->max) c->text[c->max] = 0;
            e->te_ptext = c->text; e->te_ptmplt = f->tmpl + 80 - k; e->te_pvalid = "X"; e->te_font = 3; e->te_just = 0; e->te_color = 0x1180; e->te_thickness = 0; e->te_txtlen = c->max + 1; e->te_tmplen = k + 1;      /* no frame: the AES inverts its cursor over the left edge, 3 pixels higher and lower than the text */
            obj(&t[n], G_FTEXT, OF_EDITABLE | hid, state_of(c), (long)e, x, y, w, h); e++; break; }
        case CT_COMBO:
            obj(&t[n], G_IBOX, hid, 0, 0, x, y, w, h); if (!c->max) break;
            { int k = c->w / 8 - 3; if (k > 78) k = 78; if (c->max > k) c->max = k; add(t, n, n + 1); f->owner[n+1] = i; n++; e->te_ptext = c->str; e->te_ptmplt = f->tmpl + 80 - k; e->te_pvalid = "X"; e->te_font = 3; e->te_just = 0; e->te_color = 0x1180; e->te_thickness = 0; e->te_txtlen = c->max + 1; e->te_tmplen = k + 1; obj(&t[n], G_FTEXT, OF_EDITABLE, state_of(c), (long)e, 0, 0, w - 2 * app_cw - 2, h); e++; } break;
        case CT_SPIN: case CT_SLIDER: case CT_PROGRESS: case CT_TABS: case CT_IMAGE: case CT_ICON: case CT_TABLE: case CT_FILES: case CT_TOOLBAR: case CT_DATE: case CT_GRID: case CT_PAGES: obj(&t[n], G_IBOX, hid, 0, 0, x, y, w, h); break;
        case CT_BOX: obj(&t[n], G_IBOX, hid, 0, 0x11100, x, y, w, h); if (c->text[0]) { add(t, n, n + 1); f->owner[n+1] = i; e->te_ptext = c->text; e->te_ptmplt = e->te_pvalid = ""; e->te_font = 3; e->te_color = app_3d ? 0x11F8 : 0x11F0; e->te_just = 2; e->te_thickness = 0; e->te_txtlen = strlen(c->text) + 1; obj(&t[n+1], G_BOXTEXT, 0, 0, (long)e, app_cw, -app_ch / 2, (strlen(c->text) + 1) * app_cw, app_ch); e++; n++; } break;
        case CT_LIST: obj(&t[n], G_BOX, hid, 0, 0x11170, x, y, w, h); add(t, n, n + 1); f->owner[n+1] = i; obj(&t[n+1], G_BOX, OF_TOUCHEXIT, 0, 0x11170, w - 2 * app_cw, 0, 2 * app_cw, app_ch); add(t, n, n + 2); f->owner[n+2] = i; obj(&t[n+2], G_BOX, OF_TOUCHEXIT, 0, 0x11170, w - 2 * app_cw, h - app_ch, 2 * app_cw, app_ch); n += 2; break;
        case CT_CANVAS: obj(&t[n], G_BOX, hid, 0, c->flags & CF_SMALL ? 0x1170 : 0x11170, x, y, w, h); break;
        }
        n++;
    }
    t[n-1].ob_flags |= OF_LASTOB; pages(f); return 1;
}
void ctl_rect(CONTROL *c, GRECT *r) { OBJECT *o; if (c->form && c->form->kind == FK_DESKTOP) { desk_hook(DESK_RECT, c->form, c, r); return; } if (!build(c->form)) return; o = &c->form->tree[c->ob]; objc_offset(c->form->tree, c->ob, &r->x, &r->y); r->w = o->ob_width; r->h = o->ob_height; }

/* ---- drawing ---- */
static char *nth(char *s, int n) { while (n > 0 && s) { s = strchr(s, '\n'); if (s) s++; n--; } return s; }
static int lines(CONTROL *c) { int n = 0; char *s = c->text; if (!*s) return 0; while (s) { n++; s = nth(s, 1); } return n; }
static int rows(CONTROL *c) { return (c->form && c->form->tree ? c->form->tree[c->ob].ob_height : sy(c->h)) / app_ch; }
/* a scroll bar as the theme has it, with its two arrows. 0: there is no such theme */
int _theme_bar(int x, int y, int w, int h, int from, int seen, int count) {
    int room = h - 2 * app_ch, at = 0, size = room; if (!PART(PT_TRACK, x, y + app_ch, w, room, 0)) return 0; if (count > seen && count > 0) { size = (long)room * seen / count; if (size < 8) size = 8; at = (long)(room - size) * from / (count - seen); }
    PART(PT_KNOB, x, y, w, app_ch, 0); PART(PT_KNOB, x, y + h - app_ch, w, app_ch, 0); if (count > seen) PART(PT_THUMB, x, y + app_ch + at, w, size, 0); return 1;
}
/* what SpriNT's AES knows, on the ST as on the Mac: settings of the control panel, and the documents that were used last */
enum { WORKSPACES = 0x5753, SHW_WORKSPACE = 0x57, SETTING = 5, DOCUMENT_USED = 16, SNAPPING = 10, SCROLLING = 14 };
static int sprint(void)                         /* is it that one? */
{
    static short known;
    short a = 0, b, c, d;
    if (!known)
    {
        known = aes_version >= 0x400 && appl_getinfo(WORKSPACES, &a, &b, &c, &d) && a ? 1 : -1;
    }
    return known > 0;
}
static int setting(int which, int otherwise)    /* 0 or 1; otherwise: it has no such setting, or it is another AES. Asked each time, so a change needs no message */
{
    int v = sprint() ? shel_write(SHW_WORKSPACE, SETTING, which << 8 | 0xff, NULL, NULL) : 0;
    return (v & 0xff00) == 0x100 ? v & 0xff : otherwise;
}
/* a document has been opened or written: it comes into the desktop's list of recent ones */
void app_recent(const char *path)
{
    char p[128];
    int n = 0;
    if (!path || !*path || !sprint())
    {
        return;
    }
    if (path[1] != ':')                         /* the list wants all of it */
    {
        p[0] = 'A' + Dgetdrv();
        p[1] = ':';
        p[2] = 0;
        n = 2;
        if (*path != '\\')
        {
            Dgetpath(p + 2, 0);
            n = strlen(p);
            if (p[n - 1] != '\\')
            {
                p[n++] = '\\';
            }
        }
    }
    if (n + strlen(path) < sizeof p)
    {
        strcpy(p + n, path);
        shel_write(SHW_WORKSPACE, DOCUMENT_USED, 0, p, "");
    }
}
/* the thumb of such a bar is dragged, and what it shows follows at once if the user has chosen that in the control panel, otherwise at the end: go(c, line) shows another first line. top, room: where the thumb can be. 0: y is not on it */
int _theme_drag(CONTROL *c, int y, int top, int room, int from, int seen, int count, void (*go)(CONTROL *c, int line))
{
    int size, at, line, now = from;
    short mx, my, mb, ks;
    if (count <= seen || count <= 0)
    {
        return 0;
    }
    size = (long)room * seen / count;
    size = size < 8 ? 8 : size;
    at = top + (int)((long)(room - size) * from / (count - seen));
    if (room <= size || y < at || y >= at + size)
    {
        return 0;
    }
    wind_update(BEG_MCTRL);
    if (!setting(SCROLLING, 0))                 /* an outline moves, and the list when it is let go */
    {
        GRECT r, track;
        short x;
        ctl_rect(c, &r);
        track.x = r.x + r.w - 2 * app_cw;
        track.y = top;
        track.w = 2 * app_cw;
        track.h = room;
        graf_dragbox(track.w, size, track.x, at, &track, &x, &my);
        wind_update(END_MCTRL);
        line = (int)(((long)(my - top) * (count - seen) + (room - size) / 2) / (room - size));
        line = my == at ? from : line < 0 ? 0 : line > count - seen ? count - seen : line;
        if (line != from)
        {
            go(c, line);
        }
        return 1;
    }
    for (;;)
    {
        graf_mkstate(&mx, &my, &mb, &ks);
        line = from + (int)(((long)(my - y) * (count - seen) + (my < y ? -(room - size) / 2 : (room - size) / 2)) / (room - size));
        line = line < 0 ? 0 : line > count - seen ? count - seen : line;
        if (line != now)
        {
            now = line;
            go(c, line);
        }
        if (!(mb & 1))
        {
            break;
        }
        evnt_timer(20);
    }
    wind_update(END_MCTRL);
    return 1;
}
static void list_from(CONTROL *c, int line)
{
    c->top = line;
    ctl_redraw(c);
}
static void arrow(int x, int y, int up) { int i, n = app_ch / 4 + 1; short p[4]; if (PART(PT_ARROW, x, y, 2 * app_cw, app_ch, up ? PS_UP : 0)) return; x += app_cw; y += (app_ch - n) / 2; vsl_color(app_vdi, app_ink); for (i = 0; i < n; i++) { p[1] = p[3] = up ? y + i : y + n - 1 - i; p[0] = x - i; p[2] = x + i; v_pline(app_vdi, 2, p); } }
static void draw_list(CONTROL *c, const GRECT *clip) {
    GRECT r, q; int i, bar = 0, signs = strchr(c->text, 7) && PART(PT_FOLDER, 0, 0, 0, 0, 0); char *s; ctl_rect(c, &r); q = r; if (rc_intersect(clip, &q)) { vs_clip(app_vdi, 1, &q); vswr_mode(app_vdi, 1); bar = _theme_bar(r.x + r.w - 2 * app_cw, r.y, 2 * app_cw, r.h, c->top, rows(c), lines(c)); vswr_mode(app_vdi, 1); arrow(r.x + r.w - 2 * app_cw, r.y, 1); arrow(r.x + r.w - 2 * app_cw, r.y + r.h - app_ch, 0); vs_clip(app_vdi, 0, &q); } r.x++; r.y++; r.w -= 2 * app_cw + 2; r.h -= 2; q = r; if (!rc_intersect(clip, &q)) return;
    vs_clip(app_vdi, 1, &q); vswr_mode(app_vdi, 2); vst_color(app_vdi, 1); font(1); s = nth(c->text, c->top);
    for (i = 0; s && *s && i < rows(c); i++) {
        int on = c->top + i == c->value && (app_pick != 1 || app_paper); if (on) { GRECT l; l = r; l.y += i * app_ch; l.h = app_ch; vswr_mode(app_vdi, 1); vsf_color(app_vdi, app_pick); vsf_interior(app_vdi, 1); vr_recfl(app_vdi, &l); vswr_mode(app_vdi, 2); vst_color(app_vdi, app_pickink); }
        { int k = 0; if (signs && (*s == 7 || *s == ' ')) { k = 1; if (*s == 7) { PART(PT_FOLDER, r.x + app_cw / 2, r.y + i * app_ch, 2 * app_cw, app_ch, on ? PS_ON : 0); vswr_mode(app_vdi, 2); } } text_n(r.x + app_cw / 2 + 2 * k * app_cw, r.y + i * app_ch, s + k, strcspn(s, "\n") - k, r.w - app_cw / 2 - 2 * k * app_cw); } if (on) vst_color(app_vdi, 1);
        if (c->top + i == c->value && !on) { GRECT l; l = r; l.y += i * app_ch; l.h = app_ch; vswr_mode(app_vdi, 3); vsf_color(app_vdi, 1); vsf_interior(app_vdi, 1); vr_recfl(app_vdi, &l); vswr_mode(app_vdi, 2); }
        s = nth(s, 1);
    }
    font(0); vs_clip(app_vdi, 0, &q); i = lines(c);
    if (i > rows(c) && !bar) { ctl_rect(c, &r); r.x += r.w - 2 * app_cw; r.w = 2 * app_cw; r.y += app_ch; r.h -= 2 * app_ch; r.y += r.h * c->top / i; r.h = r.h * rows(c) / i + 1; r.x++; r.w -= 2; if (rc_intersect(clip, &r)) { vs_clip(app_vdi, 1, &r); vswr_mode(app_vdi, 1); vsf_color(app_vdi, 1); vsf_interior(app_vdi, 2); vsf_style(app_vdi, 4); vr_recfl(app_vdi, &r); vs_clip(app_vdi, 0, &r); } }
}
static void check_draw(CONTROL *c, const GRECT *clip) {       /* the cross: the AES's own (OS_CROSSED) is white, so it does not show in a white box */
    GRECT r; short p[4]; int i; if (!c->value) return; objc_offset(c->form->tree, c->ob + 1, &r.x, &r.y); r.w = 2 * app_cw; r.h = app_ch; { GRECT q; q = r; if (!rc_intersect(clip, &q)) return; vs_clip(app_vdi, 1, &q); } if (PART(PT_CHECK, r.x, r.y, r.w, r.h, PS_ON)) { vs_clip(app_vdi, 0, &r); return; }
    vswr_mode(app_vdi, 1); vsl_color(app_vdi, 1); for (i = 0; i < 2; i++) { p[0] = r.x + 1; p[2] = r.x + r.w - 2; p[1] = i ? r.y + r.h - 2 : r.y + 1; p[3] = i ? r.y + 1 : r.y + r.h - 2; v_pline(app_vdi, 2, p); } vs_clip(app_vdi, 0, &r);
}
static int is_top(FORM *f) { short w, d; wind_get(0, WF_TOP, &w, &d, &d, &d); return w == f->win && !f->iconified; }
static int cursor_on; static void grip_draw(FORM *f, const GRECT *w, const GRECT *clip);
static void cursor(FORM *f, int on) {           /* the edit field's cursor: only in the top window, since the AES does not clip it */
    if (!f->edit || on == cursor_on || (on && (!is_top(f) || (modal && modal != f)))) return;
    if (on && f->parts & (WP_RIGHT | WP_BOTTOM)) { GRECT r, q; short x, y; wind_rect(f->win, WF_WORKXYWH, &r); objc_offset(f->tree, f->edit, &x, &y); q.x = x; q.y = y - 3; q.w = f->tree[f->edit].ob_width; q.h = f->tree[f->edit].ob_height + 6; if (q.x < r.x || q.y < r.y || q.x + q.w > r.x + r.w || q.y + q.h > r.y + r.h) return; }          /* scrolled away */
    {   /* ED_INIT puts it at the end, wherever it was: back to its place */
        int at = f->idx;
        cursor_on = on;
        objc_edit(f->tree, f->edit, 0, &f->idx, on ? ED_INIT : ED_END);
        while (on && at >= 0 && f->idx > at)
        {
            int was = f->idx;
            objc_edit(f->tree, f->edit, 0x4b00, &f->idx, ED_CHAR);
            if (f->idx >= was)
            {
                break;
            }
        }
    }
}
int _form_away(CONTROL *c) { return away(c); }
static int by_cursor(FORM *f, const GRECT *area) { GRECT e; short x, y; if (!f->tree) return 1; objc_offset(f->tree, f->edit, &x, &y); e.x = x - 8; e.y = y - 8; e.w = f->tree[f->edit].ob_width + 16; e.h = f->tree[f->edit].ob_height + 16; return rc_intersect(area, &e); }
/* A window that has just been opened is empty until its WM_REDRAW comes. What a program changes before that (its open
 * handler, the rest of its start) is not painted: it would be seen in pieces, and painted again right after. Only a program
 * that works for more than three seconds without looking at its events gets its window painted meanwhile. */
#define HUSHED 6
static long hush_ticks(void) { return TICKS200; }
static struct { FORM *f; long since; int soon; } hush[HUSHED];
static int hush_off(FORM *f);
static void hush_on(FORM *f) { int i; GRECT r, w; hush_off(f); for (i = 0; i < HUSHED && hush[i].f; i++) ; if (i == HUSHED) return; hush[i].f = f; hush[i].soon = 0; hush[i].since = Supexec(hush_ticks);
    if (f->tree->ob_height) { wind_update(BEG_UPDATE); graf_mouse(M_OFF, NULL); wind_rect(f->win, WF_WORKXYWH, &w); wind_rect(f->win, WF_FIRSTXYWH, &r); while (r.w && r.h) { if (rc_intersect(&desk, &r) && rc_intersect(&w, &r)) { vs_clip(app_vdi, 1, &r); vswr_mode(app_vdi, 1); vsf_interior(app_vdi, theme_hook != NULL); vsf_color(app_vdi, app_face); vr_recfl(app_vdi, &r); vs_clip(app_vdi, 0, &r); } wind_rect(f->win, WF_NEXTXYWH, &r); } vsf_color(app_vdi, 1); graf_mouse(M_ON, NULL); wind_update(END_UPDATE); }
}
static int hush_off(FORM *f) { int i; for (i = 0; i < HUSHED; i++) if (hush[i].f == f) { hush[i].f = NULL; return 1 + hush[i].soon; } return 0; }
/* A window has another size: all of it is painted, once. Most AES send a WM_REDRAW if it has grown, some always, and what
 * the program does in its resize handler comes before that. If no message is waiting it is painted then: event() */
static void hush_soon(FORM *f)
{
    int i;
    hush_off(f);
    for (i = 0; i < HUSHED && hush[i].f; i++)
    {
    }
    if (i == HUSHED)
    {
        form_redraw(f);
        return;
    }
    hush[i].f = f;
    hush[i].soon = 1;
    hush[i].since = Supexec(hush_ticks);
}
static FORM *hush_next(void)
{
    int i;
    for (i = 0; i < HUSHED; i++)
    {
        if (hush[i].f && hush[i].soon)
        {
            return hush[i].f;
        }
    }
    return NULL;
}
static int hushed(FORM *f) { int i; for (i = 0; i < HUSHED; i++) if (hush[i].f == f) { if (Supexec(hush_ticks) - hush[i].since < 600) return 1; hush[i].f = NULL; form_redraw(f); return 1; } return 0; }
int _form_bare;                                 /* what is drawn again covers all of its place: no background first, that would blink */
void _form_paint(FORM *f, const GRECT *area) {
    GRECT r, w, o; int i, on = cursor_on && f->edit && by_cursor(f, area) && is_top(f);
    if (!f->win || !f->tree || hushed(f)) return;
    wind_update(BEG_UPDATE); graf_mouse(M_OFF, NULL); if (on) cursor(f, 0);
    wind_rect(f->win, WF_WORKXYWH, &w); wind_rect(f->win, WF_FIRSTXYWH, &r);
    while (r.w && r.h) {
        if (rc_intersect(&desk, &r) && rc_intersect(area, &r)) {
            if (f->iconified) { vs_clip(app_vdi, 1, &r); vswr_mode(app_vdi, 1); vsf_interior(app_vdi, 0); vr_recfl(app_vdi, &w); app_text(w.x + 2, w.y + w.h / 2 - app_ch / 2, f->title, w.w - 2); vs_clip(app_vdi, 0, &r); }
            else {
                if (f->tree->ob_height && !_form_bare && !(theme_hook && theme_hook(TH_PAINT, f, &r))) objc_draw(f->tree, 0, 8, &r);
                if (f->doc) doc_hook(DOC_DRAW, f, &r);
                for (i = 0; i < f->n; i++) { CONTROL *c = &f->ctl[i]; if (away(c)) continue; if (glass_hook) glass_hook(GL_BEGIN, c); if (c->type == CT_LIST) draw_list(c, &r); if (c->type == CT_CHECK) check_draw(c, &r); if (c->type == CT_BUTTON && *c->text == '=' && c->text[1] && object_hook[0]) { ctl_rect(c, &o); if (rc_intersect(&r, &o)) { vs_clip(app_vdi, 1, &o); font(1); object_hook[0](c, O_DRAW, &o); font(0); vswr_mode(app_vdi, 1); vst_color(app_vdi, 1); vst_effects(app_vdi, 0); vs_clip(app_vdi, 0, &o); } } if (CLASS(c)) { ctl_rect(c, &o); if (rc_intersect(&r, &o)) { vs_clip(app_vdi, 1, &o); font(1); CLASS(c)(c, O_DRAW, &o); font(0); vswr_mode(app_vdi, 1); vst_color(app_vdi, 1); vst_effects(app_vdi, 0); vsf_perimeter(app_vdi, 1); vs_clip(app_vdi, 0, &o); } } if (c->type >= CT_COMBO && c->type < CT_IMAGE && widget_draw) { ctl_rect(c, &o); if (rc_intersect(&r, &o)) { vs_clip(app_vdi, 1, &o); font(1); widget_draw(c, &o); font(0); vswr_mode(app_vdi, 1); vst_color(app_vdi, 1); vst_effects(app_vdi, 0); vsf_perimeter(app_vdi, 1); vs_clip(app_vdi, 0, &o); } } if (c->type == CT_CANVAS && c->draw) { ctl_rect(c, &o); if (!(c->flags & CF_SMALL)) { o.x++; o.y++; o.w -= 2; o.h -= 2; } if (rc_intersect(&r, &o)) { GRECT k; ctl_rect(c, &k); _draw_begin(k.x, k.y, &o); c->draw(f, c); _draw_end(); } } if (glass_hook) glass_hook(GL_END, NULL); }
                if (keys_hook) keys_hook(KH_DRAW, f, 0, 0, &r); grip_draw(f, &w, &r);
            }
        }
        wind_rect(f->win, WF_NEXTXYWH, &r);
    }
    if (glass_hook) glass_hook(GL_PARTS, f);
    if (on) cursor(f, 1);
    graf_mouse(M_ON, NULL); wind_update(END_UPDATE);
}
void form_redraw(FORM *f) { GRECT r; if (f->kind == FK_DESKTOP) { if (f == _desk_form) desk_hook(DESK_CHANGED, f, NULL, NULL); return; } if (f->win) { wind_rect(f->win, WF_WORKXYWH, &r); _form_paint(f, &r); } }
static void around(CONTROL *c, GRECT *r) { ctl_rect(c, r); r->x -= 4; r->y -= 4; r->w += 8; r->h += 8; if (c->type == CT_BOX) { r->y -= app_ch; r->h += app_ch; } }
void ctl_redraw(CONTROL *c) { GRECT r; if (c->form && c->form->kind == FK_DESKTOP) { if (c->form == _desk_form) desk_hook(DESK_CHANGED, c->form, c, NULL); return; } if (!c->form || !c->form->win) return; around(c, &r); _form_paint(c->form, &r); }
static void moved(CONTROL *c, int x, int y, int w, int h) {
    FORM *f = c->form; GRECT r; int on; if (w < 1) w = 1; if (h < 1) h = 1; if (x == c->x && y == c->y && w == c->w && h == c->h) return; on = f && f->tree && f->kind != FK_DESKTOP && f->win && cursor_on && is_top(f); if (f && f->tree && f->kind != FK_DESKTOP) around(c, &r); if (on) cursor(f, 0);
    if (f && HOLDS(c) && (x != c->x || y != c->y)) { int i; CONTROL was = *c; for (i = 0; i < f->n; i++) { CONTROL *t = &f->ctl[i]; if (t != c && lies_in(t, &was)) { t->x += x - was.x; t->y += y - was.y; } } c->x = x; c->y = y; c->w = w; c->h = h; if (f->tree) for (i = 0; i < f->n; i++) put_there(&f->ctl[i]); }          /* it takes what is in it along */
    c->x = x; c->y = y; c->w = w; c->h = h; if (f && f->kind == FK_DESKTOP) { ctl_redraw(c); return; } if (f && f->tree) { put_there(c); if (f->win) { _form_paint(f, &r); ctl_redraw(c); } } if (on) cursor(f, 1);
}
void ctl_move(CONTROL *c, int x, int y) { moved(c, x, y, c->w, c->h); }
void ctl_size(CONTROL *c, int w, int h) { moved(c, c->x, c->y, w, h); }

/* ---- what programs call ---- */
void app_quit(void) { if (_isacc) { EACH(f) if (f->win) { f->modal = 0; form_close(f); } return; } if (!quit && doc_hook && !doc_hook(DOC_QUIT, NULL, NULL)) return; quit = 1; }
int app_alert(int b, const char *s) { int r; if (alert_hook && app_multitask && aes_count != 1 && app_vdi && !quit) return alert_hook(b, s); graf_mouse(ARROW, NULL); wind_update(BEG_UPDATE); r = form_alert(b, s); wind_update(END_UPDATE); return r; }
/* the list that uses the window's scroll bar. Some AESs keep an empty line below a window that has a sizer, even if its right side
 * has room for it: there the window gets none, and we draw one into the corner */
static CONTROL *barred(FORM *f) { int i; if (f->doc || f->kind == FK_DESKTOP) return NULL; for (i = 0; i < f->n; i++) if (f->ctl[i].flags & CF_BAR && (f->ctl[i].type == CT_TABLE || f->ctl[i].type == CT_FILES || f->ctl[i].type == CT_GRID) && !away(&f->ctl[i])) return &f->ctl[i]; return NULL; }
static int own_sizer(void) { static int known, own; GRECT i, a, b; if (!known) { known = 1; i.x = i.y = 100; i.w = i.h = 100; wind_calc(WC_BORDER, NAME | UPARROW | DNARROW | VSLIDE, &i, &a); wind_calc(WC_BORDER, NAME | UPARROW | DNARROW | VSLIDE | SIZER, &i, &b); own = b.h > a.h + 4; } return own; }
static int parts_(FORM *f);
static int parts(FORM *f) { int k = parts_(f); CONTROL *c = barred(f); if (c) { k |= UPARROW | DNARROW | VSLIDE; if (c->type == CT_GRID) k |= LFARROW | RTARROW | HSLIDE; else if (own_sizer()) k &= ~SIZER; } return k; }
static int gripped(FORM *f) { CONTROL *c; return f->sizable && !f->iconified && own_sizer() && (c = barred(f)) != NULL && c->type != CT_GRID; }
static void grip_draw(FORM *f, const GRECT *w, const GRECT *clip) { short p[4]; int i; if (!gripped(f)) return; vs_clip(app_vdi, 1, clip); vswr_mode(app_vdi, 1); vsl_color(app_vdi, 1); for (i = 3; i < 14; i += 4) { p[0] = w->x + w->w - 1 - i; p[1] = p[3] = w->y + w->h - 2; p[2] = w->x + w->w - 2; p[3] = w->y + w->h - 1 - i; p[1] = w->y + w->h - 2; v_pline(app_vdi, 2, p); } vs_clip(app_vdi, 0, clip); }
static int parts_(FORM *f) {                     /* a modal dialog has no closer */
    int kind = f->modal ? NAME | MOVER : NAME | CLOSER | MOVER; if (aes_version >= 0x410 && !f->modal) kind |= SMALLER; if (f->sizable) kind |= FULLER | SIZER;
    if (f->parts && !f->doc) {
        int p = f->parts; kind = p & WP_TITLE ? NAME | MOVER : 0; if (p & WP_CLOSE && !f->modal) kind |= CLOSER; if (p & WP_FULL) kind |= FULLER; if (p & WP_SIZE) kind |= SIZER; if (p & WP_ICON && !f->modal && aes_version >= 0x410) kind |= SMALLER;
        if (p & WP_RIGHT) kind |= UPARROW | DNARROW | VSLIDE; if (p & WP_BOTTOM) kind |= LFARROW | RTARROW | HSLIDE;
    }
    if (f->doc) kind |= FULLER | SIZER | (!f->parts || f->parts & WP_RIGHT ? UPARROW | DNARROW | VSLIDE : 0) | (!f->parts || f->parts & WP_BOTTOM ? LFARROW | RTARROW | HSLIDE : 0); return kind;
}
/* The inside of a window begins at a multiple of 8, so that letters lie on whole bytes: the VDI is faster then. Only where a screen has bitplanes, and
 * only if the user wants it. r: the whole window */
void _form_snap(FORM *f, GRECT *r)
{
    static short planes;
    GRECT in, d;
    int shift;
    if (!planes)
    {
        short *out = malloc(57 * sizeof(short));
        if (!out)
        {
            return;
        }
        vq_extnd(app_vdi, 1, out);
        planes = out[4];
        free(out);
    }
    if (planes > 8 || f->iconified || !setting(SNAPPING, 1))
    {
        return;
    }
    wind_calc(WC_WORK, parts(f), r, &in);
    wind_rect(0, WF_WORKXYWH, &d);
    shift = ((in.x + 4) & ~7) - in.x;
    if (shift < 0 && r->x >= d.x && r->x + shift < d.x)
    {
        shift += 8;
    }
    if (shift > 0 && r->x + r->w <= d.x + d.w && r->x + r->w + shift > d.x + d.w)
    {
        shift -= 8;
        if (r->x >= d.x && r->x + shift < d.x)
        {
            return;                             /* it is as wide as the screen */
        }
    }
    r->x += shift;
}
/* after the window has got another size */
#define SCROLLS(f) ((f)->parts & (WP_RIGHT | WP_BOTTOM) && !(f)->doc)
static void place(FORM *f) { GRECT r; wind_rect(f->win, WF_WORKXYWH, &r); f->tree->ob_x = r.x - (f->iconified ? 0 : f->scroll_x); f->tree->ob_y = r.y - (f->iconified ? 0 : f->scroll_y); }
/* scrolls as far as there is something, and tells the sliders. 1: it has moved */
static int scroll_to(FORM *f, long x, long y) {
    GRECT r; long w = f->tree->ob_width, h = f->tree->ob_height; int moved; wind_rect(f->win, WF_WORKXYWH, &r); if (x > w - r.w || !(f->parts & WP_BOTTOM)) x = f->parts & WP_BOTTOM ? w - r.w : 0; if (y > h - r.h || !(f->parts & WP_RIGHT)) y = f->parts & WP_RIGHT ? h - r.h : 0; if (x < 0) x = 0; if (y < 0) y = 0; moved = x != f->scroll_x || y != f->scroll_y; f->scroll_x = x; f->scroll_y = y;
    if (f->parts & WP_RIGHT) { wind_set(f->win, WF_VSLSIZE, h > r.h ? r.h * 1000L / h + 1 : 1000, 0, 0, 0); wind_set(f->win, WF_VSLIDE, h > r.h ? y * 1000 / (h - r.h) : 0, 0, 0, 0); }
    if (f->parts & WP_BOTTOM) { wind_set(f->win, WF_HSLSIZE, w > r.w ? r.w * 1000L / w + 1 : 1000, 0, 0, 0); wind_set(f->win, WF_HSLIDE, w > r.w ? x * 1000 / (w - r.w) : 0, 0, 0, 0); }
    return moved;
}
void form_scroll(FORM *f, int x, int y) { if (!f->win || f->iconified || !SCROLLS(f)) return; { int on = cursor_on && is_top(f); if (on) cursor(f, 0); if (scroll_to(f, x, y)) { place(f); form_redraw(f); } cursor(f, 1); } }
/* scrolls until an object can be seen */
static void into_view(FORM *f, CONTROL *c) { GRECT r, q; int x = f->scroll_x, y = f->scroll_y; if (!f->win || !SCROLLS(f) || f->iconified) return; wind_rect(f->win, WF_WORKXYWH, &r); ctl_rect(c, &q); q.x -= 8; q.y -= 8; q.w += 16; q.h += 16; if (q.x + q.w > r.x + r.w) x += q.x + q.w - r.x - r.w; if (q.x < r.x) x -= r.x - q.x; if (q.y + q.h > r.y + r.h) y += q.y + q.h - r.y - r.h; if (q.y < r.y) y -= r.y - q.y; form_scroll(f, x, y); }
/* after the window has got another size */
static void sized(FORM *f) { GRECT r; if ((!f->sizable && !SCROLLS(f)) || f->doc) return; wind_rect(f->win, WF_WORKXYWH, &r); _form_layout(f, r.w - sx(f->w), r.h - fh(f)); if (SCROLLS(f)) scroll_to(f, f->scroll_x, f->scroll_y); }
/* what the window's edges take of the screen */
static void wind_calc_room(int kind, short *across, short *down) { GRECT r = { 0, 0, 100, 100 }, o; wind_calc(WC_BORDER, kind, &r, &o); *across = o.w - 100; *down = o.h - 100; }
int form_show(FORM *f) {
    GRECT r, o; int kind = parts(f);
    if (f->win) { wind_set(f->win, WF_TOP, f->win, 0, 0, 0); return 1; }
    if (f->kind == FK_DESKTOP) return desk_hook ? desk_hook(DESK_SHOW, f, NULL, NULL) : 0;
    if (f->kind == FK_DOCUMENT && !f->doc) return doc_hook(DOC_NEW, f, NULL);
    if (f->block && !f->modal) return form_modal(f);
    if (!build(f)) return 0;
    if (!f->doc && !SCROLLS(f) && !barred(f) && (!(f->parts & WP_SET) || f->parts & WP_TITLE)) {         /* bigger than the screen, as many are in ST low: it can be scrolled */
        int right = f->tree->ob_height + app_ch + 6 > desk.h, below = f->tree->ob_width + 4 > desk.w; { short side = 0, bars = 0, m; wind_calc_room(kind, &side, &bars); m = below && f->tree->ob_width + squeeze(f, 0) + side <= desk.w; if (m) below = 0; if (right && f->tree->ob_height + squeeze(f, 1) + bars <= desk.h) right = 0; } if (right || below) f->parts = WP_SET | WP_TITLE | (f->modal ? 0 : WP_CLOSE) | (f->sizable ? WP_FULL | WP_SIZE : 0) | (right ? WP_RIGHT : 0) | (below ? WP_BOTTOM : 0); kind = parts(f);
    }
    r.w = f->tree->ob_width; r.h = f->doc ? fh(f) : f->tree->ob_height; { int k = f->kind == FK_DIALOG ? 0 : nforms; r.x = desk.x + (desk.w - r.w) / 2 + k * 2 * app_cw; r.y = desk.y + (desk.h - r.h) / 2 + k * app_ch; }
    wind_calc(WC_BORDER, kind, &r, &o); if (o.y < desk.y) o.y = desk.y; if (o.x < desk.x) o.x = desk.x; if (f->doc || SCROLLS(f)) { if (o.x + o.w > desk.x + desk.w) o.x = desk.x; if (o.w > desk.w) o.w = desk.w; if (o.y + o.h > desk.y + desk.h) o.y = desk.y; if (o.h > desk.h) o.h = desk.h; }
    else { if (f->sizable) { if (o.w > desk.w) o.w = desk.w; if (o.h > desk.h) o.h = desk.h; } if (o.x + o.w > desk.x + desk.w) o.x = o.w < desk.w ? desk.x + desk.w - o.w : desk.x; if (o.y + o.h > desk.y + desk.h) o.y = o.h < desk.h ? desk.y + desk.h - o.h : desk.y; }        /* all of it on the screen */
    if (f->kind != FK_DIALOG) nforms = (nforms + 1) % 5;
    if (f->was == 2) { o.x = f->left; o.y = f->top; if (f->wide > 0 && (f->doc || f->sizable)) { o.w = f->wide; o.h = f->high; } if (o.x < desk.x) o.x = desk.x; if (o.y < desk.y) o.y = desk.y; if (o.x > desk.x + desk.w - 16) o.x = desk.x + desk.w - 16; if (o.y > desk.y + desk.h - 16) o.y = desk.y + desk.h - 16; }        /* form_place has been told */
    if (f->remember && place_hook) place_hook(f, &o, 1);
    _form_snap(f, &o);
    f->win = wind_create(kind, f->doc || f->sizable || SCROLLS(f) ? &desk : &o); if (f->win < 0) { f->win = 0; app_alert(1, "[3][There are no more windows.|Please close one that you|do not need.][OK]"); return 0; }
    if (theme_hook) theme_hook(TH_WINDOW, f, NULL); if (glass_hook) glass_hook(GL_WINDOW, f); wind_str(f->win, WF_NAME, f->title); f->iconified = 0; f->result = 0; f->wide = f->high = f->in_front = f->was = f->scroll_x = f->scroll_y = 0; { EACH(g) if (g->win && g != f && g->tree) cursor(g, 0); }
    if (!f->edit) pages(f); if (f->edit) f->idx = strlen(((TEDINFO *)f->tree[f->edit].ob_spec)->te_ptext);
    f->fulled = 0; if (f->tool) wind_set(f->win, WF_BEVENT, 1, 0, 0, 0); wind_open(f->win, &o); hush_on(f); sized(f); place(f); if (f->doc) doc_hook(DOC_OPENED, f, NULL); if (f->open) f->open(f, NULL); cursor(f, 1); return 1;
}
void form_close(FORM *f) {
    int w = f->win; if (f->kind == FK_DESKTOP && f == _desk_form) { desk_hook(DESK_CLOSE, f, NULL, NULL); return; } if (!w) return;
    if (is_top(f)) cursor(f, 0); if (f->remember && place_hook) { GRECT r; place_hook(f, &r, 0); }
    hush_off(f); f->win = 0; wind_close(w); wind_delete(w); if (modal == f) modal = NULL; if (f->kind == FK_DIALOG) f->edit = 0;          /* opened again, a dialog starts in its first field */
    if (!f->modal && f->done && !quit) f->done(f, NULL); if (f->copy) f->copy = 2;
}
static void ask_close(FORM *f) { if (f->doc) { doc_hook(DOC_CLOSE, f, NULL); return; } f->result = 0; if (f->close) { f->tag = 0; f->close(f, NULL); if (f->tag == -1) return; } form_close(f); }      /* a close handler can refuse with f->tag = -1 */
void form_title(FORM *f, const char *s) { f->title = copy(s, 0); if (f->win) wind_str(f->win, WF_NAME, f->title); }
CONTROL *form_control(FORM *f, const char *n) { int i; for (i = 0; i < f->n; i++) if (!strcmp(f->ctl[i].name, n)) return &f->ctl[i]; return NULL; }
char *ctl_text(CONTROL *c) { if (c->type != CT_IMAGE && CLASS(c)) return (char *)CLASS(c)(c, O_GET, NULL); if (SECRET(c) && c->str) return c->str; return field(c) ? etext(c) : c->text; }
void ctl_set_edit(CONTROL *c, const char *s) {
    FORM *f = c->form; int on; if (!build(f)) return; on = f->win && f->edit == fob(c);
    if (on) cursor(f, 0); strncpy(etext(c), s, c->max); etext(c)[c->max] = 0; if (SECRET(c)) secret_set(c); if (on) f->idx = strlen(etext(c)); ctl_redraw(c); if (on) cursor(f, 1);
}
void ctl_set_text(CONTROL *c, const char *s) {
    FORM *f = c->form;
    if (c->type != CT_IMAGE && CLASS(c)) { CLASS(c)(c, O_TEXT, (void *)s); ctl_redraw(c); return; } if (f && f->kind != FK_DESKTOP && !build(f)) return;
    if (c->type == CT_EDIT) { ctl_set_edit(c, s); return; }
    if (c->flags & CF_OWNED) free(c->text); c->flags |= CF_OWNED;
    c->text = copy(s, 0); if (c->type == CT_LIST || c->type == CT_COMBO) { c->top = 0; c->value = -1; } else if (c->type == CT_TABS || c->type == CT_IMAGE || c->type == CT_PAGES) c->value = 0;
    if (f && f->kind == FK_DESKTOP) { if (CLASS(c)) CLASS(c)(c, O_TEXT, (void *)s); ctl_redraw(c); return; }
    if (f) { OBJECT *o = &f->tree[c->ob]; if (c->type == CT_CHECK || c->type == CT_RADIO) o[2].ob_spec = (long)c->text; else if (c->type == CT_BOX) { if (o->ob_head > 0) ((TEDINFO *)o[1].ob_spec)->te_ptext = c->text; } else if (c->type < CT_LIST) { if (c->type == CT_BUTTON && object_hook[0]) object_hook[0](c, O_TEXT, NULL); o->ob_spec = (long)face(c); } else if (CLASS(c)) CLASS(c)(c, O_TEXT, (void *)s); ctl_redraw(c); }
}
long ctl_value(CONTROL *c) { return c->value; }
void ctl_range(CONTROL *c, long low, long high, long step) { c->low = low; c->high = high; c->step = step ? step : 1; ctl_set(c, c->value); if (c->type == CT_PROGRESS) ctl_redraw(c); }
CONTROL *_form_group(CONTROL *c) { FORM *f = c->form; int i; for (i = 0; i < f->n; i++) { CONTROL *b = &f->ctl[i]; if (b->type == CT_BOX && c->x >= b->x && c->y >= b->y && c->x < b->x + b->w && c->y < b->y + b->h) return b; } return NULL; }
/* A bar that moves on: only the piece between the old end and the new one is painted, and nothing if that is the same
 * dot. All of it, white first and then the colour, flickered with each step. */
static int bar_end(CONTROL *c, int room, long v)
{
    long all = c->high - c->low;

    v -= c->low;
    while (all > 60000)
    {
        all >>= 1;
        v >>= 1;
    }
    return v * room / all;
}
static void bar_moved(CONTROL *c, long old)
{
    GRECT r, q;
    int a, b;

    if (!c->form->win)
        return;
    ctl_rect(c, &r);
    a = bar_end(c, r.w - 2, old);
    b = bar_end(c, r.w - 2, c->value);
    q = r;
    if (a != b)
    {
        if (a > b)
        {
            int t = a;

            a = b;
            b = t;
        }
        if (theme_hook)         /* its end may be round */
            a = a > r.h ? a - r.h : 0;
        q.x = r.x + 1 + a;
        q.w = b - a;
        if (theme_hook)
            q.w += 1;
        _form_paint(c->form, &q);
    }
    if (r.h >= app_ch && bar_end(c, 100, old) != bar_end(c, 100, c->value))     /* with its number */
    {
        q.w = 5 * app_cw;
        q.x = r.x + (r.w - q.w) / 2;
        _form_paint(c->form, &q);
    }
}
void ctl_set(CONTROL *c, long v) {
    FORM *f = c->form; int i;
    if (f && f->kind == FK_DESKTOP) { c->value = v; if (CLASS(c)) CLASS(c)(c, O_VALUE, NULL); ctl_redraw(c); return; } if (!f || !build(f)) { c->value = v; return; }
    if (c->type >= CT_SPIN && c->type <= CT_PROGRESS) { if (v > c->high) v = c->high; if (v < c->low) v = c->low; if (v == c->value) return; }
    if (c->type == CT_PROGRESS) { long old = c->value; c->value = v; bar_moved(c, old); return; }
    if (c->type == CT_COMBO) { c->value = v; if (c->max && v >= 0) { char b[80]; int n = c->max; char *s = nth(c->text, v); if (n > 79) n = 79; if (s) { if (n > strcspn(s, "\n")) n = strcspn(s, "\n"); memcpy(b, s, n); b[n] = 0; ctl_set_edit(c, b); } } }
    if (c->type == CT_TABS || c->type == CT_PAGES) { int on = f->win && cursor_on; if (v < 0 || (v >= lines(c) && c->type == CT_TABS)) return; if (on) cursor(f, 0); c->value = v; pages(f); ctl_redraw(c); if (on) cursor(f, 1); return; }
    if (c->type == CT_RADIO && v) for (i = 0; i < f->n; i++) { CONTROL *o = &f->ctl[i]; if (o->type == CT_RADIO && o != c && o->value && _form_group(o) == _form_group(c)) { o->value = 0; f->tree[o->ob + 1].ob_state = state_of(o); ctl_redraw(o); } }
    c->value = v; if (c->type == CT_CHECK || c->type == CT_RADIO) f->tree[c->ob + 1].ob_state = state_of(c);
    if (c->type == CT_LIST && v >= 0) { if (v < c->top) c->top = v; if (v >= c->top + rows(c)) c->top = v - rows(c) + 1; }
    if (CLASS(c)) CLASS(c)(c, O_VALUE, NULL); ctl_redraw(c);
}
char *ctl_line(CONTROL *c, char *b, int size) { char *s = field(c) ? etext(c) : c->value < 0 && c->type != CT_DATE ? NULL : c->type == CT_FILES && CLASS(c) ? (char *)CLASS(c)(c, O_GET, c) : nth(ctl_text(c), c->type == CT_DATE ? 0 : c->value); int n = s ? strcspn(s, "\n") : 0; if (n > size - 1) n = size - 1; if (n) memcpy(b, s, n); b[n] = 0; return b; }
void ctl_enable(CONTROL *c, int on) { FORM *f = c->form; if (on) c->flags &= ~CF_DISABLED; else c->flags |= CF_DISABLED; if (f && f->tree) { OBJECT *o = &f->tree[c->ob]; if (c->type == CT_CHECK || c->type == CT_RADIO) { o[1].ob_state = state_of(c); o[2].ob_state = on ? 0 : OS_DISABLED; } else if (c->type == CT_COMBO && c->max) o[1].ob_state = state_of(c); else if (c->type < CT_COMBO) o->ob_state = state_of(c); ctl_redraw(c); } }
void ctl_hide(CONTROL *c, int h) { FORM *f = c->form; if (h) c->flags |= CF_HIDDEN; else c->flags &= ~CF_HIDDEN; if (f && f->kind == FK_DESKTOP) { ctl_redraw(c); return; } if (f && f->tree) { int on = f->win && cursor_on; if (on) cursor(f, 0); pages(f); ctl_redraw(c); if (on) cursor(f, 1); } }
/* a grid can have the keys instead of a text field: then edit is 0 and idx tells which one, as -1 - its number */
static void grid_keys(FORM *f, CONTROL *c) { CONTROL *was = keys_hook && !f->edit ? _form_focus(f) : NULL; if (f->edit) { cursor(f, 0); f->edit = 0; } f->idx = -1 - (int)(c - f->ctl); if (keys_hook && was != c) { if (was) ctl_redraw(was); ctl_redraw(c); } }
void ctl_focus(CONTROL *c) { FORM *f = c->form; CONTROL *was; if (build(f) && (c->type == CT_GRID || (keys_hook && !field(c) && !(c->flags & CF_DISABLED))) && !away(c)) { grid_keys(f, c); if (f->win && keys_hook) into_view(f, c); return; } if (!build(f) || !field(c) || c->flags & CF_DISABLED || away(c)) return; if (f->win) cursor(f, 0); was = keys_hook && !f->edit ? _form_focus(f) : NULL; f->edit = fob(c); f->idx = strlen(etext(c)); if (was) ctl_redraw(was); if (f->win) { into_view(f, c); cursor(f, 1); } }
static int menu_dirty;
void menu_label(MENUITEM *m, const char *s) { if (!strcmp(m->text, s)) return; m->text = copy(s, 0); menu_dirty = 1; }       /* the menu is made again before the next event */
void menu_enable(MENUITEM *m, int on) { if (!(m->flags & CF_DISABLED) == !!on) return; if (on) m->flags &= ~CF_DISABLED; else m->flags |= CF_DISABLED; if (menu_tree && m->ob) menu_ienable(menu_tree, m->ob, on); }
void menu_check(MENUITEM *m, int on) { if (on) m->flags |= CF_CHECKED; else m->flags &= ~CF_CHECKED; if (menu_tree && m->ob) menu_icheck(menu_tree, m->ob, on); }

/* ---- the menu bar ---- */
/* TOS up to 4 keeps what is below a menu in a buffer of a quarter of the screen, and does not look whether it fits: a menu that is
 * too big loses its lines first, then its shortcuts, which still work, and at last the ends of its words */
static int menu_fits(int wide, int rows) { long words = (wide * app_cw + 32) / 16; return words * 2 * (rows * app_ch + 2) <= (long)desk.w / 8 * (desk.y + desk.h) / 4; }
static int menu_wide(MENUITEM *k, int keys) { int wide = 0; for (; k->kind == MK_ITEM || k->kind == MK_LINE; k++) if (k->kind == MK_ITEM && *k->text) { char *t = strchr(k->text, '\t'); int l = (t && !keys ? t - k->text : strlen(k->text)) + (t && keys ? 5 : 3); if (l > wide) wide = l; } return wide; }
static void make_menu(void) {
    MENUITEM *m; int no_lines, keys, n = 14, nt = 1, x, o, i, bar, act, screen, title, box_, y, wide; OBJECT *t; char *blank;
    for (m = app_menu; m->kind != MK_END; m++) { m->ob = 0; n++; if (m->kind == MK_TITLE) { n++; nt++; } }
    t = menu_tree = calloc(n + 2, sizeof(OBJECT)); menu_owner = calloc(n + 2, sizeof(short)); blank = "-----------------------------------------------------------------------"; if (!t) return;
    obj(t, G_IBOX, 0, 0, 0, 0, 0, desk.w, desk.y + desk.h); t->ob_next = t->ob_head = t->ob_tail = -1; o = 1;
    bar = o; add(t, 0, o); obj(&t[o++], G_BOX, 0, 0, 0x1100, 0, 0, desk.w, desk.y); act = o; add(t, bar, o); obj(&t[o++], G_IBOX, 0, 0, 0, 2 * app_cw, 0, 0, desk.y);
    about_line = malloc(40); strcpy(about_line, "  "); strncat(about_line, app_name, 20); strcat(about_line, "... ");
    x = 0; for (i = -1; i < 0 || app_menu[i].kind != MK_END; i++) if (i < 0 || app_menu[i].kind == MK_TITLE) { char *s = copy(" ", i < 0 ? 24 : strlen(app_menu[i].text) + 2); if (i < 0) { int j; strncat(s, app_name, 20); for (j = 0; s[j]; j++) s[j] = toupper(s[j]); strcat(s, " "); } if (i >= 0) { strcat(s, app_menu[i].text); strcat(s, " "); } add(t, act, o); obj(&t[o++], G_TITLE, 0, 0, (long)s, x, 0, strlen(s) * app_cw, desk.y); x += strlen(s) * app_cw; }
    t[act].ob_width = x; screen = o; add(t, 0, o); obj(&t[o++], G_IBOX, 0, 0, 0, 0, desk.y, desk.w, desk.h); title = act + 1;
    box_ = o; add(t, screen, o); obj(&t[o++], G_BOX, 0, 0, 0xFF1100, 2 * app_cw, 0, 0, 0); wide = strlen(about_line) > 20 ? strlen(about_line) : 20;
    for (i = 0; i < 8; i++) { menu_owner[o] = i ? -2 : -1; add(t, box_, o); obj(&t[o++], G_STRING, 0, i == 1 ? OS_DISABLED : 0, i ? i == 1 ? (long)(blank + 71 - wide) : (long)"  Desk accessory " : (long)about_line, 0, i * app_ch, wide * app_cw, app_ch); }
    t[box_].ob_width = wide * app_cw; t[box_].ob_height = 8 * app_ch;
    for (m = app_menu; m->kind != MK_END; ) {
        MENUITEM *k; title++; { int items = 0, all_ = 0; no_lines = 0; keys = 1; for (k = m + 1; k->kind == MK_ITEM || k->kind == MK_LINE; k++) if (k->kind == MK_LINE || *k->text) { all_++; items += k->kind == MK_ITEM; }
            wide = menu_wide(m + 1, 1); if (!menu_fits(wide, all_)) { no_lines = 1; if (!menu_fits(wide, items)) { keys = 0; wide = menu_wide(m + 1, 0); while (wide > 8 && !menu_fits(wide, items)) wide--; if (menu_fits(wide, all_)) no_lines = 0; } } }
        box_ = o; add(t, screen, o); { int at = t[act].ob_x + t[title].ob_x; if (at + wide * app_cw > desk.w - 2) at = desk.w - 2 - wide * app_cw; obj(&t[o++], G_BOX, 0, 0, 0xFF1100, at < 0 ? 0 : at, 0, wide * app_cw, 0); } y = 0;
        for (k = m + 1; k->kind == MK_ITEM || k->kind == MK_LINE; k++) {
            char *s; if (k->kind == MK_ITEM ? !*k->text : no_lines) continue; if (k->kind == MK_LINE) s = blank + 71 - wide; else { char *tab = strchr(k->text, '\t'); int a = tab ? tab - k->text : strlen(k->text), b = tab && keys ? strlen(tab + 1) : 0; if (a > wide - 2) a = wide - 2; s = malloc(wide + 1); memset(s, ' ', wide); s[wide] = 0; memcpy(s + 2, k->text, a); if (b) memcpy(s + wide - b - 1, tab + 1, b); }   /* the shortcut to the right */
            k->ob = o; menu_owner[o] = k - app_menu + 1; add(t, box_, o); obj(&t[o++], G_STRING, 0, (k->kind == MK_LINE || k->flags & CF_DISABLED ? OS_DISABLED : 0) | (k->flags & CF_CHECKED ? OS_CHECKED : 0), (long)s, 0, y, wide * app_cw, app_ch); y += app_ch;
        }
        t[box_].ob_height = y; m = k;
    }
    t[o-1].ob_flags |= OF_LASTOB; menu_bar(t, 1);
}
/* an entry can open a form and call a routine: then the routine gets the form, after a modal one is closed */
static void menu_again(void) {                  /* the entries have other texts */
    OBJECT *t = menu_tree; int i; menu_dirty = 0; if (!t) return; menu_bar(t, 0);
    for (i = 1; ; i++) { if (t[i].ob_type == G_TITLE || (t[i].ob_type == G_STRING && menu_owner[i] > 0 && app_menu[menu_owner[i]-1].kind == MK_ITEM)) free((char *)t[i].ob_spec); if (t[i].ob_flags & OF_LASTOB) break; }
    free(menu_owner); free(about_line); free(t); make_menu();
}
static void menu_click(MENUITEM *m) { if (!m->ob || menu_tree[m->ob].ob_state & OS_DISABLED) return; if (m->opens) form_show(m->opens); if (m->click && !quit) m->click(m->opens, (CONTROL *)m); }

/* for keys.c: where title n is (0: the program's own), and its first entry. 0: there are no more */
int _menu_where(int n, GRECT *r, MENUITEM **first) { OBJECT *t = menu_tree; int o, i; MENUITEM *m = app_menu; if (!t || menu_dirty) return 0; o = t[t[t->ob_head].ob_head].ob_head; for (i = 0; i < n && t[o].ob_type == G_TITLE; i++) o = t[o].ob_next; if (t[o].ob_type != G_TITLE) return 0; objc_offset(t, o, &r->x, &r->y); r->w = t[o].ob_width; r->h = t[o].ob_height; for (i = 0; m->kind != MK_END && i < n; m++) if (m->kind == MK_TITLE) i++; *first = n ? m : NULL; return o; }
void _menu_title(int o, int on) { menu_tnormal(menu_tree, o, !on); }
static void about_(void) { if (app_about_form) form_show(app_about_form); else app_alert(1, app_about); }
void _menu_about(void) { about_(); }

/* ---- events ---- */
static void press(FORM *f, CONTROL *c) {        /* a button does its work */
    if (c->click) c->click(f, c);
    if (c->flags & (CF_CLOSE | CF_CANCEL) && f->win) { f->result = c->flags & CF_CANCEL ? 0 : c - f->ctl + 1; form_close(f); }
}
static void click(FORM *f, int x, int y, int n) {
    int o; CONTROL *c; GRECT r; short mx, my, mb, ks; drag_c = NULL;
    if (gripped(f)) { wind_rect(f->win, WF_WORKXYWH, &r); if (x >= r.x + r.w - 15 && y >= r.y + r.h - 15) { short m[8], w, h; wind_rect(f->win, WF_CURRXYWH, &r); wind_update(BEG_MCTRL); graf_rubberbox(r.x, r.y, 8 * app_cw, 4 * app_ch, &w, &h); wind_update(END_MCTRL); m[0] = WM_SIZED; m[3] = f->win; m[4] = r.x; m[5] = r.y; m[6] = w; m[7] = h; _form_message(m); return; } } if (f->doc && y >= f->tree->ob_y + f->tree->ob_height) { f->clicks = n; f->x = x; f->y = y; doc_hook(DOC_CLICK, f, NULL); return; }
    o = objc_find(f->tree, 0, 8, x, y);
    if (o <= 0) return;
    c = &f->ctl[f->owner[o]]; if (c->flags & CF_DISABLED || (_click_b == 2 && c->type != CT_CANVAS)) return;
    ctl_rect(c, &r); f->mx = x - r.x; f->my = y - r.y; f->x = f->mx; f->y = f->my; f->clicks = n; drag_c = c;
    if (field(c) && (c->type == CT_EDIT || x - r.x < r.w - 2 * app_cw - 2)) { int i = 0, l = strlen(etext(c)); font(1); while (i < l && measure(etext(c), i + 1) <= x - r.x + app_cw / 4) i++; font(0); cursor(f, 0); f->edit = fob(c); f->idx = i; cursor(f, 1); return; }
    switch (c->type) {
    case CT_BUTTON: {
        int in = 1, was = 1; f->tree[o].ob_state |= OS_SELECTED; ctl_redraw(c); wind_update(BEG_MCTRL);
        do { graf_mkstate(&mx, &my, &mb, &ks); in = objc_find(f->tree, 0, 8, mx, my) == o; if (in != was) { f->tree[o].ob_state ^= OS_SELECTED; ctl_redraw(c); was = in; } } while (mb & 1);
        wind_update(END_MCTRL); f->tree[o].ob_state &= ~OS_SELECTED; ctl_redraw(c); if (in) press(f, c); return; }
    case CT_CHECK: ctl_set(c, !c->value); if (c->click) c->click(f, c); return;
    case CT_RADIO: if (!c->value) { ctl_set(c, 1); if (c->click) c->click(f, c); } return;
    case CT_LIST:
        if (o != c->ob + 1 && o != c->ob + 2 && x >= r.x + r.w - 2 * app_cw && _theme_drag(c, y, r.y + app_ch, r.h - 2 * app_ch, c->top, rows(c), lines(c), list_from)) return;
        if (o == c->ob + 1 || o == c->ob + 2 || x >= r.x + r.w - 2 * app_cw) {     /* the arrows repeat, between them it goes by pages */
            int d = o == c->ob + 1 ? -1 : o == c->ob + 2 ? 1 : 0, all_ = lines(c), v = rows(c), t, wait = 250; if (!d) d = y - r.y - app_ch < (r.h - 2 * app_ch) * c->top / (all_ ? all_ : 1) ? 1 - v : v - 1; wind_update(BEG_MCTRL);
            do { t = c->top + d; if (t > all_ - v) t = all_ - v; if (t < 0) t = 0; if (t == c->top) break; c->top = t; ctl_redraw(c); evnt_timer(wait); wait = 60; graf_mkstate(&mx, &my, &mb, &ks); } while (mb & 1);
            wind_update(END_MCTRL);
        }
        else { int i = c->top + (y - r.y) / app_ch; if (i < lines(c)) { ctl_set(c, i); if (c->change) c->change(f, c); if (n > 1 && c->click) c->click(f, c); } } return;
    case CT_COMBO: case CT_SPIN: case CT_SLIDER: case CT_TABS: if (widget_click) widget_click(c, x, y); return;
    case CT_LABEL: case CT_CANVAS: case CT_IMAGE: if (c->click) c->click(f, c); return;
    case CT_ICON: case CT_TABLE: case CT_FILES: case CT_TOOLBAR: case CT_DATE: case CT_GRID: if (c->type == CT_GRID || (keys_hook && !f->edit && !f->doc && c->type != CT_TOOLBAR)) grid_keys(f, c); if (CLASS(c)) CLASS(c)(c, O_CLICK, NULL); return;
    }
}
int form_drag(FORM *f) {
    short x, y, b, k; static short lx = -1, ly;
    for (;;) {
        graf_mkstate(&x, &y, &b, &k); if (!(b & 1) || !f->win) { lx = -1; return 0; }
        if (f->doc && !drag_c) { f->x = x; f->y = y; if (doc_hook(DOC_WHERE, f, NULL) || x != lx || y != ly) { lx = x; ly = y; return 1; } }      /* it scrolls when the mouse leaves the window */
        else if (x != lx || y != ly) { if (drag_c) { GRECT r; ctl_rect(drag_c, &r); f->x = x - r.x; f->y = y - r.y; f->mx = f->x; f->my = f->y; } lx = x; ly = y; return 1; }
        evnt_timer(20);
    }
}
static int next_edit(FORM *f, int o, int dir) { int i, n = f->n, k = f->owner[o]; for (i = 0; i < n; i++) { k = (k + dir + n) % n; if (field(&f->ctl[k]) && !(f->ctl[k].flags & CF_DISABLED) && !away(&f->ctl[k])) return fob(&f->ctl[k]); } return o; }
static CONTROL *flagged(FORM *f, int flag) { int i; for (i = 0; i < f->n; i++) if (f->ctl[i].type == CT_BUTTON && f->ctl[i].flags & flag && !(f->ctl[i].flags & CF_DISABLED) && !away(&f->ctl[i])) return &f->ctl[i]; return NULL; }
static int shortcut(int key, int ks) {          /* "\t^S" in a menu text */
    MENUITEM *m; int fkey = (key >> 8 & 255) - 0x3a; if (fkey >= 1 && fkey <= 10 && !(ks & (K_CTRL | K_ALT))) { for (m = app_menu; m->kind != MK_END; m++) if (m->kind == MK_ITEM) { char *t = strchr(m->text, '\t'); if (t && t[1] == 'F' && isdigit(t[2]) && atoi(t + 2) == fkey) { menu_click(m); return 1; } } return 0; }
    if (!(ks & K_CTRL) || !(key & 255) || (key & 255) > 26) return 0;
    for (m = app_menu; m->kind != MK_END; m++) if (m->kind == MK_ITEM) { char *t = strchr(m->text, '\t'); if (t && t[1] == '^' && (t[2] & 31) == (key & 255) && t[3] == 0 && (t[2] != 'M' || (key >> 8 & 255) == 0x32)) { menu_click(m); return 1; } }
    return 0;
}
static void cycle(FORM *f) { FORM **p = all, **q; int n; while (*p && *p != f) p++; for (q = p, n = 0; n < 200; n++) { if (*q) q++; if (!*q) q = all; if (*q == f || !*q) return; if ((*q)->win && !(*q)->tool) { cursor(f, 0); form_show(*q); cursor(*q, 1); return; } } }
/* the Help key: what is this for? The object that has the keys, or the one below the mouse */
static int help(FORM *f) { CONTROL *c = _form_focus(f); short x, y, b, k; if (c && _hint_look(c, -1, -1)) return 1; graf_mkstate(&x, &y, &b, &k); c = wind_find(x, y) == f->win ? _form_at(f, x, y) : NULL; return c && _hint_look(c, -1, -1); }
static void keypress(FORM *f, int key, int ks) {
    CONTROL *c; int a = key & 255, k = key >> 8 & 255;
    if (!modal && (shortcut(key, ks) || (keys_hook && keys_hook(KH_MENU, f, key, ks, NULL)))) return;
    if (ks & K_CTRL && a == 17) { if (!modal) app_quit(); return; }             /* ^Q; a question has to be answered first */
    if (!f) return;
    if (ks & K_CTRL && a == 21) { if (!modal) ask_close(f); return; }           /* ^U closes, ^W goes to the next window */
    if (ks & K_CTRL && a == 23) { if (!modal) cycle(f); return; }
    f->keycode = key; if (f->key) f->key(f, NULL); if (!f->win) return;
    if (k == 0x62 && _hint_look && f->keycode && help(f)) return; if (keys_hook && f->keycode && keys_hook(KH_KEY, f, f->keycode, ks, NULL)) return; if (!f->win) return;
    if (f->doc && !f->edit) { if (f->keycode) doc_hook(DOC_KEY, f, &ks); return; }
    if (a == 13 && (c = flagged(f, CF_DEFAULT)) != NULL) { press(f, c); return; } if (a == 13 && f->edit) return;
    if (k == 0x61) { if ((c = flagged(f, CF_CANCEL)) != NULL) press(f, c); return; }
    if (!f->edit && f->idx < 0 && -1 - f->idx < f->n && (c = &f->ctl[-1 - f->idx])->type == CT_GRID && !away(c) && CLASS(c)) { if (!(ks & (K_CTRL | K_ALT))) CLASS(c)(c, O_KEY, &ks); return; }
    if (!f->edit && !(ks & (K_CTRL | K_ALT))) { int i; for (i = 0; i < f->n; i++) { c = &f->ctl[i]; if ((c->type == CT_TABLE || c->type == CT_FILES || c->type == CT_DATE || c->type == CT_GRID) && !away(c) && CLASS(c)) { CLASS(c)(c, O_KEY, &ks); return; } } }
    if (!f->edit && SCROLLS(f) && (k == 0x48 || k == 0x50 || k == 0x4b || k == 0x4d || k == 0x47)) { GRECT w; int x = f->scroll_x, y = f->scroll_y; wind_rect(f->win, WF_WORKXYWH, &w); if (k == 0x47) x = y = 0; else if (k == 0x48) y -= ks & 3 ? w.h - app_ch : app_ch; else if (k == 0x50) y += ks & 3 ? w.h - app_ch : app_ch; else x += k == 0x4b ? -2 * app_cw : 2 * app_cw; form_scroll(f, x, y); return; }
    if (!f->edit || !is_top(f)) return;
    if (a == 9 || k == 0x50 || k == 0x48) { int o = next_edit(f, f->edit, k == 0x48 || ks & 3 ? -1 : 1); cursor(f, 0); f->edit = o; f->idx = strlen(etext(&f->ctl[f->owner[o]])); into_view(f, &f->ctl[f->owner[o]]); cursor(f, 1); return; }
    if (ks & (K_CTRL | K_ALT)) return;
    c = &f->ctl[f->owner[f->edit]];
    if (SECRET(c) && c->str)
    {
        int at = f->idx, had = strlen(c->text), l;
        graf_mouse(M_OFF, NULL);
        objc_edit(f->tree, f->edit, a >= 32 && a != 127 ? '*' | (key & 0xff00) : key, &f->idx, ED_CHAR);
        graf_mouse(M_ON, NULL);
        l = strlen(c->text);
        if (l != had)
        {
            secret_key(c, key, at, had);
        }
    }
    else
    {
        graf_mouse(M_OFF, NULL);
        objc_edit(f->tree, f->edit, key, &f->idx, ED_CHAR);
        graf_mouse(M_ON, NULL);
    }
    if (c->change && (a >= 32 || a == 8 || a == 27 || a == 127)) c->change(f, c);
}
static FORM *by_window(int w) { EACH(f) if (f->win == w && w) return f; return NULL; }
int (*hook_share)(short *m);                      /* share.c */
static void modal_front(void) { wind_set(modal->win, WF_TOP, modal->win, 0, 0, 0); cursor(modal, 1); }
void _form_message(short *m) {
    if (hook_share && hook_share(m)) return; if (theme_hook) theme_hook(TH_MESSAGE, m, NULL);
    FORM *f = by_window(m[3]); GRECT r; r.x = m[4]; r.y = m[5]; r.w = m[6]; r.h = m[7];
    if (_isacc && m[0] == AP_TERM) { quit = 2; return; }
    if (_isacc && m[0] == AC_OPEN) { if (app_forms[0]) form_show(app_forms[0]); return; }
    if (_isacc && m[0] == AC_CLOSE) { EACH(g) { g->win = 0; g->modal = 0; } modal = NULL; cursor_on = 0; return; }        /* another program ended: the AES has closed them */
    if (m[0] == AP_TERM) { app_quit(); if (!quit) { short t[8]; memset(t, 0, sizeof t); t[0] = 51; shel_write(10, 0, 0, (char *)t, NULL); } return; }       /* AP_TFAIL: a document has to be saved */
    if (m[0] == MN_SELECTED) { int o = menu_owner[m[4]]; menu_tnormal(menu_tree, m[3], 1); if (!modal) { if (o == -1) about_(); else if (o > 0) menu_click(&app_menu[o-1]); } return; }
    if (!f) return;
    if (m[0] == WM_REDRAW) { if (hush_off(f) == 2) form_redraw(f); else _form_paint(f, &r); return; }
    /* while a dialog waits, the others can still be moved, looked at and scrolled, but not closed or changed */
    if (modal && f != modal && !(m[0] == WM_TOPPED || m[0] == WM_ONTOP || m[0] == WM_NEWTOP || m[0] == WM_UNTOPPED || m[0] == WM_BOTTOMED || m[0] == WM_MOVED || m[0] == WM_ARROWED || m[0] == WM_VSLID || m[0] == WM_HSLID)) { modal_front(); return; }
    if (f->doc && doc_hook(DOC_MESSAGE, f, m)) return;
    if (m[0] == WM_ARROWED || m[0] == WM_VSLID || m[0] == WM_HSLID) { CONTROL *c = barred(f); if (c) { short v[2]; v[0] = m[0]; v[1] = m[4]; if (!f->iconified) CLASS(c)(c, O_SCROLL, v); return; } }
    switch (m[0]) {
    case WM_TOPPED: { EACH(g) if (g->win && is_top(g)) cursor(g, 0); } wind_set(f->win, WF_TOP, f->win, 0, 0, 0); cursor(f, 1); break;
    case WM_ONTOP: case WM_NEWTOP: cursor(f, 1); break; case WM_UNTOPPED: cursor_on = 0; break;
    case WM_CLOSED: ask_close(f); break; case WM_BOTTOMED: cursor(f, 0); wind_set(f->win, WF_BOTTOM, 0, 0, 0, 0); break;
    case WM_MOVED: { int on = cursor_on && is_top(f); if (on) cursor(f, 0); _form_snap(f, &r); wind_set(f->win, WF_CURRXYWH, r.x, r.y, r.w, r.h); place(f); if (on) cursor(f, 1); break; }
    case WM_SIZED: case WM_FULLED:
        if (!f->sizable) break; cursor(f, 0); if (m[0] == WM_FULLED) { wind_rect(f->win, f->fulled ? WF_PREVXYWH : WF_FULLXYWH, &r); f->fulled = !f->fulled; } else f->fulled = 0;
        { GRECT i, o; i.x = i.y = 0; i.w = sx(f->w); i.h = fh(f); if (f->parts & WP_BOTTOM) i.w = 12 * app_cw; if (f->parts & WP_RIGHT) i.h = 4 * app_ch; wind_calc(WC_BORDER, parts(f), &i, &o); if (r.w < o.w) r.w = o.w; if (r.h < o.h) r.h = o.h; }          /* never smaller than it was drawn, unless it can scroll */
        _form_snap(f, &r); wind_set(f->win, WF_CURRXYWH, r.x, r.y, r.w, r.h); hush_soon(f); sized(f); place(f); cursor(f, 1); break;
    case WM_ARROWED: { int x = f->scroll_x, y = f->scroll_y, dx = r.x; wind_rect(f->win, WF_WORKXYWH, &r); switch (dx) { case 0: y -= r.h - app_ch; break; case 1: y += r.h - app_ch; break; case 2: y -= app_ch; break; case 3: y += app_ch; break; case 4: x -= r.w - 4 * app_cw; break; case 5: x += r.w - 4 * app_cw; break; case 6: x -= 2 * app_cw; break; case 7: x += 2 * app_cw; } form_scroll(f, x, y); break; }
    case WM_VSLID: case WM_HSLID: { int at = r.x; wind_rect(f->win, WF_WORKXYWH, &r); if (m[0] == WM_VSLID) form_scroll(f, f->scroll_x, (int)((long)(f->tree->ob_height - r.h) * at / 1000)); else form_scroll(f, (int)((long)(f->tree->ob_width - r.w) * at / 1000), f->scroll_y); break; }
    case WM_ICONIFY: cursor(f, 0); f->iconified = 1; wind_set(f->win, WF_ICONIFY, r.x, r.y, r.w, r.h); place(f); break;
    case WM_UNICONIFY: f->iconified = 0; wind_set(f->win, WF_UNICONIFY, r.x, r.y, r.w, r.h); if (f->sizable) hush_soon(f); sized(f); place(f); cursor(f, 1); break;
    }
}
/* the window events. Looking at what has become of the windows, instead of at messages, finds everything: also what the program itself has done */
static int windows_changed(void) {              /* 1: a routine has run, and may have opened or closed windows */
    EACH(f) if (f->win && (f->resize || f->move || f->front || f->iconify)) {
        GRECT r; HANDLER h = NULL; int top;
        if (f->was != f->iconified) { f->was = f->iconified; h = f->iconify; }
        else if (!f->iconified) {
            wind_rect(f->win, WF_WORKXYWH, &r);
            if (r.w != f->wide || r.h != f->high) { if (!f->wide) { f->left = r.x; f->top = r.y; } f->wide = r.w; f->high = r.h; h = f->resize; }
            else if (r.x != f->left || r.y != f->top) { f->left = r.x; f->top = r.y; h = f->move; }
        }
        if (!h && f->front && (top = is_top(f)) != f->in_front) { f->in_front = top; h = f->front; }
        if (h) { h(f, NULL); return 1; }
    }
    return 0;
}
OBJECT *_app_menu_tree(void) { return menu_tree; }
static FORM *top_form(void) { short w, d; wind_get(0, WF_TOP, &w, &d, &d, &d); return by_window(w); }
FORM *_form_window(int w) { return by_window(w); }
void app_key(int key, int ks) { if (!modal && hook_keys && hook_keys(key, ks)) return; FORM *f = modal ? modal : top_form(); if (!f && _desk_form) { if (shortcut(key, ks) || (keys_hook && keys_hook(KH_MENU, _desk_form, key, ks, NULL))) return; f = _desk_form; f->keycode = key; if (f->key) f->key(f, NULL); if (f->keycode) desk_hook(DESK_RUN, f, NULL, NULL); return; } if (f) keypress(f, key, ks); else if (!shortcut(key, ks) && !(keys_hook && !modal && keys_hook(KH_MENU, NULL, key, ks, NULL)) && hook_key) { short w, d; wind_get(0, WF_TOP, &w, &d, &d, &d); hook_key(w, key, ks); } }
/* what a program driven by a script needs (strex.c) */
FORM *form_waiting(void) { return modal; }
FORM *form_top(void) { return modal ? modal : top_form(); }
FORM *form_next(FORM *f) { FORM **p = all; if (!f) return *p; while (*p && *p != f) p++; return *p ? p[1] : NULL; }
void form_front(FORM *f) { if (!f->win || is_top(f)) return; { EACH(g) if (g->win && is_top(g)) cursor(g, 0); } cursor_on = 0; wind_set(f->win, WF_TOP, f->win, 0, 0, 0); cursor(f, 1); }
int ctl_usable(CONTROL *c) { return c->form && c->form->win && !(c->flags & CF_DISABLED) && !away(c); }
void ctl_press(CONTROL *c) { FORM *f = c->form; if (c->type == CT_BUTTON) press(f, c); else if (c->type == CT_CHECK || c->type == CT_RADIO) { if (c->type == CT_CHECK || !c->value) { ctl_set(c, !c->value); if (c->click) c->click(f, c); } } else if (c->type == CT_EDIT) ctl_focus(c); else if (c->click) c->click(f, c); }
int menu_run(MENUITEM *m, int go) { if (modal || !menu_tree || !m->ob || menu_tree[m->ob].ob_state & OS_DISABLED) return 0; if (go) menu_click(m); return 1; }
/* the object of a form at a place on the screen */
CONTROL *_form_at(FORM *f, int x, int y) { int o; if (!f->tree || f->iconified) return NULL; o = objc_find(f->tree, 0, 8, x, y); return o > 0 ? &f->ctl[f->owner[o]] : NULL; }
/* Over: is there an object that wants to know that the mouse is on it? Then we look ten times a second */
static CONTROL *under;
static int wants_over(void) { int i; EACH(f) if (f->win || f == _desk_form) for (i = 0; i < f->n; i++) if (f->ctl[i].over) return 1; return under != NULL; }
void _form_again(const GRECT *r) { GRECT a = *r; wind_update(BEG_UPDATE); form_dial(FMD_FINISH, &a); wind_update(END_UPDATE); { EACH(f) if (f->win) { short m[8]; m[0] = WM_REDRAW; m[1] = apid; m[2] = 0; m[3] = f->win; m[4] = a.x; m[5] = a.y; m[6] = a.w; m[7] = a.h; _form_message(m); } } }
static void look_hint(int x, int y) { int w = wind_find(x, y); FORM *f = modal ? w == modal->win ? modal : NULL : w ? by_window(w) : NULL; _hint_look(f ? _form_at(f, x, y) : NULL, x, y); }
static void look_over(int x, int y) {
    int w = wind_find(x, y); FORM *f = modal ? w == modal->win ? modal : NULL : w ? by_window(w) : NULL; CONTROL *c = f ? _form_at(f, x, y) : NULL; if (!w && _desk_form && !modal) desk_hook(DESK_LOOK, _desk_form, NULL, &c); if (c && !c->over) c = NULL; if (c == under) return;
    { CONTROL *old = under; under = c; if (old && old->form && old->over) { old->form->over = 0; old->over(old->form, old); } } if (c && c == under) { c->form->over = 1; c->over(c->form, c); }
}
/* all windows go and come back, around another program under a single-tasking system */
void _form_windows(int open) {
    static GRECT keep[24]; int n = 0; EACH(f) { if (!f->win || n == 24) continue; if (!open) { cursor(f, 0); wind_rect(f->win, WF_CURRXYWH, &keep[n++]); wind_close(f->win); wind_delete(f->win); } else { f->win = wind_create(parts(f), f->doc || f->sizable ? &desk : &keep[n]); if (f->win < 0) f->win = 0; else { wind_str(f->win, WF_NAME, f->title); wind_open(f->win, &keep[n]); place(f); cursor(f, 1); } n++; } }
}
short _click_x, _click_y;                       /* where the last click was: dragging starts there */
short _mouse_b, _click_b, _buttons[3] = { 2, 1, 1 };      /* which mouse button it was; what the AES is asked for. 0x101, 3, 0: the first click of either, at once, without waiting for a second one */
/* An event that app_waiting has found: the AES gives it only once, so it is kept here until event() takes it */
static struct { short have, msg[8], x, y, b, ks, key, n; } found;
static long asked_at;
static long ticks_now(void) { return TICKS200; }
int _app_waiting(int events)
{
    long t;
    if (found.have || quit)
    {
        return 1;
    }
    t = Supexec(ticks_now);
    if (t - asked_at < 20 && t >= asked_at)     /* ten times a second: with MultiTOS on an ST the question costs 10 ms */
    {
        return 0;
    }
    found.have = evnt_multi(events | MU_TIMER, _buttons[0], _buttons[1], _buttons[2], 0, NULL, 0, NULL, found.msg, 0, &found.x, &found.y, &found.b, &found.ks, &found.key, &found.n) & ~MU_TIMER;
    asked_at = Supexec(ticks_now);
    return found.have != 0;
}
/* the same for a program that asks the AES itself, with portform.h: what was found comes first, or later keys would overtake it */
int _app_take(int flags, short *msg, short *x, short *y, short *b, short *ks, short *key, short *n)
{
    int e = found.have & flags & (MU_MESAG | MU_KEYBD | MU_BUTTON);
    if (!e)
    {
        return 0;
    }
    found.have &= ~e;
    if (e & MU_MESAG)
    {
        memcpy(msg, found.msg, sizeof found.msg);
    }
    *x = found.x;
    *y = found.y;
    *b = found.b;
    *ks = found.ks;
    *key = e & MU_KEYBD ? found.key : 0;
    *n = e & MU_BUTTON ? found.n : 0;
    return e;
}
int app_waiting(void)
{
    return _app_waiting(MU_MESAG | MU_KEYBD | MU_BUTTON);
}
static int event(int poll) {
    if (menu_dirty) menu_again();
    { int n_ = 0; while (!quit && windows_changed() && ++n_ < 20) ; if (quit) return 0; }          /* not for ever, if a routine always moves its window */
    static long waited; int seen = 0; short m[8], x, y, b, ks, key, n; int e; FORM *late = hush_next(); if (_desk_form) desk_hook(DESK_RUN, _desk_form, NULL, NULL);
    if (found.have) { e = found.have; found.have = 0; memcpy(m, found.msg, sizeof m); x = found.x; y = found.y; b = found.b; ks = found.ks; key = found.key; n = found.n; }
    else e = evnt_multi(MU_MESAG | MU_BUTTON | MU_KEYBD | (hook_ms || poll || late || (seen = wants_over() || _hint_look) || (_desk_form && _desk_form->palette) ? MU_TIMER : 0), _buttons[0], _buttons[1], _buttons[2], 0, NULL, 0, NULL, m, poll || late ? 0 : seen && (!hook_ms || hook_ms > 100) ? 100 : hook_ms ? hook_ms : 1000, &x, &y, &b, &ks, &key, &n);
    asked_at = Supexec(ticks_now);
    if (late && !(e & MU_MESAG) && late->win && hush_off(late)) form_redraw(late);
    if (e & MU_TIMER && !poll && !late) { int go = !seen || hook_ms <= 100; if (!go) { waited += 100; if (waited >= hook_ms) { waited = 0; go = 1; } } if (go && hook_timer && hook_ms) hook_timer(); }
    _mouse_b = b;
    if (_hint_look && !poll && !quit) {        /* once the mouse has rested for some seconds a hint has come and gone: nothing to look at until it moves */
        static short at_x, at_y, rest; if (x != at_x || y != at_y || e != MU_TIMER) { at_x = x; at_y = y; rest = 0; }
        if (e == MU_TIMER) { if (rest < 100) { rest++; look_hint(x, y); } } else if (e) _hint_look(NULL, 0, 0); }
    if (seen && !quit) { look_over(x, y); if (e & MU_TIMER && e == MU_TIMER) { if (_bury) _bury(); } }
    if (e & MU_MESAG && hook_first && hook_first(m)) e &= ~MU_MESAG;
    if (e & MU_MESAG && !(hook_message && m[0] != MN_SELECTED && !by_window(m[3]) && (!modal || m[0] == WM_REDRAW || m[0] == WM_MOVED || m[0] == AP_TERM) && hook_message(m))) _form_message(m);
    if (e & MU_KEYBD && !quit) app_key(key, ks);
    if (e & MU_BUTTON && !quit) { int w = wind_find(x, y); _click_x = x; _click_y = y; _click_b = b; FORM *f = by_window(w); if (!f && w && !modal && hook_button) { hook_button(w, x, y, n, ks); return e; } if (!w && _desk_form && !modal) { short at[4]; at[0] = x; at[1] = y; at[2] = n; at[3] = ks; desk_hook(DESK_CLICK, _desk_form, NULL, at); } else if (f && modal && f != modal) modal_front(); else if (f && !f->iconified) { shift = ks; click(f, x, y, n); } }
    if (_bury) _bury();
    return e & ~MU_TIMER;
}
int app_poll(void) { int n = 0; while (!quit && event(1) && ++n < 50) ; return !quit; }
int form_modal(FORM *f) { FORM *old = modal; f->modal = 1; if (!form_show(f)) { f->modal = 0; return 0; } modal = f; while (f->win && !quit) event(0); f->modal = 0; modal = old; if (old && old->win) cursor(old, 1); if (f->done && !quit) f->done(f, NULL); return f->result; }
/* waits too, but all the other windows and the menu bar go on working: before the next step the program has to look whether what it is about is still there */
int form_wait(FORM *f)
{
    if (f->win)
    {
        form_front(f);
        return 0;
    }
    f->result = 0;
    if (!form_show(f))
    {
        return 0;
    }
    while (f->win && !quit)
    {
        event(0);
    }
    return quit ? 0 : f->result;
}
static int any_open(void) { EACH(f) if (f->win) return 1; return 0; }
static void station(void) { short in[11], wo[57]; int i; for (i = 0; i < 10; i++) in[i] = 1; in[10] = 2; app_vdi = v_opnvwk(in, wo); app_colours = wo[13]; app_3d = app_colours >= 16 && aes_version >= 0x340; app_face = app_3d ? 8 : 0; app_dark = app_3d ? 9 : 1; vst_alignment(app_vdi, 0, 5); find_font(); if (theme_hook) theme_hook(TH_START, NULL, NULL); }
static void leave_station(void) { if (theme_hook) theme_hook(TH_LEAVE, NULL, NULL); if (fonts) vst_unload_fonts(app_vdi); fonts = 0; v_clsvwk(app_vdi); app_vdi = 0; }
/* around running another program under a single-tasking TOS; close your own windows first */
void app_suspend(void) { if (menu_tree) menu_bar(menu_tree, 0); leave_station(); appl_exit(); }
void app_resume(void) { appl_init(); station(); graf_mouse(ARROW, NULL); wind_update(BEG_UPDATE); form_dial(FMD_FINISH, &desk); wind_update(END_UPDATE); if (menu_tree) menu_bar(menu_tree, 1); }
static void prepare(FORM *f) {
    int i; for (i = 0; i < f->n; i++) {
        CONTROL *c = &f->ctl[i]; c->form = f; if (c->type == CT_EDIT) c->text = copy(c->text, 80); if (SECRET(c)) secret_set(c); if (c->type == CT_LIST) c->value = -1;
        if (CLASS(c)) CLASS(c)(c, O_MAKE, NULL);
        if (c->type == CT_COMBO) { c->str = calloc(1, 80); if (c->max) { int n = strcspn(c->text, "\n"); if (n > c->max) n = c->max; if (c->str) memcpy(c->str, c->text, n); } }
        if (c->type >= CT_SPIN && c->type <= CT_PROGRESS) { char *s = c->text; c->low = strtol(s, &s, 10); c->high = strtol(s, &s, 10); c->step = strtol(s, &s, 10); if (c->high <= c->low) c->high = c->low + 100; if (!c->step) c->step = 1; c->value = c->low; }
    }
}
int form_add(FORM *f) { FORM **a; int n = 0; while (all[n]) if (all[n++] == f) return 1; a = malloc((n + 2) * sizeof(FORM *)); if (!a) return 0; memcpy(a, all, n * sizeof(FORM *)); a[n] = f; a[n+1] = NULL; if (all != app_forms) free(all); all = a; prepare(f); return 1; }
void form_drop(FORM *f) {
    int i; FORM **p = all; if (f->win) form_close(f); while (*p && *p != f) p++; if (!*p) return; do p[0] = p[1]; while (*p++);
    for (i = 0; i < f->n; i++) { CONTROL *c = &f->ctl[i]; if (c->type == CT_EDIT || c->flags & CF_OWNED) free(c->text); free(c->str); if (CLASS(c)) CLASS(c)(c, O_FREE, NULL); } free(f->tree); free(f->ted); free(f->owner); free(f->tmpl); f->tree = NULL;
}
/* a desk accessory waits for its entry in the first menu to be chosen, and never ends unless the system says so. It has the
 * VDI only while a window is open, since the screen may change in between */
static void accessory(void) {
    char *n = malloc(24); void *room; int first = 1; if (n) { strcpy(n, "  "); strncat(n, app_name, 18); menu_register(apid, n); }
    if (aes_count == 1) { _heap_fixed = -1; room = malloc(65536); free(room); _heap_fixed = 1; }
    for (;;) {
        short m[8], d; if (!any_open()) { if (app_vdi) { leave_station(); } evnt_multi(MU_MESAG, 0, 0, 0, 0, NULL, 0, NULL, m, 0, &d, &d, &d, &d, &d, &d); } else { event(0); if (quit != 2) quit = 0; else { EACH(f) form_close(f); } if (quit == 2) return; continue; }
        if (m[0] == AP_TERM) return; if (m[0] == AC_OPEN && app_forms[0]) { if (!app_vdi) station(); graf_mouse(ARROW, NULL); if (first && app_init) app_init(); first = 0; form_show(app_forms[0]); }
    }
}
void _app_leave(void) { if (_desk_form) desk_hook(DESK_CLOSE, _desk_form, NULL, NULL); { EACH(f) if (f->win) { wind_close(f->win); wind_delete(f->win); f->win = 0; } } if (menu_tree) menu_bar(menu_tree, 0); if (app_vdi) leave_station(); appl_exit(); }
/* a program that has the whole screen, but is behind the desktop at the moment (full.c): its windows are drawn and moved, but nothing in them can be used */
extern void (*_gem_busy)(short *message);
static void busy_message(short *m)
{
    if (m[0] == WM_REDRAW || m[0] == WM_TOPPED || m[0] == WM_MOVED || m[0] == WM_BOTTOMED || m[0] == WM_ONTOP || m[0] == WM_UNTOPPED)
    {
        _form_message(m);
    }
    else if (m[0] == MN_SELECTED)
    {
        menu_tnormal(menu_tree, m[3], 1);
    }
    else if (m[0] == AP_TERM)
    {
        app_quit();
    }
}
int app_run(void) {
    _gem_busy = busy_message;
    short cw, ch;
    apid = appl_init(); if (apid < 0) return 1;
    graf_handle(&cw, &ch, &bw, &bh); app_cw = cw; app_ch = ch; wind_rect(0, WF_WORKXYWH, &desk); { EACH(f) prepare(f); }
    if (_isacc) { if (aes_version >= 0x400) shel_write(9, 0x101, 0, "", ""); accessory(); if (app_vdi) leave_station(); appl_exit(); return 0; }
    station();
    graf_mouse(ARROW, NULL); if (aes_version >= 0x400) shel_write(9, 0x101, 0, "", "");        /* we understand AP_TERM (1) and take long file names (0x100). Never on an older AES: it would start "" when we end */
    make_menu(); { EACH(f) if (f->kind == FK_DESKTOP) { form_show(f); break; } } if (app_init) app_init(); else if (app_forms[0] && app_forms[0]->kind != FK_DESKTOP) form_show(app_forms[0]);
    while (!quit) { int open = hook_message != NULL; { EACH(f) if (f->win) open = 1; } if (_desk_form) open = 1; if (!open && app_menu[0].kind == MK_END) break; event(0); }
    { EACH(f) form_close(f); } if (_bury) _bury(); if (hook_end) hook_end(); if (menu_tree) menu_bar(menu_tree, 0);
    leave_station(); appl_exit(); return 0;
}
