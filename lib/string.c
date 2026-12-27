#include <string.h>
#include <stdlib.h>
#include <ctype.h>
char *strncpy(char *d, const char *s, size_t n) { char *r = d; while (n && *s) { *d++ = *s++; n--; } while (n--) *d++ = 0; return r; }
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strncat(char *d, const char *s, size_t n) { char *p = d + strlen(d); while (n-- && *s) *p++ = *s++; *p = 0; return d; }
int strnicmp(const char *a, const char *b, size_t n) { while (n && *a && toupper(*a) == toupper(*b)) { a++; b++; n--; } return n ? toupper(*a) - toupper(*b) : 0; }
int stricmp(const char *a, const char *b) { while (*a && toupper(*a) == toupper(*b)) { a++; b++; } return toupper(*a) - toupper(*b); }
char *strrchr(const char *s, int c) { char k = c; const char *r = NULL; do if (*s == k) r = s; while (*s++); return (char *)r; }
char *strstr(const char *s, const char *f) { size_t n = strlen(f); for (; *s; s++) if (!strncmp(s, f, n)) return (char *)s; return n ? NULL : (char *)s; }
size_t strspn(const char *s, const char *set) { size_t n = 0; while (s[n] && strchr(set, s[n])) n++; return n; }
size_t strcspn(const char *s, const char *set) { size_t n = 0; while (s[n] && !strchr(set, s[n])) n++; return n; }
char *strdup(const char *s) { char *p = malloc(strlen(s) + 1); return p ? strcpy(p, s) : NULL; }
char *strpbrk(const char *s, const char *set) { s += strcspn(s, set); return *s ? (char *)s : NULL; }
char *strtok(char *s, const char *sep) { static char *p; char *r; if (s) p = s; if (!p) return NULL; p += strspn(p, sep); if (!*p) return p = NULL; r = p; p += strcspn(p, sep); if (*p) *p++ = 0; else p = NULL; return r; }

void *memchr(const void *m, int c, size_t n)
{
    const unsigned char *p = m;
    for (; n; n--, p++)
    {
        if (*p == (c & 255))
        {
            return (void *)p;
        }
    }
    return NULL;
}
