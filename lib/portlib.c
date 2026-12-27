/* The C library that old sources expect beside the one here: see port.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <portdefs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>

int vsprintf(char *s, const char *fmt, va_list ap)
{
    return vsnprintf(s, 0x7fffffff, fmt, ap);
}

/* %d %u %x %s %c %[...] and h, l; %*; widths. No numbers with a point */
int port_sscanf(const char *s, const char *fmt, ...)
{
    const char *start = s;
    va_list ap;
    int n = 0;
    va_start(ap, fmt);
    while (*fmt)
    {
        int width = 0, skip = 0, size = 0, base;
        if (isspace((unsigned char)*fmt))
        {
            fmt++;
            while (isspace((unsigned char)*s))
            {
                s++;
            }
            continue;
        }
        if (*fmt != '%')
        {
            if (*s++ != *fmt++)
            {
                break;
            }
            continue;
        }
        fmt++;
        if (*fmt == '*')
        {
            skip = 1;
            fmt++;
        }
        while (isdigit((unsigned char)*fmt))
        {
            width = width * 10 + *fmt++ - '0';
        }
        while (*fmt == 'h' || *fmt == 'l')
        {
            size = *fmt++;
        }
        if (*fmt == 'n')
        {
            *va_arg(ap, int *) = s - start;
            fmt++;
            continue;
        }
        if (*fmt != 'c' && *fmt != '[')
        {
            while (isspace((unsigned char)*s))
            {
                s++;
            }
        }
        if (!*s)
        {
            n = n ? n : -1;
            break;
        }
        if (*fmt == 's' || *fmt == 'c' || *fmt == '[')
        {
            char *to = skip ? NULL : va_arg(ap, char *);
            const char *set = NULL, *end = NULL;
            int not = 0, k = 0;
            if (*fmt == '[')
            {
                set = fmt + 1;
                if (*set == '^')
                {
                    not = 1;
                    set++;
                }
                end = strchr(set + 1, ']');
                if (!end)
                {
                    break;
                }
            }
            width = width ? width : *fmt == 'c' ? 1 : 32000;
            while (*s && k < width)
            {
                if (*fmt == 's' && isspace((unsigned char)*s))
                {
                    break;
                }
                if (set)
                {
                    const char *q;
                    int in = 0;
                    for (q = set; q < end && !in; q++)
                    {
                        if (q[1] == '-' && q + 2 < end)
                        {
                            in = *s >= *q && *s <= q[2];
                            q += 2;
                        }
                        else
                        {
                            in = *s == *q;
                        }
                    }
                    if (in == not)
                    {
                        break;
                    }
                }
                if (to)
                {
                    to[k] = *s;
                }
                s++;
                k++;
            }
            if (!k)
            {
                break;
            }
            if (to && *fmt != 'c')
            {
                to[k] = 0;
            }
            fmt = set ? end + 1 : fmt + 1;
            n += !skip;
            continue;
        }
        base = *fmt == 'x' || *fmt == 'X' || *fmt == 'p' ? 16 : *fmt == 'o' ? 8 : *fmt == 'i' ? 0 : 10;
        {
            char b[24], *e;
            long v;
            int k = 0;
            width = width && width < 23 ? width : 23;
            while (s[k] && k < width)
            {
                b[k] = s[k];
                k++;
            }
            b[k] = 0;
            v = *fmt == 'd' || *fmt == 'i' ? strtol(b, &e, base) : strtoul(b, &e, base);
            if (e == b)
            {
                break;
            }
            s += e - b;
            fmt++;
            if (skip)
            {
                continue;
            }
            if (size == 'h')
            {
                *va_arg(ap, short *) = v;
            }
            else
            {
                *va_arg(ap, long *) = v;
            }
            n++;
        }
    }
    va_end(ap);
    return n;
}

