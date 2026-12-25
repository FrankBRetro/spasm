/* see draw.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <string.h>
static struct { int on, x, y, color, width, pattern, style, font, size, dash, th, tw; GRECT clip; } D;
#define V app_vdi
#include <draw.h>
int _draw_patterned;                            /* patterns are lined up with the screen: what is moved by less than 16 pixels does not fit its surroundings */
#define FAR 16000                               /* the VDI's coordinates have 16 bits, a document's 32 */

void _draw_begin(int x, int y, const GRECT *clip) { D.on = 1; D.x = x; D.y = y; D.color = 1; D.width = 1; D.pattern = D.style = D.font = D.size = D.dash = 0; D.clip = *clip; vs_clip(V, 1, clip); }
void _draw_end(void) { draw_size(0); draw_dash(0); D.on = 0; D.font = 0; vst_effects(V, 0); vst_color(V, 1); vsl_width(V, 1); vsl_color(V, 1); vsf_perimeter(V, 1); vswr_mode(V, 1); vs_clip(V, 0, &D.clip); }
int _draw_active(void) { return D.on; }
void draw_color(int c) { D.color = c < 0 || c >= app_colours ? 1 : c; }
void draw_width(int w) { D.width = w < 1 ? 1 : w > 39 ? 39 : w | 1; }          /* the VDI has odd ones only */
void draw_pattern(int p) { D.pattern = p < 0 ? 0 : p > 8 ? 8 : p; }
void draw_style(int s) { D.style = s & 15; }
void draw_font(int f) { D.font = f; }
/* letters that are so many pixels high; 0: as usual */
void draw_size(int pixels)
{
    short w = 0, h = 0, cw = 0, ch = 0;
    if (!D.on || pixels == D.size) return;
    D.size = pixels;
    if (!pixels) { vst_height(V, app_th == 8 ? 6 : app_th * 13 / 16, NULL, NULL, NULL, NULL); return; }
    vst_font(V, 1); vst_height(V, pixels * 13 / 16 < 4 ? 4 : pixels * 13 / 16, &w, &h, &cw, &ch); D.tw = cw ? cw : 8; D.th = ch ? ch : pixels;
}
void draw_dash(int kind) { if (D.on && kind != D.dash) { D.dash = kind; vsl_type(V, kind < 1 ? 1 : kind > 5 ? 6 : kind + 1); } }
/* a slice, filled: angles in degrees, 0 at the top and clockwise */
void draw_slice(int x, int y, int w, int h, int from, int to)
{
    static const short sine[] = { 0, 1736, 3420, 5000, 6428, 7660, 8660, 9397, 9848, 10000 };
    int p[2 * 80], n = 1, a, q, s, c, k;
    if (to <= from) return;
    if (to - from >= 360) { draw_oval(x, y, w, h); return; }
    p[0] = x + w / 2; p[1] = y + h / 2;
    for (a = from; ; a += 5)
    {
        if (a > to) a = to;
        k = ((a % 360) + 360) % 360; q = k / 90; k %= 90;
        s = sine[k / 10] + (k < 90 ? (sine[k / 10 + 1] - sine[k / 10]) * (k % 10) / 10 : 0);
        c = sine[(90 - k) / 10] + (k ? (sine[(90 - k) / 10 + 1] - sine[(90 - k) / 10]) * ((90 - k) % 10) / 10 : 0);
        if (q & 1) { int t = s; s = c; c = -t; }
        if (q & 2) { s = -s; c = -c; }
        p[2*n] = x + w / 2 + (int)((long)s * (w / 2) / 10000); p[2*n+1] = y + h / 2 - (int)((long)c * (h / 2) / 10000); n++;
        if (a >= to || n > 78) break;
    }
    draw_shape(n, p);
}
int draw_colours(void) { return app_colours; }
void draw_area(int *x, int *y, int *w, int *h) { *x = D.clip.x - D.x; *y = D.clip.y - D.y; *w = D.clip.w; *h = D.clip.h; }

