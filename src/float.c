/* Decimal to IEEE single/double/extended, exactly rounded, with big integers:
 * no use of the host's own floating point, so every machine gives the same bits (and the Atari needs no FPU).
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "spasm.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#define BW 1300                 /* 32-bit words: enough for 10^+-5000 */
typedef struct { int n; uint32_t w[BW]; } Big;

static void bmul(Big *a, uint32_t m, uint32_t add) {
    uint64_t c = add;
    for (int i = 0; i < a->n; i++) { c += (uint64_t)a->w[i] * m; a->w[i] = (uint32_t)c; c >>= 32; }
    if (c && a->n < BW) a->w[a->n++] = (uint32_t)c;
}
static int bbits(const Big *a) {
    if (!a->n) return 0;
    int b = (a->n - 1) * 32; uint32_t t = a->w[a->n - 1];
    while (t) { b++; t >>= 1; }
    return b;
}
static void bshl(Big *a, int s) {
    int ws = s / 32, bs = s % 32;
    if (!a->n || !s) return;
    if (a->n + ws + 1 > BW) fatal("floating point constant out of range");
    a->w[a->n] = 0;
    for (int i = a->n; i >= 0; i--) {
        uint64_t t = (uint64_t)a->w[i] << bs;
        if (bs && i) t |= a->w[i-1] >> (32 - bs);
        a->w[i + ws] = (uint32_t)t;
    }
    memset(a->w, 0, (size_t)ws * 4);
    a->n += ws + 1;
    while (a->n && !a->w[a->n-1]) a->n--;
}
static int bcmp_(const Big *a, const Big *b) {
    if (a->n != b->n) return a->n < b->n ? -1 : 1;
    for (int i = a->n - 1; i >= 0; i--) if (a->w[i] != b->w[i]) return a->w[i] < b->w[i] ? -1 : 1;
    return 0;
}
static void bsub(Big *a, const Big *b) {
    int64_t c = 0;
    for (int i = 0; i < a->n; i++) {
        c += (int64_t)a->w[i] - (i < b->n ? b->w[i] : 0);
        a->w[i] = (uint32_t)c; c >>= 32;
    }
    while (a->n && !a->w[a->n-1]) a->n--;
}

/* digits * 10^e10 -> mantissa of `bits` bits (top bit set) and exponent of the top bit */
static bool dec2bin(const char *dig, int nd, int e10, int bits, uint64_t *mant, int *exp2) {
    static Big num, den, t;
    num.n = 0; den.n = 1; den.w[0] = 1;
    for (int i = 0; i < nd; i++) {
        if (!num.n) { if (dig[i] != '0') { num.n = 1; num.w[0] = (uint32_t)(dig[i]-'0'); } }
        else bmul(&num, 10, (uint32_t)(dig[i]-'0'));
    }
    if (!num.n) return false;
    if (e10 > 5000 || e10 < -5400) fatal("floating point constant out of range");
    for (int i = 0; i < e10; i++) bmul(&num, 10, 0);
    for (int i = 0; i > e10; i--) bmul(&den, 10, 0);
    int e = bbits(&num) - bbits(&den);          /* 2^(e-1) < num/den < 2^(e+1) */
    if (e > 0) bshl(&den, e); else bshl(&num, -e);
    if (bcmp_(&num, &den) < 0) { bshl(&num, 1); e--; }
    uint64_t m = 0;
    for (int i = 0; i < bits; i++) {            /* 1 <= num/den < 2 */
        m <<= 1;
        if (bcmp_(&num, &den) >= 0) { bsub(&num, &den); m |= 1; }
        bshl(&num, 1);
    }
    int c = bcmp_(&num, &den);                  /* the remainder against one half */
    (void)t;
    if (c > 0 || (c == 0 && (m & 1))) {
        m++;
        if (bits < 64 ? (m >> bits) != 0 : m == 0) { m = (uint64_t)1 << (bits - 1); e++; }
    }
    *mant = m; *exp2 = e;
    return true;
}

static void put(uint8_t *o, uint64_t v, int n) { for (int i = 0; i < n; i++) o[i] = (uint8_t)(v >> (8*(n-1-i))); }

