/* see image.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <image.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
char _image_fixed;                              /* for image_read: the usual colours, not those of this screen */
static int word(const unsigned char *p) { return p[0] << 8 | p[1]; }
/* the VDI's colour for each value of 4, and 2, planes in GEM's standard format */
static const char order16[] = { 0, 2, 3, 6, 4, 7, 5, 8, 9, 10, 11, 14, 12, 15, 13, 1 }, order4[] = { 0, 2, 3, 1 };
static const short usual[16][3] = { {1000,1000,1000},{0,0,0},{1000,0,0},{0,1000,0},{0,0,1000},{0,1000,1000},{1000,1000,0},{1000,0,1000},{800,800,800},{533,533,533},{600,0,0},{0,600,0},{0,0,600},{0,600,600},{600,600,0},{600,0,600} };
static const char dots[4][4] = { {0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5} };

/* the lines of all planes, one after another; NULL: no memory */
static unsigned char *unpack(const unsigned char *p, const unsigned char *end, int planes, int pat, int bytes, int h) {
    long line = (long)bytes * planes; unsigned char *o = calloc(h, line), *q = o, *e; int y = 0, k, n, i; if (!o) return NULL;
    while (y < h && p < end) {
        int again = 1; unsigned char *at = q; if (p + 4 <= end && !p[0] && !p[1] && p[2] == 255) { again = p[3]; p += 4; }
        for (k = 0; k < planes; k++) for (e = q + bytes; q < e; ) {
            int c; if (p >= end) return o; c = *p++;
            if (!c) { if (p >= end) return o; n = *p++; if (p + pat > end) return o; while (n--) for (i = 0; i < pat; i++) if (q < e) *q++ = p[i]; p += pat; }
            else if (c == 128) { if (p >= end) return o; n = *p++; if (p + n > end) return o; for (i = 0; i < n; i++) if (q < e) *q++ = p[i]; p += n; }
            else { i = c & 128 ? 255 : 0; for (n = c & 127; n; n--) if (q < e) *q++ = i; }
        }
        for (y++; --again > 0 && y < h; y++) { memcpy(q, at, line); q += line; }
    }
    return o;
}
static int value(const unsigned char *line, int bytes, int planes, int x) { int v = 0, k, m = 128 >> (x & 7); line += x >> 3; for (k = 0; k < planes; k++, line += bytes) if (*line & m) v |= 1 << k; return v; }
static int apart(const short *a, const short *b) { int r = a[0] - b[0], g = a[1] - b[1], l = a[2] - b[2]; return ((r < 0 ? -r : r) + (g < 0 ? -g : g) + (l < 0 ? -l : l)) >> 3; }
/* There are two kinds of these files, and nothing in them says which: the palette is in the order of the pixels' values, or in
 * that of the VDI's colours. In the right one, neighbours look more alike than pixels far away from each other. 1: the VDI's */
static int vdi_order(const unsigned char *b, int bytes, int planes, int w, int h, short (*pal)[3], const char *order) {
    long near[2], far[2]; int y, x, step = h / 8 + 1, half = w / 2, m; near[0] = near[1] = far[0] = far[1] = 0;
    if (planes == 4) { for (m = 0; m < 5; m++) if (apart(pal[m], usual[m]) > 60) break; if (m == 5) return 1; }          /* the VDI's own colours, in its order */
    if (w < 8) return 0;
    for (y = step / 2; y < h; y += step) { const unsigned char *l = b + (long)y * bytes * planes; int v = value(l, bytes, planes, 0); for (x = 0; x < half; x++) { int n = value(l, bytes, planes, x + 1), f = value(l, bytes, planes, x + half); near[0] += apart(pal[v], pal[n]); far[0] += apart(pal[v], pal[f]); near[1] += apart(pal[order[v]], pal[order[n]]); far[1] += apart(pal[order[v]], pal[order[f]]); v = n; } }
    for (m = 0; m < 2; m++) near[m] = near[m] * 100 / (far[m] / 10 + 1);
    if (pal[0][0] + pal[0][1] + pal[0][2] > 2600 && planes == 4) { if (pal[1][0] + pal[1][1] + pal[1][2] < 200) near[1] = near[1] * 3 / 4; if (pal[15][0] + pal[15][1] + pal[15][2] < 200) near[0] = near[0] * 3 / 4; }          /* flat drawings: colour 1 is black for the VDI, 15 for the ST */
    return near[1] < near[0];
}
static long ticks(void) { return TICKS200; }
static int nearest(const short *c, short (*have)[3], int n) { int i, best = 0; long d, min = 0x7fffffff; for (i = 0; i < n; i++) { long r = (c[0] - have[i][0]) >> 2, g = (c[1] - have[i][1]) >> 2, b = (c[2] - have[i][2]) >> 2; d = r * r * 3 + g * g * 5 + b * b * 2; if (d < min) { min = d; best = i; } } return best; }