void draw_origin(int *x, int *y) { *x = D.x; *y = D.y; }
/* the part of a box that shows, on the screen; 0: nothing */
static int part(int x, int y, int w, int h, GRECT *r) {
    int e, b; if (!D.on || w <= 0 || h <= 0) return 0; x += D.x; y += D.y; e = x + w; b = y + h;
    if (x < D.clip.x) x = D.clip.x; if (y < D.clip.y) y = D.clip.y; if (e > D.clip.x + D.clip.w) e = D.clip.x + D.clip.w; if (b > D.clip.y + D.clip.h) b = D.clip.y + D.clip.h;
    r->x = x; r->y = y; r->w = e - x; r->h = b - y; return e > x && b > y;
}
static void inside(int mode) { vswr_mode(V, mode); vsf_color(V, D.color); vsf_interior(V, D.pattern ? 2 : 1); if (D.pattern) { vsf_style(V, D.pattern); _draw_patterned = 1; } vsf_perimeter(V, 0); }
void draw_box(int x, int y, int w, int h) { GRECT r; if (part(x, y, w, h, &r)) { inside(1); vr_recfl(V, &r); } }
void draw_invert(int x, int y, int w, int h) { GRECT r; if (part(x, y, w, h, &r)) { vswr_mode(V, 3); vsf_color(V, 1); vsf_interior(V, 1); vsf_perimeter(V, 0); vr_recfl(V, &r); } }
static int far(int v) { return v < -FAR ? -FAR : v > FAR ? FAR : v; }
void draw_line(int x0, int y0, int x1, int y1) {
    short p[4]; int k, g = D.width, a, b; if (!D.on) return; x0 += D.x; x1 += D.x; y0 += D.y; y1 += D.y;
    a = x0 < x1 ? x0 : x1; b = x0 < x1 ? x1 : x0; if (b + g < D.clip.x || a - g >= D.clip.x + D.clip.w) return; a = y0 < y1 ? y0 : y1; b = y0 < y1 ? y1 : y0; if (b + g < D.clip.y || a - g >= D.clip.y + D.clip.h) return;
    for (k = 0; k < 2; k++) {                   /* a slanting line that ends far away is cut where it leaves the 16 bits */
        if (far(x0) != x0) { int n = far(x0); y0 = x1 == x0 ? y0 : y0 + (int)((long long)(y1 - y0) * (n - x0) / (x1 - x0)); x0 = n; }
        if (far(y0) != y0) { int n = far(y0); x0 = y1 == y0 ? x0 : x0 + (int)((long long)(x1 - x0) * (n - y0) / (y1 - y0)); y0 = n; }
        a = x0; x0 = x1; x1 = a; a = y0; y0 = y1; y1 = a;
    }
    p[0] = far(x0); p[1] = far(y0); p[2] = far(x1); p[3] = far(y1); vswr_mode(V, 1); vsl_color(V, D.color); vsl_width(V, g); v_pline(V, 2, p);
}
void draw_frame(int x, int y, int w, int h) { if (w < 1 || h < 1) return; w--; h--; draw_line(x, y, x + w, y); draw_line(x, y + h, x + w, y + h); draw_line(x, y, x, y + h); draw_line(x + w, y, x + w, y + h); }
void draw_oval(int x, int y, int w, int h) { GRECT r; if (!part(x, y, w, h, &r) || w > FAR || h > FAR) return; inside(1); v_ellipse(V, x + D.x + (w - 1) / 2, y + D.y + (h - 1) / 2, (w - 1) / 2, (h - 1) / 2); }
void draw_ring(int x, int y, int w, int h) { GRECT r; if (!part(x, y, w, h, &r) || w > FAR || h > FAR) return; vswr_mode(V, 1); vsl_color(V, D.color); vsl_width(V, D.width); v_ellarc(V, x + D.x + (w - 1) / 2, y + D.y + (h - 1) / 2, (w - 1) / 2, (h - 1) / 2, 0, 3600); }
void draw_lines(int n, const int *p) { for (; n > 1; n--, p += 2) draw_line(p[0], p[1], p[2], p[3]); }
void draw_shape(int n, const int *p) { short q[256]; int i; if (!D.on || n < 3) return; if (n > 127) n = 127; for (i = 0; i < 2 * n; i++) q[i] = far(p[i] + (i & 1 ? D.y : D.x)); q[2*n] = q[0]; q[2*n+1] = q[1]; inside(1); v_fillarea(V, n + 1, q); }

/* ---- text ---- */
static int length(const char *s, int n) { int l = 0; while (l < n && s[l] && s[l] != '\n') l++; return l; }
int draw_textn_width(const char *s, int n) {
    int w = 0, k; n = length(s, n); if (D.size) { while (n > 0) { k = n > 128 ? 128 : n; w += vqt_width(V, s, k); s += k; n -= k; } return w; } if (D.font) return n * app_tw; _form_font(1); while (n > 0) { k = n > 128 ? 128 : n; w += _form_measure(s, k); s += k; n -= k; } _form_font(0); return w;
}
int draw_text_width(const char *s) { return draw_textn_width(s, 0x7fffffff); }
int draw_text_height(void) { return D.size ? D.th : D.font ? app_th : app_ch; }
void draw_textn(int x, int y, const char *s, int n) {
    int k, h = draw_text_height(), right = D.clip.x + D.clip.w; if (!D.on) return; x += D.x; y += D.y; if (y + h <= D.clip.y || y >= D.clip.y + D.clip.h || x >= right) return; n = length(s, n); if (!n) return;
    if (D.size) ; else if (D.font) { if (x < D.clip.x) { k = (D.clip.x - x) / app_tw; if (k >= n) return; s += k; n -= k; x += k * app_tw; } k = (right - x) / app_tw + 1; if (n > k) n = k; } else _form_font(1);
    vswr_mode(V, 2); vst_color(V, D.color); vst_effects(V, D.style);
    while (n > 0 && x < right) { k = n > 128 ? 128 : n; if (x > -FAR) v_gtextn(V, x, y, s, k); n -= k; if (n > 0) x += D.size ? vqt_width(V, s, k) : D.font ? k * app_tw : _form_measure(s, k); s += k; }
    if (D.style) vst_effects(V, 0); if (!D.font && !D.size) _form_font(0);
}
void draw_text(int x, int y, const char *s) { draw_textn(x, y, s, 0x7fffffff); }
