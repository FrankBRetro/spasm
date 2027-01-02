#include <gem.h>
#include <string.h>
#include <addr.h>
#ifdef __SPRINT64__
#include <stdlib.h>
#include <tos.h>
#endif
int gemtrap(void *pb, int which);
static short _global[15], _intin[132], _intout[132], _ptsin[260], _ptsout[24];     /* nobody else needs to see them. The AES has arrays of its own, since it may call us back to draw */
static short _aesin[132], _aesout[34], acontrol[5];
int aes_info(int n) { return _global[n]; }
void (*_gem_busy)(short *message);              /* what form.c does with messages while a program is with full.c */
short *_aes_array(void) { return _global; }
static short control[12]; static intptr_t addrin[4], addrout[2];        /* in a native program whole pointers: who takes them to the AES turns them into the machine's addresses, and copies what is not in its memory */
static void *aespb[6] = { acontrol, _global, _aesin, _aesout, addrin, addrout }, *vdipb[7] = { control, _intin, _ptsin, _intout, _ptsout };     /* the last two: native programs' MFDBs, for calls 109, 110 and 121 */
#define I _aesin
#define O _aesout
#define A(n, p) (addrin[n] = (intptr_t)(p))
static int aes(int op, int ni, int no, int na) { acontrol[0] = op; acontrol[1] = ni; acontrol[2] = no; acontrol[3] = na; acontrol[4] = 0; gemtrap(aespb, 200); return O[0]; }
static void out4(short *a, short *b, short *c, short *d) { if (a) *a = O[1]; if (b) *b = O[2]; if (c) *c = O[3]; if (d) *d = O[4]; }
static void rin(int n, const GRECT *r) { I[n] = r->x; I[n+1] = r->y; I[n+2] = r->w; I[n+3] = r->h; }
int appl_init(void) { memset(_global, 0, sizeof _global); return aes(10, 0, 1, 0); }
int appl_exit(void) { return aes(19, 0, 1, 0); }
int appl_write(int id, int len, const void *m) { I[0] = id; I[1] = len; A(0, m); return aes(12, 2, 1, 1); }
int appl_find(const char *n) { A(0, n); return aes(13, 0, 1, 1); }
int appl_getinfo(int w, short *a, short *b, short *c, short *d) { I[0] = w; aes(130, 1, 5, 0); out4(a, b, c, d); return O[0]; }
int evnt_multi(int f, int cl, int ma, int st, int m1, GRECT *r1, int m2, GRECT *r2, short *msg, long ms, short *mx, short *my, short *mb, short *ks, short *key, short *br) {
    I[0] = f; I[1] = cl; I[2] = ma; I[3] = st; I[4] = m1; if (r1) rin(5, r1); I[9] = m2; if (r2) rin(10, r2); I[14] = ms; I[15] = ms >> 16; A(0, msg);
    aes(25, 16, 7, 1); out4(mx, my, mb, ks); if (key) *key = O[5]; if (br) *br = O[6]; return O[0];
}
int evnt_timer(long ms) { I[0] = ms; I[1] = ms >> 16; return aes(24, 2, 1, 0); }
int evnt_button(int cl, int ma, int st, short *x, short *y, short *b, short *k) { I[0] = cl; I[1] = ma; I[2] = st; aes(21, 3, 5, 0); out4(x, y, b, k); return O[0]; }
int menu_bar(OBJECT *t, int s) { I[0] = s; A(0, t); return aes(30, 1, 1, 1); }
int menu_icheck(OBJECT *t, int i, int on) { I[0] = i; I[1] = on; A(0, t); return aes(31, 2, 1, 1); }
int menu_ienable(OBJECT *t, int i, int on) { I[0] = i; I[1] = on; A(0, t); return aes(32, 2, 1, 1); }
int menu_tnormal(OBJECT *t, int i, int n) { I[0] = i; I[1] = n; A(0, t); return aes(33, 2, 1, 1); }
int menu_text(OBJECT *t, int i, const char *s) { I[0] = i; A(0, t); A(1, s); return aes(34, 1, 1, 2); }
int menu_register(int id, const char *n) { I[0] = id; A(0, n); return aes(35, 1, 1, 1); }
int objc_draw(OBJECT *t, int s, int d, const GRECT *c) { I[0] = s; I[1] = d; rin(2, c); A(0, t); return aes(42, 6, 1, 1); }
int objc_find(OBJECT *t, int s, int d, int x, int y) { I[0] = s; I[1] = d; I[2] = x; I[3] = y; A(0, t); return aes(43, 4, 1, 1); }
/* added up here: a call of the AES takes milliseconds on an ST */
int objc_offset(OBJECT *t, int o, short *x, short *y) {
    int sx = 0, sy = 0, up;
    for (;;) { sx += t[o].ob_x; sy += t[o].ob_y; if (o <= 0) break; for (up = t[o].ob_next; up > 0 && t[up].ob_tail != o; up = t[o].ob_next) o = up; if (up < 0) break; o = up; }          /* the last child's "next" is its parent */
    *x = sx; *y = sy; return 1;
}
int objc_edit(OBJECT *t, int o, int ch, short *idx, int k) { I[0] = o; I[1] = ch; I[2] = *idx; I[3] = k; A(0, t); aes(46, 4, 2, 1); *idx = O[1]; return O[0]; }
int objc_change(OBJECT *t, int o, const GRECT *c, int st, int re) { I[0] = o; I[1] = 0; rin(2, c); I[6] = st; I[7] = re; A(0, t); return aes(47, 8, 1, 1); }
int form_do(OBJECT *t, int e) { I[0] = e; A(0, t); return aes(50, 1, 1, 1); }
int form_dial(int w, const GRECT *r) { I[0] = w; rin(1, r); rin(5, r); return aes(51, 9, 1, 0); }
int form_alert(int d, const char *s) { I[0] = d; A(0, s); return aes(52, 1, 1, 1); }
int form_center(OBJECT *t, GRECT *r) { A(0, t); aes(54, 0, 5, 1); out4(&r->x, &r->y, &r->w, &r->h); return O[0]; }
int form_keybd(OBJECT *t, int o, int nx, int key, short *no, short *nk) { I[0] = o; I[1] = key; I[2] = nx; A(0, t); aes(55, 3, 3, 1); out4(no, nk, 0, 0); return O[0]; }
int form_button(OBJECT *t, int o, int cl, short *no) { I[0] = o; I[1] = cl; A(0, t); aes(56, 2, 2, 1); out4(no, 0, 0, 0); return O[0]; }
int graf_handle(short *a, short *b, short *c, short *d) { aes(77, 0, 5, 0); out4(a, b, c, d); return O[0]; }
static short own_vdi; static int vdi1(int op, int h, int v);          /* out of the way and back again: the VDI does that ten times as fast, and counts with the AES */
int graf_mouse(int f, const void *d) { if ((f == 256 || f == 257) && own_vdi) { vdi1(379 - f, own_vdi, 1); return 1; } I[0] = f; A(0, d); return aes(78, 1, 1, 1); }
int graf_mkstate(short *x, short *y, short *b, short *k) { aes(79, 0, 5, 0); out4(x, y, b, k); return O[0]; }
int graf_rubberbox(int x, int y, int mw, int mh, short *w, short *h) { I[0] = x; I[1] = y; I[2] = mw; I[3] = mh; aes(70, 4, 3, 0); out4(w, h, 0, 0); return O[0]; }
int graf_dragbox(int w, int h, int x, int y, const GRECT *b, short *ex, short *ey) { I[0] = w; I[1] = h; I[2] = x; I[3] = y; rin(4, b); aes(71, 8, 3, 0); out4(ex, ey, 0, 0); return O[0]; }
int scrp_read(char *p) { A(0, p); return aes(80, 0, 1, 1); }
int scrp_write(const char *p) { A(0, p); return aes(81, 0, 1, 1); }
int fsel_exinput(char *p, char *n, short *b, const char *t) { A(0, p); A(1, n); if (aes_version >= 0x140) { A(2, t); aes(91, 0, 2, 3); } else aes(90, 0, 2, 2); *b = O[1]; return O[0]; }
int wind_create(int k, const GRECT *r) { I[0] = k; rin(1, r); return aes(100, 5, 1, 0); }
int wind_open(int w, const GRECT *r) { I[0] = w; rin(1, r); return aes(101, 5, 1, 0); }
int wind_close(int w) { I[0] = w; return aes(102, 1, 1, 0); }
int wind_delete(int w) { I[0] = w; return aes(103, 1, 1, 0); }
int wind_get(int w, int f, short *a, short *b, short *c, short *d) { I[0] = w; I[1] = f; aes(104, 2, 5, 0); out4(a, b, c, d); return O[0]; }
int wind_rect(int w, int f, GRECT *r) { return wind_get(w, f, &r->x, &r->y, &r->w, &r->h); }
int wind_set(int w, int f, int a, int b, int c, int d) { I[0] = w; I[1] = f; I[2] = a; I[3] = b; I[4] = c; I[5] = d; return aes(105, 6, 1, 0); }
#ifdef __SPRINT64__                             /* the AES reads it later, too: so it gets a copy in the machine's memory, which lives as long as we do */
int wind_str(int w, int f, const char *s)
{
    static struct TITLE { struct TITLE *next; int w, f; long room; char *text; } *all;
    struct TITLE *t;
    long n = (long)strlen(s) + 1;
    char *b;
    for (t = all; t && (t->w != w || t->f != f); t = t->next)
    {
    }
    if (!t)
    {
        t = calloc(1, sizeof *t);
        if (!t)
        {
            return 0;
        }
        t->w = w;
        t->f = f;
        t->next = all;
        all = t;
    }
    b = t->room >= n ? t->text : Malloc(n + 40);
    if (!b)
    {
        return 0;
    }
    memcpy(b, s, n);
    f = wind_set(w, f, ADDR_HIGH(b), ADDR_LOW(b), 0, 0);
    if (b != t->text)
    {
        if (t->text)
        {
            Mfree(t->text);
        }
        t->text = b;
        t->room = n + 40;
    }
    return f;
}
#elif defined(__LITTLE_ENDIAN__)                /* a long has its low half first */
int wind_str(int w, int f, const char *s) { return wind_set(w, f, ADDR_LOW(s), ADDR_HIGH(s), 0, 0); }
#else
int wind_str(int w, int f, const char *s) { return wind_set(w, f, ADDR_HIGH(s), ADDR_LOW(s), 0, 0); }
#endif
int wind_find(int x, int y) { I[0] = x; I[1] = y; return aes(106, 2, 1, 0); }
int wind_update(int w) { I[0] = w; return aes(107, 1, 1, 0); }
int wind_calc(int t, int k, const GRECT *i, GRECT *o) { I[0] = t; I[1] = k; rin(2, i); aes(108, 6, 5, 0); out4(&o->x, &o->y, &o->w, &o->h); return O[0]; }
int rsrc_obfix(OBJECT *t, int o) { I[0] = o; A(0, t); return aes(114, 1, 1, 1); }
int shel_write(int d, int g, int c, const char *cmd, const char *tail) { I[0] = d; I[1] = g; I[2] = c; A(0, cmd); A(1, tail); return aes(121, 3, 1, 2); }
int shel_find(char *p) { A(0, p); return aes(124, 0, 1, 1); }
int shel_envrn(char **v, const char *n) { A(0, v); A(1, n); return aes(125, 0, 1, 2); }

