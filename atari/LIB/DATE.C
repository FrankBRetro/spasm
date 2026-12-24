/* see date.h: the days. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <date.h>
#include <tos.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
static const char *mon = "January;February;March;April;May;June;July;August;September;October;November;December", *wday = "Monday;Tuesday;Wednesday;Thursday;Friday;Saturday;Sunday"; int _date_first;
void date_names(const char *m, const char *d, int first) { if (m) mon = m; if (d) wday = d; _date_first = (first % 7 + 7) % 7; }
const char *_date_name(int month, int i, int *len) { const char *s = month ? mon : wday; while (i-- > 0 && (s = strchr(s, ';')) != NULL) s++; if (!s) s = ""; *len = strcspn(s, ";"); return s; }
static long down(long a, long b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }
long date_make(int y, int m, int d) {            /* the year begins in March here: the odd day is the last one */
    long era, yoe; y += down(m - 1, 12); m = m - 1 - down(m - 1, 12) * 12 + 1; if (m <= 2) y--; era = down(y, 400); yoe = y - era * 400;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1 - 719468;
}
void date_split(long z, int *y, int *m, int *d) {
    long era, doe, yoe, doy, mp; z += 719468; era = down(z, 146097); doe = z - era * 146097; yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; doy = doe - (365 * yoe + yoe / 4 - yoe / 100); mp = (5 * doy + 2) / 153;
    if (d) *d = doy - (153 * mp + 2) / 5 + 1; mp = mp < 10 ? mp + 3 : mp - 9; if (m) *m = mp; if (y) *y = yoe + era * 400 + (mp <= 2);
}
int date_weekday(long d) { return d + 3 - down(d + 3, 7) * 7; }
int date_week(long d) { int y; long t = d - date_weekday(d) + 3; date_split(t, &y, NULL, NULL); return (t - date_make(y, 1, 1)) / 7 + 1; }      /* that of its Thursday */
int date_month_length(int y, int m) { return date_make(y, m + 1, 1) - date_make(y, m, 1); }
long date_add_months(long day, int n) { int y, m, d, l; long first; date_split(day, &y, &m, &d); first = date_make(y, m + n, 1); date_split(first, &y, &m, NULL); l = date_month_length(y, m); return first + (d > l ? l : d) - 1; }
long date_today(void) { int d = Tgetdate(); return date_make((d >> 9 & 127) + 1980, d >> 5 & 15, d & 31); }
long time_now(void) { int t = Tgettime(); return (t >> 11 & 31) * 3600L + (t >> 5 & 63) * 60 + (t & 31) * 2; }
long date_parse(const char *s) {
    int v[3], i, n = 0; while (*s == ' ') s++; for (i = 0; i < 3; i++) { if (!isdigit(*s)) return DATE_NONE; v[i] = 0; for (n = 0; isdigit(*s) && n < 5; n++) v[i] = v[i] * 10 + *s++ - '0'; if (i == 0 && n > 2) n = 9; if (i == 0) v[0] = n == 9 ? -v[0] : v[0]; if (i < 2) { if (!*s) return DATE_NONE; s++; } }
    while (*s == ' ') s++; if (*s) return DATE_NONE; if (v[0] < 0) v[0] = -v[0]; else { if (n < 4) return DATE_NONE; i = v[0]; v[0] = v[2]; v[2] = i; }
    if (v[0] < 1 || v[1] < 1 || v[1] > 12 || v[2] < 1 || v[2] > date_month_length(v[0], v[1])) return DATE_NONE; return date_make(v[0], v[1], v[2]);
}
char *date_format(long day, const char *how, char *buf, int size) {
    int y, m, d, n = 0, l; date_split(day, &y, &m, &d);
    for (; *how; how++) {
        char t[16]; const char *s = t; t[0] = *how; l = 1;
        if (*how == '%' && how[1]) switch (*++how) {
        case 'd': l = sprintf(t, "%d", d); break; case 'm': l = sprintf(t, "%02d", m); break; case 'y': l = sprintf(t, "%04d", y); break; case 'W': l = sprintf(t, "%d", date_week(day)); break;
        case 'D': l = sprintf(t, "%02d", d); break; case 'b': case 'B': s = _date_name(1, m - 1, &l); if (*how == 'b' && l > 3) l = 3; break; case 'a': case 'A': s = _date_name(0, date_weekday(day), &l); if (*how == 'a' && l > 3) l = 3; break; default: t[0] = *how; }
        if (n + l > size - 1) l = size - 1 - n; if (l > 0) { memcpy(buf + n, s, l); n += l; }
    }
    if (size > 0) buf[n] = 0; return buf;
}
