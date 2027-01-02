/* GEMDOS's calls for a PC: DOS has nearly the same ones, since GEMDOS was made after it.
 * Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE. */
#include <tos.h>
#include <string.h>
#include "dospc.h"
DOSREGS _dos_r;
long _dos_call(int ax, int bx, int cx, int dx, int ds)
{
    memset(&_dos_r, 0, sizeof _dos_r);
    _dos_r.ax = ax;
    _dos_r.bx = bx;
    _dos_r.cx = cx;
    _dos_r.dx = dx;
    _dos_r.ds = _dos_r.es = ds;
    _dos_int(0x21, &_dos_r);
    if (_dos_r.flags & 1)
    {
        return -31 - (long)(_dos_r.ax & 0xffff);
    }
    return _dos_r.ax & 0xffff;
}
static long named(int ax, int bx, int cx, const char *name)     /* a call with a path */
{
    _dos_put(_dos_at, name, strlen(name) + 1);
    return _dos_call(ax, bx, cx, 0, _dos_seg);
}
long Dsetdrv(int d)
{
    return _dos_call(0x0e00, 0, 0, d, 0) & 255;
}
long Dgetdrv(void)
{
    return _dos_call(0x1900, 0, 0, 0, 0) & 255;
}
long Tgetdate(void)                             /* DOS has the parts in registers */
{
    _dos_call(0x2a00, 0, 0, 0, 0);
    return ((_dos_r.cx & 0xffff) - 1980) << 9 | (_dos_r.dx >> 8 & 15) << 5 | (_dos_r.dx & 31);
}
long Tgettime(void)
{
    _dos_call(0x2c00, 0, 0, 0, 0);
    return (_dos_r.cx >> 8 & 31) << 11 | (_dos_r.cx & 63) << 5 | (_dos_r.dx >> 9 & 31);
}
long Sversion(void)
{
    return 0;
}
long Dfree(int32_t *b, int drive)
{
    _dos_call(0x3600, 0, 0, drive, 0);
    if ((_dos_r.ax & 0xffff) == 0xffff)
    {
        return -46;
    }
    b[0] = _dos_r.bx & 0xffff;
    b[1] = _dos_r.dx & 0xffff;
    b[2] = _dos_r.cx & 0xffff;
    b[3] = _dos_r.ax & 0xffff;
    return 0;
}
long Dcreate(const char *p)
{
    long r = named(0x3900, 0, 0, p);
    return r < 0 ? r : 0;
}
long Ddelete(const char *p)
{
    long r = named(0x3a00, 0, 0, p);
    return r < 0 ? r : 0;
}
long Dsetpath(const char *p)
{
    long r = named(0x3b00, 0, 0, *p ? p : "\\");
    return r < 0 ? r : 0;
}
long Dgetpath(char *b, int drive)
{
    long r;
    char t[72];
    memset(&_dos_r, 0, sizeof _dos_r);
    _dos_r.ax = 0x4700;
    _dos_r.dx = drive;
    _dos_r.si = 0;
    _dos_r.ds = _dos_seg;
    _dos_int(0x21, &_dos_r);
    r = _dos_r.flags & 1 ? -31 - (long)(_dos_r.ax & 0xffff) : 0;
    *b = 0;
    if (!r)
    {
        _dos_get(_dos_at, t, 68);
        t[68] = 0;
        if (*t)                                 /* GEMDOS has the \ in front */
        {
            *b = '\\';
            strcpy(b + 1, t);
        }
    }
    return r;
}
long Fcreate(const char *n, int a)
{
    return named(0x3c00, 0, a, n);
}
long Fopen(const char *n, int m)
{
    return named(0x3d00 | (m & 3), 0, 0, n);
}
long Fclose(int h)
{
    long r = _dos_call(0x3e00, h, 0, 0, 0);
    return r < 0 ? r : 0;
}
long Fread(int h, long n, void *b)
{
    long got = 0;
    char *p = b;
    while (n > 0)
    {
        long k = n > DOS_BUF ? DOS_BUF : n, r = _dos_call(0x3f00, h, (int)k, 0, (int)_dos_seg);
        if (r < 0)
        {
            return got ? got : r;
        }
        _dos_get(_dos_at, p, r);
        if (h == 0 && r >= 2 && p[r - 2] == 13 && p[r - 1] == 10)       /* the console: a line without its end, as GEMDOS gives it */
        {
            return got + r - 2;
        }
        got += r;
        p += r;
        n -= r;
        if (r < k)
        {
            break;
        }
    }
    return got;
}
long Fwrite(int h, long n, const void *b)
{
    long done = 0;
    const char *p = b;
    while (n > 0)
    {
        long k = n > DOS_BUF ? DOS_BUF : n, r;
        _dos_put(_dos_at, p, k);
        r = _dos_call(0x4000, h, (int)k, 0, (int)_dos_seg);
        if (r < 0)
        {
            return done ? done : r;
        }
        done += r;
        p += r;
        n -= r;
        if (r < k)
        {
            break;
        }
    }
    return done;
}
long Fdelete(const char *n)
{
    long r = named(0x4100, 0, 0, n);
    return r < 0 ? r : 0;
}
long Fseek(long pos, int h, int how)
{
    long r = _dos_call(0x4200 | how, h, (int)(pos >> 16 & 0xffff), (int)(pos & 0xffff), 0);
    return r < 0 ? r : (_dos_r.dx & 0xffff) << 16 | (_dos_r.ax & 0xffff);
}
long Fattrib(const char *n, int set, int a)
{
    long r = named(0x4300 | (set != 0), 0, a, n);
    return r < 0 ? r : _dos_r.cx & 0xffff;
}
long Fdup(int h)
{
    return _dos_call(0x4500, h, 0, 0, 0);
}
long Fforce(int std, int h)
{
    long r = _dos_call(0x4600, h, std, 0, 0);
    return r < 0 ? r : 0;
}
long Fdatime(void *t, int h, int set)
{
    unsigned short *w = t;
    long r = _dos_call(0x5700 | (set != 0), h, w[0], w[1], 0);
    if (r >= 0 && !set)
    {
        w[0] = _dos_r.cx;
        w[1] = _dos_r.dx;
    }
    return r < 0 ? r : 0;
}
long Frename(int zero, const char *a, const char *b)
{
    long r, n = strlen(a) + 1;
    (void)zero;
    _dos_put(_dos_at, a, n);
    _dos_put(_dos_at + n, b, strlen(b) + 1);
    memset(&_dos_r, 0, sizeof _dos_r);
    _dos_r.ax = 0x5600;
    _dos_r.di = n;
    _dos_r.ds = _dos_r.es = _dos_seg;
    _dos_int(0x21, &_dos_r);
    r = _dos_r.flags & 1 ? -31 - (long)(_dos_r.ax & 0xffff) : 0;
    return r;
}
/* ---- looking for files: the DTA is the same as GEMDOS's ---- */
static DTA *dta, own_dta;
long Fsetdta(void *d)
{
    dta = d;
    return 0;
}
void *Fgetdta(void)
{
    return dta ? dta : &own_dta;
}
static long search(int ax, const char *spec, int attr)
{
    DTA *d = Fgetdta();
    long r;
    _dos_call(0x1a00, 0, 0, 256, _dos_seg);
    _dos_put(_dos_at + 256, d, 44);
    if (spec)
    {
        _dos_put(_dos_at, spec, strlen(spec) + 1);
    }
    r = _dos_call(ax, 0, attr, 0, _dos_seg);
    _dos_get(_dos_at + 256, d, 44);
    return r < 0 ? (r == -49 || r == -33 ? (spec ? -33 : -49) : r) : 0;
}
long Fsfirst(const char *spec, int attr)
{
    return search(0x4e00, spec, attr);
}
long Fsnext(void)
{
    return search(0x4f00, NULL, 0);
}
/* ---- memory ---- */
void *Malloc(long n)
{
    return n == -1 ? (void *)_dpmi_most() : (void *)_dpmi_get(n);
}
void *Mxalloc(long n, int mode)
{
    (void)mode;
    return Malloc(n);
}
long Mfree(void *p)
{
    _dpmi_free((long)p);
    return 0;
}
/* ---- the console ---- */
long Cconws(const char *s)
{
    return Fwrite(1, strlen(s), s);
}
long Cconout(int c)
{
    _dos_call(0x0200, 0, 0, c & 255, 0);
    return 0;
}
static long key(int ah)                         /* the BIOS: the code of the key and its letter */
{
    memset(&_dos_r, 0, sizeof _dos_r);
    _dos_r.ax = ah << 8;
    _dos_int(0x16, &_dos_r);
    return (_dos_r.ax & 0xff00) << 8 | (_dos_r.ax & 255);
}
long Crawcin(void)
{
    return key(0);
}
long Cnecin(void)
{
    return key(0);
}
long Cconis(void)
{
    key(1);
    return _dos_r.flags & 64 ? 0 : -1;
}
long Cconin(void)
{
    long k = key(0);
    Cconout((int)k);
    return k;
}
long Crawio(int c)
{
    if (c == 255)
    {
        return Cconis() ? key(0) : 0;
    }
    return Cconout(c);
}
long Cconrs(char *b)
{
    long n = Fread(0, (unsigned char)*b, b + 2);
    b[1] = n < 0 ? 0 : n;
    return 0;
}
long Bconstat(int d)
{
    return d == 2 ? Cconis() : 0;
}
long Bconin(int d)
{
    return d == 2 ? key(0) : 0;
}
long Bconout(int d, int c)
{
    if (d == 0)
    {
        _dos_call(0x0500, 0, 0, c & 255, 0);
        return -1;
    }
    return Cconout(c);
}
long Kbshift(int set)                           /* the same bits, but the PC has Right Shift and Left Shift the same way, and Control and Alternate */
{
    (void)set;
    key(2);
    return _dos_r.ax & 15;
}
/* ---- the rest ---- */
long _ticks200(void)                            /* as the Atari's clock with 200 a second: DOS's has 18.2 */
{
    unsigned long t = 0;
    _dos_get(0x46c, &t, 4);
    return (long)(t * 11 - t / 64);
}
long Supexec(long (*f)(void))
{
    return f();
}
long Random(void)
{
    static unsigned long s;
    if (!s)
    {
        s = _ticks200() | 1;
    }
    s = s * 1103515245 + 12345;
    return s >> 8 & 0xffffff;
}
long Vsync(void)
{
    return 0;
}
void _exit(int code);
long Pterm0(void)
{
    _exit(0);
    return 0;
}
long Ssystem(int mode, long a, long b)
{
    (void)mode;
    (void)a;
    (void)b;
    return -32;
}
/* ---- where the program itself is: behind the environment ---- */
int _own_path(char *p)
{
    int i, n = 0;
    long at;
#ifdef __I86__
    unsigned short seg = 0;
    char c[2];
    _dos_get((_psp << 4) + 0x2c, &seg, 2);
    if (!seg)
    {
        return 0;
    }
    at = (long)seg << 4;
    do
    {
        _dos_get(at++, c, 2);
    }
    while (c[0] || c[1]);
    at += 3;
#else
    extern long _own_at;
    at = _own_at;
#endif
    _dos_get(at, p, 128);
    p[128] = 0;
    for (i = 0; p[i]; i++)
    {
        if (p[i] == '\\')
        {
            n = i + 1;
        }
    }
    p[n] = 0;
    return n;
}