/* the pen of each value. The pictures of a toolbar have the same palette, one after another: it is looked up once. The screen's
 * colours are asked for again after a second */
static void pens_of(short (*pal)[3], const char *order, int n, short *to) {
    static short have[16][3], last[16][3], was[16]; static int had, colours, fixed; static const char *kind; static long at; long now = Supexec(ticks); int i, most = app_colours < 16 && !_image_fixed ? app_colours : 16;
    if (!had || now - at > 200 || colours != app_colours || fixed != _image_fixed) { had = 0; at = now; colours = app_colours; fixed = _image_fixed; for (i = 0; i < 16 && (_image_fixed || i < app_colours); i++) { have[i][0] = usual[i][0]; have[i][1] = usual[i][1]; have[i][2] = usual[i][2]; if (!_image_fixed) vq_color(app_vdi, i, 1, have[i]); } }
    if (n <= 16 && had == n && kind == order && !memcmp(last, pal, n * sizeof *last)) { memcpy(to, was, n * sizeof *to); return; }
    for (i = 0; i < n; i++) to[i] = nearest(pal[order ? order[i] : i], have, most);
    if (n <= 16) { had = n; kind = order; memcpy(last, pal, n * sizeof *last); memcpy(was, to, n * sizeof *to); } else had = 17;
}
/* 8 dots at a time, and of those all of one colour at once */
static void spread(IMAGE *im, const unsigned char *l, int bytes, int planes, const short *to) {
    char at[16]; int i, k, x, y; for (i = 0; i < 1 << planes; i++) for (k = 0; k < im->n; k++) if (im->pen[k] == to[i]) at[i] = k;
    for (y = 0; y < im->h; y++, l += (long)bytes * planes) for (x = 0; x < bytes; x++) {
        const unsigned char *q = l + x; unsigned char c[4]; int left = 255, bit = 128; for (k = 0; k < planes; k++, q += bytes) c[k] = *q; if (!to[0]) { for (left = k = 0; k < planes; k++) left |= c[k]; }
        while (left) { int m = left, v = 0; while (!(left & bit)) bit >>= 1; for (k = 0; k < planes; k++) if (c[k] & bit) { v |= 1 << k; m &= c[k]; } else m &= ~c[k]; if (to[v]) ((unsigned char *)im->bits[at[v]])[2L * im->words * y + x] |= m; left &= ~m; }
    }
}
/* a colour that no dot has would only cost time whenever the picture is drawn */
static void without_empty(IMAGE *im) { int k, n = 0; long i, all = (long)im->words * im->h; for (k = 0; k < im->n; k++) { for (i = 0; i < all && !im->bits[k][i]; i++) ; if (i == all) free(im->bits[k]); else { im->bits[n] = im->bits[k]; im->pen[n++] = im->pen[k]; } } for (k = n; k < im->n; k++) im->bits[k] = NULL; im->n = n; }

/* the bits are in bytes, from left to right: a mask for a whole word has to be turned round on a processor that has its low byte first */
static int _low_first(void)
{
#ifdef __LITTLE_ENDIAN__
    return 1;
#else
    return 0;
#endif
}

