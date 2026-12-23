/* Decimal to double and back, exactly rounded, with whole numbers only. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef FPC_API
#define FPC_API
typedef unsigned long long FP; typedef unsigned int FU;
#endif
#define LIMBS 100                               /* of 16 bits, lowest first */
typedef struct { unsigned short w[LIMBS]; int n; } Big;
static void big_mul(Big *b, FU m, FU add) { int i; for (i = 0; i < b->n; i++) { add += (FU)b->w[i] * m; b->w[i] = add; add >>= 16; } while (add && b->n < LIMBS) { b->w[b->n++] = add; add >>= 16; } }
static FU big_div(Big *b, FU d) { FU r = 0; int i; for (i = b->n - 1; i >= 0; i--) { r = r << 16 | b->w[i]; b->w[i] = r / d; r %= d; } while (b->n && !b->w[b->n-1]) b->n--; return r; }
static void big_shl(Big *b, int k) { int i, q = k >> 4; k &= 15; if (!b->n) return; if (q) { for (i = b->n - 1; i >= 0; i--) b->w[i+q] = b->w[i]; for (i = 0; i < q; i++) b->w[i] = 0; b->n += q; } if (k) big_mul(b, (FU)1 << k, 0); }
static int big_bits(const Big *b) { int k; FU v; if (!b->n) return 0; k = (b->n - 1) * 16; for (v = b->w[b->n-1]; v; v >>= 1) k++; return k; }
static int big_cmp(const Big *a, const Big *b) { int i; if (a->n != b->n) return a->n < b->n ? -1 : 1; for (i = a->n - 1; i >= 0; i--) if (a->w[i] != b->w[i]) return a->w[i] < b->w[i] ? -1 : 1; return 0; }
static void big_sub(Big *a, const Big *b) { int i; FU c = 0, t; for (i = 0; i < a->n; i++) { t = (FU)a->w[i] - (i < b->n ? b->w[i] : 0) - c; a->w[i] = t; c = t >> 31; } while (a->n && !a->w[a->n-1]) a->n--; }
static void big_ten(Big *b, int k) { for (; k >= 4; k -= 4) big_mul(b, 10000, 0); while (k-- > 0) big_mul(b, 10, 0); }

/* a number at s; *end: behind it (s if there is none) */
FPC_API FP _fp_atod(const char *s, const char **end) {
    static Big num, den; const char *p = s, *q; int neg = 0, any = 0, exp10 = 0, nd = 0, dot = 0, more = 0, i, k, e; FP m = 0, r;
    while (*p == ' ' || (*p >= 9 && *p <= 13)) p++;
    if (*p == '-' || *p == '+') neg = *p++ == '-';
    num.n = 0;
    for (;; p++) {
        if (*p == '.' && !dot) { dot = 1; continue; } if (*p < '0' || *p > '9') break; any = 1;
        if (nd < 60) { if (nd || *p != '0') { nd++; big_mul(&num, 10, *p - '0'); } if (dot) exp10--; } else { if (*p != '0') more = 1; if (!dot) exp10++; }
    }
    if (!any) { if (end) *end = s; return 0; }
    if (*p == 'e' || *p == 'E') { q = p + 1; i = 0; k = *q == '-'; if (*q == '-' || *q == '+') q++; if (*q >= '0' && *q <= '9') { for (; *q >= '0' && *q <= '9'; q++) if (i < 20000) i = i * 10 + *q - '0'; exp10 += k ? -i : i; p = q; } }
    if (end) *end = p;
    if (more) { big_mul(&num, 10, 1); exp10--; }
    if (!num.n || nd + exp10 < -330) return (FP)neg << 63;
    if (nd + exp10 > 320) return (FP)neg << 63 | (FP)0x7ff << 52;
    den.w[0] = 1; den.n = 1; if (exp10 >= 0) big_ten(&num, exp10); else big_ten(&den, -exp10);
    /* 1 <= num / den < 2, then its bits one by one: as many as there is room for */
    e = big_bits(&num) - big_bits(&den); if (e >= 0) big_shl(&den, e); else big_shl(&num, -e); if (big_cmp(&num, &den) < 0) { big_mul(&num, 2, 0); e--; }
    k = e < -1022 ? 53 + e + 1022 : 53; if (k < 0) return (FP)neg << 63;
    for (i = 0; i < k; i++) { m <<= 1; if (big_cmp(&num, &den) >= 0) { big_sub(&num, &den); m |= 1; } big_mul(&num, 2, 0); }
    i = big_cmp(&num, &den); if (i > 0 || (!i && (m & 1))) { if (i || num.n) m++; } else if (!i && 0) m++;
    if (e < -1022) r = m; else if (e > 1023) r = (FP)0x7ff << 52; else r = ((FP)(FU)(e + 1022) << 52) + m;
    return (FP)neg << 63 | r;
}
/* the decimal digits of a finite number that is not negative. mode 'e': n digits in all; 'f': n digits after the point.
 * b gets the digits without leading zeros, *point where the point is (0.b * 10^point). Returns how many digits. */