/* ---- arithmetic on extended numbers (64-bit mantissa, top bit set), rounded to nearest ---- */
static Ext mk(bool sign, int exp, uint64_t m, bool sticky, bool half) {     /* half: the first bit below m */
    Ext r; memset(&r, 0, sizeof r); r.sign = sign;
    if (!m) { r.zero = true; return r; }
    if (half && (sticky || (m & 1))) { m++; if (!m) { m = (uint64_t)1 << 63; exp++; } }
    r.exp = exp; r.mant = m; return r;
}
static Ext norm(bool sign, int exp, uint64_t m, bool half, bool sticky) {   /* shifts the top bit up to 63 */
    if (!m) return mk(sign, 0, 0, false, false);
    while (!(m >> 63)) { m = m << 1 | half; half = false; exp--; }
    return mk(sign, exp, m, sticky, half);
}
static Ext xint(int64_t v) { return norm(v < 0, 63, v < 0 ? 0 - (uint64_t)v : (uint64_t)v, false, false); }
static Ext xneg(Ext a) { a.sign = !a.sign; return a; }
static Ext xadd(Ext a, Ext b) {
    if (a.zero) return b;
    if (b.zero) return a;
    if (a.exp < b.exp || (a.exp == b.exp && a.mant < b.mant)) { Ext t = a; a = b; b = t; }
    int d = a.exp - b.exp; uint64_t m = b.mant, low = 0;                    /* low: what b loses, as a fraction */
    if (d > 64) return a;
    if (d == 64) { low = m; m = 0; } else if (d) { low = m << (64 - d); m >>= d; }
    if (a.sign == b.sign) {
        uint64_t s = a.mant + m; bool half = low >> 63 & 1, st = (low << 1) != 0;
        if (s < a.mant) { st = st || half; half = s & 1; s = s >> 1 | (uint64_t)1 << 63; return mk(a.sign, a.exp + 1, s, st, half); }
        return mk(a.sign, a.exp, s, st, half);
    }
    uint64_t s = a.mant - m; if (low) { s--; low = 0 - low; }
    if (!s && !low) return mk(false, 0, 0, false, false);
    int e = a.exp; while (!(s >> 63)) { s = s << 1 | low >> 63; low <<= 1; e--; }
    return mk(a.sign, e, s, (low << 1) != 0, low >> 63 & 1);
}
static Ext xmul(Ext a, Ext b) {
    bool sign = a.sign != b.sign; if (a.zero || b.zero) return mk(sign, 0, 0, false, false);
    uint64_t ah = a.mant >> 32, al = a.mant & 0xffffffffu, bh = b.mant >> 32, bl = b.mant & 0xffffffffu;
    uint64_t ll = al * bl, m1 = ah * bl, m2 = al * bh, mid = (ll >> 32) + (m1 & 0xffffffffu) + (m2 & 0xffffffffu);
    uint64_t hi = ah * bh + (m1 >> 32) + (m2 >> 32) + (mid >> 32), lo = mid << 32 | (ll & 0xffffffffu); int e = a.exp + b.exp + 1;
    if (!(hi >> 63)) { hi = hi << 1 | lo >> 63; lo <<= 1; e--; }
    return mk(sign, e, hi, (lo << 1) != 0, lo >> 63 & 1);
}
static Ext xdiv(Ext a, Ext b) {
    bool sign = a.sign != b.sign; if (b.zero) { error("division by zero"); return a; }
    if (a.zero) return mk(sign, 0, 0, false, false);
    uint64_t r = a.mant, q = 0; int e = a.exp - b.exp; bool top = false;
    if (r < b.mant) { e--; top = r >> 63; r <<= 1; }
    for (int i = 0; i < 64; i++) { q <<= 1; if (top || r >= b.mant) { r -= b.mant; q |= 1; } top = r >> 63; r <<= 1; }
    bool half = top || r >= b.mant; if (half) r -= b.mant;
    return mk(sign, e, q, r != 0, half);
}
Ext ext_int(int64_t v) { return xint(v); }
int64_t ext_to_int(Ext a) { if (a.zero || a.exp < 0) return 0; if (a.exp > 62) { error("floating point value too big for a number"); return 0; } int64_t v = (int64_t)(a.mant >> (63 - a.exp)); return a.sign ? -v : v; }

static int encode(Ext a, int fmt, uint8_t *o) {
    static const int bits[] = { 24, 53, 64 }, emax[] = { 127, 1023, 16383 }, size[] = { 4, 8, 12 };
    int b = bits[fmt], z = size[fmt]; memset(o, 0, 12); if (a.sign) o[0] = 0x80;
    if (a.zero) return z;
    int e = a.exp; uint64_t m = a.mant; bool den = e < 1 - emax[fmt];
    if (den) b -= 1 - emax[fmt] - e;
    if (b < 0) return z;
    if (b < 64) {
        int k = 64 - b; uint64_t rest = k == 64 ? m : m << (64 - k), half = (uint64_t)1 << 63; m = k == 64 ? 0 : m >> k;
        if (rest > half || (rest == half && (m & 1))) { m++; if (!den && m >> b) { m >>= 1; e++; } }
    }
    if (e > emax[fmt]) { error("floating point constant out of range"); return z; }
    if (den) e = -emax[fmt]; 
    uint64_t s = a.sign;
    if (fmt == F_S) put(o, s << 31 | (den ? m : (uint64_t)(e + 127) << 23 | (m & 0x7fffff)), 4);
    else if (fmt == F_D) put(o, s << 63 | (den ? m : (uint64_t)(e + 1023) << 52 | (m & 0xfffffffffffffULL)), 8);
    else { put(o, s << 15 | (uint64_t)(e + 16383), 2); put(o + 4, m, 8); }
    return z;
}

