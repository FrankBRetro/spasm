/* the part of the BASIC library whose results are fractions. An FPU returns those in another way, so with one this file
 * is compiled again instead of using basfp.lib. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <basic.h>
double b_val(const char *s) {
    if (!s) return 0; while (*s == ' ') s++;
    if (*s == '&' || *s == '$' || *s == '%') return b_vali(s);
    return atof(s);
}
double b_nzd(double v) { if (v == 0) b_error("division by zero"); return v; }
double b_pow(double a, double b) {              /* whole powers exactly */
    if (b >= 0 && b <= 64 && b == floor(b)) { int n = (int)b; double r = 1; while (n) { if (n & 1) r *= a; a *= a; n >>= 1; } return r; }
    if (a == 0 && b < 0) b_error("division by zero"); if (a < 0 && b != floor(b)) b_error("^: a number below zero has no such power"); return pow(a, b);
}
double b_sqr(double x) { if (x < 0) b_error("SQR of a number below zero"); return sqrt(x); }
double b_log(double x) { if (x <= 0) b_error("LOG needs a number above zero"); return log(x); }
double b_log10(double x) { if (x <= 0) b_error("LOG10 needs a number above zero"); return log10(x); }
double b_frac(double x) { return x - trunc(x); }
double b_deg(double x) { return x * (180 / M_PI); }
double b_rad(double x) { return x * (M_PI / 180); }
double b_round(double x, int d) { double f = 1; int i; for (i = d < 0 ? -d : d; i; i--) f *= 10; return d < 0 ? round(x / f) * f : round(x * f) / f; }
int b_cint(double x) { return (int)round(x); }
double b_maxd(double a, double b) { return a > b ? a : b; }
double b_mind(double a, double b) { return a < b ? a : b; }
double b_rnd(void) { return (b_step() >> 1) / 2147483648.0; }