IMAGE *image_make(const void *file, long size) {
    const unsigned char *p = file, *end = p + size; int head, planes, pat, w, h, bytes, n, i, k, x, y, two = app_colours <= 2 && !_image_fixed; unsigned char *b, *l; IMAGE *im; static short pal[256][3]; short to[256]; long all;
    if (size < 18 || (head = word(p + 2)) < 8 || head * 2 >= size) return NULL; planes = word(p + 4); pat = word(p + 6); w = word(p + 12); h = word(p + 14);
    if ((planes > 4 && planes != 8) || planes < 1 || pat < 1 || pat > 8 || w < 1 || h < 1 || w > 4000 || h > 4000) return NULL; bytes = (w + 7) / 8; n = 1 << planes;
    b = unpack(p + head * 2, end, planes, pat, bytes, h); if (!b) return NULL; im = calloc(1, sizeof(IMAGE)); if (!im) { free(b); return NULL; } im->w = w; im->h = h; im->words = (w + 15) / 16; all = 2L * im->words * h;
    /* the colour of each value: a pen, or with two colours how dark it is */
    if (planes == 1 && !(head >= 17 && !memcmp(p + 16, "XIMG", 4))) { to[0] = 0; to[1] = two ? 16 : 1; }
    else {
        const char *order = planes == 4 ? order16 : planes == 2 ? order4 : NULL;
        if (head >= 11 + 3 * n && !memcmp(p + 16, "XIMG", 4)) { for (i = 0; i < n; i++) for (k = 0; k < 3; k++) pal[i][k] = word(p + 22 + i * 6 + k * 2); if (order && !vdi_order(b, bytes, planes, w, h, pal, order)) order = NULL; }
        else for (i = 0; i < n; i++) for (k = 0; k < 3; k++) pal[i][k] = i < 16 ? usual[i][k] : 1000 - (i * 4 > 1000 ? 1000 : i * 4);
        if (!two) pens_of(pal, order, n, to); else for (i = 0; i < n; i++) { const short *c = pal[order ? order[i] : i]; to[i] = 16 - (int)((c[0] * 3L + c[1] * 5L + c[2] * 2L) * 17 / 10001); }
    }
    for (i = 0; i < n; i++) if (to[i]) {        /* white is what is left */
        int pen = two ? 1 : to[i], j; unsigned char *o; for (j = 0; j < im->n && im->pen[j] != pen; j++) ; if (j == im->n) { if (j == 16) continue; im->bits[j] = calloc(1, all); if (!im->bits[j]) { free(b); image_free(im); return NULL; } im->pen[j] = pen; im->n++; }
        if (planes == 8 || !two) continue; o = (unsigned char *)im->bits[j]; l = b;
        for (y = 0; y < h; y++, l += (long)bytes * planes, o += im->words * 2) {
            int d = 255; if (two && to[i] < 16) { for (d = k = 0; k < 4; k++) if (dots[y&3][k] < to[i]) d |= 0x88 >> k; }
            for (x = 0; x < bytes; x++) { int m = d; const unsigned char *q = l + x; for (k = 0; k < planes && m; k++, q += bytes) m &= i >> k & 1 ? *q : ~*q; o[x] |= m; }
        }
    }
    if (planes < 8 && !two) spread(im, b, bytes, planes, to);
    if (planes == 8) { char at[256]; for (i = 0; i < 256; i++) for (k = 0; k < im->n; k++) if (im->pen[k] == (two ? 1 : to[i])) at[i] = k; l = b; for (y = 0; y < h; y++, l += (long)bytes * 8) for (x = 0; x < w; x++) { i = value(l, bytes, 8, x); if (to[i] && (!two || dots[y&3][x&3] < to[i])) ((unsigned char *)im->bits[at[i]])[2L * im->words * y + (x >> 3)] |= 128 >> (x & 7); } }
    free(b); if (w & 15) { int last = -1 << (16 - (w & 15)) & 0xffff; if (_low_first()) last = last >> 8 | (last & 255) << 8; for (k = 0; k < im->n; k++) for (y = 0; y < h; y++) im->bits[k][(long)im->words * y + im->words - 1] &= last; } without_empty(im); return im;
}
IMAGE *image_load(const char *path) {
    long f = Fopen(path, 0), n; char *b; IMAGE *im = NULL; if (f < 0) return NULL; n = Fseek(0, f, 2); Fseek(0, f, 0); b = n > 0 ? malloc(n) : NULL; if (b) { if (Fread(f, n, b) == n) im = image_make(b, n); free(b); } Fclose(f); return im;
}
void image_free(IMAGE *im) { int i; if (!im) return; for (i = 0; i < im->n; i++) free(im->bits[i]); free(im->mask); free(im->dark); free(im); }
int image_width(IMAGE *im) { return im ? im->w : 0; }
int image_height(IMAGE *im) { return im ? im->h : 0; }
/* on the screen; the clipping is set */
void _image_put(IMAGE *im, int x, int y) {
    MFDB from, to; short p[8], c[2]; int i; GRECT r; if (!im) return; memset(&to, 0, sizeof to); memset(&from, 0, sizeof from); from.fd_w = im->words * 16; from.fd_h = im->h; from.fd_wdwidth = im->words; from.fd_nplanes = 1;
    r.x = x; r.y = y; r.w = im->w; r.h = im->h; vswr_mode(app_vdi, 1); vsf_perimeter(app_vdi, 0); vsf_color(app_vdi, 0); vsf_interior(app_vdi, 1); vr_recfl(app_vdi, &r); vsf_color(app_vdi, 1);
    p[0] = p[1] = 0; p[2] = im->w - 1; p[3] = im->h - 1; p[4] = x; p[5] = y; p[6] = x + im->w - 1; p[7] = y + im->h - 1; c[1] = 0;
    for (i = 0; i < im->n; i++) { from.fd_addr = im->bits[i]; c[0] = im->pen[i]; vrt_cpyfm(app_vdi, 2, p, &from, &to, c); }
}
void draw_image(int x, int y, IMAGE *im) { int ox, oy; if (!im || !_draw_active()) return; draw_origin(&ox, &oy); _image_put(im, ox + x, oy + y); }

