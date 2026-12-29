/* A stand-in for GEM, for tests: windows, menus, dialogs and drawing in memory, driven by a script.
 *   menu Title|Item   click X Y [clicks]   clicktext TEXT [clicks]   drag X1 Y1 X2 Y2   type TEXT   key ^S|Return|F1...
 *   near DX DY TEXT (a click so many letters from where a text starts)
 *   right X Y (the right button)   alert N   fsel PATH   shot FILE   idle N   expect TEXT   close   print TEXT
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "emu68.h"
#include "cpu.h"
#include "font.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAXW 1280
#define MAXH 960
static int W = 640, H = 400;                 /* EMU_LOW=1: 320 x 200, with letters of 8 x 8; EMU_MED=1: 640 x 200; EMU_SCREEN=1024x768 */
static int BAR = 19;
/* the AES's font: EMU_FONT=8x8, 10x20 or prop (10 x 20, proportional, by a GDOS) */
static int fw = 8, fh = 16; static bool prop;
enum { F_AES, F_SMALL, F_FIXED, F_BIG };        /* F_FIXED: the VDI's own 8 x 16 */
static int cwid(int f, int c) { if (f == F_SMALL) return 6; if (f == F_FIXED) return 8; if (prop) return strchr("il.,:;'!| ", c) && c ? 4 : c == 'm' || c == 'W' || c == 'M' || c == 'w' ? 10 : 7; return fw; }
static int chei(int f) { return f == F_SMALL ? 6 : f == F_FIXED ? 16 : fh; }
static int twid(int f, const char *s, int n) { int w = 0; while (n-- > 0) w += cwid(f, (unsigned char)*s++); return w; }
static int right_, locks, multi_;                        /* wind_update calls that are open; EMU_MULTI: a multitasking AES */
typedef struct { int x, y, w, h; } Rc;
static uint8_t pal[16][3] = { {255,255,255},{0,0,0},{255,0,0},{0,220,0},{0,0,255},{0,200,200},{230,230,0},{220,0,220},{204,204,204},{136,136,136},{136,0,0},{0,136,0},{0,0,136},{0,136,136},{136,136,0},{136,0,136} };
static uint8_t scr[MAXH][MAXW]; static FILE *sc; static int mono; static short pens[256][3];         /* EMU_COLOURS=256: the pens from 16 on can be changed */
static struct Win { bool bev; bool used, open; int kind, app; Rc cur, prev, full; char name[128], info[128]; int hs, vs, hz, vz; bool icon; } win[24]; static int z[24], nz_;     /* z[0] is the top one */
extern int floppy; static int app; static uint32_t menu[8], newdesk[8]; static int mx = 320, my = 200, mb, mk_;
static struct { short m[8]; } mq[200]; static int nmq;
static int path[8][3], npath, ipath;            /* where the mouse goes during a drag */
static struct T { char s[130]; Rc r; int f; } txt[1500]; static int ntxt;
static uint32_t cb, ii, io, pi, po, ai, ao;
static int gi(int n) { return (int16_t)rd(ii + 2u * (unsigned)n, 2); }
static uint32_t ga(int n) { return rd(ai + 4u * (unsigned)n, 4); }
static void so(int n, int v) { wr(io + 2u * (unsigned)n, (uint32_t)v, 2); }
static int g16(uint32_t a) { return (int16_t)rd(a, 2); }

/* ---- drawing ---- */
static Rc clip = { 0, 0, MAXW, MAXH };
static bool cut(Rc a, Rc *b) { int x = a.x > b->x ? a.x : b->x, y = a.y > b->y ? a.y : b->y, r = a.x + a.w < b->x + b->w ? a.x + a.w : b->x + b->w, d = a.y + a.h < b->y + b->h ? a.y + a.h : b->y + b->h; b->x = x; b->y = y; b->w = r - x; b->h = d - y; return b->w > 0 && b->h > 0; }
static void stop(const char *why); static bool is_fine[MAXH][MAXW];
static void px(int x, int y, int c, int mode) { if (x < clip.x || y < clip.y || x >= clip.x + clip.w || y >= clip.y + clip.h || x < 0 || y < 0 || x >= W || y >= H) return; is_fine[y][x] = false; if (mode == 3) scr[y][x] = scr[y][x] ? 0 : 1; else scr[y][x] = (uint8_t)(mono ? c != 0 : c); }
static void forget(Rc r) { int k = 0; if (!cut(clip, &r)) return; for (int i = 0; i < ntxt; i++) { Rc q = txt[i].r; if (q.x >= r.x && q.y + 3 >= r.y && q.x + q.w <= r.x + r.w && q.y + q.h - 3 <= r.y + r.h) continue; txt[k++] = txt[i]; } ntxt = k; }
static void box(Rc r, int c, int pat, int mode) { if (mode != 3) forget(r); for (int y = r.y; y < r.y + r.h; y++) for (int x = r.x; x < r.x + r.w; x++) { bool on = pat >= 8 || pat == -1 || (pat == 4 ? (x + y) & 1 : pat > 0 ? !((x + y * 2) % (9 - pat)) : false); if (mode == 2 && !on) continue; px(x, y, on ? c : 0, mode); } }
static void frame(Rc r, int c, int n) { for (int i = 0; i < n; i++) { for (int x = r.x + i; x < r.x + r.w - i; x++) { px(x, r.y + i, c, 1); px(x, r.y + r.h - 1 - i, c, 1); } for (int y = r.y + i; y < r.y + r.h - i; y++) { px(r.x + i, y, c, 1); px(r.x + r.w - 1 - i, y, c, 1); } } }
static void text(int x, int y, const char *s, int n, int c, int mode, int eff, int f) {     /* y: top */
    if (n <= 0) return;
    Rc r = { x, y, twid(f, s, n), chei(f) }, q = r; if (mode == 1) forget(r);
    for (int i = 0, xx = x; i < n; i++) { int w = cwid(f, (uint8_t)s[i]); for (int j = 0; j < r.h; j++) { int b = f == F_SMALL ? font[(uint8_t)toupper(s[i])][j * 2 + 3] : font[(uint8_t)s[i]][j * 16 / r.h]; if (eff & 1) b |= b >> 1; if (eff & 8 && j == r.h - 1) b = 255; if (eff & 2) b &= j & 1 ? 0x55 : 0xaa; for (int k = 0; k < w; k++) { if (b & 0x80 >> (w < 8 && f != F_SMALL ? (w == 4 ? k + 2 : k) : k * 8 / (w < 8 ? 8 : w))) px(xx + k, y + j, c, mode == 3 ? 3 : 1); else if (mode == 1) px(xx + k, y + j, 0, 1); } } xx += w; }
    if (cut(clip, &q) && q.h > 3) { if (ntxt == 1500) { memmove(txt, txt + 500, sizeof *txt * 1000); ntxt = 1000; } struct T *t = &txt[ntxt++]; int a = 0, xx = x; while (a < n && xx < q.x) xx += cwid(f, (uint8_t)s[a++]); int m = n - a; if (m > 129) m = 129; memcpy(t->s, s + a, (size_t)m); t->s[m] = 0; t->r = r; t->r.x = xx; t->r.w = r.x + r.w - xx; t->f = f; }
}
static void shot(const char *f);

/* ---- windows ---- */
static Rc calc(int type, int k, Rc r) {         /* 1: outside to work area, 0: back */
    int t = 1 + (k & 11 ? BAR : 0) + (k & 16 ? BAR : 0), b = 1 + (k & (512|1024|2048) ? BAR : k & 32 && (!(k & (64|128|256)) || getenv("EMU_STRIP")) ? BAR : 0), l = 1, g = 1 + (k & (64|128|256|32) ? BAR : 0), s = type ? 1 : -1;
    r.x += s * l; r.y += s * t; r.w -= s * (l + g); r.h -= s * (t + b); return r;
}
static Rc work(int w) { if (!w) return (Rc){ 0, BAR, W, H - BAR }; return calc(1, win[w].icon ? 1 : win[w].kind, win[w].cur); }
static int visible(int w, Rc in, Rc *o, int max) {      /* the parts of `in` that no higher window covers */
    int n = 0; if (!cut((Rc){ 0, BAR, W, H - BAR }, &in)) return 0;
    o[n++] = in;
    for (int i = 0; i < nz_ && z[i] != w; i++) { Rc c = win[z[i]].cur; c.w += 2; c.h += 2; for (int j = 0, m = n; j < m; j++) { Rc a = o[j], q = c; if (!cut(a, &q)) continue; o[j].w = 0; if (q.y > a.y && n < max) o[n++] = (Rc){ a.x, a.y, a.w, q.y - a.y }; if (q.x > a.x && n < max) o[n++] = (Rc){ a.x, q.y, q.x - a.x, q.h }; if (q.x + q.w < a.x + a.w && n < max) o[n++] = (Rc){ q.x + q.w, q.y, a.x + a.w - q.x - q.w, q.h }; if (q.y + q.h < a.y + a.h && n < max) o[n++] = (Rc){ a.x, q.y + q.h, a.w, a.y + a.h - q.y - q.h }; } int k = 0; for (int j = 0; j < n; j++) if (o[j].w > 0 && o[j].h > 0) o[k++] = o[j]; n = k; }
    return n;
}
static void msg(int m, int w, int a, int b, int c, int d) { if (nmq == 200) return; if (m == 20) for (int i = 0; i < nmq; i++) if (mq[i].m[0] == 20 && mq[i].m[3] == w) { Rc r = { mq[i].m[4], mq[i].m[5], mq[i].m[6], mq[i].m[7] }; int x = a < r.x ? a : r.x, y = b < r.y ? b : r.y, e = a + c > r.x + r.w ? a + c : r.x + r.w, f = b + d > r.y + r.h ? b + d : r.y + r.h; mq[i].m[4] = (short)x; mq[i].m[5] = (short)y; mq[i].m[6] = (short)(e - x); mq[i].m[7] = (short)(f - y); return; }
    short t[8] = { (short)m, 0, 0, (short)w, (short)a, (short)b, (short)c, (short)d }; memcpy(mq[nmq++].m, t, sizeof t); }