#undef I
#undef O
#define I _intin
#define O _intout
void (*_vdi_tap)(short *control, short *intin, short *ptsin);              /* meta.c: calls for this handle go into a file. It may put another one into control[6]; 0: that is all */
static void vdi(int op, int sub, int np, int ni, int h) { control[0] = op; control[1] = np; control[3] = ni; control[5] = sub; control[6] = h; if (h == 0x7ff0 && _vdi_tap) { _vdi_tap(control, _intin, _ptsin); if (!control[6]) return; } gemtrap(vdipb, 0x73); }
void _vdi_play(int h, int op, int sub, int np, const short *p, int ni, const short *n) { memcpy(_ptsin, p, np * 4); memcpy(_intin, n, ni * 2); vdi(op, sub, np, ni, h); }
static int vdi1(int op, int h, int v) { I[0] = v; vdi(op, 0, 0, 1, h); return O[0]; }
int v_opnvwk(short *in, short *wo) { int i; short h = graf_handle(0, 0, 0, 0); for (i = 0; i < 11; i++) I[i] = in[i]; vdi(100, 0, 0, 11, h); h = control[6]; if (!own_vdi) own_vdi = h; for (i = 0; i < 45; i++) wo[i] = O[i]; for (i = 0; i < 12; i++) wo[45+i] = _ptsout[i]; return h; }
void v_clsvwk(int h) { if (h == own_vdi) own_vdi = 0; vdi(101, 0, 0, 0, h); }
static void rpts(const GRECT *r) { _ptsin[0] = r->x; _ptsin[1] = r->y; _ptsin[2] = r->x + r->w - 1; _ptsin[3] = r->y + r->h - 1; }
void vs_clip(int h, int on, const GRECT *r) { I[0] = on; if (r) rpts(r); vdi(129, 0, 2, 1, h); }
void v_gtextn(int h, int x, int y, const char *s, int n) { short *p = I; int i; if (n > 128) n = 128; for (i = 0; i < n && *s; i++) *p++ = (unsigned char)*s++; if (!i) return; _ptsin[0] = x; _ptsin[1] = y; vdi(8, 0, 1, i, h); }
void v_gtext(int h, int x, int y, const char *s) { v_gtextn(h, x, y, s, 128); }
void vr_recfl(int h, const GRECT *r) { if (r->w <= 0 || r->h <= 0) return; rpts(r); vdi(114, 0, 2, 0, h); }
void v_pline(int h, int n, const short *p) { int i; for (i = 0; i < 2 * n; i++) _ptsin[i] = p[i]; vdi(6, 0, n, 0, h); }
void v_fillarea(int h, int n, const short *p) { int i; for (i = 0; i < 2 * n; i++) _ptsin[i] = p[i]; vdi(9, 0, n, 0, h); }
/* moves a part of the screen */
#ifdef __SPRINT64__
static void fdbs(const MFDB *a, const MFDB *b) { vdipb[5] = (void *)a; vdipb[6] = (void *)b; }
#else
static void fdbs(const MFDB *a, const MFDB *b) { *(int32_t *)(control + 7) = (int32_t)(intptr_t)a; *(int32_t *)(control + 9) = (int32_t)(intptr_t)b; }
#endif
void vro_scroll(int h, const GRECT *r, int dx, int dy) { static MFDB screen; I[0] = 3; rpts(r); _ptsin[4] = _ptsin[0] + dx; _ptsin[5] = _ptsin[1] + dy; _ptsin[6] = _ptsin[2] + dx; _ptsin[7] = _ptsin[3] + dy; fdbs(&screen, &screen); vdi(109, 0, 4, 1, h); }
void vro_cpyfm(int h, int m, const short *p, const MFDB *a, const MFDB *b) { int i; for (i = 0; i < 8; i++) _ptsin[i] = p[i]; I[0] = m; fdbs(a, b); vdi(109, 0, 4, 1, h); }
void vrt_cpyfm(int h, int m, const short *p, const MFDB *a, const MFDB *b, const short *c) { int i; for (i = 0; i < 8; i++) _ptsin[i] = p[i]; I[0] = m; I[1] = c[0]; I[2] = c[1]; fdbs(a, b); vdi(121, 0, 4, 3, h); }
void vr_trnfm(int h, const MFDB *a, const MFDB *b) { fdbs(a, b); vdi(110, 0, 0, 0, h); }
void vq_extnd(int h, int what, short *out) { int i; I[0] = what; vdi(102, 0, 0, 1, h); for (i = 0; i < 45; i++) out[i] = O[i]; for (i = 0; i < 12; i++) out[45+i] = _ptsout[i]; }
void vs_color(int h, int c, const short *rgb) { I[0] = c; I[1] = rgb[0]; I[2] = rgb[1]; I[3] = rgb[2]; vdi(14, 0, 0, 4, h); }
int vq_color(int h, int c, int real, short *rgb) { I[0] = c; I[1] = real; O[0] = -1; vdi(26, 0, 0, 2, h); if (O[0] < 0) return 0; rgb[0] = O[1]; rgb[1] = O[2]; rgb[2] = O[3]; return 1; }
void v_ellipse(int h, int x, int y, int rx, int ry) { _ptsin[0] = x; _ptsin[1] = y; _ptsin[2] = rx; _ptsin[3] = ry; vdi(11, 5, 2, 0, h); }
void v_ellarc(int h, int x, int y, int rx, int ry, int from, int to) { _ptsin[0] = x; _ptsin[1] = y; _ptsin[2] = rx; _ptsin[3] = ry; I[0] = from; I[1] = to; vdi(11, 6, 2, 2, h); }
void vsf_color(int h, int c) { vdi1(25, h, c); }
void vsf_interior(int h, int c) { vdi1(23, h, c); }
void vsf_style(int h, int c) { vdi1(24, h, c); }
void vsf_perimeter(int h, int c) { vdi1(104, h, c); }
void vsl_color(int h, int c) { vdi1(17, h, c); }
void vsl_type(int h, int c) { vdi1(15, h, c); }
void vsl_width(int h, int w) { _ptsin[0] = w; _ptsin[1] = 0; vdi(16, 0, 1, 0, h); }
void vst_color(int h, int c) { vdi1(22, h, c); }
void vst_effects(int h, int c) { vdi1(106, h, c); }
void vswr_mode(int h, int c) { vdi1(32, h, c); }
void vst_height(int h, int px, short *a, short *b, short *c, short *d) { _ptsin[0] = 0; _ptsin[1] = px; vdi(12, 0, 1, 0, h); if (a) *a = _ptsout[0]; if (b) *b = _ptsout[1]; if (c) *c = _ptsout[2]; if (d) *d = _ptsout[3]; }
void vst_alignment(int h, int a, int b) { I[0] = a; I[1] = b; vdi(39, 0, 0, 2, h); }
int vst_font(int h, int id) { return vdi1(21, h, id); }
int vst_load_fonts(int h) { return vdi1(119, h, 0); }
void vst_unload_fonts(int h) { vdi1(120, h, 0); }
/* the width in pixels of the first n letters as the VDI will draw them, whatever the font */
int vqt_width(int h, const char *s, int n) { short *p = I; int i, x0, x1; if (n > 128) n = 128; for (i = 0; i < n && *s; i++) *p++ = (unsigned char)*s++; if (!i) return 0; vdi(116, 0, 0, i, h); x0 = _ptsout[0]; x1 = _ptsout[2]; return x1 > x0 ? x1 - x0 : x0 - x1; }
/* the size of a letter's cell in the font that is set */
void vqt_cell(int h, short *w, short *ch) { vdi(38, 0, 0, 0, h); if (w) *w = _ptsout[2]; if (ch) *ch = _ptsout[3]; }
#undef I
#undef O
#define I _aesin
#define O _aesout
int aes_call(int op, const short *in, int nin, void *const *addr, int naddr, short *out, int nout) { int i, r; if (nin > 128) nin = 128; if (naddr > 4) naddr = 4; if (nout > 32) nout = 32; for (i = 0; i < nin; i++) I[i] = in[i]; for (i = 0; i < naddr; i++) A(i, addr[i]); r = aes(op, nin, nout < 1 ? 1 : nout, naddr); for (i = 0; out && i < nout; i++) out[i] = O[i]; return r; }
#undef I
#undef O
#define I _intin
#define O _intout
int vdi_call(int h, int op, int sub, const short *pts, int npts, const short *in, int nin, short *ptsout, int nptsout, short *out, int nout) { int i; if (npts > 129) npts = 129; if (nin > 132) nin = 132; for (i = 0; i < 2 * npts; i++) _ptsin[i] = pts[i]; for (i = 0; i < nin; i++) I[i] = in[i]; vdi(op, sub, npts, nin, h); for (i = 0; ptsout && i < 2 * nptsout && i < 24; i++) ptsout[i] = _ptsout[i]; for (i = 0; out && i < nout; i++) out[i] = O[i]; return control[6]; }
int rc_intersect(const GRECT *a, GRECT *b) {
    int x = a->x > b->x ? a->x : b->x, y = a->y > b->y ? a->y : b->y, r = a->x + a->w < b->x + b->w ? a->x + a->w : b->x + b->w, d = a->y + a->h < b->y + b->h ? a->y + a->h : b->y + b->h;
    b->x = x; b->y = y; b->w = r - x; b->h = d - y; return b->w > 0 && b->h > 0;
}