/* ---- the time ---- */
static long days_to(int y, int m)               /* from 1 January 1970 to the first of a month, m from 0 */
{
    static const short before[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    long d = (y - 1970) * 365L + (y - 1969) / 4 + before[m];
    return m > 1 && !(y & 3) && y != 2100 ? d + 1 : d;
}

static time_t from_dos(unsigned date, unsigned t)
{
    return (days_to(1980 + (date >> 9 & 127), ((date >> 5 & 15) + 11) % 12) + (date & 31) - 1) * 86400L + (t >> 11 & 31) * 3600L + (t >> 5 & 63) * 60 + (t & 31) * 2;
}

time_t time(time_t *t)
{
    time_t v = from_dos((unsigned)Tgetdate(), (unsigned)Tgettime());
    if (t)
    {
        *t = v;
    }
    return v;
}

time_t mktime(struct tm *t)
{
    return (days_to(t->tm_year + 1900, t->tm_mon) + t->tm_mday - 1) * 86400L + t->tm_hour * 3600L + t->tm_min * 60 + t->tm_sec;
}

struct tm *localtime(const time_t *t)
{
    static struct tm r;
    long d = *t / 86400, s = *t % 86400;
    int y = 1970, m = 11;
    r.tm_hour = s / 3600;
    r.tm_min = s / 60 % 60;
    r.tm_sec = s % 60;
    r.tm_wday = (d + 4) % 7;
    while (days_to(y + 1, 0) <= d)
    {
        y++;
    }
    while (days_to(y, m) > d)
    {
        m--;
    }
    r.tm_year = y - 1900;
    r.tm_mon = m;
    r.tm_mday = d - days_to(y, m) + 1;
    r.tm_yday = d - days_to(y, 0);
    r.tm_isdst = 0;
    return &r;
}

static long ticks;

static long read_ticks(void)
{
    ticks = *(volatile long *)0x4ba;
    return 0;
}

clock_t clock(void)
{
    Supexec(read_ticks);
    return ticks;
}

unsigned int sleep(unsigned int seconds)
{
    evnt_timer(seconds * 1000L);
    return 0;
}

/* ---- files ---- */

/* old sources may have / in their paths, as MiNTLib allows. b: 260 letters; the path itself if there is none */
static const char *dos(const char *path, char *b)
{
    int i;
    if (!strchr(path, '/') || strlen(path) > 259)
    {
        return path;
    }
    for (i = 0; path[i]; i++)
    {
        b[i] = path[i] == '/' ? '\\' : path[i];
    }
    b[i] = 0;
    return b;
}

FILE *port_fopen(const char *path, const char *how)
{
    char b[260];
    return fopen(dos(path, b), how);
}

int port_remove(const char *path)
{
    char b[260];
    return remove(dos(path, b));
}

int port_rename(const char *from, const char *to)
{
    char a[260], b[260];
    return rename(dos(from, a), dos(to, b));
}

int stat(const char *path, struct stat *st)
{
    char slash[260];
    DTA d, *old = Fgetdta();
    int n = strlen(path);
    long r;
    path = dos(path, slash);
    memset(st, 0, sizeof *st);
    st->st_nlink = 1;
    if (n == 2 && path[1] == ':' || n && (path[n - 1] == '\\' || path[n - 1] == '/'))      /* C:, C:\ and folders with a \ at the end */
    {
        char p[260];
        if (n > 250)
        {
            return -1;
        }
        strcpy(p, path);
        if (n > 3)
        {
            p[n - 1] = 0;
            return stat(p, st);
        }
        st->st_mode = S_IFDIR | 0777;
        return 0;
    }
    Fsetdta(&d);
    r = Fsfirst(path, 0x17);
    Fsetdta(old);
    if (r < 0)
    {
        return -1;
    }
    st->st_mode = d.d_attrib & 16 ? S_IFDIR | 0777 : S_IFREG | (d.d_attrib & 1 ? 0444 : 0666);
    st->st_size = d.d_length;
    st->st_mtime = st->st_atime = st->st_ctime = from_dos(d.d_date, d.d_time);
    return 0;
}

/* long names where the system has them */
typedef struct { short d_ino; char d_name[130]; } ENTRY;
typedef struct { long handle; DTA dta; short first; ENTRY entry; } DIR_;

DIR_ *opendir(const char *path)
{
    DIR_ *d = calloc(1, sizeof *d);
    char p[270], b[260];
    int n = strlen(path);
    path = dos(path, b);
    if (!d || n > 250)
    {
        free(d);
        return NULL;
    }
    d->handle = Dopendir(path, 0);
    if ((d->handle & 0xff000000) == 0xff000000)
    {
        DTA *old = Fgetdta();
        d->handle = 0;
        sprintf(p, n && (path[n - 1] == '\\' || path[n - 1] == '/') ? "%s*.*" : "%s\\*.*", path);
        Fsetdta(&d->dta);
        d->first = Fsfirst(p, 0x17);
        Fsetdta(old);
        if (d->first && d->first != -33 && d->first != -49)
        {
            free(d);
            return NULL;
        }
    }
    return d;
}

ENTRY *readdir(DIR_ *d)
{
    if (d->handle)
    {
        char b[136];
        if (Dreaddir(sizeof b, d->handle, b))
        {
            return NULL;
        }
        strcpy(d->entry.d_name, b + 4);         /* its number comes first */
    }
    else
    {
        if (d->first)
        {
            return NULL;
        }
        strcpy(d->entry.d_name, d->dta.d_fname);
        {
            DTA *old = Fgetdta();
            Fsetdta(&d->dta);
            d->first = Fsnext();
            Fsetdta(old);
        }
    }
    return &d->entry;
}

int closedir(DIR_ *d)
{
    if (d->handle)
    {
        Dclosedir(d->handle);
    }
    free(d);
    return 0;
}

/* t: two times, of which the second is that of the last change; NULL: now */
int utime(const char *path, const time_t *t)
{
    time_t v = t ? t[1] : time(NULL);
    struct tm *m = localtime(&v);
    unsigned short when[2];
    char b[260];
    long h = Fopen(dos(path, b), 2);
    if (h < 0)
    {
        return -1;
    }
    when[0] = m->tm_hour << 11 | m->tm_min << 5 | m->tm_sec / 2;
    when[1] = (m->tm_year - 80) << 9 | (m->tm_mon + 1) << 5 | m->tm_mday;
    Fdatime(when, (int)h, 1);
    Fclose((int)h);
    return 0;
}

int port_ftruncate(int h, long size)
{
    return gemdos_call(260, "wlw", h, (long)&size, 'F' << 8 | 4) < 0 ? -1 : 0;
}

int unlink(const char *path)
{
    char b[260];
    return Fdelete(dos(path, b)) < 0 ? -1 : 0;
}

int mkdir(const char *path, int mode)
{
    char b[260];
    (void)mode;
    return Dcreate(dos(path, b)) < 0 ? -1 : 0;
}

int rmdir(const char *path)
{
    char b[260];
    return Ddelete(dos(path, b)) < 0 ? -1 : 0;
}

int access(const char *path, int mode)
{
    struct stat st;
    return stat(path, &st) || (mode & 2 && !(st.st_mode & 0200)) ? -1 : 0;
}

char *getcwd(char *buf, int size)
{
    char p[260];
    p[0] = 'A' + Dgetdrv();
    p[1] = ':';
    Dgetpath(p + 2, 0);
    if (!p[2])
    {
        strcpy(p + 2, "\\");
    }
    if ((int)strlen(p) >= size)
    {
        return NULL;
    }
    return strcpy(buf, p);
}

int getpid(void)
{
    return Pgetpid();
}

void (*signal(int number, void (*handler)(long)))(long)
{
    long r = Psignal(number, handler);
    return r == -32 ? SIG_DFL : (void (*)(long))r;
}