static void odraw(uint32_t t, int ob, int depth, int ox, int oy);
static void gadget(Rc r, const char *s) { box(r, 0, 0, 1); frame(r, 1, 1); if (s) text(r.x + (r.w - fw) / 2, r.y + 2, s, 1, 1, 2, 0, 0); }
static void wframe(int w) {
    struct Win *p = &win[w]; Rc r = p->cur, o[64]; int n = visible(w, (Rc){ r.x, r.y, r.w + 2, r.h + 2 }, o, 64), k = p->icon ? 1 : p->kind; bool top = nz_ && z[0] == w;
    for (int i = 0; i < n; i++) {
        clip = o[i]; Rc wk = work(w); frame(r, 1, 1); box((Rc){ r.x + 2, r.y + r.h, r.w, 2 }, 1, 8, 1); box((Rc){ r.x + r.w, r.y + 2, 2, r.h }, 1, 8, 1);
        int y = r.y + 1; if (k & 11) { Rc t = { r.x, y - 1, r.w, BAR + 1 }; box(t, top ? 8 : 0, 8, 1); frame(t, 1, 1); if (k & 1) { int l = (int)strlen(p->name), m = (r.w - 50) / fw; if (l > m) l = m; text(r.x + (r.w - twid(0, p->name, l)) / 2, y + 1, p->name, l, top ? 1 : 9, 2, 0, 0); } if (k & 2) gadget((Rc){ r.x, y - 1, BAR + 1, BAR + 1 }, "\5"); if (k & 4) gadget((Rc){ r.x + r.w - BAR - 1, y - 1, BAR + 1, BAR + 1 }, "\4"); y += BAR; }
        if (k & 16) { Rc t = { r.x, y - 1, r.w, BAR + 1 }; box(t, 0, 0, 1); frame(t, 1, 1); text(r.x + 6, y + 1, p->info, (int)strlen(p->info) < (r.w - 8) / fw ? (int)strlen(p->info) : (r.w - 8) / fw, 1, 2, 0, 0); }
        bool in_bar = k & 32 && k & (64|128|256) && !(k & (512|1024|2048)) && !getenv("EMU_STRIP");       /* the sizer has its place in the right column */
        if (k & (64|128|256|32)) { int x = wk.x + wk.w, h = wk.h; box((Rc){ x, wk.y - 1, BAR + 1, h + 2 }, 0, 0, 1); frame((Rc){ x, wk.y - 1, BAR + 1, h + 2 }, 1, 1); if (in_bar) h -= BAR; if (k & 64) gadget((Rc){ x, wk.y - 1, BAR + 1, BAR + 1 }, "\1"); if (k & 128) gadget((Rc){ x, wk.y + h - BAR, BAR + 1, BAR + 1 }, "\2"); if (k & 256) { int g = h - 2 * BAR, s = p->vz <= 0 ? BAR : g * p->vz / 1000; if (s < BAR) s = BAR; if (s > g) s = g; box((Rc){ x + 1, wk.y + BAR, BAR - 1, g }, 1, 4, 1); gadget((Rc){ x, wk.y + BAR + (g - s) * p->vs / 1000, BAR + 1, s }, NULL); } }
        if (k & (512|1024|2048)) { int yy = wk.y + wk.h; box((Rc){ r.x, yy, wk.w + 2, BAR + 1 }, 0, 0, 1); frame((Rc){ r.x, yy, wk.w + 2, BAR + 1 }, 1, 1); if (k & 512) gadget((Rc){ r.x, yy, BAR + 1, BAR + 1 }, "\4"); if (k & 1024) gadget((Rc){ wk.x + wk.w - BAR, yy, BAR + 1, BAR + 1 }, "\3"); if (k & 2048) { int g = wk.w - 2 * BAR, s = p->hz <= 0 ? BAR : g * p->hz / 1000; if (s < BAR) s = BAR; if (s > g) s = g; box((Rc){ wk.x + BAR, yy + 1, g, BAR - 1 }, 1, 4, 1); gadget((Rc){ wk.x + BAR + (g - s) * p->hs / 1000, yy, s, BAR + 1 }, NULL); } }
        else if (k & 32 && !in_bar) box((Rc){ r.x + 1, wk.y + wk.h, wk.w + 1, BAR }, 0, 0, 1);
        if (k & 32) gadget((Rc){ wk.x + wk.w, wk.y + wk.h - (in_bar ? BAR : 0), BAR + 1, BAR + 1 }, NULL);
    }
    clip = (Rc){ 0, 0, W, H };
}
static void redraw(Rc d) {                      /* something changed there: desktop, frames, and messages to the owners */
    Rc o[64]; int n = visible(-1, d, o, 64); for (int i = 0; i < n; i++) { clip = o[i]; if (newdesk[app]) { odraw(newdesk[app], 0, 8, 0, 0); } else box(o[i], mono ? 1 : 3, 4, 1); }
    clip = (Rc){ 0, 0, W, H };
    for (int i = nz_ - 1; i >= 0; i--) { Rc r = win[z[i]].cur; r.w += 2; r.h += 2; if (!cut(d, &r)) continue; wframe(z[i]); r = work(z[i]); if (cut(d, &r)) msg(20, z[i], r.x, r.y, r.w, r.h); }
}
static void rez(int w) { int k = 0; for (int i = 0; i < nz_; i++) if (z[i] != w) z[k++] = z[i]; nz_ = k; }
static void topw(int w) { if (nz_ && z[0] == w) return; int old = nz_ ? z[0] : 0; rez(w); memmove(z + 1, z, sizeof *z * (size_t)nz_++); z[0] = w; if (old) wframe(old); wframe(w); Rc r = work(w); msg(20, w, r.x, r.y, r.w, r.h); }
static void movew(int w, Rc r) { Rc a = win[w].cur; win[w].prev = a; win[w].cur = r; Rc d = { a.x < r.x ? a.x : r.x, a.y < r.y ? a.y : r.y, 0, 0 }; d.w = (a.x + a.w > r.x + r.w ? a.x + a.w : r.x + r.w) + 2 - d.x; d.h = (a.y + a.h > r.y + r.h ? a.y + a.h : r.y + r.h) + 2 - d.y; if (win[w].open) redraw(d); }

/* ---- objects ---- */
#define OB(t, o) ((t) + 24u * (unsigned)(o))
enum { NX = 0, HD = 2, TL = 4, TY = 6, FL = 8, ST = 10, SP = 12, OX = 16, OY = 18, OW = 20, OH = 22 };
static int of(uint32_t t, int o, int f) { return g16(OB(t, o) + (unsigned)f); }
static void os(uint32_t t, int o, int f, int v) { wr(OB(t, o) + (unsigned)f, (uint32_t)v, 2); }
static uint32_t spec(uint32_t t, int o) { uint32_t s = rd(OB(t, o) + SP, 4); return of(t, o, FL) & 256 ? rd(s, 4) : s; }
static int parent(uint32_t t, int o) { int p; if (!o) return -1; do { p = o; o = of(t, o, NX); } while (o >= 0 && of(t, o, TL) != p); return o; }
static void offs(uint32_t t, int o, int *x, int *y) { *x = *y = 0; while (o >= 0) { *x += of(t, o, OX); *y += of(t, o, OY); o = parent(t, o); } }
static void tedtext(uint32_t te, char *b) { const char *p = gstr(rd(te, 4)), *m = gstr(rd(te + 4, 4)); int i = 0; if (*p == '@') p = ""; for (; *m && i < 128; m++) b[i++] = *m == '_' ? (*p ? *p++ : '_') : *m; b[i] = 0; }
static void odraw(uint32_t t, int o, int depth, int x, int y) {
    int f = of(t, o, FL), s = of(t, o, ST), ty = of(t, o, TY) & 255; if (f & 128) return;
    x += of(t, o, OX); y += of(t, o, OY); Rc r = { x, y, of(t, o, OW), of(t, o, OH) }; uint32_t sp = spec(t, o); int th = 0, bc = 1, tc = 1, fc = 0, pat = 0; char b[140] = ""; int just = 2, small = 0;
    switch (ty) {
    case 20: case 25: case 27: th = (int8_t)(sp >> 16); bc = sp >> 12 & 15; tc = sp >> 8 & 15; pat = sp >> 4 & 7; fc = sp & 15; if (ty == 27) { b[0] = (char)(sp >> 24); b[1] = 0; } break;
    case 21: case 22: case 29: case 30: { int c = g16(sp + 18); th = (int8_t)g16(sp + 22); bc = c >> 12 & 15; tc = c >> 8 & 15; pat = c >> 4 & 7; fc = c & 15; just = g16(sp + 16); small = g16(sp + 12) == 5; if (ty >= 29) tedtext(sp, b); else snprintf(b, sizeof b, "%.129s", gstr(rd(sp, 4))); if (ty == 21 || ty == 29) { th = 0; if (c & 128) box(r, fc, 8, 1); } break; }
    case 26: th = f & 2 ? f & 4 ? -3 : -2 : f & 4 ? -2 : -1; snprintf(b, sizeof b, "%.129s", gstr(sp)); break;
    case 28: case 32: snprintf(b, sizeof b, "%.129s", gstr(sp)); just = 0; break;
    }
    if (s & 16) { Rc q = { r.x - 3, r.y - 3, r.w + 6, r.h + 6 }; box(q, 0, 0, 1); frame(q, 1, 1); } if (s & 32) { box((Rc){ r.x + 3, r.y + r.h, r.w, 3 }, bc, 8, 1); box((Rc){ r.x + r.w, r.y + 3, 3, r.h }, bc, 8, 1); }
    Rc fr = r; if (th < 0) { fr.x += th; fr.y += th; fr.w -= 2 * th; fr.h -= 2 * th; }
    if (ty == 20 || ty == 22 || ty == 26 || ty == 27 || ty == 30) { box(fr, pat == 7 ? fc : fc ? fc : 1, pat == 7 ? 8 : pat, 1); if (th) frame(fr, bc, th < 0 ? -th : th); } else if (ty == 25 && th) frame(fr, bc, th < 0 ? -th : th);
    if (*b) { int l = (int)strlen(b), tw = twid(small, b, l); int tx = just == 2 ? r.x + (r.w - tw) / 2 : just == 1 ? r.x + r.w - tw : r.x; text(tx, r.y + (r.h - chei(small)) / 2, b, l, tc, 2, s & 8 ? 2 : 0, small); }
    if (ty == 23) { uint32_t d = rd(sp, 4); int wb = g16(sp + 4), hl = g16(sp + 6), col = g16(sp + 12); for (int j = 0; j < hl; j++) for (int i = 0; i < wb * 8; i++) if (rd(d + (uint32_t)(j * wb + (i >> 3)), 1) & (128u >> (i & 7))) px(r.x + i, r.y + j, col, 1); }
    if (ty == 24) {                             /* the program draws it: with everything saved, since we are in the middle of a call */
        uint32_t code = rd(sp, 4), keep[16], pb = emu_alloc(32), a[5] = { ii, pi, io, po, ai }, c2 = cb; Rc c = clip; uint16_t v[15] = { (uint16_t)(t >> 16), (uint16_t)t, (uint16_t)o, 0, 0, (uint16_t)r.x, (uint16_t)r.y, (uint16_t)r.w, (uint16_t)r.h, (uint16_t)c.x, (uint16_t)c.y, (uint16_t)c.w, (uint16_t)c.h, 0, 0 };
        for (int i = 0; i < 15; i++) wr(pb + 2u * (unsigned)i, v[i], 2); memcpy(keep, R, sizeof keep); R[15] -= 4; wr(R[15], pb, 4); emu_call(code); memcpy(R, keep, sizeof keep); ii = a[0]; pi = a[1]; io = a[2]; po = a[3]; ai = a[4]; cb = c2; clip = c; }
    if (s & 4) text(r.x + 2, r.y + (r.h - fh) / 2, "\10", 1, 1, 2, 0, 0);
    if (s & 2) for (int i = 0; i < r.h; i++) { px(r.x + i * r.w / r.h, r.y + i, 0, 1); px(r.x + r.w - 1 - i * r.w / r.h, r.y + i, 0, 1); }      /* white, as the real AES does */
    if (s & 1) box(r, 1, 8, 3);
    if (depth > 0) for (int c = of(t, o, HD); c >= 0 && c != o; c = of(t, c, NX)) odraw(t, c, depth - 1, x, y);
}
static int ofind(uint32_t t, int o, int d, int x, int y, int px_, int py) { if (of(t, o, FL) & 128) return -1; int ox = px_ + of(t, o, OX), oy = py + of(t, o, OY); if (x < ox || y < oy || x >= ox + of(t, o, OW) || y >= oy + of(t, o, OH)) return -1; int f = o; if (d > 0) for (int c = of(t, o, HD); c >= 0 && c != o; c = of(t, c, NX)) { int q = ofind(t, c, d - 1, x, y, ox, oy); if (q >= 0) f = q; } return f; }
static void show(uint32_t t, int o) { int x, y; offs(t, o, &x, &y); Rc c = clip; clip = (Rc){ 0, 0, W, H }; if (x > -1000) odraw(t, o, 8, x - of(t, o, OX), y - of(t, o, OY)); clip = c; }
static bool obutton(uint32_t t, int o, int clicks, int *next) {     /* false: the dialog is over */
    int f = of(t, o, FL), s = of(t, o, ST); *next = f & 8 ? o : 0; if (s & 8) return true;
    if (f & 64) { *next = o | (clicks > 1 ? 0x8000 : 0); return false; }
    if (!(f & 1)) return true;
    if (f & 16) { int p = parent(t, o); for (int c = of(t, p, HD); c >= 0 && c != p; c = of(t, c, NX)) if (of(t, c, FL) & 16 && c != o && of(t, c, ST) & 1) { os(t, c, ST, of(t, c, ST) & ~1); show(t, c); } os(t, o, ST, s | 1); } else os(t, o, ST, s ^ 1);
    show(t, o); if (f & 4 && of(t, o, ST) & 1) { *next = o; return false; } return true;
}
static int nextedit(uint32_t t, int o, int dir) { int n = 0; while (!(of(t, n, FL) & 32)) n++; for (int i = 0; i <= n; i++) { o += dir; if (o > n) o = 0; if (o < 0) o = n; if (of(t, o, FL) & 8 && !(of(t, o, FL) & 128)) return o; } return 0; }
static void oedit(uint32_t t, int o, int key, int *idx, int kind) {
    uint32_t te = spec(t, o), tp = rd(te, 4); char s[140]; snprintf(s, sizeof s, "%.139s", gstr(tp)); if (*s == '@') *s = 0; int l = (int)strlen(s), max = g16(te + 24) - 1, a = key & 255, k = key >> 8 & 255; const char *v = gstr(rd(te + 8, 4));
    if (kind == 1) { *idx = l; } if (*idx > l) *idx = l;
    if (kind == 2) {
        if (a == 8) { if (*idx) { memmove(s + *idx - 1, s + *idx, (size_t)(l - *idx + 1)); --*idx; } } else if (a == 127) { if (*idx < l) memmove(s + *idx, s + *idx + 1, (size_t)(l - *idx)); } else if (a == 27) { *s = 0; *idx = 0; } else if (k == 0x4b) { if (*idx) --*idx; } else if (k == 0x4d) { if (*idx < l) ++*idx; }
        else if (a >= 32 && l < max) { int vc = v[strlen(v) > (size_t)*idx ? *idx : (int)strlen(v) - 1]; if (vc == '9' && !isdigit(a)) return; if (vc == 'F' && strchr(" ,;", a)) return; memmove(s + *idx + 1, s + *idx, (size_t)(l - *idx + 1)); s[(*idx)++] = (char)a; }
        for (int i = 0;; i++) { wr(tp + (unsigned)i, (uint8_t)s[i], 1); if (!s[i]) break; }
    }
    show(t, o); if (kind == 1 || kind == 2) { int x, y; offs(t, o, &x, &y); const char *m = gstr(rd(te + 4, 4)); int c = 0, n = *idx; while (m[c] && (m[c] != '_' || n--)) c++; char b[140]; tedtext(te, b); int just = g16(te + 16); if (just == 2) x += (of(t, o, OW) - twid(0, b, (int)strlen(b))) / 2; for (int i = 0; i < fh; i++) px(x + twid(0, b, c), y + i, 1, 1); }
}

