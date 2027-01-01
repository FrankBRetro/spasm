/* Floating point with whole numbers only: doubles as 64-bit patterns, correctly rounded (to nearest, ties to even).
 * spcc works out constants with it; programs for machines without an FPU calculate with it.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef FP_API
#define FP_API
#endif
#if defined(__SPCC__) && !defined(__SPCC86__)
/* on an Atari fpfast.s has the usual cases of these, and calls them for the others */
#define _fp_add _fp_add_c
#define _fp_sub _fp_sub_c
#define _fp_mul _fp_mul_c
#define _fp_div _fp_div_c
#define _fp_cmpl _fp_cmpl_c
#define _fp_cmpg _fp_cmpg_c
#endif
typedef unsigned long long FP; typedef unsigned int FU;
#define FP_SIGN ((FP)1 << 63)
#define FP_INF ((FP)0x7ff << 52)
#define FP_QNAN ((FP)0xfff << 51)
#define FP_EXP(a) ((int)((FU)((a) >> 32) >> 20) & 0x7ff)
#define FP_ISNAN(a) (((a) & ~FP_SIGN) > FP_INF)

/* m / 2^62 * 2^(e - 1023); the lowest bit of m stands for everything below it too */
static FP fp_pack(int neg, int e, FP m) {
    FU hi, rest; FP r;
    if (!m) return neg ? FP_SIGN : 0;
    hi = m >> 32; if (hi >> 31) { m = m >> 1 | (m & 1); e++; } else { if (!hi) { m <<= 31; e -= 31; hi = m >> 32; } while (!(hi >> 22)) { m <<= 8; e -= 8; hi = m >> 32; } while (!(hi >> 30)) { m <<= 1; e--; hi = m >> 32; } }
    if (e >= 0x7ff) return FP_INF | (neg ? FP_SIGN : 0);
    if (e <= 0) { int n = 1 - e; if (n > 63) m = 1; else m = m >> n | ((m << (64 - n)) != 0); e = 0; }
    rest = (FU)m & 1023; r = m >> 10; if (rest > 512 || (rest == 512 && (r & 1))) r++;
    if (e) r += (FP)(FU)(e - 1) << 52;
    return neg ? r | FP_SIGN : r;
}
/* the mantissa with its leading bit at 52, the exponent to *e */
static FP fp_mant(FP a, int *e) { FP m = a & (((FP)1 << 52) - 1); int x = FP_EXP(a); if (x) m |= (FP)1 << 52; else { x = 1; while (!(m >> 52)) { m <<= 1; x--; } } *e = x; return m; }

FP_API FP _fp_add(FP a, FP b) {
    int ea, eb, neg, d; FP x = a & ~FP_SIGN, y = b & ~FP_SIGN, t;
    if (x < y) { t = a; a = b; b = t; t = x; x = y; y = t; }
    if (x >= FP_INF) return x > FP_INF ? a : y == FP_INF && a != b ? FP_QNAN : a;
    if (!y) return x ? a : a & b;
    neg = (int)(a >> 63); x = fp_mant(x, &ea) << 9; y = fp_mant(y, &eb) << 9; d = ea - eb;
    if (d > 62) y = 1; else if (d) y = y >> d | ((y << (64 - d)) != 0);
    if ((a ^ b) >> 63) { x -= y; if (!x) return 0; } else x += y;
    return fp_pack(neg, ea + 1, x);
}
FP_API FP _fp_sub(FP a, FP b) { return FP_ISNAN(b) ? b : _fp_add(a, b ^ FP_SIGN); }
FP_API FP _fp_mul(FP a, FP b) {
    int ea, eb; FP sign = (a ^ b) & FP_SIGN, x = a & ~FP_SIGN, y = b & ~FP_SIGN, p, q, r; FU xh, xl, yh, yl;
    if (x >= FP_INF || y >= FP_INF) return x > FP_INF ? a : y > FP_INF ? b : !x || !y ? FP_QNAN : FP_INF | sign;
    if (!x || !y) return sign;
    x = fp_mant(x, &ea) << 10; y = fp_mant(y, &eb) << 11; xh = x >> 32; xl = x; yh = y >> 32; yl = y;
    p = (FP)xh * yh; q = (FP)xh * yl; r = (FP)xl * yh; q += ((FP)xl * yl) >> 32 | (((FU)((FP)xl * yl)) != 0); r += (FU)q; p += (q >> 32) + (r >> 32);
    return fp_pack(sign != 0, ea + eb - 1022, p | ((FU)r != 0));
}
FP_API FP _fp_div(FP a, FP b) {
    int ea, eb, i, k; FP sign = (a ^ b) & FP_SIGN, x = a & ~FP_SIGN, y = b & ~FP_SIGN; FU q[2];
    if (x > FP_INF) return a; if (y > FP_INF) return b;
    if (x == FP_INF) return y == FP_INF ? FP_QNAN : FP_INF | sign;
    if (y == FP_INF) return sign;
    if (!y) return x ? FP_INF | sign : FP_QNAN;
    if (!x) return sign;
    x = fp_mant(x, &ea); y = fp_mant(y, &eb);
    for (k = 0; k < 2; k++) { FU w = 0; for (i = 0; i < 28; i++) { w <<= 1; if (x >= y) { x -= y; w |= 1; } x <<= 1; } q[k] = w; }       /* 56 bits, two halves */
    return fp_pack(sign != 0, ea - eb + 1023, ((FP)q[0] << 28 | q[1]) << 7 | (x != 0));
}
/* -1, 0, 1; if one is not a number: 1 or -1, so that every comparison but != is false */
static int fp_order(FP a, FP b, int nan) { if (FP_ISNAN(a) || FP_ISNAN(b)) return nan; if (a == b || !((a | b) << 1)) return 0; if ((a ^ b) >> 63) return a >> 63 ? -1 : 1; return (a < b) != (int)(a >> 63) ? -1 : 1; }
#if defined(__SPCC86__) && defined(__HAVE_FPU__)
int _fp_cmpl(FP a, FP b) { int r; asm("\tfld\tqword [ebp+16]\n\tfld\tqword [ebp+8]\n\tfcompp\n\tfnstsw\tax\n\tsahf\n\tmov\teax, 1\n\tjp\t.end\n\tmov\teax, 0\n\tje\t.end\n\tmov\teax, 1\n\tja\t.end\n\tmov\teax, -1\n.end:\tmov\t[ebp-4], eax"); return r; }
int _fp_cmpg(FP a, FP b) { int r; asm("\tfld\tqword [ebp+16]\n\tfld\tqword [ebp+8]\n\tfcompp\n\tfnstsw\tax\n\tsahf\n\tmov\teax, -1\n\tjp\t.end\n\tmov\teax, 0\n\tje\t.end\n\tmov\teax, 1\n\tja\t.end\n\tmov\teax, -1\n.end:\tmov\t[ebp-4], eax"); return r; }
#else
FP_API int _fp_cmpl(FP a, FP b) { return fp_order(a, b, 1); }
FP_API int _fp_cmpg(FP a, FP b) { return fp_order(a, b, -1); }
#endif

