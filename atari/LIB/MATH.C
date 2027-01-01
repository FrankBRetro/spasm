/* The mathematics library. A 68881 or 68882 knows most functions itself; the 68040 and machines without an FPU
 * calculate them here. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <math.h>
#include <stdlib.h>
typedef unsigned long long U; typedef union { double d; U u; } V;
#define SIGN ((U)1 << 63)
#define EXPO(u) ((int)((u) >> 52) & 2047)
extern U _fp_atod(const char *s, const char **end);
double strtod(const char *s, char **end)
{
    V v;
    void (*lock)(int on) = _lib_lock;
    if (lock)
    {
        lock(1);
    }
    v.u = _fp_atod(s, (const char **)end);
    if (lock)
    {
        lock(0);
    }
    return v.d;
}
double atof(const char *s) { return strtod(s, NULL); }
int isnan(double x) { return x != x; }
int isinf(double x) { V v; v.d = x; return (v.u << 1) == (U)0x7ff << 53; }
double fabs(double x) { V v; v.d = x; v.u &= ~SIGN; return v.d; }
double trunc(double x) { V v; int e; v.d = x; e = EXPO(v.u) - 1023; if (e < 0) v.u &= SIGN; else if (e < 52) v.u &= ~(((U)1 << (52 - e)) - 1); return v.d; }
double floor(double x) { double t = trunc(x); return t > x ? t - 1 : t; }
double ceil(double x) { double t = trunc(x); return t < x ? t + 1 : t; }
double round(double x) { double t = trunc(x), d = x - t; return d >= 0.5 ? t + 1 : d <= -0.5 ? t - 1 : t; }
double modf(double x, double *w) { V v, r; *w = trunc(x); if (isinf(x)) r.d = 0; else r.d = x - *w; v.d = x; r.u = (r.u & ~SIGN) | (v.u & SIGN); return r.d; }
double frexp(double x, int *e) { V v; int k; v.d = x; k = EXPO(v.u); *e = 0; if (k == 2047 || !(v.u << 1)) return x; if (!k) { v.d = x * 18014398509481984.0; k = EXPO(v.u) - 54; } *e = k - 1022; v.u = (v.u & ~((U)2047 << 52)) | (U)1022 << 52; return v.d; }
static double two(int e) { V v; v.u = (U)(e + 1023) << 52; return v.d; }        /* 2^e */
double ldexp(double x, int e) {
    int k; double m = frexp(x, &k); if (m == 0 || k == 0 && (isinf(x) || x != x)) return x; k += e;
    if (k > 1024) return m * two(1023) * 4; if (k < -1080) return m * 0.0; if (k < -1021) return m * two(k + 60) * two(-60); return m * 2 * two(k - 1);
}
double fmod(double x, double y) {               /* exact: the remainder of a long division */
    V a, b; U s, m, n; int ea, eb; a.d = x; b.d = y; s = a.u & SIGN; a.u &= ~SIGN; b.u &= ~SIGN;
    if (!b.u || a.u >= (U)0x7ff << 52 || b.u > (U)0x7ff << 52) return (x * y) / (x * y); if (a.u < b.u) return x;
    ea = EXPO(a.u); eb = EXPO(b.u); m = a.u & (((U)1 << 52) - 1); n = b.u & (((U)1 << 52) - 1); if (ea) m |= (U)1 << 52; else ea = 1; if (eb) n |= (U)1 << 52; else eb = 1;
    for (; ea > eb; ea--) { if (m >= n) m -= n; m <<= 1; } if (m >= n) m -= n;
    if (m) { while (!(m >> 52) && ea > 1) { m <<= 1; ea--; } if (m >> 52) m += (U)(ea - 1) << 52; }
    a.u = m | s; return a.d;
}
#if defined(__HAVE_FPU__) && defined(__SPCC86__)
double sqrt(double x) { asm("\tfld\tqword [ebp+8]\n\tfsqrt\n\tfstp\tqword [ebp+8]"); return x; }
#elif defined(__HAVE_FPU__)
double sqrt(double x) { asm("\tfsqrt.d\t8(a6),fp0"); }
#else
/* 15 bits with whole numbers, two of Newton's steps with doubles, and then the last bit is put right: the difference of the squares is small enough for 64 bits */
double sqrt(double x) {
    V v, y; int e; U m, q; unsigned int h, s; long long d; v.d = x;
    if (v.u << 1 == 0 || x != x || v.u == (U)0x7ff << 52) return x; if (v.u >> 63) return (x - x) / (x - x);
    e = EXPO(v.u); m = v.u & (((U)1 << 52) - 1); if (e) m |= (U)1 << 52; else { e = 1; while (!(m >> 52)) { m <<= 1; e--; } }
    e -= 1023; v.u = (m & (((U)1 << 52) - 1)) | (U)(1023 + (e & 1)) << 52; if (e & 1) m <<= 1; e >>= 1;                /* 1 to 4, and its root is 1 to 2 */
    h = (unsigned int)(m >> 24); s = 8192 + (h >> 15); s = (s + h / s) >> 1; s = (s + h / s) >> 1; s = (s + h / s) >> 1;
    y.d = (double)(int)s; y.u -= (U)14 << 52; y.d = y.d + v.d / y.d; y.u -= (U)1 << 52; y.d = y.d + v.d / y.d; y.u -= (U)1 << 52;
    q = y.u >> 52 >= 1024 ? ((U)1 << 53) - 1 : (y.u & (((U)1 << 52) - 1)) | (U)1 << 52; m <<= 52;
    for (;;) { d = (long long)(m - q * q); if (d > (long long)q) q++; else if (d <= -(long long)q) q--; else break; }
    v.u = q + ((U)(e + 1022) << 52); return v.d;
}
#endif
double hypot(double x, double y) { double t; x = fabs(x); y = fabs(y); if (isinf(x) || isinf(y)) return HUGE_VAL; if (x < y) { t = x; x = y; y = t; } if (x == 0) return 0; t = y / x; return x * sqrt(1 + t * t); }