/* ---- pictures of objects ---- those in the program are unpacked once, also if several windows show them. There may be another one
 * for two colours, and one for low screens */
typedef struct KEPT { const void *file; IMAGE *im; struct KEPT *next; } KEPT;
static KEPT *kept;
static int low(void) { GRECT d; wind_rect(0, WF_CURRXYWH, &d); return d.h < 300; }
void _pictures_again(void) { while (kept) { KEPT *k = kept; kept = k->next; image_free(k->im); free(k); } }
static IMAGE *unpacked(const NUM32 *file)        /* its length, then the file: pictures.c has that in numbers of 32 bits, so an Intel processor sees them the wrong way round */
{
#ifdef __LITTLE_ENDIAN__
    long n = (*file + 3) / 4, i;
    if (file[1] == 0x10008)
    {
        NUM32 *t = malloc(n * 4 + 4);
        IMAGE *im;
        if (!t)
        {
            return NULL;
        }
        for (i = 0; i < n; i++)
        {
            unsigned long v = file[i + 1];
            t[i] = v << 24 | (v & 0xff00) << 8 | (v >> 8 & 0xff00) | (v >> 24 & 255);
        }
        im = image_make(t, *file);
        free(t);
        return im;
    }
#endif
    return image_make(file + 1, *file);
}
IMAGE *_picture(const PICTURE_ *t) { const NUM32 *file; KEPT *k; if (!t) return NULL; file = low() && (*t)[2] ? (*t)[2] : app_colours <= 2 && (*t)[1] ? (*t)[1] : (*t)[0]; if (!file) return NULL; for (k = kept; k; k = k->next) if (k->file == file) return k->im; k = malloc(sizeof(KEPT)); if (!k) return NULL; graf_mouse(BUSYBEE, NULL); k->file = file; k->im = unpacked(file); if (k->im && svg_hook && file == (*t)[0]) k->im->svg = (*t)[3]; k->next = kept; kept = k; graf_mouse(ARROW, NULL); return k->im; }
/* from the disk: "A.IMG", or "COLOUR.IMG/MONO.IMG/LOW.IMG" */
IMAGE *_picture_file(const char *s, int len) {
    const char *v[3]; int n[3], i, use; char p[130]; for (i = 0; i < 3; i++) { v[i] = s; for (n[i] = 0; n[i] < len && s[n[i]] != '/'; n[i]++) ; use = n[i] < len; s += n[i] + use; len -= n[i] + use; } use = low() && n[2] ? 2 : app_colours <= 2 && n[1] ? 1 : 0; if (!n[use] || n[use] > 128) return NULL; memcpy(p, v[use], n[use]); p[n[use]] = 0; return image_load(p);
}
static const char *shown(CONTROL *c) { const char *s = c->text; int n = c->value; if (n < 0) return NULL; while (n-- && s) { s = strchr(s, '\n'); if (s) s++; } return s && *s && *s != '\n' ? s : NULL; }
IMAGE *_image_of(CONTROL *c) { return c->picture ? shown(c) ? _picture(((const PICTURE_ *const *)c->picture)[c->value]) : NULL : c->image; }
/* an Image: its text has a file in each line, its value says which one is shown */
/* a button with a picture: "=SAVE.IMG Save". The caption is below the picture if there is room, or else to the right of it */
static void on_button(CONTROL *c, int what) {
    int n = strcspn(c->text, " \n"), st, x, y, w, l, below; const char *s = c->text + n; GRECT r; IMAGE *im; if (what != O_DRAW) { image_free(c->image); c->image = NULL; c->picture = NULL; return; }
    if (*c->text != '=') return; if (!c->picture && !c->image) c->image = _picture_file(c->text + 1, n - 1); im = c->picture ? _picture(*(const PICTURE_ *const *)c->picture) : c->image; while (*s == ' ') s++; l = strlen(s); w = l ? vqt_width(app_vdi, s, l) : 0;
    ctl_rect(c, &r); st = c->form->tree[c->ob].ob_state; below = l && im && r.h >= im->h + app_ch + 2; x = r.x + (r.w - (below || !im ? im ? im->w : 0 : im->w + (l ? app_cw + w : 0))) / 2; y = im ? r.y + (r.h - im->h - (below ? app_ch + 1 : 0)) / 2 : r.y;
    if (st & OS_SELECTED && app_3d) { x++; y++; } if (im) { _image_outline(im); _image_icon(im, x, y, st & OS_DISABLED ? 2 : st & OS_SELECTED && !app_3d); }
    if (l) { vswr_mode(app_vdi, 2); vst_color(app_vdi, st & OS_SELECTED && !app_3d ? 0 : 1); vst_effects(app_vdi, st & OS_DISABLED ? 2 : 0); v_gtextn(app_vdi, below || !im ? r.x + (r.w - w) / 2 : x + im->w + app_cw, below ? y + im->h + 1 : r.y + (r.h - app_ch) / 2, s, l); }
}
long _image_object(CONTROL *c, int what, void *p) {
    GRECT r; IMAGE *im; const char *s; (void)p; if (c->type == CT_BUTTON) { on_button(c, what); return 0; }
    switch (what) {
    case O_DRAW: im = _image_of(c); if (!im) break; ctl_rect(c, &r); r.x += (r.w - im->w) / 2; r.y += (r.h - im->h) / 2; if (!im->svg || !svg_hook || !svg_hook(im->svg, r.x, r.y, im->w, im->h, 0)) _image_put(im, r.x, r.y); break;
    case O_VALUE: if (c->picture) break; /* fall through */
    case O_TEXT: case O_FREE: image_free(c->image); c->image = NULL; if (what == O_FREE) break; c->picture = NULL; s = shown(c); if (s) c->image = _picture_file(s, strcspn(s, "\n")); break;
    }
    return 0;
}

