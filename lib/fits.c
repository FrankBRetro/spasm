/* does a name fit a mask such as "*.TXT"? Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <ctype.h>
#include <string.h>
#define toupper_(c) toupper((c) & 255)
int _fits(const char *m, const char *s) { for (; *m; m++, s++) { if (*m == '*') { while (*m == '*') m++; if (m[0] == '.' && !strchr(s, '.')) return m[1] == '*'; for (; ; s++) { if (_fits(m, s)) return 1; if (!*s) return 0; } } if (!*s || (*m != '?' && toupper_(*m) != toupper_(*s))) return 0; } return !*s; }