/* ---- the script ---- */
static char line[600]; static bool held; static int lineno;
static bool peek(void) { if (held) return true; while (sc && fgets(line, sizeof line, sc)) { lineno++; line[strcspn(line, "\r\n")] = 0; if (*line && *line != '#') return held = true; } return false; }
static bool cmd(const char *c, char **arg) { size_t l = strlen(c); if (!peek() || strncmp(line, c, l) || (line[l] && line[l] != ' ')) return false; *arg = line + l + (line[l] == ' '); return true; }
static void stop(const char *why) { fflush(stdout); fprintf(stderr, "GEM script line %d: %s: %s\n", lineno, why, line); shot("fail.ppm"); exit(96); }
static int keycode(const char *s) {
    static const struct { const char *n; int k; } t[] = { {"Return",0x1c0d},{"Esc",0x011b},{"Tab",0x0f09},{"Undo",0x6100},{"Help",0x6200},{"ShiftHelp",0x6200},{"Backspace",0x0e08},{"Delete",0x537f},{"Up",0x4800},{"Down",0x5000},{"Left",0x4b00},{"Right",0x4d00},{"Home",0x4700},{"End",0x4737},{"Space",0x3920},{"PgUp",0x4838},{"PgDn",0x5032},{"F1",0x3b00},{"F2",0x3c00},{"F3",0x3d00},{"F4",0x3e00},{"F6",0x4000},{"F5",0x3f00},{"F7",0x4100},{"F8",0x4200},{"F9",0x4300},{"F10",0x4400} };
    static const char rows[] = "1234567890-= qwertyuiop[]  asdfghjkl;'  \\zxcvbnm,./"; mk_ = 0;
    if (*s == '^' && s[1]) { mk_ = 4; if (s[1] == '^') { mk_ = 5; s++; } int c = tolower(s[1]); const char *p = strchr(rows, c); int sn = p ? (int)(p - rows) + (p - rows < 13 ? 2 : 3) : 0; if (strlen(s) > 2) { for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (!strcmp(s + 1, t[i].n)) return t[i].k; } return sn << 8 | (c & 31); }
    if (!strncmp(s, "Shift", 5)) { mk_ = 1; s += 5; } if (!strncmp(s, "Alt", 3)) { mk_ = 8; s += 3; const char *p = strchr(rows, tolower(*s)); return (!p ? 0 : isdigit((uint8_t)*s) ? (int)(p - rows) + 0x78 : (int)(p - rows) + (p - rows < 13 ? 2 : 3)) << 8; }
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (!strcmp(s, t[i].n)) return t[i].k;
    if (strlen(s) == 1) { const char *p = strchr(rows, tolower(*s)); return (p ? (int)(p - rows) + (p - rows < 13 ? 2 : 3) : 0) << 8 | (uint8_t)*s; } stop("unknown key"); return 0;
}
/* things any wait can do: true if the line was used up */
static bool common(void) {
    char *a;
    if (cmd("shot", &a)) { shot(a); held = false; return true; }
    if (cmd("print", &a)) { puts(a); held = false; return true; }
    if (cmd("expect", &a)) { for (int i = ntxt - 1; i >= 0; i--) if (strstr(txt[i].s, a)) { held = false; return true; } stop("text is not on the screen"); }
    for (int want = 0; want < 2; want++) if (cmd(want ? "ink" : "noink", &a)) {      /* ink DX DY TEXT: is something drawn there, in characters from the text? */
        int dx, dy, k = 0, on = 0, f = -1; if (sscanf(a, "%d %d %n", &dx, &dy, &k) < 2 || !k) stop("ink DX DY TEXT expected"); for (int i = ntxt - 1; i >= 0 && f < 0; i--) if (strstr(txt[i].s, a + k)) f = i; if (f < 0) stop("text is not on the screen");
        int x = txt[f].r.x + dx * fw, y = txt[f].r.y + fh / 2 + dy * fh; for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) if (x + i >= 0 && x + i < W && y + j >= 0 && y + j < H && scr[y+j][x+i] == 1) on = 1;
        if (on != want) stop(want ? "nothing is drawn there" : "something is drawn there"); held = false; return true; }
    if (cmd("absent", &a)) { for (int i = ntxt - 1; i >= 0; i--) if (strstr(txt[i].s, a)) stop("text is on the screen"); held = false; return true; }
    return false;
}
int depth_apps(void);
/* ---- STREX ---- with EMU_REXX: REXXD is program 90, a script is 91.   rexx RC COMMAND   result TEXT (=TEXT: exactly)   rexxuntil TEXT|COMMAND */
static uint32_t rx_msg; static int rx_rc; static bool rx_wait, rx_port; static char rx_res[8000]; static uint64_t rx_s0; static int rx_turn;
static void rx_send(const char *a) { uint32_t n = (uint32_t)strlen(a); if (!rx_port) stop("the program has no port"); if (!rx_msg) rx_msg = emu_alloc(700); wr(rx_msg, 0x5258534d, 4); wr(rx_msg + 4, 1, 2); wr(rx_msg + 6, 1, 2); wr(rx_msg + 8, 91, 2); wr(rx_msg + 24, n, 4); for (uint32_t i = 0; i <= n; i++) wr(rx_msg + 28 + i, (uint8_t)a[i], 1); rx_wait = true; rx_rc = -1; }
static void rx_post(int type, int from, int a, int b) { short t[8] = { (short)type, (short)from, 0, (short)a, (short)b, 0, 0, 0 }; memcpy(mq[nmq++].m, t, sizeof t); }
static void rx_write(int to, uint32_t p) {
    int type = g16(p) & 0xffff; uint32_t m = rd(p + 6, 4);
    if (to == 90 && type == 0x5259) { rx_post(0x525a, 90, 1, 0); for (int i = 0; i < 4; i++) mq[nmq-1].m[4+i] = (short)g16(p + 6u + 2u * (unsigned)i); rx_port = true; }
    if (to == 90 && type == 0x525b) rx_port = false;
    /* another program with a port, 92: EMU_PEER=FCONTACT. The file PEER.TXT has its answers, "command<tab>RC<tab>result", with | between lines */
    if (to == 90 && type == 0x525c) { char n[11]; const char *q = getenv("EMU_PEER"); for (int i = 0; i < 10; i++) n[i] = (char)rd(p + 6u + (unsigned)i, 1); n[10] = 0; n[strcspn(n, ".")] = 0; rx_post(0x525d, 90, q && !strcmp(q, n) ? 92 : -1, 0); for (int i = 0; i < 4; i++) mq[nmq-1].m[4+i] = (short)g16(p + 6u + 2u * (unsigned)i); }
    if (to == 92 && type == 0x525e) {
        char c[600], l[2000]; uint32_t n = rd(m + 24, 4), at = 0; if (n > 599) n = 599; for (uint32_t i = 0; i < n; i++) c[i] = (char)rd(m + 28 + i, 1); c[n] = 0; printf("ASKED %s\n", c); int rc = 20;
        FILE *f = fopen("PEER.TXT", "r"); while (f && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; char *a = strchr(l, '\t'), *b = a ? strchr(a + 1, '\t') : NULL; if (!b) continue; *a++ = 0; *b++ = 0; if (strcmp(l, c)) continue; rc = atoi(a); if (!rc) { n = (uint32_t)strlen(b); at = emu_alloc(n + 1); for (uint32_t i = 0; i <= n; i++) wr(at + i, b[i] == '|' ? '\n' : (uint8_t)b[i], 1); wr(m + 20, n, 4); } break; } if (f) fclose(f);
        wr(m + 12, (uint32_t)rc, 4); wr(m + 16, at, 4); rx_post(0x525f, 92, (int)(m >> 16), (int)(m & 0xffff));
    }
    if (to == 91 && type == 0x525f && m == rx_msg) { uint32_t s = rd(m + 16, 4), n = rd(m + 20, 4); rx_wait = false; rx_rc = (int)rd(m + 12, 4); *rx_res = 0; if (s) { if (n >= sizeof rx_res) n = sizeof rx_res - 1; for (uint32_t i = 0; i < n; i++) rx_res[i] = (char)rd(s + i, 1); rx_res[n] = 0; rx_post(0x5260, 91, (int)(s >> 16), (int)(s & 0xffff)); } }
}
static bool rexx(void) {                        /* true if the line was used up */
    char *a; static int want;
    if (cmd("rexx", &a)) { int k = 0; if (sscanf(a, "%d %n", &want, &k) < 1 || !k) stop("rexx RC COMMAND expected"); a += k; rx_send(a); rx_post(0x525e, 91, (int)(rx_msg >> 16), (int)(rx_msg & 0xffff)); rx_s0 = steps; memmove(line, "rexx? ", 6); held = true; return true; }
    if (cmd("rexx?", &a)) { if (rx_wait) { if (steps - rx_s0 > 3000000000u) stop("no answer"); return false; } if (rx_rc != want) { fprintf(stderr, "RC %d, not %d; ", rx_rc, want); stop("wrong return code"); } held = false; return true; }
    if (cmd("rexxany", &a)) {                   /* for tests/strex/bridge.py: the answer goes to stdout, then the timer has a turn */
        if (!rx_turn) { rx_send(a); rx_post(0x525e, 91, (int)(rx_msg >> 16), (int)(rx_msg & 0xffff)); rx_turn = 1; return true; } if (rx_wait) return false;
        if (rx_turn == 1) { printf("\1RC %d %d\n%s", rx_rc, (int)strlen(rx_res), rx_res); fflush(stdout); rx_turn = 2; return false; } rx_turn = 0; held = false; return true; }
    if (cmd("rexxuntil", &a)) {                 /* asks again and again; the program's timer gets its turn in between */
        char t[100]; char *b = strchr(a, '|'); if (!b || b - a > 99) stop("rexxuntil TEXT|COMMAND expected"); if (rx_turn == 1 && !rx_wait) { memcpy(t, a, (size_t)(b - a)); t[b-a] = 0; if (strstr(rx_res, t)) { held = false; rx_turn = 0; return true; } rx_turn = 2; return false; }
        if (rx_wait) return false; if (!rx_turn) rx_s0 = steps; if (steps - rx_s0 > 3000000000u) stop("never happened"); rx_send(b + 1); rx_post(0x525e, 91, (int)(rx_msg >> 16), (int)(rx_msg & 0xffff)); rx_turn = 1; return true; }
    if (cmd("result", &a)) { if (*a == '=' ? strcmp(rx_res, a + 1) : !strstr(rx_res, a)) { fprintf(stderr, "RESULT is <%s>\n", rx_res); stop("wrong result"); } held = false; return true; }
    return false;
}
static int clicks;
static bool mouse(void) {                       /* a click or drag: sets mx my mb path */
    char *a; int x, y, x2, y2, n = 1; npath = ipath = 0;
    if (cmd("click", &a)) { if (sscanf(a, "%d %d %d", &x, &y, &n) < 2) stop("numbers expected"); mx = x; my = y; clicks = n; mb = 1; path[0][0] = x; path[0][1] = y; path[0][2] = 0; npath = 1; held = false; return true; }
    if (cmd("clicktext", &a)) { char s[200]; strcpy(s, a); size_t l = strlen(s); if (l > 2 && s[l-2] == ' ' && isdigit((uint8_t)s[l-1])) { n = s[l-1] - '0'; s[l-2] = 0; } int f = -1; for (int i = ntxt - 1; i >= 0 && f < 0; i--) if (strstr(txt[i].s, s)) f = i; if (f < 0) stop("text is not on the screen"); mx = txt[f].r.x + twid(txt[f].f, txt[f].s, (int)(strstr(txt[f].s, s) - txt[f].s)) + twid(txt[f].f, s, (int)strlen(s)) / 2; my = txt[f].r.y + txt[f].r.h / 2; clicks = n; mb = 1; path[0][0] = mx; path[0][1] = my; path[0][2] = 0; npath = 1; held = false; return true; }
    if (cmd("near", &a)) { int dx, dy, k = 0; if (sscanf(a, "%d %d %n", &dx, &dy, &k) < 2 || !k) stop("near DX DY TEXT expected"); int f = -1; for (int i = ntxt - 1; i >= 0 && f < 0; i--) if (strstr(txt[i].s, a + k)) f = i; if (f < 0) stop("text is not on the screen"); mx = txt[f].r.x + dx * fw; my = txt[f].r.y + fh / 2 + dy * fh; clicks = 1; mb = 1; path[0][0] = mx; path[0][1] = my; path[0][2] = 0; npath = 1; held = false; return true; }
    if (cmd("drag", &a)) { if (sscanf(a, "%d %d %d %d", &x, &y, &x2, &y2) != 4) stop("numbers expected"); mx = x; my = y; mb = 1; clicks = 1; int p[5][3] = { {x,y,1},{(x+x2)/2,(y+y2)/2,1},{x2,y2,1},{x2,y2,1},{x2,y2,0} }; memcpy(path, p, sizeof p); npath = 5; held = false; return true; }
    return false;
}
/* over X Y, or over DX DY TEXT: the mouse goes there without a click */
static bool overs(void) {
    char *a; int x, y, k = 0; if (!cmd("over", &a)) return false; if (sscanf(a, "%d %d %n", &x, &y, &k) < 2) stop("numbers expected"); mx = x; my = y;
    if (a[k]) { int f = -1; for (int i = ntxt - 1; i >= 0 && f < 0; i--) if (strstr(txt[i].s, a + k)) f = i; if (f < 0) stop("text is not on the screen"); mx = txt[f].r.x + x * fw; my = txt[f].r.y + fh / 2 + y * fh; } held = false; return true;
}
static void track(void) { if (ipath < npath) { mx = path[ipath][0]; my = path[ipath][1]; mb = path[ipath++][2]; } else mb = 0; }
static void endpath(void) { while (ipath < npath) track(); mb = 0; }