FPC_API int _fp_digits(FP a, int mode, int n, char *b, int *point) {
    static Big in, fr; int e = (int)((FU)(a >> 32) >> 20 & 0x7ff), i, k = 0, pt = 0, want, fbits, up; FP m = a & (((FP)1 << 52) - 1); FU r;
    if (e) m |= (FP)1 << 52; else e = 1; e -= 1075; *point = 0; if (!m) return 0;
    in.n = fr.n = 0; for (i = 0; i < 4; i++) { in.w[i] = m; m >>= 16; } in.n = 4; while (!in.w[in.n-1]) in.n--;
    if (e >= 0) { big_shl(&in, e); fbits = 0; }
    else {                                      /* the fraction: fr / 2^(16 * fbits) */
        fbits = (-e + 15) >> 4; big_shl(&in, fbits * 16 + e); fr = in; if (fr.n > fbits) fr.n = fbits; while (fr.n && !fr.w[fr.n-1]) fr.n--;
        if (in.n > fbits) { for (i = fbits; i < in.n; i++) in.w[i-fbits] = in.w[i]; in.n -= fbits; } else in.n = 0;
    }
    { static char t[320]; int c = 0, j; while (in.n) { r = big_div(&in, 10000); for (j = 0; j < 4; j++) { t[c++] = '0' + r % 10; r /= 10; } } while (c && t[c-1] == '0') c--; pt = c; want = mode == 'f' ? pt + n : n; while (c) b[k++] = t[--c]; }
    if (k > want) { up = want >= 0 ? b[want] - '5' : -1; if (!up) { for (i = want + 1; i < k; i++) if (b[i] != '0') up = 1; if (fr.n) up = 1; } k = want < 0 ? 0 : want; }
    else {
        while (k < want || (mode == 'f' && !k && pt > -n) || (mode != 'f' && !k)) {
            if (!fr.n) break; big_mul(&fr, 10, 0); r = 0; if (fr.n > fbits) { r = fr.w[fbits]; fr.n = fbits; } while (fr.n && !fr.w[fr.n-1]) fr.n--;
            if (!k && !r) { pt--; if (mode == 'f') { want--; if (pt <= -n) break; } continue; } b[k++] = '0' + r;
        }
        up = -1; if (fr.n) { big_mul(&fr, 2, 0); if (fr.n > fbits) { fr.n = fbits; while (fr.n && !fr.w[fr.n-1]) fr.n--; up = fr.n ? 1 : 0; } }
    }
    if (up > 0 || (!up && k && (b[k-1] & 1))) { for (i = k - 1; i >= 0 && b[i] == '9'; i--) b[i] = '0'; if (i >= 0) b[i]++; else { for (i = k; i > 0; i--) b[i] = b[i-1]; b[0] = '1'; pt++; if (mode == 'f' || !k) k++; } }
    *point = pt; return k;
}
/* what printf shows for %e, %f and %g (conv), without a sign */
FPC_API char *_fp_format(FP a, int conv, int prec, int alt) {
    static char d[830], o[860]; char *p = o; int g = 0, k, pt, x, i, up = conv < 'a'; if (up) conv += 32;
    if (((FU)(a >> 32) >> 20 & 0x7ff) == 0x7ff) { k = a << 12 ? 3 : 0; for (i = 0; i < 3; i++) o[i] = "infnan"[k+i] - (up ? 32 : 0); o[3] = 0; return o; }
    if (prec > 500) prec = 500;
    if (conv == 'g') { if (!prec) prec = 1; g = prec; k = _fp_digits(a, 'e', prec, d, &pt); x = k ? pt - 1 : 0; if (x < -4 || x >= g) { conv = 'e'; prec = g - 1; } else { conv = 'f'; prec = g - 1 - x; } }
    else { k = _fp_digits(a, conv, conv == 'e' ? prec + 1 : prec, d, &pt); x = k ? pt - 1 : 0; }
    if (g && !alt) { while (k && d[k-1] == '0') k--; i = conv == 'e' ? k - 1 : k - pt; if (prec > i) prec = i < 0 || !k ? 0 : i; }
    if (conv == 'e') { *p++ = k ? d[0] : '0'; if (prec || alt) *p++ = '.'; for (i = 1; i <= prec; i++) *p++ = i < k ? d[i] : '0'; *p++ = up ? 'E' : 'e'; *p++ = x < 0 ? '-' : '+'; if (x < 0) x = -x; if (x >= 100) *p++ = '0' + x / 100; *p++ = '0' + x / 10 % 10; *p++ = '0' + x % 10; }
    else { if (!k || pt <= 0) *p++ = '0'; else for (i = 0; i < pt; i++) *p++ = i < k ? d[i] : '0'; if (prec || alt) *p++ = '.'; for (i = 0; i < prec; i++) { x = pt + i; *p++ = k && x >= 0 && x < k ? d[x] : '0'; } }
    *p = 0; return o;
}
