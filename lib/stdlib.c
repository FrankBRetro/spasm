#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <tos.h>
/* first fit from a list sorted by address; memory comes from TOS in 16K pieces */
typedef struct Head { struct Head *next; size_t size; } Head;       /* size: of the whole block */
static Head base; static Head *freep; int _heap_fixed;      /* accessories under TOS: no more memory than at the start, since it would belong to whichever program runs then */
/* a large one comes from the system by itself, and goes back there: a program is smaller again when its document is closed */
#define BIG 16384
#define ALONE ((Head *)1)
static void give(void *v) {
    Head *b = (Head *)v - 1, *p;
    if (b->next == ALONE)
    {
        Mfree(b);
        return;
    }
    for (p = freep; !(b > p && b < p->next); p = p->next) if (p >= p->next && (b > p || b < p->next)) break;
    if ((char *)b + b->size == (char *)p->next) { b->size += p->next->size; b->next = p->next->next; } else b->next = p->next;
    if ((char *)p + p->size == (char *)b) { p->size += b->size; p->next = b->next; } else p->next = b;
    freep = p;
}
static void *take(size_t n) {
    Head *p, *q = freep;
    if (!n || n > 0x7ffffff0) return NULL;
    n = (n + sizeof(Head) + 7) & ~7;
    if (n >= BIG && !_heap_fixed && (p = Malloc(n)) != NULL)
    {
        p->size = n;
        p->next = ALONE;
        return p + 1;
    }
    if (!q) { base.next = freep = q = &base; base.size = 0; }
    for (p = q->next; ; q = p, p = p->next) {
        if (p->size >= n) {
            if (p->size < n + 16) q->next = p->next; else { p->size -= n; p = (Head *)((char *)p + p->size); p->size = n; }
            freep = q; p->next = NULL; return p + 1;
        }
        if (p == freep) { size_t k = n > 16384 ? n : 16384; Head *b = _heap_fixed > 0 ? NULL : Malloc(k); if (!b && k > n && _heap_fixed <= 0) b = Malloc(k = n); if (!b) return NULL; b->size = k; b->next = NULL; give(b + 1); p = freep; }
    }
}
/* one list for all threads */
void free(void *v)
{
    if (!v)
    {
        return;
    }
    if (_lib_lock)
    {
        _lib_lock(1);
        give(v);
        _lib_lock(0);
        return;
    }
    give(v);
}
void *malloc(size_t n)
{
    void *p;
    if (_lib_lock)
    {
        _lib_lock(1);
        p = take(n);
        _lib_lock(0);
        return p;
    }
    return take(n);
}
void *calloc(size_t n, size_t s) { void *p = malloc(n * s); if (p) memset(p, 0, n * s); return p; }
void *realloc(void *p, size_t n) { void *q; size_t old; if (!p) return malloc(n); old = ((Head *)p - 1)->size - sizeof(Head); if (n <= old) return p; q = malloc(n); if (!q) return NULL; memcpy(q, p, old); free(p); return q; }
long strtol(const char *s, char **end, int b) {
    long v = 0; int neg = 0, any = 0, d; const char *s0 = s;
    while (isspace(*s)) s++;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    if ((b == 0 || b == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { s += 2; b = 16; } else if (!b) b = *s == '0' ? 8 : 10;
    for (;; s++) { if (isdigit(*s)) d = *s - '0'; else if (isalpha(*s)) d = toupper(*s) - 'A' + 10; else break; if (d >= b) break; v = v * b + d; any = 1; }
    if (end) *end = (char *)(any ? s : s0);
    return neg ? -v : v;
}
unsigned long strtoul(const char *s, char **end, int b) { return strtol(s, end, b); }
unsigned long long strtoull(const char *s, char **end, int b) {
    unsigned long long v = 0; int d; if ((b == 0 || b == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { s += 2; b = 16; } else if (!b) b = 10;
    for (;; s++) { if (isdigit(*s)) d = *s - '0'; else if (isalpha(*s)) d = toupper(*s) - 'A' + 10; else break; if (d >= b) break; v = v * b + d; }
    if (end) *end = (char *)s;
    return v;
}
long atol(const char *s) { return strtol(s, NULL, 10); }
int atoi(const char *s) { return strtol(s, NULL, 10); }
int abs(int n) { return n < 0 ? -n : n; }
long labs(long n) { return n < 0 ? -n : n; }
static unsigned long seed = 1;
int rand(void) { seed = seed * 1103515245 + 12345; return seed >> 16 & 32767; }
void srand(unsigned s) { seed = s; }
static void swap(char *a, char *b, size_t n) { char t; while (n--) { t = *a; *a++ = *b; *b++ = t; } }
void qsort(void *base, size_t n, size_t z, int (*cmp)(const void *, const void *)) {     /* heap sort: no bad cases, no extra stack */
    char *a = base; size_t i, r, c;
    if (n < 2) return;
    for (i = n / 2; i-- > 0; ) for (r = i; (c = 2 * r + 1) < n; r = c) { if (c + 1 < n && cmp(a + c * z, a + (c + 1) * z) < 0) c++; if (cmp(a + r * z, a + c * z) >= 0) break; swap(a + r * z, a + c * z, z); }
    while (--n > 0) { swap(a, a + n * z, z); for (r = 0; (c = 2 * r + 1) < n; r = c) { if (c + 1 < n && cmp(a + c * z, a + (c + 1) * z) < 0) c++; if (cmp(a + r * z, a + c * z) >= 0) break; swap(a + r * z, a + c * z, z); } }
}
void *bsearch(const void *key, const void *base, size_t n, size_t z, int (*cmp)(const void *, const void *)) { size_t lo = 0, m; int c; while (lo < n) { m = (lo + n) / 2; c = cmp(key, (const char *)base + m * z); if (!c) return (char *)base + m * z; if (c < 0) n = m; else lo = m + 1; } return NULL; }
