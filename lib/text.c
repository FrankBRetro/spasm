/* see text.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <text.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <ctype.h>
typedef struct { void *next; int cap, len; } Head;             /* the same as BASIC's */
#define H(s) ((Head *)(s) - 1)

const char *text_c(const char *s) { return s ? s : ""; }
int text_length(const char *s) { return s ? strlen(s) : 0; }
void text_free(Text *t) { if (*t) free(H(*t)); *t = NULL; }
static int room(Text *t, int n) {               /* for n letters */
    Head *h; int cap; if (*t && H(*t)->cap > n) return 1; cap = n + 1 + (*t ? n / 2 + 16 : 0); h = malloc(sizeof(Head) + cap); if (!h) return 0;
    h->next = NULL; h->cap = cap; h->len = *t ? H(*t)->len : 0; if (*t) memcpy(h + 1, *t, h->len + 1); else *(char *)(h + 1) = 0; text_free(t); *t = (char *)(h + 1); return 1;
}
static void end(Text *t, int n) { (*t)[n] = 0; H(*t)->len = n; }
/* s may be a part of t itself: it is found again when t has moved */
int text_insert(Text *t, int at, const char *s) {
    int n = text_length(s), l = *t ? H(*t)->len : 0, in = *t && s >= *t && s <= *t + l ? s - *t : -1; char *copy = NULL; if (at < 0) at = 0; if (at > l) at = l;
    if (in >= 0) { copy = malloc(n + 1); if (!copy) return 0; memcpy(copy, s, n + 1); s = copy; } if (!room(t, l + n)) { free(copy); return 0; }
    memmove(*t + at + n, *t + at, l - at); if (n) memcpy(*t + at, s, n); end(t, l + n); free(copy); return 1;
}
int text_add_part(Text *t, const char *s, int n) {
    int l = *t ? H(*t)->len : 0, k = 0, in; if (s) while (k < n && s[k]) k++; in = *t && s >= *t && s <= *t + l ? s - *t : -1; if (!room(t, l + k)) return 0; if (in >= 0) s = *t + in; if (k) memmove(*t + l, s, k); end(t, l + k); return 1;
}
int text_add(Text *t, const char *s) { return text_add_part(t, s, 0x7fffffff); }
int text_part(Text *t, const char *s, int from, int n) {
    int l = text_length(s), in; if (from < 0) from = 0; if (from > l) from = l; if (n < 0) n = 0; if (n > l - from) n = l - from; in = *t && s >= *t && s <= *t + H(*t)->len ? s - *t : -1;
    if (!room(t, n)) return 0; if (in >= 0) s = *t + in; if (n) memmove(*t, s + from, n); end(t, n); return 1;
}
int text_set(Text *t, const char *s) { return text_part(t, s, 0, 0x7fffffff); }
void text_delete(Text *t, int at, int n) { int l = *t ? H(*t)->len : 0; if (at < 0) { n += at; at = 0; } if (at >= l || n <= 0) return; if (n > l - at) n = l - at; memmove(*t + at, *t + at + n, l - at - n); end(t, l - n); }
static int form(Text *t, int at, const char *fmt, va_list ap) {
    va_list b; char s[200], *p = s; int n, ok; va_copy(b, ap); n = vsnprintf(s, sizeof s, fmt, ap); if (n >= sizeof s) { p = malloc(n + 1); if (p) vsnprintf(p, n + 1, fmt, b); } va_end(b);
    ok = p && room(t, at + n); if (ok) { memcpy(*t + at, p, n); end(t, at + n); } if (p != s) free(p); return ok;
}
int text_format(Text *t, const char *fmt, ...) { va_list ap; int r; va_start(ap, fmt); r = form(t, 0, fmt, ap); va_end(ap); return r; }
int text_add_format(Text *t, const char *fmt, ...) { va_list ap; int r; va_start(ap, fmt); r = form(t, *t ? H(*t)->len : 0, fmt, ap); va_end(ap); return r; }
int text_piece(Text *t, const char *s, int which, char between) { const char *e; s = text_c(s); while (which-- > 0) { s = strchr(s, between); if (!s) { text_set(t, ""); return 0; } s++; } e = strchr(s, between); return text_part(t, s, 0, e ? e - s : 0x7fffffff); }
int text_replace(Text *t, const char *what, const char *with) {      /* counted first, so that everything is moved only once */
    int n = text_length(what), w = text_length(with), k = 0, l; char *p, *q, *o; Head *h; if (!n || !*t) return 0; for (p = *t; (p = strstr(p, what)) != NULL; p += n) k++; if (!k) return 0;
    l = H(*t)->len + k * (w - n); h = malloc(sizeof(Head) + l + 1); if (!h) return -1; h->next = NULL; h->cap = l + 1; h->len = l; o = (char *)(h + 1);
    for (p = *t; (q = strstr(p, what)) != NULL; p = q + n) { memcpy(o, p, q - p); o += q - p; if (w) memcpy(o, with, w); o += w; } strcpy(o, p); text_free(t); *t = (char *)(h + 1); return k;
}
void text_upper(Text *t) { char *p; if (*t) for (p = *t; *p; p++) *p = toupper((unsigned char)*p); }
void text_lower(Text *t) { char *p; if (*t) for (p = *t; *p; p++) *p = tolower((unsigned char)*p); }
void text_trim(Text *t) { int a = 0, l; if (!*t) return; l = H(*t)->len; while (l && isspace((unsigned char)(*t)[l-1])) l--; while (a < l && isspace((unsigned char)(*t)[a])) a++; text_part(t, *t, a, l - a); }
int text_find(const char *s, const char *what, int from) { const char *p; int l = text_length(s); if (from < 0) from = 0; if (from > l || !text_length(what)) return -1; p = strstr(s + from, what); return p ? p - s : -1; }
static int begins(const char *s, const char *w) { while (*w && toupper((unsigned char)*s) == toupper((unsigned char)*w)) { s++; w++; } return !*w; }
int text_same(const char *a, const char *b) { return text_length(a) == text_length(b) && begins(text_c(a), text_c(b)); }
int text_starts(const char *s, const char *w) { return begins(text_c(s), text_c(w)); }
int text_ends(const char *s, const char *w) { int l = text_length(s), n = text_length(w); return n <= l && begins(text_c(s) + l - n, text_c(w)); }