static int formdo(uint32_t t, int ed) {
    if (multi_) stop("form_do stops all other programs");
    int idx = 0, nx; if (!ed) ed = nextedit(t, -1, 1); if (ed) oedit(t, ed, 0, &idx, 1);
    for (;;) {
        char *a; int key = 0; if (common()) continue;
        if (mouse()) { endpath(); int o = ofind(t, 0, 8, mx, my, 0, 0); if (o < 0) stop("click outside the dialog"); if (!obutton(t, o, clicks, &nx)) { if (ed) oedit(t, ed, 0, &idx, 3); return nx; } if (nx && nx != ed) { oedit(t, ed, 0, &idx, 3); ed = nx; oedit(t, ed, 0, &idx, 1); } continue; }
        if (cmd("type", &a)) { for (; *a; a++) if (ed) oedit(t, ed, (uint8_t)*a, &idx, 2); held = false; continue; }
        if (cmd("key", &a)) {
            key = keycode(a); held = false; int n = 0; while (!(of(t, n, FL) & 32)) n++;
            if ((key & 255) == 13) { for (int o = 0; o <= n; o++) if (of(t, o, FL) & 2) { os(t, o, ST, of(t, o, ST) | 1); show(t, o); if (ed) oedit(t, ed, 0, &idx, 3); return o; } continue; }
            if (key == 0x0f09 || key == 0x5000 || key == 0x4800) { if (ed) { oedit(t, ed, 0, &idx, 3); ed = nextedit(t, ed, key == 0x4800 || mk_ & 3 ? -1 : 1); oedit(t, ed, 0, &idx, 1); } continue; }
            if (ed) oedit(t, ed, key, &idx, 2); continue;
        }
        if (peek()) stop("not possible in a dialog"); fflush(stdout); fprintf(stderr, "script ended in a dialog\n"); shot("fail.ppm"); exit(96);
    }
}
static int alert(int def, const char *s) {
    if (multi_) stop("form_alert stops all other programs");
    char ln[6][100], bt[4][40]; int nl = 0, nb = 0, r = def; char *a; const char *p = strchr(s, ']'); if (!p || p[1] != '[') stop("bad alert string"); p += 2;
    for (int part = 0; part < 2; part++) { int k = 0; for (;; p++) { if (*p == '|' || *p == ']' || !*p) { if (part) { bt[nb < 3 ? nb : 3][k] = 0; nb++; } else { ln[nl < 5 ? nl : 5][k] = 0; nl++; } k = 0; if (*p != '|') break; } else if (part) { if (nb < 3 && k < 39) bt[nb][k++] = *p; } else if (nl < 5 && k < 99) ln[nl][k++] = *p; } if (!part) { if (*p) p++; if (*p != '[') stop("bad alert string"); p++; } }
    if (nl > 5) stop("alert has more than 5 lines"); if (nb > 3) stop("alert has more than 3 buttons"); size_t w = 0; printf("ALERT"); for (int i = 0; i < nl; i++) { if (strlen(ln[i]) > 40) stop("alert line too long"); if (strlen(ln[i]) > w) w = strlen(ln[i]); printf(" %s", ln[i]); } printf(" ["); size_t bw = 0; for (int i = 0; i < nb; i++) { printf("%s%s", i ? "|" : "", bt[i]); if (strlen(bt[i]) > 10) stop("alert button too long"); bw += strlen(bt[i]) * 8 + 24; } printf("]\n");
    Rc q = { 0, 0, (int)(w * 8 + 70 > bw + 20 ? w * 8 + 70 : bw + 20), nl * 16 + 50 }; q.x = (W - q.w) / 2; q.y = (H - q.h) / 2; static uint8_t sv[MAXH][MAXW]; memcpy(sv, scr, sizeof sv); static struct T ts[1500]; memcpy(ts, txt, sizeof ts); int tn = ntxt; clip = (Rc){ 0, 0, W, H }; box(q, 0, 0, 1); frame(q, 1, 2); for (int i = 0; i < nl; i++) text(q.x + 55, q.y + 10 + i * 16, ln[i], (int)strlen(ln[i]), 1, 2, 0, 0); int x = q.x + 20; for (int i = 0; i < nb; i++) { Rc b = { x, q.y + q.h - 30, (int)strlen(bt[i]) * 8 + 12, 20 }; frame(b, 1, i + 1 == def ? 2 : 1); text(b.x + 6, b.y + 2, bt[i], (int)strlen(bt[i]), 1, 2, 0, 0); x += b.w + 12; }
    while (common()) ; if (cmd("alert", &a)) { r = atoi(a); held = false; } if (r < 1 || r > nb) stop("alert has no such button"); memcpy(scr, sv, sizeof sv); memcpy(txt, ts, sizeof ts); ntxt = tn; return r;
}
static void wclick(int w, int *ev) {            /* the frame of a window */
    struct Win *p = &win[w]; Rc r = p->cur, k = work(w); int kd = p->kind; *ev = 0;
    if (z[0] != w) { endpath(); msg(21, w, 0, 0, 0, 0); return; }
    if (my < r.y + BAR + 1 && kd & 11) { if (kd & 2 && mx < r.x + BAR) { endpath(); msg(22, w, 0, 0, 0, 0); } else if (kd & 4 && mx > r.x + r.w - BAR) { endpath(); msg(23, w, 0, 0, 0, 0); } else if (kd & 8 && npath > 1) { int x = mx, y = my; endpath(); msg(28, w, r.x + mx - x, r.y + my - y < BAR ? BAR : r.y + my - y, r.w, r.h); } return; }
    if (mx >= k.x + k.w && my >= k.y + k.h) { int x = mx, y = my; endpath(); if (kd & 32) msg(27, w, r.x, r.y, r.w + mx - x, r.h + my - y); return; }
    if (mx >= k.x + k.w) { int y = my; if (y < k.y + BAR) msg(24, w, 2, 0, 0, 0); else if (y > k.y + k.h - BAR) msg(24, w, 3, 0, 0, 0); else if (npath > 1) { endpath(); int v = (my - k.y - BAR) * 1000 / (k.h - 2 * BAR); msg(26, w, v < 0 ? 0 : v > 1000 ? 1000 : v, 0, 0, 0); } else msg(24, w, y < k.y + BAR + (k.h - 2 * BAR) * p->vs / 1000 ? 0 : 1, 0, 0, 0); endpath(); return; }
    if (my >= k.y + k.h) { if (mx < k.x + BAR) msg(24, w, 6, 0, 0, 0); else if (mx > k.x + k.w - BAR) msg(24, w, 7, 0, 0, 0); else msg(24, w, mx < k.x + k.w / 2 ? 4 : 5, 0, 0, 0); endpath(); return; }
}
static int wfind(int x, int y) { for (int i = 0; i < nz_; i++) { Rc r = win[z[i]].cur; if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return z[i]; } return 0; }
/* TOS up to 4 keeps what is below a menu in a buffer of a quarter of the screen, and does not look whether it fits */
static void menusize(uint32_t t) {
    int s = of(t, of(t, 0, HD), NX), x0 = of(t, s, 16), n = 0;
    for (int b = of(t, s, HD); b >= 0 && b != s; b = of(t, b, NX), n++) {
        int x = x0 + of(t, b, 16) - 1, w = of(t, b, 20) + 2, h = of(t, b, 22) + 2; long words = (x + w + 15) / 16 - (x < 0 ? 0 : x) / 16;
        if (words * 2 * h > (long)W / 8 * H / 4) { printf("MENU %d is too big for the AES's buffer: %ld of %ld bytes for each plane\n", n, words * 2 * h, (long)W / 8 * H / 4); if (!getenv("EMU_BIGMENU")) stop("the menu is too big"); }
    }
}
static void domenu(char *a) {
    uint32_t t = menu[app]; if (!t) stop("no menu"); char ti[100]; char *b = strchr(a, '|'); if (!b) stop("Title|Item expected"); memcpy(ti, a, (size_t)(b - a)); ti[b-a] = 0; b++;
    int bar = of(t, 0, HD), act = of(t, bar, HD), scrn = of(t, 0, TL), bx = of(t, scrn, HD);
    for (int c = of(t, act, HD); c >= 0 && c != act; c = of(t, c, NX), bx = of(t, bx, NX)) if (strstr(gstr(spec(t, c)), ti)) { for (int i = of(t, bx, HD); i >= 0 && i != bx; i = of(t, i, NX)) if (strstr(gstr(spec(t, i)), b)) { if (of(t, i, ST) & 8) stop("menu item is disabled"); held = false; os(t, c, ST, of(t, c, ST) | 1); show(t, c); msg(10, c, i, 0, 0, 0); return; } stop("no such menu item"); } stop("no such menu");
}
bool gem_later; void fs_leave(void); extern bool fs_busy;        /* EMU_FULL with a clock: a program that has no time only looks, always */
static int multi(void) {
    if (multi_ && locks > (gi(0) & 1 && gi(0) & 32 ? 2 : 0)) stop("the program waits and has the screen locked");       /* a menu or combo box may, for as long as it is down */
    int f = gi(0), ev = 0, key = 0, br = 0; long ms = (uint16_t)gi(14) | (long)gi(15) << 16; char *a; static int idle; static uint64_t s0;
    for (int spin = 0;; spin++) {
        if (nmq && f & 16) { uint32_t p = ga(0); for (int i = 0; i < 8; i++) wr(p + 2u * (unsigned)i, (uint16_t)mq[0].m[i], 2); memmove(mq, mq + 1, sizeof *mq * (size_t)--nmq); ev |= 16; break; }
        if (idle && f & 32) { idle--; ev |= 32; break; }
        if (rexx()) continue; if (rx_turn == 2) { rx_turn = 3; if (f & 32) { ev |= 32; break; } continue; } if (rx_wait) { if (f & 32) { ev |= 32; break; } stop("no answer"); }
        if (f & 32 && !ms && !fs_busy) { if (cmd("during", &a)) memmove(line, a, strlen(a) + 1); else { ev |= 32; break; } }          /* just looking: only "during COMMAND" is done then */
        if (common() || overs()) continue;
        if (cmd("disk", &a)) { floppy = atoi(a); held = false; continue; } if (cmd("menu", &a)) { domenu(a); continue; } if (cmd("close", &a)) { if (!nz_) stop("no window"); held = false; msg(22, z[0], 0, 0, 0, 0); continue; } if (cmd("message", &a)) { if (atoi(a) == 41) while (nz_) { int w_ = z[0]; rez(w_); win[w_].open = win[w_].used = false; redraw((Rc){ 0, 0, W, H }); }        /* AC_CLOSE: the AES has taken the windows away */
            int n_ = 0, q_[4] = { 0, 0, 0, 0 }; sscanf(a, "%d %d %d %d %d", &n_, q_, q_ + 1, q_ + 2, q_ + 3); msg(n_, nz_ ? z[0] : 0, q_[0], q_[1], q_[2], q_[3]); held = false; continue; }
        if (cmd("drop", &a)) { int n_ = 0; if (sscanf(a, "%d %d %n", &mx, &my, &n_) < 2 || !n_ || !drop_paths(a + n_)) stop("a place and paths expected"); msg(63, wfind(mx, my), mx, my, 0, 0x5a5a); held = false; continue; }         /* from another program: AP_DRAGDROP */
        if (cmd("glass", &a)) { setenv("EMU_GLASS", a, 1); msg(0x5448, 0, 0, 0, 0, 0); held = false; continue; }         /* the user has changed it in SpriNTtoMac */
        if (cmd("theme", &a)) { setenv("EMU_THEME", a, 1); msg(21, nz_ ? z[0] : 0, 0, 0, 0, 0); held = false; continue; }         /* chosen in SpriNTtoMac's panel; then a click on our window */
        if (cmd("host", &a)) { if (system(a)) stop("that went wrong"); held = false; continue; }          /* a command of this computer: files change while the program runs */
        if (cmd("right", &a)) { if (sscanf(a, "%d %d", &mx, &my) != 2) stop("numbers expected"); right_ = 2; held = false; continue; }          /* the right button, for programs that look at it themselves */
        if (cmd("idle", &a)) { idle = atoi(a); held = false; if (!(f & 32)) idle = 0; continue; }
        if (cmd("until", &a)) { bool on = false; for (int i = 0; i < ntxt && !on; i++) on = strstr(txt[i].s, a); if (on) { held = false; s0 = 0; continue; } if (!s0) s0 = steps; if (steps - s0 > 3000000000u) stop("never appeared"); if (f & 32) { ev |= 32; break; } if (th_alive()) { gem_later = true; return 0; } stop("waiting without a timer"); }
        if (cmd("key", &a) && f & 1) { key = keycode(a); held = false; ev |= 1; break; }
        if (cmd("type", &a) && f & 1) { if (!*a) { held = false; continue; } char c[2] = { *a, 0 }; key = keycode(*a == ' ' ? "Space" : c); memmove(a, a + 1, strlen(a)); if (!*a) held = false; ev |= 1; break; }
        if (mouse()) { int w = locks > 1 ? 0 : wfind(mx, my); if (w) { Rc k = work(w); if (mx < k.x || my < k.y || mx >= k.x + k.w || my >= k.y + k.h) { int e; wclick(w, &e); continue; } if (z[0] != w && !win[w].bev && !(f & 2 && gi(2) >> 8)) { endpath(); msg(21, w, 0, 0, 0, 0); continue; } } if (!(f & 2)) stop("the program does not want clicks"); if (npath > 1) mb = 1; ev |= 2; br = clicks < gi(1) ? clicks : gi(1) & 255; if (!br) br = 1; break; }
        if (peek()) stop("unknown command, or not possible now");
        if (f & 32 && ms < 100000 && spin == 0 && depth_apps() > 1) { ev |= 32; break; }
        fflush(stdout); exit(0);                /* the end of the script */
    }
    if (ev & 32) sound_time(ms > 0 && ms < 200 ? (int)ms : 50);
    so(0, ev); so(1, mx); so(2, my); so(3, mb); so(4, mk_); so(5, key); so(6, br); if (!(ev & 1)) mk_ = 0; return ev;
}
int depth_apps(void) { return app; }