FP_API FP _fp_ull2d(FP v) { return fp_pack(0, 1023 + 62, v); }
FP_API FP _fp_ll2d(FP v) { return v >> 63 ? fp_pack(1, 1023 + 62, 0 - v) : fp_pack(0, 1023 + 62, v); }
FP_API FP _fp_ul2d(FU v) { return fp_pack(0, 1023 + 62, v); }
FP_API FP _fp_l2d(FU v) { return v >> 31 ? fp_pack(1, 1023 + 62, (FU)(0 - v)) : fp_pack(0, 1023 + 62, v); }
FP_API FP _fp_d2ll(FP a) {                      /* towards zero; what does not fit gives the largest */
    int e = FP_EXP(a) - 1075; FP m = (a & (((FP)1 << 52) - 1)) | (FP)1 << 52;
    if (e <= -53) return 0; if (e > 11) return a >> 63 ? FP_SIGN : ~(FP)0 >> 1;
    m = e < 0 ? m >> -e : m << e; return a >> 63 ? 0 - m : m;
}
FP_API FP _fp_d2ull(FP a) { int e = FP_EXP(a) - 1075; if (e != 11 || a >> 63) return _fp_d2ll(a); return ((a & (((FP)1 << 52) - 1)) | (FP)1 << 52) << 11; }
FP_API FU _fp_d2l(FP a) { int e = FP_EXP(a) - 1023; FU m; if (e < 0) return 0; if (e > 31) return a >> 63 ? (FU)1 << 31 : ((FU)1 << 31) - 1; m = (FU)(a >> 21) | (FU)1 << 31; m >>= 31 - e; return a >> 63 ? 0 - m : m; }
FP_API FP _fp_s2d(FU s) {
    FP sign = (FP)(s >> 31) << 63; int e = s >> 23 & 255; FU m = s & 0x7fffff;
    if (e == 255) return sign | FP_INF | (FP)m << 29; if (!e) return m ? sign | fp_pack(0, 1023 - 126 + 39, (FP)m) : sign;
    return sign | (FP)((FU)(e + 896) << 20 | m >> 3) << 32 | m << 29;
}
FP_API FU _fp_d2s(FP a) {
    FU sign = (FU)(a >> 32) & (FU)1 << 31, m, rest; int e = FP_EXP(a) - 896, n; FP x = a & (((FP)1 << 52) - 1);
    if (e == 0x7ff - 896) return sign | 0x7f800000 | (x ? 0x400000 | (FU)(x >> 29) : 0);
    if (e >= 255) return sign | 0x7f800000; if (e < -24) return sign;
    m = (FU)(x >> 22) | (((FU)x & 0x3fffff) != 0); m |= (FU)1 << 30;       /* 1 bit, 23 bits, 7 more; the last one for all below */
    if (e <= 0) { n = 1 - e; m = m >> n | ((m << (32 - n)) != 0); e = 0; }
    rest = m & 127; m >>= 7; if (rest > 64 || (rest == 64 && (m & 1))) m++;
    return sign | (e ? ((FU)(e - 1) << 23) + m : m);
}
