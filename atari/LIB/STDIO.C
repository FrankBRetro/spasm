#if defined(__MSDOS__) && !defined(__SPRINT__)
#define FILES 5                                 /* the first handle of a file; those below are devices, or what they were sent to */
#else
#define FILES 6
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <tos.h>
void _exit(int code);
FILE _stdin = { 0, 0, 0, 1, 0, 0, 0, -1 }, _stdout = { 1, 0, 0, 1, 0, 0, 0, -1 }, _stderr = { 1, 0, 0, 1, 0, 0, 0, -1 };
#define MAXF 16
static FILE *files[MAXF];
static int put_out(FILE *f) { long n = f->n; f->n = 0; if (n && Fwrite(f->h, n, f->buf) != n) { f->err = 1; return EOF; } return 0; }
static void to_mode(FILE *f, int m) {
    if (f->mode == m) return;
    if (f->mode == 2) put_out(f);
    if (f->mode == 1 && f->pos < f->n && f->h >= FILES) Fseek(f->pos - f->n, f->h, 1);
    f->mode = m; f->n = f->pos = 0;
}
int fflush(FILE *f) { int i; if (!f) { fflush(stdout); for (i = 0; i < MAXF; i++) if (files[i]) fflush(files[i]); return 0; } return f->mode == 2 ? put_out(f) : 0; }
FILE *fopen(const char *name, const char *mode) {
    long h; FILE *f; int i, plus = strchr(mode, '+') != NULL;
    for (i = 0; i < MAXF && files[i]; i++) ;
    if (i == MAXF) return NULL;
    if (*mode == 'w') h = Fcreate(name, 0); else { h = Fopen(name, *mode == 'a' || plus ? 2 : 0); if (h < 0 && *mode == 'a') h = Fcreate(name, 0); }
    if (h < 0) return NULL;
    f = malloc(sizeof(FILE)); if (!f) { Fclose(h); return NULL; }
    f->h = h; f->n = f->pos = 0; f->open = 1; f->mode = f->eof = f->err = 0; f->back = -1;
    if (_lib_lock)
    {
        _lib_lock(1);                           /* another thread may have taken this place */
        for (i = 0; i < MAXF && files[i]; i++)
        {
            ;
        }
    }
    if (i < MAXF)
    {
        files[i] = f;
    }
    if (_lib_lock)
    {
        _lib_lock(0);
    }
    if (i == MAXF)
    {
        Fclose(h);
        free(f);
        return NULL;
    }
    if (*mode == 'a') Fseek(0, h, 2);
    return f;
}
int fclose(FILE *f) { int i, r = fflush(f); if (Fclose(f->h) < 0) r = EOF; for (i = 0; i < MAXF; i++) if (files[i] == f) { files[i] = NULL; free(f); } return r; }
void exit(int code) { fflush(NULL); _exit(code); }
#ifdef __SPRINT__
static int terminal(int h)
{
    short g[3];
    return Fcntl(h, (long)g, 0x5400) >= 0;      /* TIOCGETP */
}
#endif
int fgetc(FILE *f) {
    int c;
    if (f->back >= 0) { c = f->back; f->back = -1; return c; }
    to_mode(f, 1);
    if (f->pos >= f->n) {
        long n; if (f == stdin) fflush(stdout);
        n = Fread(f->h, BUFSIZ - 2, f->buf); if (n < 0) { f->err = 1; n = 0; }
#ifdef __SPRINT__                               /* a line of a terminal may lack its end, a pipe or a file has all it needs, and nothing is the end there */
        if (f == stdin && n > 0 && f->buf[n - 1] != '\n' && terminal(f->h))
        {
            f->buf[n++] = '\n';
        }
#else
        if (f == stdin && n >= 0) f->buf[n++] = '\n';            /* the console gives a line without its end */
#endif
        f->n = n; f->pos = 0; if (!n) { f->eof = 1; return EOF; }
    }
    return (unsigned char)f->buf[f->pos++];
}
int getc(FILE *f) { return fgetc(f); }
int getchar(void) { return fgetc(stdin); }
int ungetc(int c, FILE *f) { f->back = c; f->eof = 0; return c; }
int fputc(int c, FILE *f) {
    to_mode(f, 2);
    if (c == '\n' && f->h < FILES) fputc('\r', f);                  /* the console wants CR LF */
    f->buf[f->n++] = c; if (f->n == BUFSIZ || (c == '\n' && f->h < FILES) || f == stderr) if (put_out(f)) return EOF;
    return (unsigned char)c;
}
int putc(int c, FILE *f) { return fputc(c, f); }
int putchar(int c) { return fputc(c, stdout); }
int fputs(const char *s, FILE *f) { while (*s) if (fputc(*s++, f) == EOF) return EOF; return 0; }
int puts(const char *s) { fputs(s, stdout); return putchar('\n'); }
char *fgets(char *s, int n, FILE *f) { char *p = s; int c; while (n > 1 && (c = fgetc(f)) != EOF) { *p++ = c; n--; if (c == '\n') break; } if (p == s) return NULL; *p = 0; return s; }
size_t fread(void *p, size_t size, size_t n, FILE *f) {
    char *b = p; size_t want = size * n, got = 0; int c;
    while (got < want) { if (want - got >= BUFSIZ && f->back < 0 && (f->mode != 1 || f->pos >= f->n) && f->h >= FILES) { long r; to_mode(f, 1); r = Fread(f->h, want - got, b + got); if (r <= 0) { f->eof = 1; break; } got += r; continue; } if ((c = fgetc(f)) == EOF) break; b[got++] = c; }
    return size ? got / size : 0;
}
size_t fwrite(const void *p, size_t size, size_t n, FILE *f) {
    const char *b = p; size_t want = size * n, i;
    if (f->h >= FILES && want >= BUFSIZ) { to_mode(f, 2); if (put_out(f)) return 0; return Fwrite(f->h, want, p) == want ? n : 0; }
    if (f->h >= FILES && f != stderr)                /* a file: whole pieces */
    {
        to_mode(f, 2);
        for (i = 0; i < want; )
        {
            size_t k = BUFSIZ - f->n;
            if (k > want - i) k = want - i;
            memcpy(f->buf + f->n, b + i, k); f->n += k; i += k;
            if (f->n == BUFSIZ && put_out(f)) break;
        }
        return size ? i / size : 0;
    }
    for (i = 0; i < want; i++) if (fputc(b[i], f) == EOF) break;
    return size ? i / size : 0;
}
int fseek(FILE *f, long off, int how) { if (how == SEEK_CUR) { off += ftell(f); how = SEEK_SET; } to_mode(f, 0); f->back = -1; f->eof = 0; return Fseek(off, f->h, how) < 0 ? -1 : 0; }
long ftell(FILE *f) { long p = Fseek(0, f->h, 1); if (p < 0) return -1; if (f->mode == 2) p += f->n; if (f->mode == 1) p -= f->n - f->pos; return f->back >= 0 ? p - 1 : p; }
void rewind(FILE *f) { fseek(f, 0, SEEK_SET); f->err = 0; }
int feof(FILE *f) { return f->eof; }
int ferror(FILE *f) { return f->err; }
int remove(const char *n) { return Fdelete(n) < 0 ? -1 : 0; }
int rename(const char *a, const char *b) { return Frename(0, a, b) < 0 ? -1 : 0; }
void perror(const char *s) { fputs(s, stderr); fputs(": error\n", stderr); }