long aes_n[256];                                /* EMU_AES=1: how often each call was made, at the end */
static void aes(void) {
    int op = (int)rd(cb, 2), w = gi(0); uint32_t t = rd(ai, 4); int r = 1, x, y; Rc q = { gi(1), gi(2), gi(3), gi(4) };
    aes_n[op & 255]++;
    switch (op) {
    case 10: { app++; menu[app] = newdesk[app] = 0; uint32_t g = rd(R[1] + 4, 4); wr(g, 0x0340, 2); wr(g + 2, multi_ ? 0xffff : 1, 2); if (fw != 8 || fh != 16 || getenv("EMU_GLASS")) wr(g, 0x0400, 2); if (getenv("EMU_AES")) wr(g, (uint32_t)strtol(getenv("EMU_AES"), NULL, 16), 2); wr(g + 4, (uint32_t)app, 2); r = app; break; }
    case 19: for (int i = 1; i < 24; i++) if (win[i].used && win[i].app == app) { printf("WARNING: window %d left open\n", i); if (win[i].open) { rez(i); win[i].open = false; redraw(win[i].cur); } win[i].used = false; } if (app > 1) { app--; redraw((Rc){ 0, 0, W, H }); if (menu[app]) odraw(menu[app], of(menu[app], 0, HD), 8, 0, 0); } else app = 0; break;
    case 12: { uint32_t p = t; if (w >= 50 && w < 90) { printf("TO %d: %d %d\n", w, (short)g16(p), (short)g16(p + 6)); break; } if (w >= 90) { rx_write(w, p); break; } if (nmq < 200) { for (int i = 0; i < 8; i++) mq[nmq].m[i] = (short)g16(p + 2u * (unsigned)i); nmq++; } break; } case 13: { char nm[10]; snprintf(nm, sizeof nm, "%s", gstr(t)); r = getenv("EMU_REXX") && !strcmp(nm, "REXXD   ") ? 90 : -1; nm[strcspn(nm, " ")] = 0; char *q = getenv("EMU_RUNS"); if (q && *nm && (q = strstr(q, nm)) && strchr(",", q[strlen(nm)])) r = 50 + (int)(q - getenv("EMU_RUNS")); break; }          /* EMU_RUNS=EDWORD,FPAINT: other programs that seem to run; the first has window 40 */ case 130: if (getenv("EMU_SPRINT") && w == 0x5753 && fs_busy) { so(1, 2); so(2, 5); so(3, 5); so(4, 2); r = 1; break; } if (w == 0x5753 && getenv("EMU_GLASS")) { so(1, 1); so(2, 1); so(3, 1); so(4, 0); r = 1; break; } if (!w && rd(rd(R[1] + 4, 4), 2) >= 0x400) { so(1, fh == 8 ? 6 : fh == 16 ? 13 : 16); so(2, prop ? 2 : 1); so(3, prop); so(4, 0); r = 1; break; } so(1, 0); so(2, 0); so(3, 0); so(4, 0); r = 1; break;
    case 24: r = 1; break; case 26: r = 3; break; case 25: multi(); return; case 21: if (!gi(2)) { endpath(); so(1, mx); so(2, my); so(3, 0); so(4, 0); r = 1; break; } for (;;) { if (common()) continue; if (mouse()) { so(1, mx); so(2, my); so(3, 1); so(4, 0); r = 1; break; } stop("a click is expected"); } break;
    case 30: if ((short)w == -1) { r = g16(rd(R[1] + 4, 4) + 4); break; }          /* whose menu is it? Ours */
        if (w) menusize(t); menu[app] = w ? t : 0; clip = (Rc){ 0, 0, W, H }; box((Rc){ 0, 0, W, BAR }, 0, 0, 1); box((Rc){ 0, BAR - 1, W, 1 }, 1, 8, 1); if (w) odraw(t, of(t, 0, HD), 8, 0, 0); break;
    case 31: os(t, w, ST, gi(1) ? of(t, w, ST) | 4 : of(t, w, ST) & ~4); break; case 32: w &= 0x7fff; os(t, w, ST, gi(1) ? of(t, w, ST) & ~8 : of(t, w, ST) | 8); break; case 33: os(t, w, ST, gi(1) ? of(t, w, ST) & ~1 : of(t, w, ST) | 1); offs(t, w, &x, &y); box((Rc){ x, y, of(t, w, OW), of(t, w, OH) - 1 }, 0, 0, 1); show(t, w); break;
    case 34: { uint32_t d = spec(t, w), s = ga(1); for (int i = 0;; i++) { int c = (int)rd(s + (unsigned)i, 1); wr(d + (unsigned)i, (uint32_t)c, 1); if (!c) break; } break; } case 35: r = 0; break;
    case 42: { clip = (Rc){ gi(2), gi(3), gi(4), gi(5) }; if (cut((Rc){ 0, 0, W, H }, &clip)) { offs(t, w, &x, &y); odraw(t, w, gi(1), x - of(t, w, OX), y - of(t, w, OY)); } clip = (Rc){ 0, 0, W, H }; break; }
    case 43: { offs(t, w, &x, &y); r = ofind(t, w, gi(1), gi(2), gi(3), x - of(t, w, OX), y - of(t, w, OY)); break; }
    case 44: offs(t, w, &x, &y); so(1, x); so(2, y); break; case 46: { int i = gi(2); oedit(t, w, gi(1) & 0xffff, &i, gi(3)); so(1, i); break; }
    case 47: os(t, w, ST, gi(6)); if (gi(7)) { clip = (Rc){ gi(2), gi(3), gi(4), gi(5) }; if (cut((Rc){ 0, 0, W, H }, &clip)) { offs(t, w, &x, &y); odraw(t, w, 8, x - of(t, w, OX), y - of(t, w, OY)); } clip = (Rc){ 0, 0, W, H }; } break;
    case 50: r = formdo(t, w); break; case 51: if (w == 3) { Rc d = { gi(5), gi(6), gi(7), gi(8) }; redraw(d); if (d.y < BAR && menu[app]) odraw(menu[app], of(menu[app], 0, HD), 8, 0, 0); } break; case 52: r = alert(w, gstr(t)); break;
    case 54: { int ww = of(t, 0, OW), h = of(t, 0, OH); x = (W - ww) / 2; y = (H - BAR - h) / 2 + BAR; os(t, 0, OX, x); os(t, 0, OY, y); so(1, x - 3); so(2, y - 3); so(3, ww + 6); so(4, h + 6); break; }
    case 55: { int key = gi(1) & 0xffff, nk = key, no = w, n = 0; while (!(of(t, n, FL) & 32)) n++; if ((key & 255) == 13) { for (int o = 0; o <= n; o++) if (of(t, o, FL) & 2 && !(of(t, o, ST) & 8)) { os(t, o, ST, of(t, o, ST) | 1); show(t, o); no = o; r = 0; nk = 0; break; } } else if (key == 0x0f09 || key == 0x5000) { no = nextedit(t, w, 1); nk = 0; } else if (key == 0x4800) { no = nextedit(t, w, -1); nk = 0; } so(1, no); so(2, nk); break; }
    case 56: { int n; r = obutton(t, w, gi(1), &n); so(1, n); break; }
    case 70: { int x0 = w, y0 = gi(1); endpath(); so(1, mx - x0 < gi(2) ? gi(2) : mx - x0); so(2, my - y0 < gi(3) ? gi(3) : my - y0); break; }
    case 71: { int sx = path[0][0], sy = path[0][1]; endpath(); x = gi(2) + mx - sx; y = gi(3) + my - sy; if (x > gi(4) + gi(6) - w) x = gi(4) + gi(6) - w; if (y > gi(5) + gi(7) - gi(1)) y = gi(5) + gi(7) - gi(1); if (x < gi(4)) x = gi(4); if (y < gi(5)) y = gi(5); so(1, x); so(2, y); break; }
    case 77: so(1, fw); so(2, fh); so(3, BAR); so(4, BAR); r = 1; break; case 78: break; case 79: track(); so(1, mx); so(2, my); so(3, mb | (right_ > 0 ? 2 : 0)); if (right_ > 0) right_--; so(4, mk_); break;
    case 80: { const char *c = "C:\\CLIPBRD\\"; for (int i = 0;; i++) { wr(t + (unsigned)i, (uint8_t)c[i], 1); if (!c[i]) break; } break; } case 81: break;
    case 90: case 91: { char *a; if (multi_) stop("the system's file selector stops all other programs"); while (common()) ; printf("FSEL %s\n", op == 91 ? gstr(ga(2)) : ""); if (!cmd("fsel", &a)) stop("a file selector is open"); if (!strcmp(a, "cancel")) so(1, 0); else { char p[300]; snprintf(p, sizeof p, "%s", a); char *b = strrchr(p, '\\'); const char *n = b ? b + 1 : p; uint32_t d = ga(1); for (int i = 0;; i++) { wr(d + (unsigned)i, (uint8_t)n[i], 1); if (!n[i]) break; } if (b) { b[1] = 0; strcat(p, "*.*"); for (int i = 0;; i++) { wr(t + (unsigned)i, (uint8_t)p[i], 1); if (!p[i]) break; } } so(1, 1); } held = false; break; }
    case 100: r = -1; for (int i = 1; i < 24; i++) if (!win[i].used) { memset(&win[i], 0, sizeof win[i]); win[i].used = true; win[i].kind = w & 0xffff; win[i].full = q; win[i].app = app; win[i].hz = win[i].vz = 1000; r = i; break; } break;
    case 101: win[w].cur = win[w].prev = q; win[w].open = true; rez(w); { int old = nz_ ? z[0] : 0; memmove(z + 1, z, sizeof *z * (size_t)nz_++); z[0] = w; if (old) wframe(old); } wframe(w); { Rc k = work(w); msg(20, w, k.x, k.y, k.w, k.h); } break;
    case 102: { if (!win[w].open) stop("window is not open"); win[w].open = false; rez(w); int k = 0; for (int i = 0; i < nmq; i++) if (mq[i].m[3] != w || mq[i].m[0] == 10) mq[k++] = mq[i]; nmq = k; Rc d = win[w].cur; d.w += 2; d.h += 2; redraw(d); if (nz_) { wframe(z[0]); if (win[z[0]].app == app) msg(31, z[0], 0, 0, 0, 0); } break; }
    case 103: win[w].used = false; break;
    case 104: if (gi(1) == 20) { r = w == 40 && getenv("EMU_RUNS") ? 1 : 0; so(1, 50); so(2, 1); break; }
    { static Rc o[64]; static int n, i; Rc v = { 0, 0, 0, 0 }; switch (gi(1)) { case 4: v = work(w); break; case 5: v = w ? win[w].cur : (Rc){ 0, 0, W, H }; break; case 6: v = win[w].prev; break; case 7: v = w ? win[w].full : (Rc){ 0, BAR, W, H - BAR }; break; case 8: v.x = win[w].hs; break; case 9: v.x = win[w].vs; break; case 10: v.x = nz_ ? z[0] : 0; v.y = nz_ ? win[z[0]].app : 0; break; case 11: n = visible(w, work(w), o, 64); i = 0; /* fall through */ case 12: if (i < n) v = o[i++]; break; case 15: v.x = win[w].hz; break; case 16: v.x = win[w].vz; break; case 26: v.x = win[w].icon; break; default: r = 0; } so(1, v.x); so(2, v.y); so(3, v.w); so(4, v.h); break; }
    case 105: { int f = gi(1); uint32_t p = (uint32_t)(uint16_t)gi(2) << 16 | (uint16_t)gi(3); q = (Rc){ gi(2), gi(3), gi(4), gi(5) }; if (f == 0x5754) { printf("PARTS %d\n", gi(4)); for (int i = 0; i < gi(4); i++) { printf("PART"); for (int k = 0; k < 8; k++) printf(" %d", (int16_t)g16(p + 16u * (unsigned)i + 2u * (unsigned)k)); printf("\n"); } break; } if (f == 0x5755) { printf("TAB %x %x %x\n", gi(2), gi(3), (uint16_t)gi(4)); break; } if (f == 0x5753) { printf("GLASS %d %d %d %d %d\n", gi(2), gi(3), gi(4), gi(5) >> 8 & 255, gi(5) & 255); break; } switch (f) { case 2: snprintf(win[w].name, 128, "%.127s", gstr(p)); if (win[w].open) wframe(w); break; case 3: snprintf(win[w].info, 128, "%.127s", gstr(p)); if (win[w].open) wframe(w); break; case 5: movew(w, q); break; case 8: win[w].hs = gi(2); if (win[w].open) wframe(w); break; case 9: win[w].vs = gi(2); if (win[w].open) wframe(w); break; case 15: win[w].hz = gi(2); if (win[w].open) wframe(w); break; case 16: win[w].vz = gi(2); if (win[w].open) wframe(w); break; case 10: topw(w); break; case 14: newdesk[app] = p; break; case 25: rez(w); z[nz_++] = w; redraw((Rc){ 0, BAR, W, H - BAR }); break; case 26: win[w].icon = true; movew(w, q); break; case 27: win[w].icon = false; movew(w, q); break; case 24: win[w].bev = gi(2) & 1; break; default: r = 0; } break; }
    case 106: r = wfind(w, gi(1)); break; case 107: locks += w & 1 ? 1 : -1; break; case 108: { Rc v = calc(w, gi(1), (Rc){ gi(2), gi(3), gi(4), gi(5) }); so(1, v.x); so(2, v.y); so(3, v.w); so(4, v.h); break; }
    case 17: case 109: break;
    case 114: { int s[4] = { fw, fh, fw, fh }; for (int i = 0; i < 4; i++) { int v = of(t, w, OX + i * 2) & 0xffff; os(t, w, OX + i * 2, (v & 255) * s[i] + (int8_t)(v >> 8)); } break; }
    case 121: { if (w == 0x57 && gi(1) == 6) { r = getenv("EMU_SPRINT") && atoi(getenv("EMU_SPRINT")) == 1 ? 5 : 0; printf("WORKSPACE %x\n", gi(2)); if (r) fs_workspace(gi(2)); break; } if (w == 0x57 && gi(1) == 1 && fs_busy) { printf("WORKSPACE shows %d\n", gi(2)); r = gi(2) == 1; if (r) fs_leave(); break; } if (w == 0x57 && gi(1) == 16) { printf("RECENT %s\n", gstr(t)); r = 1; break; } if (w == 0x57 && gi(1) == 5 && gi(2) == 0xeff && getenv("EMU_SCROLL")) { r = 0x100 | atoi(getenv("EMU_SCROLL")); break; } if (w == 0x57) { r = getenv("EMU_SNAP") && gi(1) == 5 && gi(2) == 0xaff ? 0x100 | atoi(getenv("EMU_SNAP")) : getenv("EMU_GLASS") && gi(1) == 5 && gi(2) == 0x8ff ? 0x100 | atoi(getenv("EMU_GLASS")) : getenv("EMU_GLASS") && getenv("EMU_THEME") && gi(1) == 5 && gi(2) == 0x7ff ? 0x100 | atoi(getenv("EMU_THEME")) : 0; break; } int n = (int)rd(ga(1), 1); printf("SHEL_WRITE %d %d %d %s %.*s\n", w, gi(1), gi(2), gstr(t), n, gstr(ga(1) + 1)); break; } case 124: { FILE *f = NULL; (void)f; r = 0; break; } case 125: wr(t, 0, 4); break;
    default: if (op == 120) { const char *q = getenv("EMU_CMD"); int i = 0; for (; q && q[i]; i++) wr(ga(0) + (uint32_t)i, (uint8_t)q[i], 1); wr(ga(0) + (uint32_t)i, 0, 1); wr(ga(1), 0, 1); break; }         /* shel_read: it only knows what EMU_CMD says */
        fflush(stdout); fprintf(stderr, "AES call %d is not simulated\n", op); exit(96);
    }
    so(0, r);
}