#ifdef __HAVE_68881__
/* in full precision inside, then rounded once to a double */
#define F1(name, op) double name(double x) { asm("\tfmove.l\t#0,fpcr\n\t" op ".d\t8(a6),fp0\n\tfmove.l\t#$80,fpcr\n\tfmove.d\tfp0,8(a6)\n\tfmove.d\t8(a6),fp0"); }
F1(sin, "fsin") F1(cos, "fcos") F1(tan, "ftan") F1(asin, "fasin") F1(acos, "facos") F1(atan, "fatan") F1(sinh, "fsinh") F1(cosh, "fcosh") F1(tanh, "ftanh")
F1(exp, "fetox") F1(log, "flogn") F1(log10, "flog10") F1(log2, "flog2")
static double powpos(double x, double y) { asm("\tfmove.l\t#0,fpcr\n\tflog2.d\t8(a6),fp0\n\tfmul.d\t16(a6),fp0\n\tftwotox.x\tfp0\n\tfmove.l\t#$80,fpcr\n\tfmove.d\tfp0,8(a6)\n\tfmove.d\t8(a6),fp0"); }
#else
/* x = n * pi/2 + the result, |result| <= pi/4; good to |x| of a million or so */
static double reduce(double x, int *n) {
    double k = floor(x * 0.63661977236758134308 + 0.5), r, w; *n = (int)(k - 4 * floor(k * 0.25));
    r = x - k * 1.57079632673412561417; w = k * 6.07710050630396597660e-11; x = r - w; w = k * 2.02226624879595063154e-21 - ((r - x) - w); return x - w;
}
static double series(double z, const double *c, int n) { double s = c[0]; int i; for (i = 1; i < n; i++) s = s * z + c[i]; return s; }
static const double sc[] = { 1.0/355687428096000.0, -1.0/1307674368000.0, 1.0/6227020800.0, -1.0/39916800.0, 1.0/362880.0, -1.0/5040.0, 1.0/120.0, -1.0/6.0 };
static const double cc[] = { 1.0/20922789888000.0, -1.0/87178291200.0, 1.0/479001600.0, -1.0/3628800.0, 1.0/40320.0, -1.0/720.0, 1.0/24.0 };
static double ksin(double x) { double z = x * x; return x + x * z * series(z, sc, 8); }
static double kcos(double x) { double z = x * x, h = 0.5 * z, w = 1 - h; return w + ((1 - w) - h + z * z * series(z, cc, 7)); }
static double quadrant(double x, int add) { int n; if (isinf(x) || x != x) return x - x; x = reduce(x, &n); n += add; x = n & 1 ? kcos(x) : ksin(x); return n & 2 ? -x : x; }
double sin(double x) { return fabs(x) < 1e-8 ? x : quadrant(x, 0); }
double cos(double x) { return quadrant(x, 1); }
double tan(double x) { int n; double s, c; if (isinf(x) || x != x) return x - x; if (fabs(x) < 1e-8) return x; x = reduce(x, &n); s = ksin(x); c = kcos(x); return n & 1 ? -c / s : s / c; }
static const double ac[] = { 1.0/21, -1.0/19, 1.0/17, -1.0/15, 1.0/13, -1.0/11, 1.0/9, -1.0/7, 1.0/5, -1.0/3 };
double atan(double x) {                         /* atan x = atan c + atan((x - c) / (1 + x c)) for the nearest c = k/8 */
    static const double at[] = { 0, 0.12435499454676143503, 0.24497866312686415417, 0.35877067027057222040, 0.46364760900080611621, 0.55859931534356243597, 0.64350110879328438680, 0.71882999962162450542, 0.78539816339744830962 };
    double y = fabs(x), z; int k, inv = y > 1; if (x != x) return x; if (y < 1e-8) return x; if (inv) y = 1 / y;
    k = (int)(y * 8 + 0.5); if (k) y = (y - k * 0.125) / (1 + y * k * 0.125); z = y * y; y = at[k] + (y + y * z * series(z, ac, 10));
    if (inv) y = M_PI_2 - (y - 6.12323399573676603587e-17); return x < 0 ? -y : y;
}
double asin(double x) { if (fabs(x) > 1) return (x - x) / (x - x); return fabs(x) < 1e-8 ? x : fabs(x) == 1 ? x * M_PI_2 : atan(x / sqrt((1 - x) * (1 + x))); }
double acos(double x) { if (fabs(x) > 1) return (x - x) / (x - x); return 2 * atan2(sqrt(1 - x), sqrt(1 + x)); }
static const double ec[] = { 1.0/87178291200.0, 1.0/6227020800.0, 1.0/479001600.0, 1.0/39916800.0, 1.0/3628800.0, 1.0/362880.0, 1.0/40320.0, 1.0/5040.0, 1.0/720.0, 1.0/120.0, 1.0/24.0, 1.0/6.0, 0.5 };
#define LN2H 6.93147180369123816490e-01
#define LN2L 1.90821492927058770002e-10
static double expm(double a, double b) { double r = a + b, t = (a - r) + b; return r + (t + r * r * series(r, ec, 13)); }     /* e^(a + b) - 1 for small a, tiny b */
static double exp2part(double x, double t) { double k; if (x != x) return x; if (x > 710) return HUGE_VAL; if (x < -746) return 0; k = floor(x * 1.44269504088896340736 + 0.5); return ldexp(1 + expm(x - k * LN2H, t - k * LN2L), (int)k); }
double exp(double x) { return exp2part(x, 0); }
static const double lc[] = { 2.0/21, 2.0/19, 2.0/17, 2.0/15, 2.0/13, 2.0/11, 2.0/9, 2.0/7, 2.0/5, 2.0/3 };
/* log x as a number and a small rest: about 20 bits more than a double, which pow needs */
static double head(double x) { V v; v.d = x; v.u &= ~(U)0x7ffffff; return v.d; }
static double log2part(double x, double *rest) {
    int e; double m = frexp(x, &e), f, d, s, sh, sl, z, h, l, a, b, k; if (m < 0.70710678118654752440) { m *= 2; e--; }
    f = m - 1; d = m + 1; s = f / d; sh = head(s); a = head(d); b = m - (a - 1); sl = ((f - sh * a) - sh * b) / d; z = s * s;       /* s = sh + sl */
    k = e; h = 2 * sh; l = 2 * sl + s * z * series(z, lc, 10) + k * LN2L; a = k * LN2H; b = a + h; l += fabs(a) >= fabs(h) ? (a - b) + h : (h - b) + a; h = b + l; *rest = (b - h) + l; return h;
}
double log(double x) { double r, h; if (x != x || x == HUGE_VAL) return x; if (x == 0) return -HUGE_VAL; if (x < 0) return (x - x) / (x - x); h = log2part(x, &r); return h + r; }
double log10(double x) { double r, h, a; if (!(x > 0) || x == HUGE_VAL) return log(x); h = log2part(x, &r); a = head(h); return a * 0.43429448190325176116 + ((h - a) + r) * 0.43429448190325182765 + a * 0.0; }
double log2(double x) { int e; double r, h, m; if (!(x > 0) || x == HUGE_VAL) return log(x); m = frexp(x, &e); if (m < 0.70710678118654752440) { m *= 2; e--; } h = log2part(m, &r); return e + (h + r) * 1.44269504088896340736; }
static double powpos(double x, double y) { double r, h = log2part(x, &r), yh = head(y), hh = head(h), p = y * h, t = ((yh * hh - p) + yh * (h - hh) + (y - yh) * hh) + (y - yh) * (h - hh) + y * r; return exp2part(p, t); }
double sinh(double x) { double y = fabs(x), e; if (y < 0.3) { e = x * x; return x + x * e * (1.0/6 + e * (1.0/120 + e * (1.0/5040 + e * (1.0/362880 + e * (1.0/39916800 + e / 6227020800.0))))); } if (y > 709) { e = exp(y / 2); e = e / 2 * e; } else { e = exp(y); e = (e - 1 / e) / 2; } return x < 0 ? -e : e; }
double cosh(double x) { double e; x = fabs(x); if (x > 709) { e = exp(x / 2); return e / 2 * e; } e = exp(x); return (e + 1 / e) / 2; }
double tanh(double x) { double y = fabs(x), e; if (y < 0.3) return sinh(x) / cosh(x); if (y > 20) e = 1; else { e = exp(2 * y); e = 1 - 2 / (e + 1); } return x != x ? x : x < 0 ? -e : e; }
#endif
double atan2(double y, double x) {
    V a, b; double r; a.d = y; b.d = x; if (x != x || y != y) return x + y;
    if (y == 0) return b.u >> 63 ? (a.u >> 63 ? -M_PI : M_PI) : y; if (x == 0) return y > 0 ? M_PI_2 : -M_PI_2;
    if (isinf(x)) { if (isinf(y)) r = x > 0 ? M_PI_2 / 2 : 3 * (M_PI_2 / 2); else r = x > 0 ? 0 : M_PI; } else if (isinf(y)) r = M_PI_2; else { r = atan(fabs(y / x)); if (x < 0) r = M_PI - (r - 1.22464679914735317723e-16); }
    return y < 0 ? -r : r;
}
double pow(double x, double y) {
    int odd = 0, whole; double r; V v; v.d = x;
    if (y == 0 || x == 1) return 1; if (x != x || y != y) return x + y;
    whole = trunc(y) == y; if (whole && fabs(y) < 9007199254740992.0) odd = fmod(y, 2) != 0;
    if (x == 0) { r = y > 0 ? 0 : HUGE_VAL; return odd && v.u >> 63 ? -r : r; }
    if (isinf(y)) { r = fabs(x); return r == 1 ? 1 : (r > 1) == (y > 0) ? HUGE_VAL : 0; }
    if (isinf(x)) { r = y > 0 ? HUGE_VAL : 0; return odd && x < 0 ? -r : r; }
    if (x < 0 && !whole) return (x - x) / (x - x);
    r = powpos(fabs(x), y); return odd && x < 0 ? -r : r;
}
