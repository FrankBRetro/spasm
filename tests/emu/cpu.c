/* A 68000 interpreter, for testing what spasm and spcc produce; also what they use of a 68030, 68882 and 68040.
 * Not cycle exact; address errors are caught.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "cpu.h"
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
#include <math.h>
#include <string.h>

uint8_t *mem; uint32_t memsize; uint32_t R[16], pc, usp_, ssp_; bool fX, fN, fZ, fV, fC, fS, fT; uint64_t steps;
int cpu_model; bool has_fpu; double F[8]; uint32_t fpcr, fpsr; static uint32_t cacr;
static jmp_buf jb; static uint32_t pc0;
static int fI;          /* the interrupt level: only kept */
uint16_t get_sr(void) { return (uint16_t)(fT << 15 | fI << 8 | fS << 13 | fX << 4 | fN << 3 | fZ << 2 | fV << 1 | fC); }
void set_sr(uint16_t v) { bool s = v >> 13 & 1; if (s != fS) { if (fS) { ssp_ = R[15]; R[15] = usp_; } else { usp_ = R[15]; R[15] = ssp_; } } fS = s; fT = v >> 15; fI = v >> 8 & 7; fX = v >> 4 & 1; fN = v >> 3 & 1; fZ = v >> 2 & 1; fV = v >> 1 & 1; fC = v & 1; }
uint8_t blt[64]; void (*blt_wr)(void); uint32_t (*key_rd)(uint32_t a); uint32_t (*io_rd)(uint32_t a); void (*io_wr)(uint32_t a, uint8_t v);          /* the sound chip, with EMU_SOUND=1 */
bool (*dev)(uint32_t a, uint32_t *v, int z, bool write);     /* EMU_FULL with a clock: the video chip, the timer and the DMA sound */
uint32_t rd(uint32_t a, int z) {
    a &= 0xffffff; if (dev && a >= 0xff8200) { uint32_t v = 0; if (dev(a, &v, z, false)) return v; } if (io_rd && a >> 8 == 0xff89 && z == 1) return io_rd(a); if (key_rd && a >= 0xfffa00 && z == 1) return key_rd(a); if (blt_wr && a >> 8 == 0xff8a) { uint32_t v = 0; for (int i = 0; i < z; i++) v = v << 8 | blt[(a + (uint32_t)i) & 63]; return v; } if (a + (uint32_t)z > memsize) { exception(2); longjmp(jb, 1); } if (z > 1 && a & 1 && !cpu_model) { exception(3); longjmp(jb, 1); }
    uint8_t *p = mem + a; return z == 1 ? p[0] : z == 2 ? (uint32_t)(p[0] << 8 | p[1]) : (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
void wr(uint32_t a, uint32_t v, int z) {
    a &= 0xffffff; if (dev && a >= 0xff8200 && dev(a, &v, z, true)) return; if (io_wr && a >> 8 == 0xff89 && z == 1) { io_wr(a, (uint8_t)v); return; } if (key_rd && a >= 0xfffa00 && z == 1) return; if (blt_wr && a >> 8 == 0xff8a) { for (int i = 0; i < z; i++) blt[(a + (uint32_t)i) & 63] = (uint8_t)(v >> 8 * (z - 1 - i)); if ((a & 63) <= 0x3c && (a & 63) + (uint32_t)z > 0x3c && blt[0x3c] & 0x80) blt_wr(); return; } if (a + (uint32_t)z > memsize || a < 8) { exception(2); longjmp(jb, 1); } if (z > 1 && a & 1 && !cpu_model) { exception(3); longjmp(jb, 1); }
    uint8_t *p = mem + a; if (z == 1) p[0] = (uint8_t)v; else if (z == 2) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; } else { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
}
void exception(int v) {
    uint32_t h = rd((uint32_t)v * 4, 4); if (!h) { fault(v, NULL); return; }
    uint16_t sr = get_sr(); uint32_t back = v == 4 || v == 2 || v == 3 || v == 8 ? pc0 : pc; set_sr((uint16_t)((sr | 0x2000) & 0x7fff));
    if (cpu_model) {                            /* frames with a format */
        int f = v == 9 || v == 5 || v == 6 || v == 7 ? 2 : v == 2 ? (cpu_model == 40 ? 7 : 11) : 0, extra = f == 2 ? 4 : f == 7 ? 52 : f == 11 ? 84 : 0; R[15] -= (uint32_t)extra; for (int i = 0; i < extra; i += 4) wr(R[15] + (uint32_t)i, f == 2 ? pc0 : 0, 4);
        R[15] -= 2; wr(R[15], (uint32_t)(f << 12 | v * 4), 2); R[15] -= 4; wr(R[15], back, 4); R[15] -= 2; wr(R[15], sr, 2); pc = h; return;
    }
    R[15] -= 4; wr(R[15], back, 4); R[15] -= 2; wr(R[15], sr, 2);
    if (v == 2 || v == 3) { R[15] -= 8; wr(R[15], 0, 4); wr(R[15] + 4, 0, 4); }
    pc = h;
}
static uint32_t f16(void) { uint32_t v = rd(pc, 2); pc += 2; return v; }
static uint32_t f32(void) { uint32_t v = rd(pc, 4); pc += 4; return v; }
static uint32_t sx(uint32_t v, int z) { return z == 1 ? (uint32_t)(int32_t)(int8_t)v : z == 2 ? (uint32_t)(int32_t)(int16_t)v : v; }
static uint32_t mk(uint32_t v, int z) { return z == 1 ? v & 0xff : z == 2 ? v & 0xffff : v; }
static bool sg(uint32_t v, int z) { return v >> (z * 8 - 1) & 1; }
static void ill(void) { exception(4); longjmp(jb, 1); }
static uint32_t ix(uint32_t base) {
    uint32_t e = f16(); if (e & 0x700 && !cpu_model) ill(); uint32_t x = R[e >> 12]; if (!(e & 0x800)) x = sx(x, 2); x <<= e >> 9 & 3;
    if (e & 0x100) {                            /* the long form */
        uint32_t bd = 0, od = 0; int i = e & 7; if (e & 0x80) base = 0; if (e & 0x40) x = 0; if ((e >> 4 & 3) == 2) bd = sx(f16(), 2); else if ((e >> 4 & 3) == 3) bd = f32(); else if (!(e >> 4 & 3)) ill();
        if ((i & 3) == 2) od = sx(f16(), 2); else if ((i & 3) == 3) od = f32(); if (!i) return base + bd + x; if (i == 4 || (e & 0x40 && i > 3)) ill();
        return i < 4 ? rd(base + bd + x, 4) + od : rd(base + bd, 4) + x + od;
    }
    return base + x + sx(e & 0xff, 1); }
/* effective address; memory modes only */
static uint32_t ea(int m, int r, int z) {
    uint32_t *a = &R[8 + r], p; int s = z == 1 && r == 7 ? 2 : z;
    switch (m) {
    case 2: return *a; case 3: p = *a; *a += (uint32_t)s; return p; case 4: return *a -= (uint32_t)s; case 5: return *a + sx(f16(), 2); case 6: return ix(*a);
    case 7: switch (r) { case 0: return sx(f16(), 2); case 1: return f32(); case 2: p = pc; return p + sx(f16(), 2); case 3: return ix(pc); case 4: p = z == 1 ? pc + 1 : pc; pc += z == 4 ? 4u : 2u; return p; }
    }
    ill(); return 0;
}
/* the variables of the system and the hardware are for supervisor mode only, as on the real machine. EMU_LOWMEM=1: allowed all the same */
static uint32_t mine(uint32_t a) { static int easy = -1; uint32_t b = a & 0xffffff; if (easy < 0) easy = getenv("EMU_LOWMEM") != NULL; if (!fS && !easy && (b < 0x800 || b >= 0xff8000)) { fault(2, " (this address is for supervisor mode only: Supexec)"); longjmp(jb, 1); } return a; }
static uint32_t get(int m, int r, int z) { if (m == 0) return mk(R[r], z); if (m == 1) return mk(R[8+r], z); { uint32_t a = ea(m, r, z); return rd(m == 7 && r == 4 ? a : mine(a), z); } }
static void setd(int r, uint32_t v, int z) { R[r] = z == 4 ? v : z == 2 ? (R[r] & 0xffff0000u) | (v & 0xffff) : (R[r] & 0xffffff00u) | (v & 0xff); }
static void nz(uint32_t v, int z) { fN = sg(v, z); fZ = !mk(v, z); fV = fC = false; }
static uint32_t add(uint32_t s, uint32_t d, int z) { uint32_t r = mk(d + s, z); bool S = sg(s, z), D = sg(d, z), Q = sg(r, z); fV = S == D && Q != S; fC = fX = (S && D) || (!Q && (S || D)); fN = Q; fZ = !r; return r; }
static uint32_t sub(uint32_t s, uint32_t d, int z, bool x) { uint32_t r = mk(d - s, z); bool S = sg(s, z), D = sg(d, z), Q = sg(r, z); fV = S != D && Q != D; fC = (S && !D) || (Q && (S || !D)); if (x) fX = fC; fN = Q; fZ = !r; return r; }
static bool cc(int c) {
    switch (c) { case 0: return true; case 1: return false; case 2: return !fC && !fZ; case 3: return fC || fZ; case 4: return !fC; case 5: return fC; case 6: return !fZ; case 7: return fZ; case 8: return !fV; case 9: return fV; case 10: return !fN; case 11: return fN; case 12: return fN == fV; case 13: return fN != fV; case 14: return !fZ && fN == fV; }
    return fZ || fN != fV;
}
static uint32_t shf(int t, bool left, uint32_t v, int n, int z) {
    int bits = z * 8; fV = false; v = mk(v, z); if (!n) { fC = t == 2 ? fX : false; fN = sg(v, z); fZ = !v; return v; }
    for (; n; n--) {
        bool o = left ? v >> (bits - 1) & 1 : v & 1; bool top = sg(v, z);
        if (left) { v = mk(v << 1, z); if (t == 2) v |= fX; else if (t == 3) v |= o; } else { v >>= 1; bool in = t == 0 ? top : t == 2 ? fX : t == 3 ? o : false; if (in) v |= 1u << (bits - 1); }
        if (t == 0 && left && sg(v, z) != top) fV = true;
        fC = o; if (t != 3) fX = o;
    }
    fN = sg(v, z); fZ = !v; return v;
}
static uint32_t bcd(uint32_t s, uint32_t d, bool sb) { int r; if (sb) { int lo = (int)(d & 15) - (int)(s & 15) - fX, a = 0; if (lo < 0) { lo += 10; a = 1; } int hi = (int)(d >> 4 & 15) - (int)(s >> 4 & 15) - a; fC = fX = hi < 0; if (hi < 0) hi += 10; r = hi << 4 | lo; } else { int lo = (int)(d & 15) + (int)(s & 15) + fX, a = 0; if (lo > 9) { lo -= 10; a = 1; } int hi = (int)(d >> 4 & 15) + (int)(s >> 4 & 15) + a; fC = fX = hi > 9; if (hi > 9) hi -= 10; r = hi << 4 | lo; } if (r & 0xff) fZ = false; return (uint32_t)r & 0xff; }
static uint32_t logic(int k, uint32_t a, uint32_t b) { return k == 0 ? a | b : k == 1 ? a & b : a ^ b; }

/* ---- the FPU ---- registers are doubles: programs of ours run it with that precision */
static double todbl(uint64_t v) { double d; memcpy(&d, &v, 8); return d; }
static uint64_t frdbl(double d) { uint64_t v; memcpy(&v, &d, 8); return v; }
static double frd(uint32_t a, int f) {
    switch (f) {
    case 0: return (int32_t)rd(a, 4); case 4: return (int16_t)rd(a, 2); case 6: return (int8_t)rd(a, 1);
    case 1: { uint32_t v = rd(a, 4); float x; memcpy(&x, &v, 4); return x; }
    case 5: return todbl((uint64_t)rd(a, 4) << 32 | rd(a + 4, 4));
    case 2: { uint32_t e = rd(a, 4) >> 16; uint64_t m = (uint64_t)rd(a + 4, 4) << 32 | rd(a + 8, 4); double x; if ((e & 0x7fff) == 0x7fff) x = m << 1 ? NAN : INFINITY; else x = ldexp((double)m, (int)(e & 0x7fff) - 16383 - 63); return e >> 15 ? -x : x; }
    }
    ill(); return 0;
}
static double fround_(double x) { int m = fpcr >> 4 & 3; return m == 0 ? nearbyint(x) : m == 1 ? trunc(x) : m == 2 ? floor(x) : ceil(x); }
static void fwr(uint32_t a, int f, double x) {
    switch (f) {
    case 0: case 4: case 6: { double lim = f == 0 ? 2147483648.0 : f == 4 ? 32768.0 : 128.0; x = fround_(x); int32_t v = isnan(x) ? -1 : x >= lim ? (int32_t)(lim - 1) : x < -lim ? (int32_t)-lim : (int32_t)x; wr(a, (uint32_t)v, f == 0 ? 4 : f == 4 ? 2 : 1); return; }
    case 1: { float y = (float)x; uint32_t v; memcpy(&v, &y, 4); wr(a, v, 4); return; }
    case 5: { uint64_t v = frdbl(x); wr(a, (uint32_t)(v >> 32), 4); wr(a + 4, (uint32_t)v, 4); return; }
    case 2: { uint32_t s = signbit(x) ? 0x80000000u : 0; int e = 0; uint64_t m; x = fabs(x); if (isnan(x) || isinf(x)) { e = 0x7fff; m = isnan(x) ? ~(uint64_t)0 >> 1 : 0; } else if (x == 0) m = 0; else { m = (uint64_t)ldexp(frexp(x, &e), 64); e += 16382; } wr(a, s | (uint32_t)e << 16, 4); wr(a + 4, (uint32_t)(m >> 32), 4); wr(a + 8, (uint32_t)m, 4); return; }
    }
    ill();
}
static const int fsz[] = { 4, 4, 12, 0, 2, 8, 1, 0 };
static uint32_t fea(int m, int r, int n) { if (m == 3) { uint32_t p = R[8+r]; R[8+r] += (uint32_t)(n == 1 && r == 7 ? 2 : n); return p; } if (m == 4) return R[8+r] -= (uint32_t)(n == 1 && r == 7 ? 2 : n); if (m == 7 && r == 4) { uint32_t p = n == 1 ? pc + 1 : pc; pc += (uint32_t)(n == 1 ? 2 : n); return p; } return ea(m, r, 4); }
static void fcc(double x) { fpsr = (fpsr & 0xffffffu) | (signbit(x) ? 8u << 24 : 0) | (x == 0 ? 4u << 24 : 0) | (isinf(x) ? 2u << 24 : 0) | (isnan(x) ? 1u << 24 : 0); }
static bool fcond(int c) { bool N = fpsr >> 27 & 1, Z = fpsr >> 26 & 1, U = fpsr >> 24 & 1; switch (c & 15) { case 0: return false; case 1: return Z; case 2: return !(U || Z || N); case 3: return Z || !(U || N); case 4: return N && !(U || Z); case 5: return Z || (N && !U); case 6: return !(U || Z); case 7: return !U; case 8: return U; case 9: return U || Z; case 10: return U || !(N || Z); case 11: return U || Z || !N; case 12: return U || (N && !Z); case 13: return U || Z || N; case 14: return !Z; default: return true; } }
static void fline(void) { exception(11); longjmp(jb, 1); }
static void fpu(uint32_t op) {
    int m = op >> 3 & 7, r = op & 7, k = op >> 6 & 7; uint32_t a = pc, w, s;
    if (op >> 9 & 7 || (op >> 9 & 7) != 0) ;
    if ((op >> 9 & 7) == 2 && cpu_model == 40) { if (!fS) { exception(8); longjmp(jb, 1); } return; }       /* cpush: there is no cache here */
    if (!has_fpu || (op >> 9 & 7) != 1) fline();
    if (k == 2 || k == 3) { s = k == 2 ? sx(f16(), 2) : f32(); if (fcond(op & 63)) pc = a + s; return; }
    if (k) fline(); w = f16();
    int cls = w >> 13, x = w >> 7 & 7, src = w >> 10 & 7; double v, d;
    if (cls == 0 || cls == 2) {
        int o = w & 127;
        if (cls == 2 && src == 7) { if (cpu_model == 40) fline(); ill(); }
        if (cls == 0) v = F[src]; else if (m == 0) { if (fsz[src] > 4 || !fsz[src]) ill(); uint32_t t = mk(R[r], fsz[src]); if (src == 1) { float y; memcpy(&y, &t, 4); v = y; } else v = (int32_t)sx(t, fsz[src]); } else { if (m == 1) ill(); v = frd(fea(m, r, fsz[src]), src); }
        d = F[x];
        if (cpu_model == 40) { static const uint8_t ok[] = { 0,4,0x18,0x1a,0x20,0x22,0x23,0x24,0x27,0x28,0x38,0x3a,0x40,0x41,0x44,0x45,0x58,0x5a,0x5c,0x5e,0x60,0x62,0x63,0x64,0x66,0x67,0x68,0x6c }; if (!memchr(ok, o, sizeof ok)) fline(); }     /* left to software there */
        else if (o >= 0x40) fline();
        switch (o) {
        case 0: case 0x40: case 0x44: break; case 1: v = fround_(v); break; case 3: v = trunc(v); break; case 4: case 0x41: case 0x45: v = sqrt(v); break; case 0x18: case 0x58: case 0x5c: v = fabs(v); break; case 0x1a: case 0x5a: case 0x5e: v = -v; break;
        case 2: v = sinh(v); break; case 9: v = tanh(v); break; case 0xa: v = atan(v); break; case 0xc: v = asin(v); break; case 0xe: v = sin(v); break; case 0xf: v = tan(v); break; case 0x10: v = exp(v); break; case 0x11: v = exp2(v); break; case 0x14: v = log(v); break; case 0x15: v = log10(v); break; case 0x16: v = log2(v); break; case 0x19: v = cosh(v); break; case 0x1c: v = acos(v); break; case 0x1d: v = cos(v); break; case 8: v = expm1(v); break; case 6: v = log1p(v); break; case 0x12: v = pow(10, v); break; case 0xd: v = atanh(v); break;
        case 0x20: case 0x60: case 0x64: case 0x24: v = d / v; break; case 0x22: case 0x62: case 0x66: v = d + v; break; case 0x23: case 0x63: case 0x67: case 0x27: v = d * v; break; case 0x28: case 0x68: case 0x6c: v = d - v; break; case 0x21: v = fmod(d, v); break; case 0x25: v = remainder(d, v); break; case 0x26: v = ldexp(d, (int)v); break;
        case 0x38: { double q = d - v; if (d == v) q = signbit(d) ? -0.0 : 0.0; else if (isnan(d) || isnan(v)) q = NAN; else q = d < v ? -1 : 1; fcc(q); return; } case 0x3a: fcc(v); return;
        default: fline(); return;
        }
        if (o == 0x40 || o == 0x41 || (o >= 0x58 && !(o & 4)) || o == 0x24 || o == 0x27 || (fpcr >> 6 & 3) == 1) v = (float)v;
        F[x] = v; fcc(v); return;
    }
    if (cls == 3) { if (src == 3 || src == 7) fline(); if (m == 0) { if (fsz[src] > 4) ill(); uint8_t sv[4]; memcpy(sv, mem + 16, 4); fwr(16, src, F[x]); setd(r, rd(16, fsz[src]), fsz[src]); memcpy(mem + 16, sv, 4); } else { if (m == 1) ill(); fwr(fea(m, r, fsz[src]), src, F[x]); } return; }
    if (cls == 4 || cls == 5) {                 /* the control registers */
        uint32_t zero = 0, *c[3] = { &fpcr, &fpsr, &zero }; int l = w >> 10 & 7, n = (l >> 2) + (l >> 1 & 1) + (l & 1); if (!l) ill();
        if (m < 2) { if (n != 1) ill(); for (int i = 0; i < 3; i++) if (l >> (2 - i) & 1) { if (cls == 5) R[m * 8 + r] = *c[i]; else *c[i] = R[m * 8 + r]; } return; }
        a = fea(m, r, n * 4); for (int i = 0; i < 3; i++) if (l >> (2 - i) & 1) { if (cls == 5) wr(a, *c[i], 4); else *c[i] = rd(a, 4); a += 4; } return;
    }
    if (cls >= 6) {                             /* fmovem */
        int l = w & 255, n = 0; if (w >> 11 & 1) l = R[w >> 4 & 7] & 255; for (int i = 0; i < 8; i++) n += l >> i & 1; bool pre = !(w >> 12 & 1);
        if (cls == 7) { if (m == 4) { if (!pre) ill(); a = R[8+r]; for (int i = 7; i >= 0; i--) if (l >> i & 1) { a -= 12; fwr(a, 2, F[i]); } R[8+r] = a; } else { a = fea(m, r, n * 12); for (int i = 0; i < 8; i++) if (l >> (7 - i) & 1) { fwr(a, 2, F[i]); a += 12; } } }
        else { a = fea(m, r, n * 12); for (int i = 0; i < 8; i++) if (l >> (7 - i) & 1) { F[i] = frd(a, 2); a += 12; } }
        return;
    }
    fline();
}
uint32_t (*nat_hook)(int call, uint32_t sp);      /* native features: $7300 asks for the number of one, $7301 calls it */
uint32_t *prof;                                 /* EMU_PROF: how often each address was run */
static void step1(void) {
    static const int zs[] = { 1, 2, 4, 0 };
    if (setjmp(jb)) return;
    bool trace = fT; pc0 = pc; steps++; if (prof && !cycles_on) prof[pc >> 1 & 0x1fffff]++;
    uint32_t op = f16(); int m = op >> 3 & 7, r = op & 7, x = op >> 9 & 7, z = zs[op >> 6 & 3]; uint32_t a, s, d, v;
    switch (op >> 12) {
    case 0:
        if (op & 0x100 && m == 1) { a = R[8+r] + sx(f16(), 2); int n = op & 0x40 ? 4 : 2; if (op & 0x80) for (int i = 0; i < n; i++) wr(a + 2u * (unsigned)i, R[x] >> 8 * (n-1-i), 1); else { v = 0; for (int i = 0; i < n; i++) v = v << 8 | rd(a + 2u * (unsigned)i, 1); setd(x, v, n); } break; }
        if (op & 0x100 || x == 4) {             /* bit operations */
            s = op & 0x100 ? R[x] : f16(); int k = op >> 6 & 3;
            if (m == 0) { uint32_t b = 1u << (s & 31); fZ = !(R[r] & b); if (k == 1) R[r] ^= b; else if (k == 2) R[r] &= ~b; else if (k == 3) R[r] |= b; }
            else { if (m == 1) ill(); a = ea(m, r, 1); v = rd(a, 1); uint32_t b = 1u << (s & 7); fZ = !(v & b); if (k == 1) wr(a, v ^ b, 1); else if (k == 2) wr(a, v & ~b, 1); else if (k == 3) wr(a, v | b, 1); }
            break;
        }
        if (!z) ill();
        s = z == 4 ? f32() : f16(); s = mk(s, z); { static const int lk[] = { 0, 1, -1, -1, -1, 2 };
        if (m == 7 && r == 4) { if (x > 5 || lk[x] < 0) ill(); if (z == 1) { uint16_t q = get_sr(); set_sr((uint16_t)((q & 0xff00) | (logic(lk[x], q & 0xff, s) & 0x1f))); } else { if (!fS) { exception(8); return; } set_sr((uint16_t)logic(lk[x], get_sr(), s)); } break; }
        if (m == 1) ill();
        a = m ? ea(m, r, z) : 0; d = m ? rd(a, z) : mk(R[r], z);
        switch (x) { case 0: case 1: case 5: v = logic(lk[x], d, s); nz(v, z); break; case 2: v = sub(s, d, z, true); break; case 3: v = add(s, d, z); break; case 6: sub(s, d, z, false); goto done; default: ill(); return; }
        if (m) wr(a, v, z); else setd(r, v, z); }
        break;
    case 1: case 2: case 3: {
        z = op >> 12 == 1 ? 1 : op >> 12 == 2 ? 4 : 2; int dm = op >> 6 & 7; if (z == 1 && (m == 1 || dm == 1)) ill(); v = get(m, r, z);
        if (dm == 1) { R[8+x] = sx(v, z); break; }
        nz(v, z); if (dm == 0) setd(x, v, z); else { if (dm == 7 && x > 1) ill(); wr(mine(ea(dm, x, z)), v, z); } break; }
    case 4:
        if (op == 0x4e71) break;
        if (op == 0x4e75) { pc = rd(R[15], 4); R[15] += 4; break; }
        if (op == 0x4e77) { set_sr((uint16_t)((get_sr() & 0xff00) | (rd(R[15], 2) & 0xff))); R[15] += 2; pc = rd(R[15], 4); R[15] += 4; break; }
        if (op == 0x4e73) { if (!fS) { exception(8); return; } s = rd(R[15], 2); pc = rd(R[15] + 2, 4); if (cpu_model) { static const uint8_t z_[] = { 8, 8, 12, 12, 16, 8, 8, 60, 58, 20, 32, 92, 8, 8, 8, 8 }; R[15] += z_[rd(R[15] + 6, 2) >> 12]; } else R[15] += 6; set_sr((uint16_t)s); break; }
        if (op == 0x4e76) { if (fV) exception(7); break; }
        if (op == 0x4e70) break;
        if (cpu_model) {
            if ((op & 0xfffe) == 0x4e7a) { s = f16(); if (!fS) { exception(8); return; } if ((s & 0xfff) == 2) { if (op & 1) cacr = R[s >> 12]; else R[s >> 12] = cacr; } else if (!(op & 1)) R[s >> 12] = 0; break; }
            if ((op & 0xfff8) == 0x49c0) { R[r] = sx(R[r], 1); nz(R[r], 4); break; }
            if ((op & 0xfff8) == 0x4808) { s = f32(); R[15] -= 4; wr(R[15], R[8+r], 4); R[8+r] = R[15]; R[15] += s; break; }
            if ((op & 0xff80) == 0x4c00) {      /* 32-bit multiply and divide */
                uint32_t e = f16(); int lo = e >> 12 & 7, h = e & 7; bool sg_ = e >> 11 & 1, q64 = e >> 10 & 1; s = get(m, r, 4); if (m == 1) ill();
                if (!(op & 0x40)) { uint64_t p = sg_ ? (uint64_t)((int64_t)(int32_t)s * (int32_t)R[lo]) : (uint64_t)s * R[lo]; R[lo] = (uint32_t)p; if (q64) R[h] = (uint32_t)(p >> 32); fV = !q64 && (sg_ ? (int64_t)p != (int32_t)p : p >> 32 != 0); fC = false; fN = q64 ? p >> 63 : p >> 31 & 1; fZ = q64 ? !p : !(uint32_t)p; break; }
                if (!s) { exception(5); return; } uint64_t n = q64 ? (uint64_t)R[h] << 32 | R[lo] : sg_ ? (uint64_t)(int64_t)(int32_t)R[lo] : R[lo]; uint64_t q, rem; if (sg_) { if ((int32_t)s == -1) { q = 0 - n; rem = 0; } else { q = (uint64_t)((int64_t)n / (int32_t)s); rem = (uint64_t)((int64_t)n % (int32_t)s); } if ((int64_t)q != (int32_t)q) { fV = true; fC = false; break; } } else { q = n / s; rem = n % s; if (q >> 32) { fV = true; fC = false; break; } }
                if (h != lo) R[h] = (uint32_t)rem; R[lo] = (uint32_t)q; nz(R[lo], 4); break;
            }
            if ((op & 0xff00) == 0x4a00 && z > 1 && (m == 1 || (m == 7 && r > 1))) { nz(get(m, r, z), z); break; }
        }
        if (op == 0x4e72) { set_sr((uint16_t)f16()); break; }
        if ((op & 0xfff0) == 0x4e40) { trap_hook(op & 15); break; }
        if ((op & 0xfff8) == 0x4e50) { s = f16(); R[15] -= 4; wr(R[15], R[8+r], 4); R[8+r] = R[15]; R[15] += sx(s, 2); break; }
        if ((op & 0xfff8) == 0x4e58) { R[15] = R[8+r]; v = rd(R[15], 4); R[15] += 4; R[8+r] = v; break; }
        if ((op & 0xfff0) == 0x4e60) { if (!fS) { exception(8); return; } if (op & 8) R[8+r] = usp_; else usp_ = R[8+r]; break; }
        if ((op & 0xffc0) == 0x4e80 || (op & 0xffc0) == 0x4ec0) { if (m < 2 || m == 3 || m == 4 || (m == 7 && r > 3)) ill(); a = ea(m, r, 4); if (!(op & 0x40)) { R[15] -= 4; wr(R[15], pc, 4); } if (a & 1) { pc0 = a; exception(3); return; } pc = a; break; }
        if ((op & 0x1c0) == 0x1c0) { if (m < 2 || m == 3 || m == 4 || (m == 7 && r > 3)) ill(); R[8+x] = ea(m, r, 4); break; }
        if ((op & 0x1c0) == 0x180) { s = get(m, r, 2); if ((int16_t)R[x] < 0 || (int16_t)R[x] > (int16_t)s) exception(6); break; }
        if ((op & 0xfff8) == 0x4840) { R[r] = R[r] >> 16 | R[r] << 16; nz(R[r], 4); break; }
        if ((op & 0xffc0) == 0x4840) { a = ea(m, r, 4); R[15] -= 4; wr(R[15], a, 4); break; }
        if ((op & 0xfff8) == 0x4880) { setd(r, sx(R[r], 1), 2); nz(R[r], 2); break; }
        if ((op & 0xfff8) == 0x48c0) { R[r] = sx(R[r], 2); nz(R[r], 4); break; }
        if ((op & 0xfb80) == 0x4880) {          /* movem */
            uint32_t l = f16(); z = op & 0x40 ? 4 : 2;
            if (op & 0x400) { bool inc = m == 3; if (m < 2 || m == 4 || (m == 7 && r > 3)) ill(); a = inc ? R[8+r] : ea(m, r, z); for (int i = 0; i < 16; i++) if (l >> i & 1) { v = sx(rd(a, z), z); if (!(inc && i == 8 + r)) R[i] = v; a += (uint32_t)z; } if (inc) R[8+r] = a; }
            else if (m == 4) { a = R[8+r]; uint32_t sv[16]; for (int i = 0; i < 16; i++) sv[i] = R[i]; for (int i = 0; i < 16; i++) if (l >> i & 1) { a -= (uint32_t)z; wr(a, sv[15-i], z); } R[8+r] = a; }
            else { if (m < 2 || m == 3 || (m == 7 && r > 1)) ill(); a = ea(m, r, z); for (int i = 0; i < 16; i++) if (l >> i & 1) { wr(a, R[i], z); a += (uint32_t)z; } }
            break;
        }
        if ((op & 0xffc0) == 0x40c0) { v = get_sr(); if (m) wr(ea(m, r, 2), v, 2); else setd(r, v, 2); break; }
        if ((op & 0xffc0) == 0x44c0) { v = get(m, r, 2); set_sr((uint16_t)((get_sr() & 0xff00) | (v & 0x1f))); break; }
        if ((op & 0xffc0) == 0x46c0) { if (!fS) { exception(8); return; } set_sr((uint16_t)get(m, r, 2)); break; }
        if (op == 0x4afc) { exception(4); return; }
        if (m == 1 || (m == 7 && r > 1)) ill();
        if ((op & 0xffc0) == 0x4ac0) { a = m ? ea(m, r, 1) : 0; v = m ? rd(a, 1) : mk(R[r], 1); nz(v, 1); v |= 0x80; if (m) wr(a, v, 1); else setd(r, v, 1); break; }
        if ((op & 0xffc0) == 0x4800) { a = m ? ea(m, r, 1) : 0; v = bcd(m ? rd(a, 1) : mk(R[r], 1), 0, true); if (m) wr(a, v, 1); else setd(r, v, 1); break; }
        if (!z || op & 0x100) ill();
        a = m ? ea(m, r, z) : 0; d = m ? rd(a, z) : mk(R[r], z);
        switch (x) { case 0: { bool oz = fZ; v = mk(0 - d - fX, z); fV = sg(d, z) && sg(v, z); fC = fX = sg(d, z) || sg(v, z); fN = sg(v, z); fZ = v ? false : oz; break; } case 1: v = 0; nz(0, z); break; case 2: v = sub(d, 0, z, true); break; case 3: v = mk(~d, z); nz(v, z); break; case 5: nz(d, z); goto done; default: ill(); return; }
        if (m) wr(a, v, z); else setd(r, v, z);
        break;
    case 5:
        if (!z) {
            if (m == 1) { a = pc; s = f16(); if (!cc(op >> 8 & 15)) { setd(r, R[r] - 1, 2); if ((R[r] & 0xffff) != 0xffff) pc = a + sx(s, 2); } break; }
            v = cc(op >> 8 & 15) ? 0xff : 0; if (m) { if (m == 7 && r > 1) ill(); wr(ea(m, r, 1), v, 1); } else setd(r, v, 1); break;
        }
        s = x ? (uint32_t)x : 8; if (m == 1) { if (z == 1) ill(); R[8+r] += op & 0x100 ? 0 - s : s; break; }
        if (m == 7 && r > 1) ill();
        a = m ? ea(m, r, z) : 0; d = m ? rd(a, z) : mk(R[r], z); v = op & 0x100 ? sub(s, d, z, true) : add(s, d, z); if (m) wr(a, v, z); else setd(r, v, z); break;
    case 6: { a = pc; s = sx(op & 0xff, 1); if (!(op & 0xff)) s = sx(f16(), 2); else if ((op & 0xff) == 0xff && cpu_model) s = f32(); int c = op >> 8 & 15; if (c == 1) { R[15] -= 4; wr(R[15], pc, 4); pc = a + s; } else if (cc(c)) pc = a + s; if (pc & 1) { pc0 = pc; exception(3); return; } break; }
    case 7: if ((op & 0xfffe) == 0x7300 && nat_hook) { R[0] = nat_hook(op & 1, R[15]); break; } if (op & 0x100) ill(); R[x] = sx(op & 0xff, 1); nz(R[x], 4); break;
    case 8: case 12:
        if (!z) {
            s = get(m, r, 2); if (m == 1) ill();
            if (op >> 12 == 12) { R[x] = op & 0x100 ? (uint32_t)((int32_t)(int16_t)R[x] * (int16_t)s) : (R[x] & 0xffff) * s; nz(R[x], 4); break; }
            if (!s) { exception(5); return; }
            if (op & 0x100) { int64_t q = (int64_t)(int32_t)R[x] / (int16_t)s; if (q < -32768 || q > 32767) { fV = true; fC = false; break; } R[x] = (uint32_t)((int32_t)R[x] % (int16_t)s) << 16 | ((uint32_t)q & 0xffff); }
            else { uint32_t q = R[x] / s; if (q > 65535) { fV = true; fC = false; break; } R[x] = (R[x] % s) << 16 | q; }
            nz(R[x], 2); break;
        }
        if (op & 0x100 && m < 2) {
            if (z == 1) { if (m == 0) setd(x, bcd(R[r], R[x], op >> 12 == 8), 1); else { s = rd(R[8+r] -= 1, 1); a = R[8+x] -= 1; wr(a, bcd(s, rd(a, 1), op >> 12 == 8), 1); } break; }
            if (op >> 12 == 12) { int k = op >> 3 & 31; if (k == 8) { v = R[x]; R[x] = R[r]; R[r] = v; } else if (k == 9) { v = R[8+x]; R[8+x] = R[8+r]; R[8+r] = v; } else if (k == 17) { v = R[x]; R[x] = R[8+r]; R[8+r] = v; } else ill(); break; }
            ill();
        }
        if (op & 0x100) { if (m == 7 && r > 1) ill(); a = ea(m, r, z); v = logic(op >> 12 == 12, rd(a, z), mk(R[x], z)); nz(v, z); wr(a, v, z); } else { if (m == 1) ill(); v = logic(op >> 12 == 12, mk(R[x], z), get(m, r, z)); nz(v, z); setd(x, v, z); }
        break;
    case 9: case 13: {
        bool ad = op >> 12 == 13;
        if (!z) { z = op & 0x100 ? 4 : 2; s = sx(get(m, r, z), z); R[8+x] += ad ? s : 0 - s; break; }
        if (op & 0x100 && m < 2) {
            bool oz = fZ; int c = fX; if (m) { s = rd(R[8+r] -= (uint32_t)(z == 1 && r == 7 ? 2 : z), z); a = R[8+x] -= (uint32_t)(z == 1 && x == 7 ? 2 : z); d = rd(a, z); } else { s = mk(R[r], z); d = mk(R[x], z); a = 0; }
            v = mk(ad ? d + s + (uint32_t)c : d - s - (uint32_t)c, z); bool S = sg(s, z), D = sg(d, z), Q = sg(v, z); if (ad) { fV = S == D && Q != S; fC = fX = (S && D) || (!Q && (S || D)); } else { fV = S != D && Q != D; fC = fX = (S && !D) || (Q && (S || !D)); }
            fN = Q; fZ = v ? false : oz; if (m) wr(a, v, z); else setd(x, v, z); break;
        }
        if (op & 0x100) { if (m == 7 && r > 1) ill(); a = ea(m, r, z); d = rd(a, z); s = mk(R[x], z); wr(a, ad ? add(s, d, z) : sub(s, d, z, true), z); } else { if (m == 1 && z == 1) ill(); s = get(m, r, z); d = mk(R[x], z); setd(x, ad ? add(s, d, z) : sub(s, d, z, true), z); }
        break; }
    case 11:
        if (!z) { z = op & 0x100 ? 4 : 2; sub(sx(get(m, r, z), z), R[8+x], 4, false); break; }
        if (!(op & 0x100)) { if (m == 1 && z == 1) ill(); s = get(m, r, z); sub(s, mk(R[x], z), z, false); break; }
        if (m == 1) { s = rd(ea(3, r, z), z); d = rd(ea(3, x, z), z); sub(s, d, z, false); break; }
        if (m == 7 && r > 1) ill();
        a = m ? ea(m, r, z) : 0; v = (m ? rd(a, z) : mk(R[r], z)) ^ mk(R[x], z); nz(v, z); if (m) wr(a, v, z); else setd(r, v, z); break;
    case 14:
        if (!z && op & 0x800 && cpu_model) {    /* bit fields: in a register, or in memory */
            int k = op >> 8 & 7; uint32_t e = f16(), o = e & 0x800 ? R[e >> 6 & 7] : e >> 6 & 31, w = ((e & 0x20 ? R[e & 7] : e) - 1 & 31) + 1, d, msk = w == 32 ? 0xffffffffu : (1u << w) - 1; uint64_t b; int n, sh;
            if (m == 1 || m == 3 || m == 4 || (m == 7 && r > 3)) ill();
            if (!m) { o &= 31; b = (uint64_t)R[r] << o; d = (uint32_t)(((uint32_t)b | (uint32_t)(o ? R[r] >> (32 - o) : 0)) >> (32 - w)); sh = 0; n = 0; a = 0; }
            else { a = ea(m, r, 1) + (uint32_t)((int32_t)o >> 3); o &= 7; n = (int)(o + w + 7) / 8; b = 0; for (int i = 0; i < n; i++) b = b << 8 | rd(a + (uint32_t)i, 1); sh = n * 8 - (int)(o + w); d = (uint32_t)(b >> sh) & msk; }
            uint32_t nw = d; fN = d >> (w - 1) & 1; fZ = !d; fV = fC = false;
            if (k == 1) { R[e >> 12 & 7] = d; break; } if (k == 3) { R[e >> 12 & 7] = fN && w < 32 ? d | ~msk : d; break; } if (!k) break;
            if (k == 5) { uint32_t i = 0; while (i < w && !(d >> (w - 1 - i) & 1)) i++; R[e >> 12 & 7] = (e & 0x800 ? R[e >> 6 & 7] : e >> 6 & 31) + i; break; }
            if (k == 2) nw = ~d & msk; else if (k == 4) nw = 0; else if (k == 6) nw = msk; else { nw = R[e >> 12 & 7] & msk; fN = nw >> (w - 1) & 1; fZ = !nw; }
            if (!m) { uint32_t mk_ = msk << (32 - w), v2 = nw << (32 - w); if (o) { mk_ = mk_ >> o | mk_ << (32 - o); v2 = v2 >> o | v2 << (32 - o); } R[r] = (R[r] & ~mk_) | v2; }
            else { b = (b & ~((uint64_t)msk << sh)) | (uint64_t)nw << sh; for (int i = n - 1; i >= 0; i--, b >>= 8) wr(a + (uint32_t)i, (uint32_t)b & 255, 1); }
            break;
        }
        if (!z) { if (op & 0x800 || m < 2 || (m == 7 && r > 1)) ill(); a = ea(m, r, 2); v = shf(op >> 9 & 3, op & 0x100, rd(a, 2), 1, 2); wr(a, v, 2); break; }
        setd(r, shf(op >> 3 & 3, op & 0x100, R[r], op & 0x20 ? (int)(R[x] & 63) : x ? x : 8, z), z); break;
    case 10: exception(10); return;
    default: if (!cpu_model) { exception(11); return; } fpu(op); break;
    }
done:
    if (trace) exception(9);
}

/* EMU_CYCLES: "steps" are microseconds of a 68000 with 8 MHz in an ST, where every instruction ends at a multiple of 4 cycles */
bool cycles_on; uint32_t cycles_more; static uint32_t cycles_left;
static int cyc_ea(int m, int r, bool l)          /* the address, and what is read there */
{
    static const uint8_t t[12] = { 0, 0, 4, 4, 6, 8, 10, 8, 12, 8, 10, 4 };
    int i = m < 7 ? m : 7 + r; if (i > 11) return 0;
    return t[i] + (i > 1 && l ? 4 : 0);
}
static int cycles68(uint32_t op, uint32_t at)
{
    int m = op >> 3 & 7, r = op & 7, z = op >> 6 & 3, x = op >> 9 & 7; bool l = z == 2, reg = m < 2, taken = pc != at + 2 && pc != at + 4; int e = cyc_ea(m, r, l), n = 0;
    uint32_t w = rd(at + 2, 2);
    switch (op >> 12)
    {
    case 0: if (op & 0x100 && m == 1) return z & 1 ? 24 : 16; if (op & 0x100 || x == 4) return (op & 0x100 ? 0 : 4) + (reg ? 8 : (z ? 8 : 4) + cyc_ea(m, r, false)); return reg ? l ? x == 6 ? 14 : 16 : 8 : (x == 6 ? l ? 12 : 8 : l ? 20 : 12) + e;
    case 1: case 2: case 3: { bool b = op >> 12 == 2; int dm = z | (op >> 6 & 4 ? 4 : 0), i; static const uint8_t t[9] = { 0, 0, 4, 4, 4, 8, 10, 8, 12 }; dm = (int)(op >> 6 & 7); i = dm < 7 ? dm : 7 + x; return 4 + cyc_ea(m, r, b) + (i < 9 ? t[i] : 0) + (i > 1 && b ? 4 : 0); }
    case 4:
        if ((op & 0xfb80) == 0x4880 && m) { static const uint8_t c[12] = { 0, 0, 0, 0, 0, 4, 6, 4, 8, 4, 6, 0 }; for (; w; w &= w - 1) n++; return (op & 0x400 ? 12 : 8) + c[m < 7 ? m : 7 + r] + n * (op & 0x40 ? 8 : 4); }
        if ((op & 0x1c0) == 0x1c0) { static const uint8_t t[12] = { 0, 0, 4, 0, 0, 8, 12, 8, 12, 8, 12, 0 }; return t[m < 7 ? m : 7 + r]; }
        if ((op & 0xff80) == 0x4e80) { static const uint8_t t[12] = { 0, 0, 8, 0, 0, 10, 14, 10, 12, 10, 14, 0 }; return t[m < 7 ? m : 7 + r] + (op & 0x40 ? 0 : 8); }
        if (op == 0x4e75) return 16; if (op == 0x4e73 || op == 0x4e77) return 20; if ((op & 0xfff0) == 0x4e40) return 400; if ((op & 0xfff8) == 0x4e50) return 16; if ((op & 0xfff8) == 0x4e58) return 12; if ((op & 0xfff0) == 0x4e60 || op == 0x4e71) return 4; if (op == 0x4e72) return 4;
        if ((op & 0xffc0) == 0x4840) { static const uint8_t t[12] = { 4, 0, 12, 0, 0, 16, 20, 16, 20, 16, 20, 0 }; return t[m < 7 ? m : 7 + r]; }
        if ((op & 0xff80) == 0x4880) return 4;
        if ((op & 0xff00) == 0x4a00) return z == 3 ? 14 + e : 4 + e;
        if (z == 3) return op & 0x400 ? 12 + cyc_ea(m, r, false) : reg ? 6 : 8 + cyc_ea(m, r, false);
        return reg ? l ? 6 : 4 : (l ? 12 : 8) + e;
    case 5: if (z == 3) return m == 1 ? taken ? 10 : 12 : reg ? 6 : 8 + cyc_ea(m, r, false); return m == 1 || (reg && l) ? 8 : reg ? 4 : (l ? 12 : 8) + e;
    case 6: if ((op >> 8 & 15) == 1) return 18; return taken || (op & 0xff && pc != at + 2) ? 10 : op & 0xff ? 8 : 12;
    case 7: return 4;
    case 8: if (z == 3) return (op & 0x100 ? 150 : 132) + cyc_ea(m, r, false); break;
    case 12: if (z == 3) { uint32_t q = m == 0 ? R[r] : m == 7 && r == 4 ? w : 0x5555; q &= 0xffff; if (op & 0x100) q = (q ^ q << 1) & 0xffff; for (; q; q &= q - 1) n++; return 38 + 2 * n + cyc_ea(m, r, false); } if ((op & 0x130) == 0x100 && (op & 0xc0)) return 6; break;
    case 14: if (z == 3) return 8 + cyc_ea(m, r, false); n = op & 0x20 ? (int)(R[x] & 63) : x ? x : 8; return (l ? 8 : 6) + 2 * n;
    case 10: case 15: return 34;
    }
    if (z == 3) return (op & 0x100 ? op >> 12 == 11 ? 6 + cyc_ea(m, r, true) : (m < 2 || (m == 7 && r == 4) ? 8 : 6) + cyc_ea(m, r, true) : (op >> 12 == 11 ? 6 : 8) + cyc_ea(m, r, false));
    if (op & 0x100 && op >> 12 != 11 && m < 2) return m ? l ? 30 : 18 : l ? 8 : 4;       /* addx, subx */
    if (op & 0x100 && op >> 12 == 11 && m == 1) return l ? 20 : 12;
    if (op & 0x100) return reg ? l ? 8 : 4 : (l ? 12 : 8) + e;
    return (l ? reg || (m == 7 && r == 4) ? 8 : 6 : 4) + e;
}
void step(void)
{
    if (!cycles_on) { step1(); return; }
    uint32_t at = pc, op = at + 1 < memsize ? rd(at, 2) : 0x4e71; int n;
    n = op >> 12 == 14 || op >> 12 == 12 ? cycles68(op, at) : 0;
    step1(); if (!n) n = cycles68(op, at);
    if (prof) prof[at >> 1 & 0x1fffff] += (uint32_t)((n + 3) & ~3);
    cycles_left += (uint32_t)((n + 3) & ~3) + cycles_more; cycles_more = 0;
    steps += cycles_left >> 3; steps--; cycles_left &= 7;
}