/* a picture of half the size: of each four dots the colour that most of them have, but black lines stay */
static IMAGE *smaller(const IMAGE *s, int across)
{
    IMAGE *d = calloc(1, sizeof(IMAGE));
    int x, y, k;
    if (!d)
    {
        return NULL;
    }
    d->w = across ? s->w / 2 : s->w;
    d->h = s->h / 2;
    d->words = (d->w + 15) / 16;
    d->n = s->n;
    d->svg = s->svg;
    for (k = 0; k < s->n; k++)
    {
        d->pen[k] = s->pen[k];
        d->bits[k] = calloc(d->h, d->words * 2L);
        if (!d->bits[k])
        {
            image_free(d);
            return NULL;
        }
    }
    if (!across)                                /* 16 dots at a time: black if there is any, or else the first colour of the two */
    {
        for (y = 0; y < d->h; y++)
        {
            for (x = 0; x < d->words; x++)
            {
                unsigned short left = 0xffff;
                int black;
                for (black = 1; black >= 0; black--)
                {
                    for (k = 0; k < s->n; k++)
                    {
                        if ((s->pen[k] == 1) == black)
                        {
                            const unsigned short *a = (const unsigned short *)s->bits[k] + 2L * y * s->words + x;
                            unsigned short it = (a[0] | a[s->words]) & left;
                            ((unsigned short *)d->bits[k])[(long)y * d->words + x] = it;
                            left &= ~it;
                        }
                    }
                }
            }
        }
        return d;
    }
    for (y = 0; y < d->h; y++)
    {
        for (x = 0; x < d->w; x++)
        {
            int best = -1, most = 0, all = 0;
            for (k = 0; k < s->n; k++)
            {
                const unsigned char *a = (const unsigned char *)s->bits[k] + 2L * y * s->words * 2 + (across ? x >> 2 : x >> 3), *b = a + s->words * 2;
                int sh = across ? 6 - (x & 3) * 2 : 7 - (x & 7), u = *a >> sh & (across ? 3 : 1), v = *b >> sh & (across ? 3 : 1), n = (u & 1) + (u >> 1) + (v & 1) + (v >> 1);
                all += n;
                n = n * 2 + (s->pen[k] == 1 && n > across ? across ? 3 : 1 : 0);         /* half as high: an outline of one line stays */
                if (n > most)
                {
                    most = n;
                    best = k;
                }
            }
            if (best >= 0 && all > across)
            {
                ((unsigned char *)d->bits[best])[2L * y * d->words + (x >> 3)] |= 128 >> (x & 7);
            }
        }
    }
    return d;
}