/* ---- VDI ---- */
static struct V { int used, fid, tiny, big, fc, fi, fs, lc, lt, lw, tc, te, mode, ha, va, on, h; Rc cl; } vw[16];
static int pt(int n) { return (int16_t)rd(pi + 2u * (unsigned)n, 2); }
static void pline(int x0, int y0, int x1, int y1, int c, int mode, int ty) { int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy, i = 0; for (;; i++) { if (ty < 2 || (ty == 3 ? !(i & 1) : (i & 7) < 4)) px(x0, y0, c, mode); if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } } }
/* pictures that a program makes in memory with vrt_cpyfm: for each a shadow here, with a pen for every dot. Their own memory is not touched */
static struct { uint32_t a; int w, h; uint8_t *p; } shade[8];
static int shade_of(uint32_t mf, bool make) { uint32_t a = rd(mf, 4); int w = (int)rd(mf + 8, 2) * 16, h = (int)rd(mf + 6, 2), i; if (!a) return -1; for (i = 0; i < 8; i++) if (shade[i].p && shade[i].a == a && shade[i].w == w && shade[i].h == h) return i; if (!make) return -1; if ((int)rd(mf + 12, 2) != (getenv("EMU_DEPTH") ? atoi(getenv("EMU_DEPTH")) : mono ? 1 : getenv("EMU_COLOURS") ? 8 : 4)) stop("a picture in memory has not the planes of the screen"); for (i = 0; i < 8 && shade[i].p && shade[i].a != a; i++) ; if (i == 8) stop("too many pictures in memory"); free(shade[i].p); shade[i].a = a; shade[i].w = w; shade[i].h = h; shade[i].p = calloc(1, (size_t)(w * h)); wr(a, rd(a, 2), 2); wr(a + (uint32_t)(w / 8 * h) * rd(mf + 12, 2) - 2, 0, 2); return i; }
static bool shade_op(int op, int i0) {
    uint32_t from = rd(cb + 14, 4), to = rd(cb + 18, 4); int d = shade_of(to, op == 121), s_ = op == 109 ? shade_of(from, false) : -1; if (d < 0 && s_ < 0) return false; int w = pt(2) - pt(0) + 1, h = pt(3) - pt(1) + 1; uint32_t m = rd(from, 4); int fw_ = (int)rd(from + 8, 2);
    if (d >= 0 && (pt(4) < 0 || pt(5) < 0 || pt(4) + w > shade[d].w || pt(5) + h > shade[d].h)) stop("this leaves the picture in memory"); if (m && (pt(0) < 0 || pt(1) < 0 || pt(2) >= fw_ * 16 || pt(3) >= (int)rd(from + 6, 2))) stop("this reads beside the picture in memory"); if (op == 109 && (i0 != 3 || s_ < 0)) stop("vro_cpyfm from a picture that nobody made"); if (op == 121 && (rd(from + 12, 2) != 1 || !m)) stop("vrt_cpyfm: from one plane");
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int c; if (op == 121) { bool on = rd(m + 2u * (unsigned)((y + pt(1)) * fw_ + ((x + pt(0)) >> 4)), 2) >> (15 - ((x + pt(0)) & 15)) & 1; if (!on && i0 == 2) continue; c = on ? gi(1) : gi(2); if (mono) c = c != 0; } else c = shade[s_].p[(y + pt(1)) * shade[s_].w + x + pt(0)]; if (d >= 0) shade[d].p[(y + pt(5)) * shade[d].w + x + pt(4)] = (uint8_t)c; else px(pt(4) + x, pt(5) + y, c, 1); }
    if (d < 0) forget((Rc){ pt(4), pt(5), w, h }); return true;
}
#include "shapes.h"
static void shot(const char *f) {
    FILE *o = fopen(f, "wb"); if (!o) return; int z_ = fine_on ? 2 : 1; fprintf(o, "P6 %d %d 255\n", W * z_, H * z_);
    for (int y = 0; y < H * z_; y++) for (int x = 0; x < W * z_; x++) { if (fine_on && is_fine[y/2][x/2]) { fwrite(hi[y][x], 1, 3, o); continue; } int c = scr[y/z_][x/z_]; if (c < 16) fwrite(pal[c], 1, 3, o); else for (int k = 0; k < 3; k++) fputc(pens[c][k] * 255 / 1000, o); } fclose(o);
}
static void vdi(void) {
    int op = (int)rd(cb, 2), h = (int)rd(cb + 12, 2) & 15, i0 = gi(0); struct V *v = &vw[h]; clip = v->on ? v->cl : (Rc){ 0, 0, W, H }; int nin = (int)rd(cb + 6, 2), np = (int)rd(cb + 2, 2);
    #define VF(v) ((v)->tiny && (v)->fid != 2 ? F_SMALL : (v)->fid == 2 || (v)->big || fh == 8 ? F_AES : F_FIXED)
    #define PO(n, x) wr(po + 2u * (unsigned)(n), (uint32_t)(x), 2)
    if ((op == 121 || op == 109) && shade_op(op, i0)) return;
    switch (op) {
    case 5: if (rd(cb + 2, 2) == 1 && rd(cb + 10, 2) == 0x5348) { if (shapes(nin)) { wr(cb + 8, 1, 2); so(0, 1); } } else so(0, i0); break;          /* SpriNTtoMac's shapes */
    case 100: { for (h = 2; h < 16 && vw[h].used; h++) ; if (h == 16) stop("too many workstations are open"); memset(&vw[h], 0, sizeof *vw); vw[h].used = 1; vw[h].fc = vw[h].lc = vw[h].tc = 1; vw[h].mode = 1; vw[h].fi = 1; vw[h].h = 16; wr(cb + 12, (uint32_t)h, 2); for (int i = 0; i < 45; i++) so(i, 0); so(0, W - 1); so(1, H - 1); so(3, 372); so(4, 372); so(13, mono ? 2 : getenv("EMU_COLOURS") ? atoi(getenv("EMU_COLOURS")) : 16); break; }
    case 101: v->used = 0; break; case 129: v->on = i0; if (np) { v->cl = (Rc){ pt(0), pt(1), pt(2) - pt(0) + 1, pt(3) - pt(1) + 1 }; cut((Rc){ 0, 0, W, H }, &v->cl); } break;
    case 8: { char s[132]; int n = nin > 130 ? 130 : nin; for (int i = 0; i < n; i++) s[i] = (char)gi(i); int x = pt(0), y = pt(1); int f = VF(v), tw = twid(f, s, n); if (v->ha == 1) x -= tw / 2; if (v->ha == 2) x -= tw; if (v->va == 0) y -= 12; else if (v->va == 3) y -= 15; text(x, y, s, n, v->tc, v->mode == 1 ? 1 : v->mode, v->te, f); break; }
    case 114: { Rc r = { pt(0) < pt(2) ? pt(0) : pt(2), pt(1) < pt(3) ? pt(1) : pt(3), abs(pt(2) - pt(0)) + 1, abs(pt(3) - pt(1)) + 1 }; box(r, v->fc, v->fi == 0 ? 0 : v->fi == 1 ? 8 : v->fs, v->mode); break; }
    case 6: for (int i = 0; i + 1 < np; i++) pline(pt(2*i), pt(2*i+1), pt(2*i+2), pt(2*i+3), v->lc, v->mode, v->lt); break;
    case 11: { int sub = (int)rd(cb + 10, 2); if (sub == 1 || sub == 8 || sub == 9) { Rc r = { pt(0) < pt(2) ? pt(0) : pt(2), pt(1) < pt(3) ? pt(1) : pt(3), abs(pt(2) - pt(0)) + 1, abs(pt(3) - pt(1)) + 1 }; if (sub != 8) box(r, v->fc, v->fi == 0 ? 0 : v->fi == 1 ? 8 : v->fs, v->mode); if (sub != 9) { pline(r.x, r.y, r.x + r.w - 1, r.y, v->lc, v->mode, 1); pline(r.x, r.y + r.h - 1, r.x + r.w - 1, r.y + r.h - 1, v->lc, v->mode, 1); pline(r.x, r.y, r.x, r.y + r.h - 1, v->lc, v->mode, 1); pline(r.x + r.w - 1, r.y, r.x + r.w - 1, r.y + r.h - 1, v->lc, v->mode, 1); } break; }
        if (sub == 10) { char t[132]; int n = nin > 130 ? 130 : nin; for (int i = 2; i < n; i++) t[i - 2] = (char)gi(i); if (n > 2) text(pt(0), pt(1), t, n - 2, v->tc, 1, v->te, VF(v)); break; }
        if (sub == 2 || sub == 3 || sub == 4) { int x = pt(0), y = pt(1), a = pt(sub == 4 ? 4 : 6); for (int j = -a; j <= a; j++) for (int i = -a; i <= a; i++) { long d = (long)i * i + (long)j * j; if (d <= (long)a * a && (sub != 2 || d > (long)(a - 1) * (a - 1))) px(x + i, y + j, sub == 2 ? v->lc : v->fc, v->mode); } break; } }
        if (rd(cb + 10, 2) == 6) { int x = pt(0), y = pt(1), a = pt(2), b = pt(3); for (int j = -b; j <= b; j++) for (int i = -a; i <= a; i++) { long e = (long)a * a * b * b; bool in = (long)i * i * b * b + (long)j * j * a * a <= e, all = true; for (int d = 0; d < 4; d++) { long u = i + (d == 0) - (d == 1), w = j + (d == 2) - (d == 3); if (u * u * b * b + w * w * a * a > e) all = false; } if (in && !all) px(x + i, y + j, v->lc, v->mode); } break; }
        { int x = pt(0), y = pt(1), a = pt(2), b = pt(3); for (int j = -b; j <= b; j++) for (int i = -a; i <= a; i++) if ((long)i * i * b * b + (long)j * j * a * a <= (long)a * a * b * b) px(x + i, y + j, v->fi ? v->fc : 0, v->mode); break; }
    case 9: { int lo = 9999, hi = -9999; for (int i = 0; i < np; i++) { if (pt(2*i+1) < lo) lo = pt(2*i+1); if (pt(2*i+1) > hi) hi = pt(2*i+1); } if (lo < 0) lo = 0; if (hi >= H) hi = H - 1;
        for (int y = lo; y <= hi; y++) { int xs[130], n = 0; for (int i = 0; i < np; i++) { int j = (i + 1) % np, y0 = pt(2*i+1), y1 = pt(2*j+1), x0 = pt(2*i), x1 = pt(2*j); if ((y0 <= y) != (y1 <= y)) xs[n++] = x0 + (int)((long)(y - y0) * (x1 - x0) / (y1 - y0)); } for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) if (xs[b] < xs[a]) { int t = xs[a]; xs[a] = xs[b]; xs[b] = t; } for (int a = 0; a + 1 < n; a += 2) box((Rc){ xs[a], y, xs[a+1] - xs[a] + 1, 1 }, v->fc, v->fi == 0 ? 0 : v->fi == 1 ? 8 : v->fs, v->mode); } break; }
    case 14: printf("COLOUR %d = %d %d %d\n", i0, gi(1), gi(2), gi(3)); if (i0 >= 16 && i0 < 256) for (int i = 0; i < 3; i++) pens[i0][i] = (short)gi(1 + i); if (i0 >= 0 && i0 < 16 && getenv("EMU_PENS")) for (int i = 0; i < 3; i++) pal[i0][i] = (uint8_t)(gi(1 + i) * 255 / 1000); break;
    case 102: so(4, getenv("EMU_DEPTH") ? atoi(getenv("EMU_DEPTH")) : mono ? 1 : getenv("EMU_COLOURS") ? 8 : 4); break;         /* EMU_DEPTH: 16 or 32 bits for each dot, and 256 pens */
    case 26: { if (i0 >= 16 && i0 < 256 && getenv("EMU_COLOURS")) { so(0, i0); for (int i = 0; i < 3; i++) so(1 + i, pens[i0][i]); break; } static const short rgb[16][3] = { {1000,1000,1000},{0,0,0},{1000,0,0},{0,862,0},{0,0,1000},{0,784,784},{902,902,0},{862,0,862},{800,800,800},{533,533,533},{533,0,0},{0,533,0},{0,0,533},{0,533,533},{533,533,0},{533,0,533} }; so(0, i0 < 0 || i0 > (mono ? 1 : 15) ? -1 : i0); for (int i = 0; i < 3; i++) so(1 + i, rgb[i0&15][i]); break; }
    case 121: {                                 /* one plane in memory to the screen, in a colour */
        if (getenv("EMU_LOOSE")) { uint32_t a = rd(cb + 14, 4); if (!rd(a, 4) || rd(rd(cb + 18, 4), 4) || rd(a + 12, 2) != 1 || pt(0) || pt(1) || (i0 != 1 && i0 != 2)) break; }
        uint32_t a = rd(cb + 14, 4), m = rd(a, 4); if (!m || rd(rd(cb + 18, 4), 4) || rd(a + 12, 2) != 1 || pt(0) || pt(1)) stop("vrt_cpyfm: only memory to screen"); if (i0 != 1 && i0 != 2) stop("vrt_cpyfm: mode 1 or 2"); int ww = (int)rd(a + 8, 2);
        for (int y = 0; y <= pt(3); y++) for (int x = 0; x <= pt(2); x++) { bool on = rd(m + 2u * (unsigned)(y * ww + (x >> 4)), 2) >> (15 - (x & 15)) & 1; if (on || i0 == 1) px(pt(4) + x, pt(5) + y, on ? gi(1) : gi(2), 1); } break; }
    case 110: if (getenv("EMU_LOOSE") && (!rd(rd(cb + 14, 4), 4) || rd(rd(cb + 14, 4), 4) == rd(rd(cb + 18, 4), 4) || rd(rd(cb + 14, 4) + 10, 2) != 1)) break; { uint32_t a = rd(cb + 14, 4), b = rd(cb + 18, 4), m = rd(a, 4), n = rd(b, 4); uint32_t words = rd(a + 8, 2) * rd(a + 6, 2), k_ = rd(a + 12, 2); if (!m || !n || m == n || rd(a + 10, 2) != 1) stop("vr_trnfm: only from the standard form, and to another place"); for (uint32_t k = 0; k < k_; k++) for (uint32_t i = 0; i < words; i++) wr(n + 2 * (i * k_ + k), rd(m + 2 * (k * words + i), 2), 2); break; }
    case 109: {                                 /* screen to screen */
        if (fine_on && getenv("EMU_DEPTH") && atoi(getenv("EMU_DEPTH")) == 32 && i0 == 3 && !rd(rd(cb + 14, 4), 4) != !rd(rd(cb + 18, 4), 4))         /* with all colours, both ways */
        {
            bool out = rd(rd(cb + 14, 4), 4) != 0;
            uint32_t mf = rd(cb + (out ? 14 : 18), 4), m = rd(mf, 4), wide = rd(mf + 8, 2) * 16;
            int mx_ = pt(out ? 0 : 4), my_ = pt(out ? 1 : 5), sx = pt(out ? 4 : 0), sy = pt(out ? 5 : 1), w = pt(2) - pt(0) + 1, h = pt(3) - pt(1) + 1;
            if (rd(mf + 12, 2) != 32 || mx_ < 0 || my_ < 0 || mx_ + w > (int)wide || my_ + h > (int)rd(mf + 6, 2)) stop("vro_cpyfm: this leaves the picture in memory");
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++)
            {
                uint32_t a = m + ((uint32_t)(my_ + y) * wide + (uint32_t)(mx_ + x)) * 4, c;
                int X_ = sx + x, Y_ = sy + y;
                if (X_ < 0 || Y_ < 0 || X_ >= W || Y_ >= H) continue;
                if (!out) { double p[3]; if (is_fine[Y_][X_]) for (int k = 0; k < 3; k++) p[k] = (hi[2*Y_][2*X_][k] + hi[2*Y_][2*X_+1][k] + hi[2*Y_+1][2*X_][k] + hi[2*Y_+1][2*X_+1][k]) / 4; else pen_rgb(scr[Y_][X_], p); wr(a, (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | (uint32_t)p[2], 4); continue; }
                if (X_ < clip.x || Y_ < clip.y || X_ >= clip.x + clip.w || Y_ >= clip.y + clip.h) continue;
                c = rd(a, 4); is_fine[Y_][X_] = true;
                for (int k = 0; k < 4; k++) { uint8_t *q = hi[2*Y_ + (k >> 1)][2*X_ + (k & 1)]; q[0] = (uint8_t)(c >> 16); q[1] = (uint8_t)(c >> 8); q[2] = (uint8_t)c; }
            }
            if (out) { Rc b = { sx, sy, w, h }; int k = 0; for (int i = 0; i < ntxt; i++) { Rc u = txt[i].r; if (!(cut(clip, &u) && cut(b, &u) && u.h > 3)) txt[k++] = txt[i]; } ntxt = k; }
            break;
        }
        if (getenv("EMU_LOOSE") && !(i0 == 3 && rd(rd(cb + 14, 4), 4) && !rd(rd(cb + 18, 4), 4) && rd(rd(cb + 14, 4) + 12, 2) == (mono ? 1 : getenv("EMU_COLOURS") ? 8 : 4)) && (i0 != 3 || rd(rd(cb + 14, 4), 4) || rd(rd(cb + 18, 4), 4) || pt(5) < BAR || pt(1) < BAR || pt(0) < 0 || pt(4) < 0 || pt(2) >= W || pt(6) >= W || pt(3) >= H || pt(7) >= H)) break;          /* a benchmark: whatever it copies */
        static uint8_t t[MAXH][MAXW]; { uint32_t a = rd(cb + 14, 4), m = rd(a, 4); if (m && getenv("EMU_DEPTH")) { int dp = atoi(getenv("EMU_DEPTH")), wd = (int)rd(a + 8, 2); if (i0 != 3 || (int)rd(a + 12, 2) != dp || pt(2) >= wd * 16 || pt(3) >= (int)rd(a + 6, 2)) stop("vro_cpyfm: the picture has not the planes of the screen"); static uint32_t last = ~0u; static int lastp; for (int y = 0; y <= pt(3) - pt(1); y++) for (int x = 0; x <= pt(2) - pt(0); x++) { uint32_t v = rd(m + (uint32_t)((y + pt(1)) * wd * 16 + x + pt(0)) * (dp / 8), dp / 8); if (v != last) { int c[3]; if (dp == 32) { c[0] = v >> 16 & 255; c[1] = v >> 8 & 255; c[2] = v & 255; } else { c[0] = v >> 8 & 248; c[1] = v >> 3 & 248; c[2] = v << 3 & 248; } long bd = 1L << 40; last = v; for (int i = 0; i < 256; i++) { long d = 0; for (int q = 0; q < 3; q++) { int g = i < 16 ? pal[i][q] : pens[i][q] * 255 / 1000; d += (long)(g - c[q]) * (g - c[q]); } if (d < bd) { bd = d; lastp = i; } } } px(pt(4) + x, pt(5) + y, lastp, 1); } break; } if (m) {          /* or a picture in memory, in the form that vr_trnfm makes here: the words of the planes beside each other */
            static const uint8_t pen[16] = { 0, 2, 3, 6, 4, 7, 5, 8, 9, 10, 11, 14, 12, 15, 13, 1 }; int ww = (int)rd(a + 8, 2), np_ = (int)rd(a + 12, 2), deep = mono ? 1 : getenv("EMU_COLOURS") ? 8 : 4; if (i0 != 3 || np_ != deep || rd(a + 10, 2) || pt(0) < 0 || pt(1) < 0 || pt(2) >= ww * 16 || pt(3) >= (int)rd(a + 6, 2)) stop("vro_cpyfm: a picture of this screen's form is expected, in mode 3");
            for (int y = 0; y <= pt(3) - pt(1); y++) for (int x = 0; x <= pt(2) - pt(0); x++) { int q = 0, u = x + pt(0), w_ = y + pt(1); for (int k = 0; k < np_; k++) q |= (int)(rd(m + 2u * (unsigned)((w_ * ww + (u >> 4)) * np_ + k), 2) >> (15 - (u & 15)) & 1) << k; px(pt(4) + x, pt(5) + y, np_ == 4 ? pen[q] : np_ == 8 ? q == 255 ? 1 : q < 16 ? pen[q] : q : q, 1); } break; } }
        if (i0 != 3 || rd(rd(cb + 14, 4), 4) || rd(rd(cb + 18, 4), 4)) stop("vro_cpyfm: only screen to screen, mode 3"); Rc a = { pt(0), pt(1), pt(2) - pt(0) + 1, pt(3) - pt(1) + 1 }, b = { pt(4), pt(5), a.w, a.h }; if (a.x < 0 || a.y < BAR || a.x + a.w > W || a.y + a.h > H || b.x < 0 || b.y < BAR || b.x + b.w > W || b.y + b.h > H) stop("vro_cpyfm leaves the screen");
        memcpy(t, scr, sizeof t); if (fine_on) { static uint8_t th[2*MAXH][2*MAXW][3]; static bool tf[MAXH][MAXW]; memcpy(th, hi, sizeof hi); memcpy(tf, is_fine, sizeof tf); for (int y = 0; y < a.h; y++) { memcpy(&is_fine[b.y+y][b.x], &tf[a.y+y][a.x], (size_t)a.w); for (int k = 0; k < 2; k++) memcpy(hi[2*(b.y+y)+k][2*b.x], th[2*(a.y+y)+k][2*a.x], (size_t)a.w * 6); } } for (int y = 0; y < a.h; y++) memcpy(&scr[b.y+y][b.x], &t[a.y+y][a.x], (size_t)a.w); int k = 0, dx = b.x - a.x, dy = b.y - a.y;
        for (int i = 0; i < ntxt; i++) { struct T q = txt[i]; bool in = q.r.x >= a.x && q.r.y + 3 >= a.y && q.r.x < a.x + a.w && q.r.y + q.r.h - 3 <= a.y + a.h, d; Rc u = q.r; if (in) { q.r.x += dx; q.r.y += dy; } else { d = cut(b, &u); if (d && u.h > 3) continue; } txt[k++] = q; } ntxt = k; break; }
    case 12: v->big = pt(1) >= 15; v->tiny = pt(1) <= 4; PO(0, 7); PO(1, 13); PO(2, VF(v) ? 8 : fw); PO(3, VF(v) ? 16 : fh); break; case 21: if (i0 == 1 || (i0 == 2 && prop)) v->fid = i0; else v->fid = 1; so(0, v->fid); break; case 119: so(0, 1); break; case 120: break;
    case 38: for (int i = 0; i < 6; i++) so(i, i == 0 ? v->fid ? v->fid : 1 : i == 1 ? v->tc : i == 5 ? v->mode : 0); PO(0, 7); PO(1, 13); PO(2, VF(v) ? 8 : fw); PO(3, VF(v) ? 16 : fh); break; case 116: { char s[132]; int n = nin > 130 ? 130 : nin; for (int i = 0; i < n; i++) s[i] = (char)gi(i); int w = twid(VF(v), s, n); PO(0, 0); PO(1, 0); PO(2, w); PO(3, 0); PO(4, w); PO(5, 16); PO(6, 0); PO(7, 16); break; } case 15: v->lt = i0; break; case 16: break; case 17: v->lc = i0; break; case 22: v->tc = i0; break; case 23: v->fi = i0; break; case 24: v->fs = i0; break; case 25: v->fc = i0; break; case 32: v->mode = i0; break; case 39: v->ha = i0; v->va = gi(1); break; case 104: break; case 106: v->te = i0; break;
    /* only old sources use these (PORT.H). Shapes are shown roughly */
    case 1: case 2: case 3: case 4: case 13: case 18: case 19: case 20: case 103: case 108: case 112: case 113: case 122: case 123: case 236: case 237: case 244: case 245: if (op == 1) wr(cb + 12, 0, 2); so(0, i0); break;
    case 7: for (int i = 0; i < np; i++) for (int k = -3; k <= 3; k++) { px(pt(2*i) + k, pt(2*i+1), v->lc, 1); px(pt(2*i), pt(2*i+1) + k, v->lc, 1); } break;
    case 105: { int x = pt(0), y = pt(1), c = x >= 0 && y >= 0 && x < W && y < H ? scr[y][x] : 0; static const uint8_t bits[16] = { 0, 15, 1, 2, 4, 6, 3, 5, 7, 8, 9, 10, 12, 14, 11, 13 }; so(0, mono ? c != 0 : c == 1 && getenv("EMU_COLOURS") ? 255 : c < 16 ? bits[c] : c); so(1, c); break; }          /* what is in memory for it, and the pen */
    case 107: case 246: { int hh = i0 * 16 / 10; v->big = i0 >= 10; v->tiny = i0 <= 8; PO(0, fw); PO(1, hh * 13 / 16); PO(2, fw); PO(3, hh); so(0, i0); break; }
    case 117: PO(0, twid(VF(v), (char[]){ (char)i0 }, 1)); PO(1, 0); PO(2, 0); PO(3, 0); PO(4, 0); PO(5, 0); so(0, i0); break;
    case 247: PO(0, twid(VF(v), (char[]){ (char)i0 }, 1)); PO(1, 0); PO(2, 0); PO(3, 0); PO(4, twid(VF(v), (char[]){ (char)i0 }, 1)); PO(5, 0); PO(6, 0); PO(7, 0); break;
    case 124: track(); so(0, mb | (right_ > 0 ? 2 : 0)); if (right_ > 0) right_--; PO(0, mx); PO(1, my); break;
    case 130: { const char *n = i0 == 1 ? "6x6 system font" : "Fixed"; so(0, i0); for (int i = 0; i < 32; i++) so(1 + i, i < (int)strlen(n) ? n[i] : ' '); so(33, 0); break; }
    case 131: so(0, 0); so(1, 255); PO(0, fw); PO(1, 3); PO(2, 0); PO(3, 3); PO(4, 0); PO(5, 7); PO(6, 0); PO(7, 13); PO(8, 0); PO(9, 13); break;
    default: fflush(stdout); fprintf(stderr, "VDI call %d is not simulated\n", op); exit(96);
    }
    clip = (Rc){ 0, 0, W, H };
}
void gem_trap(void) {
    uint32_t p = R[1]; int w = (int)(R[0] & 0xffff); if (w == 0xfffe) { if (prop) R[0] = 0; return; } cb = rd(p, 4);
    if (w == 200) { ii = rd(p + 8, 4); io = rd(p + 12, 4); ai = rd(p + 16, 4); ao = rd(p + 20, 4); (void)ao; aes(); } else if (w == 0x73) { ii = rd(p + 4, 4); pi = rd(p + 8, 4); io = rd(p + 12, 4); po = rd(p + 16, 4); vdi(); } else fault(34, " unknown trap #2 function");
}
void gem_init(const char *s) { if (s) { sc = fopen(s, "r"); if (!sc) { fprintf(stderr, "can't open script %s\n", s); exit(1); } } mono = getenv("EMU_MONO") != NULL; fine_on = getenv("EMU_SHAPES") != NULL; multi_ = getenv("EMU_MULTI") != NULL; { const char *f = getenv("EMU_FONT"); if (f) { prop = *f == 'p'; if (prop) fw = 10, fh = 20; else sscanf(f, "%dx%d", &fw, &fh); } if (getenv("EMU_LOW")) W = 320, H = 200, fw = fh = 8, clip = (Rc){ 0, 0, W, H }; if (getenv("EMU_MED")) H = 200, fw = fh = 8, clip = (Rc){ 0, 0, W, H }; { const char *z = getenv("EMU_SCREEN"); if (z) { if (sscanf(z, "%dx%d", &W, &H) < 2 || W > MAXW || H > MAXH) stop("EMU_SCREEN: up to 1280x960"); clip = (Rc){ 0, 0, W, H }; } } BAR = fh + 3; } box((Rc){ 0, 0, W, H }, mono ? 1 : 3, 4, 1); }
void gem_done(void) { for (int i = 0; i < 2 && !rx_wait && sc && held; i++) rexx(); if (sc && peek()) stop("the program ended before the script"); }