/* a plain decimal literal? digits[.digits][e[+-]digits] */
static bool scan_dec(char *p, char **end, char *dig, int *nd, int *e10) {
    int n = 0, e = 0; bool any = false;
    while (isdigit((unsigned char)*p) || *p == '_') { if (*p != '_') { any = true; if (n < 400) dig[n++] = *p; else e++; } p++; }
    if (*p == '.' && (isdigit((unsigned char)p[1]) || any)) {
        p++;
        while (isdigit((unsigned char)*p)) { any = true; if (n < 400) { dig[n++] = *p; e--; } p++; }
    }
    if (!any) return false;
    if (*p == 'e' || *p == 'E') {
        char *q = p + 1; bool neg = false; int x = 0;
        if (*q == '+' || *q == '-') neg = *q++ == '-';
        if (isdigit((unsigned char)*q)) {
            while (isdigit((unsigned char)*q)) { if (x < 100000) x = x*10 + *q - '0'; q++; }
            e += neg ? -x : x; p = q;
        }
    }
    *nd = n; *e10 = e; *end = p;
    return true;
}

static Ext fsum(char **pp);
static Ext fprim(char **pp) {
    char dig[400]; int nd, e10; char *end; Ext z = mk(false, 0, 0, false, false);
    if (O.spaces) skipws(pp);
    if (**pp == '-') { (*pp)++; return xneg(fprim(pp)); }
    if (**pp == '+') { (*pp)++; return fprim(pp); }
    if (**pp == '(') {
        (*pp)++; Ext d = fsum(pp);
        if (**pp != ')') error("missing )"); else (*pp)++;
        return d;
    }
    if (scan_dec(*pp, &end, dig, &nd, &e10)) {
        uint64_t m; int e; *pp = end;
        if (!dec2bin(dig, nd, e10, 64, &m, &e)) return z;
        return mk(false, e, m, false, false);
    }
    if (is_ident1((unsigned char)**pp)) {
        char *save = *pp, *id = read_ident(pp);
        Sym *s = id ? lookup(id) : NULL;
        if (s && s->kind == K_FEQU) return *s->f;
        *pp = save;
    }
    if (**pp == '$') warn("hexadecimal value converted to floating point as a number, not as a bit pattern");
    Val v = expr(pp);
    if (!is_const(v)) error("floating point constant expected");
    return xint(v.v);
}
static Ext fterm(char **pp) {
    Ext a = fprim(pp);
    for (;;) {
        if (**pp == '*') { (*pp)++; a = xmul(a, fprim(pp)); }
        else if (**pp == '/') { (*pp)++; a = xdiv(a, fprim(pp)); }
        else return a;
    }
}
static Ext fsum(char **pp) {
    Ext a = fterm(pp);
    for (;;) {
        if (**pp == '+') { (*pp)++; a = xadd(a, fterm(pp)); }
        else if (**pp == '-') { (*pp)++; a = xadd(a, xneg(fterm(pp))); }
        else return a;
    }
}
Ext fexpr(char **pp) { skipws(pp); return fsum(pp); }

int fexpr_bytes(char **pp, int fmt, uint8_t *o) {
    char dig[400]; int nd, e10; char *p, *end; bool neg = false;
    skipws(pp); p = *pp;
    while (*p == '-' || *p == '+') { if (*p == '-') neg = !neg; p++; }
    if (scan_dec(p, &end, dig, &nd, &e10) && !strchr("+-*/", *end ? *end : 'x')) {     /* one number: rounded once, to its own size */
        static const int bits[] = { 24, 53, 64 }, emin[] = { -126, -1022, -16382 };
        uint64_t m; int e, b = bits[fmt]; *pp = end;
        if (!dec2bin(dig, nd, e10, b, &m, &e)) return encode(mk(neg, 0, 0, false, false), fmt, o);
        if (e < emin[fmt]) { b -= emin[fmt] - e; if (b > 0) dec2bin(dig, nd, e10, b, &m, &e); else if (!b) { m = 1; e = emin[fmt] - bits[fmt] + 1; } else m = 0; }
        while (m && !(m >> 63)) m <<= 1;
        return encode(mk(neg, e, m, false, false), fmt, o);
    }
    return encode(fexpr(pp), fmt, o);
}