IMAGE *image_half(const IMAGE *s)
{
    return smaller(s, 1);
}

IMAGE *image_flat(const IMAGE *s)
{
    return smaller(s, 0);
}

/* 16 dots as a number, the leftmost one at the top: on a PC the bytes of the picture are the other way round for that */
#ifdef __LITTLE_ENDIAN__
#define DOTS(v) ((unsigned short)((unsigned short)(v) << 8 | (unsigned short)(v) >> 8))
#else
#define DOTS(v) (v)
#endif

/* ---- pictures of icons: white that reaches the edge is nothing ---- */
void _image_outline(IMAGE *im) {
    int y, x, k, w = im->words, h = im->h, again; unsigned short *out, *full, *m; long all = (long)w * h; if (im->mask) return; m = calloc(all, 2); im->dark = calloc(all, 2); if (!m || !im->dark) { free(m); free(im->dark); im->dark = NULL; return; }
    out = calloc(all, 2); full = calloc(all, 2); if (!out || !full) { free(out); free(full); memset(m, 0, all * 2); im->mask = (short *)m; return; }
    for (k = 0; k < im->n; k++) for (x = 0; x < all; x++) full[x] |= DOTS(im->bits[k][x]);
    do { again = 0;
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
            long i = (long)y * w + x; unsigned v = out[i], was = v, n = ~full[i] & 0xffff; if (!n) continue; if (y == 0 || y == h - 1) v = n; else v |= (out[i-w] | out[i+w]) & n; if (x == 0) v |= n & 0x8000; else if (out[i-1] & 1) v |= n & 0x8000; if (x == w - 1) v |= n & (im->w & 15 ? 0x10000 >> (im->w & 15) : 1); else if (out[i+1] & 0x8000) v |= n & 1;
            for (;;) { unsigned t = (v | v << 1 | v >> 1) & n; if (t == v) break; v = t; } if (v != was) { out[i] = v; again = 1; }
        } } while (again);
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) { long i = (long)y * w + x; m[i] = ~out[i]; if (x == w - 1 && im->w & 15) m[i] &= 0xffff << (16 - (im->w & 15)); m[i] = DOTS(m[i]); im->dark[i] = m[i] & (y & 1 ? 0x5555 : 0xaaaa); } free(out); free(full); im->mask = (short *)m;
}
/* dark: 1 pressed, with black dots; 2 greyed, half of it in the colour of what is behind it */
void _image_icon(IMAGE *im, int x, int y, int dark) {
    MFDB from, to; short p[8], c[2]; int i; if (im->svg && svg_hook && svg_hook(im->svg, x, y, im->w, im->h, dark)) return; memset(&to, 0, sizeof to); memset(&from, 0, sizeof from); from.fd_w = im->words * 16; from.fd_h = im->h; from.fd_wdwidth = im->words; from.fd_nplanes = 1; p[0] = p[1] = 0; p[2] = im->w - 1; p[3] = im->h - 1; p[4] = x; p[5] = y; p[6] = x + im->w - 1; p[7] = y + im->h - 1; c[1] = 0;
    for (i = -1; i < im->n + (dark != 0); i++) { from.fd_addr = i < 0 ? im->mask : i == im->n ? im->dark : im->bits[i]; c[0] = i < 0 ? 0 : i == im->n ? dark == 2 ? app_face : 1 : im->pen[i]; if (from.fd_addr) vrt_cpyfm(app_vdi, 2, p, &from, &to, c); }
}