typedef unsigned long long big;
extern char *(*_fp_hook)(big a, int conv, int prec, int alt);       /* spcc fills it in for programs with float or double */
/* one printf for all: to a file, or to a string with a limit */
typedef struct Out { FILE *f; char *s; size_t max; int n; } Out;
static void put(Out *o, int c) { if (o->f) fputc(c, o->f); else if ((size_t)(o->n + 1) < o->max) o->s[o->n] = c; o->n++; }
#define NEXT (ll > 1 ? va_arg(ap, unsigned long long) : va_arg(ap, unsigned long))
static void format(Out *o, const char *p, va_list ap) {
    char b[34]; const char *s; int width, prec, len, left, zero, sign, neg, base, i; big v; const char *digits; char pre, ll, held = 0;
    for (; *p; p++) {
        if (*p != '%') { put(o, *p); continue; }
        left = zero = sign = neg = pre = ll = 0; prec = -1; width = 0;
        for (p++; ; p++) { if (*p == '-') left = 1; else if (*p == '0') zero = 1; else if (*p == '+' || *p == ' ') sign = *p; else if (*p == '#') pre = 1; else break; }
        if (*p == '*') { width = va_arg(ap, int); if (width < 0) { left = 1; width = -width; } p++; } else while (isdigit(*p)) width = width * 10 + *p++ - '0';
        if (*p == '.') { prec = 0; p++; if (*p == '*') { prec = va_arg(ap, int); p++; } else while (isdigit(*p)) prec = prec * 10 + *p++ - '0'; }
        while (*p == 'l' || *p == 'h' || *p == 'z' || *p == 'L') { if (*p == 'l') ll++; p++; }
        base = 10; digits = "0123456789abcdef"; s = b;
        switch (*p) {
        case 0: return;
        case 'c': b[0] = va_arg(ap, int); len = 1; zero = 0; break;
        case 's': s = va_arg(ap, char *); if (!s) s = "(null)"; for (len = 0; s[len] && len != prec; len++) ; zero = 0; break;
        case 'd': case 'i': {
            long d;
            if (ll > 1) { long long x = va_arg(ap, long long); if (x < 0) { neg = '-'; v = 0 - (big)x; } else { neg = sign; v = x; } goto number; }
            d = va_arg(ap, long); if (d < 0) { neg = '-'; v = -(unsigned long)d; } else { neg = sign; v = (unsigned long)d; } goto number; }
        case 'e': case 'E': case 'f': case 'F': case 'g': case 'G':
            if (_lib_lock)                      /* its answer is in static memory */
            {
                _lib_lock(1);
                held = 1;
            }
            v = va_arg(ap, big); neg = v >> 63 ? '-' : sign; s = _fp_hook ? _fp_hook(v << 1 >> 1, *p, prec < 0 ? 6 : prec, pre) : "?"; for (len = 0; s[len]; len++) ; if (s[0] > '9') zero = 0; break;
        case 'X': digits = "0123456789ABCDEF"; /* fall through */
        case 'x': case 'p': base = 16; v = NEXT; if (*p == 'p' || (pre && v)) neg = 'x'; goto number;
        case 'o': base = 8; v = NEXT; goto number;
        case 'u': v = NEXT;
        number:
            i = sizeof b; do { unsigned long lo = v; if (lo == v) { b[--i] = digits[lo % base]; v = lo / base; } else { b[--i] = digits[v % base]; v /= base; } } while (v);
            if (prec == 0 && (int)sizeof b - i == 1 && b[i] == '0') i++;
            while ((int)sizeof b - i < prec && i > 0) b[--i] = '0';
            if (prec >= 0) zero = 0;
            s = b + i; len = sizeof b - i; break;
        default: b[0] = *p; len = 1; zero = 0;
        }
        i = len + (neg == 'x' ? 2 : neg ? 1 : 0);
        if (!left && !zero) for (; i < width; i++) put(o, ' ');
        if (neg == 'x') { put(o, '0'); put(o, 'x'); } else if (neg) put(o, neg);
        if (!left && zero) for (; i < width; i++) put(o, '0');
        while (len--) put(o, *s++);
        for (; i < width; i++) put(o, ' ');
        if (held)
        {
            _lib_lock(0);
            held = 0;
        }
    }
}
int vfprintf(FILE *f, const char *fmt, va_list ap) { Out o; o.f = f; o.n = 0; format(&o, fmt, ap); return o.n; }
int vprintf(const char *fmt, va_list ap) { return vfprintf(stdout, fmt, ap); }
int vsnprintf(char *s, size_t n, const char *fmt, va_list ap) { Out o; o.f = NULL; o.s = s; o.max = n; o.n = 0; format(&o, fmt, ap); if (n) s[o.n < n ? o.n : n - 1] = 0; return o.n; }
int printf(const char *fmt, ...) { va_list ap; int n; va_start(ap, fmt); n = vfprintf(stdout, fmt, ap); va_end(ap); return n; }
int fprintf(FILE *f, const char *fmt, ...) { va_list ap; int n; va_start(ap, fmt); n = vfprintf(f, fmt, ap); va_end(ap); return n; }
int sprintf(char *s, const char *fmt, ...) { va_list ap; int n; va_start(ap, fmt); n = vsnprintf(s, 0x7fffffff, fmt, ap); va_end(ap); return n; }
int snprintf(char *s, size_t m, const char *fmt, ...) { va_list ap; int n; va_start(ap, fmt); n = vsnprintf(s, m, fmt, ap); va_end(ap); return n; }
