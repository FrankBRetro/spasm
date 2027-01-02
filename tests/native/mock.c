/* mock.c - stands in for SpriNT when a native program is tested without it: gemtrap, and the few system calls that the C library has not.
 * MOCK=file: what the user does, a line for each: "click X Y" in the first window, "key CODE", "quit". What is drawn as text goes to stdout at
 * the end, as the last text at each place. Copyright (c) 2027 Francis C Bullen. MIT licence. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

typedef struct { short x, y, w, h; } R;
typedef struct { int used, open; R at; } W;
static W win[32];
static int top;
static struct { int x, y; char s[130]; } text[2000];
static int ntext, redraws[64], nredraw, started;
static FILE *todo;
static short mouse[2] = { 5, 5 };
int mock_find(void *tree, int x, int y);

static void redraw(int w)
{
    if (nredraw < 64)
    {
        redraws[nredraw++] = w;
    }
}
static void work(const W *w, short *o)
{
    o[1] = w->at.x + 1;
    o[2] = w->at.y + 20;
    o[3] = w->at.w - 2;
    o[4] = w->at.h - 21;
}
static void done(void)
{
    int i;
    for (i = 0; i < ntext; i++)
    {
        if (text[i].s[0])
        {
            printf("%d,%d %s\n", text[i].x, text[i].y, text[i].s);
        }
    }
}
static void event(short *in, short *out, short *m)
{
    char l[100], what[20];
    int a = 0, b = 0;
    out[0] = 0;
    out[1] = mouse[0];
    out[2] = mouse[1];
    if (nredraw)
    {
        int w = redraws[0];
        memmove(redraws, redraws + 1, --nredraw * sizeof redraws[0]);
        memset(m, 0, 16);
        m[0] = 20;
        m[3] = w;
        memcpy(m + 4, &win[w].at, 8);
        out[0] = 16;
        return;
    }
    if (!started++)
    {
        todo = getenv("MOCK") ? fopen(getenv("MOCK"), "r") : NULL;
    }
    if (!todo || !fgets(l, sizeof l, todo) || sscanf(l, "%19s %i %i", what, &a, &b) < 1 || !strcmp(what, "quit"))
    {
        if (started > 400)
        {
            fprintf(stderr, "mock: the program does not end\n");
            exit(3);
        }
        memset(m, 0, 16);
        m[0] = 50;                              /* AP_TERM */
        out[0] = 16;
    }
    else if (!strcmp(what, "click") && in[0] & 2)
    {
        out[0] = 2;
        out[1] = mouse[0] = win[1].at.x + 1 + a;
        out[2] = mouse[1] = win[1].at.y + 20 + b;
        out[3] = 1;
        out[6] = 1;
    }
    else if (!strcmp(what, "key"))
    {
        out[0] = 1;
        out[5] = a;
    }
    else
    {
        out[0] = 32;
    }
}
static void aes(short *c, short *g, short *in, short *out, intptr_t *addr)
{
    int i;
    memset(out, 0, c[2] * 2);
    out[0] = 1;
    switch (c[0])
    {
    case 10: g[0] = 0x410; g[1] = -1; g[2] = 3; out[0] = 3; break;
    case 13: out[0] = -1; break;
    case 25: event(in, out, (short *)addr[0]); break;
    case 43: out[0] = mock_find((void *)addr[0], in[2], in[3]); break;
    case 77: out[1] = 8; out[2] = 16; out[3] = 9; out[4] = 18; break;
    case 79: out[1] = mouse[0]; out[2] = mouse[1]; break;
    case 100:
        for (i = 1; i < 31 && win[i].used; i++)
        {
        }
        win[i].used = 1;
        out[0] = i;
        break;
    case 101: memcpy(&win[in[0]].at, in + 1, 8); win[in[0]].open = 1; top = in[0]; redraw(in[0]); break;
    case 102: win[in[0]].open = 0; top = 0; for (i = 1; i < 32; i++) if (win[i].open) top = i; break;
    case 103: memset(&win[in[0]], 0, sizeof(W)); break;
    case 104:
        switch (in[1])
        {
        case 4: case 5: case 7: case 11:
            if (!in[0])
            {
                out[2] = in[1] == 4 ? 19 : 0;
                out[3] = 640;
                out[4] = in[1] == 4 ? 381 : 400;
            }
            else if (in[1] == 4 || in[1] == 11)
            {
                work(&win[in[0]], out);
            }
            else
            {
                memcpy(out + 1, &win[in[0]].at, 8);
            }
            break;
        case 10: out[1] = top; break;
        }
        break;
    case 105: if (in[1] == 5) { memcpy(&win[in[0]].at, in + 2, 8); redraw(in[0]); } if (in[1] == 10) top = in[0]; break;
    case 106:
        out[0] = 0;
        for (i = 1; i < 32; i++)
        {
            if (win[i].open && in[0] >= win[i].at.x && in[0] < win[i].at.x + win[i].at.w && in[1] >= win[i].at.y && in[1] < win[i].at.y + win[i].at.h)
            {
                out[0] = i;
            }
        }
        break;
    case 108: i = in[0] ? 1 : -1; out[1] = in[2] + i; out[2] = in[3] + 20 * i; out[3] = in[4] - 2 * i; out[4] = in[5] - 21 * i; break;
    case 125: *(char **)addr[0] = NULL; break;
    case 130: out[0] = 0; break;
    }
}
static void vdi(short *c, short *in, short *pts, short *out, short *ptsout)
{
    int i, k;
    switch (c[0])
    {
    case 100: case 102:
        memset(out, 0, 90);
        memset(ptsout, 0, 24);
        out[0] = 639; out[1] = 399; out[3] = out[4] = 372; out[13] = 2;
        if (c[0] == 102 && in[0])
        {
            out[4] = 1;
        }
        c[6] = 1;
        break;
    case 116: memset(ptsout, 0, 16); ptsout[2] = ptsout[4] = c[3] * 8; ptsout[5] = ptsout[7] = 16; break;
    case 38: out[0] = 1;                        /* fall through */
    case 12: ptsout[0] = 6; ptsout[1] = 13; ptsout[2] = 8; ptsout[3] = 16; break;
    case 26: out[0] = in[0]; out[1] = out[2] = out[3] = in[0] ? 0 : 1000; break;
    case 21: out[0] = 1; break;
    case 8:
        for (i = 0; i < ntext && (text[i].x != pts[0] || text[i].y != pts[1]); i++)
        {
        }
        if (i < 2000)
        {
            text[i].x = pts[0];
            text[i].y = pts[1];
            for (k = 0; k < c[3] && k < 129; k++)
            {
                text[i].s[k] = (char)in[k];
            }
            text[i].s[k] = 0;
            ntext = i == ntext ? i + 1 : ntext;
        }
        break;
    default: out[0] = 0;
    }
}
int gemtrap(void *pb, int which)
{
    static int first;
    void **p = pb;
    if (!first++)
    {
        atexit(done);
    }
    if (which == 200)
    {
        aes(p[0], p[1], p[2], p[3], p[4]);
    }
    else
    {
        vdi(p[0], p[1], p[2], p[3], p[4]);
    }
    return 0;
}
/* ---- the system ---- */
static char *here(const char *n, char *b)
{
    const char *q = strrchr(n, '\\');
    strcpy(b, q ? q + 1 : n[0] && n[1] == ':' ? n + 2 : n);
    return b;
}
void *Malloc(long n) { return n < 0 ? (void *)0x100000L : malloc(n); }
void *Mxalloc(long n, short mode) { (void)mode; return Malloc(n); }
long Mfree(void *p) { free(p); return 0; }
long Fopen(const char *n, short mode) { char b[200]; int h = open(here(n, b), mode); return h < 0 ? -33 : h; }
long Fcreate(const char *n, short a) { char b[200]; int h = open(here(n, b), O_RDWR | O_CREAT | O_TRUNC, 0644); (void)a; return h < 0 ? -36 : h; }
long Fclose(short h) { return close(h); }
long Fread(short h, long n, void *b) { return read(h, b, n); }
long Fwrite(short h, long n, const void *b) { return write(h, b, n); }
long Fseek(long at, short h, short how) { return lseek(h, at, how); }
long Fdelete(const char *n) { char b[200]; return unlink(here(n, b)) ? -33 : 0; }
long Frename(short z, const char *a, const char *c) { char b[200], d[200]; (void)z; return rename(here(a, b), here(c, d)) ? -33 : 0; }
long Fattrib(const char *n, short set, short a) { char b[200]; (void)set; (void)a; return access(here(n, b), 0) ? -33 : 0; }
short Dgetdrv(void) { return 2; }
long Dsetdrv(short d) { (void)d; return 4; }
long Dgetpath(char *b, short d) { (void)d; *b = 0; return 0; }
long Dsetpath(const char *p) { (void)p; return 0; }
long Cconws(const char *s) { return fputs(s, stderr); }
long Cconis(void) { return 0; }
long Cnecin(void) { return 0; }
long Kbshift(short v) { (void)v; return 0; }
long Pexec(short m, const char *a, const char *b, const char *c) { (void)m; (void)a; (void)b; (void)c; return -33; }
short Sversion(void) { return 0x4000; }
long Syield(void) { return 0; }
long Random(void) { return 12345; }
long Tgetdate(void) { return 47 << 9 | 1 << 5 | 2; }
long Tgettime(void) { return 12 << 11 | 34 << 5; }
long Dcreate(const char *n) { (void)n; return -36; }
long Ddelete(const char *n) { (void)n; return -36; }
static void *dta;
long Fsetdta(void *p) { dta = p; return 0; }
void *Fgetdta(void) { return dta; }
long Fsfirst(const char *n, int a) { (void)n; (void)a; return -33; }
long Fsnext(void) { return -49; }
long Fxattr(int l, const char *n, void *x) { (void)l; (void)n; (void)x; return -32; }
long Dpathconf(const char *p, int w) { (void)p; (void)w; return -32; }
long Dopendir(const char *p, short f) { (void)p; (void)f; return -32; }
long Dreaddir(short n, long h, char *b) { (void)n; (void)h; (void)b; return -32; }
long Dclosedir(long h) { (void)h; return 0; }
long Fdatime(void *t, int h, int s) { (void)h; (void)s; memset(t, 0, 4); return 0; }
long Finstat(int h) { (void)h; return 0; }
long Fdup(int h) { return dup(h); }
long Fforce(int a, int b) { (void)a; (void)b; return 0; }
long Pwaitpid(int p, int n, void *u) { (void)p; (void)n; (void)u; return 0; }
short Pgetpid(void) { return 3; }
long Pkill(short p, short s) { (void)p; (void)s; return 0; }
long Psignal(int s, void (*h)(long)) { (void)s; (void)h; return 0; }
long Fcntl(short h, long a, short c) { (void)h; (void)a; (void)c; return -32; }
long Bconstat(int d) { (void)d; return 0; }
long Bconin(int d) { (void)d; return 0; }
long Keytbl(void) { return 0; }
long Psetpgrp(int p, int g) { (void)p; (void)g; return 0; }
long Prenice(int p, int n) { (void)p; (void)n; return 0; }
uint32_t nv_addr(const void *p) { return (uint32_t)(uintptr_t)p; }      /* not good for anything: it is only looked at */
void *nv_ptr(uint32_t a) { (void)a; return NULL; }
int nv_word(const void *p) { const uint8_t *b = p; return (int16_t)(b[0] << 8 | b[1]); }
int32_t nv_long(const void *p) { const uint8_t *b = p; return (int32_t)((uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]); }
void nv_set_word(void *p, int v) { uint8_t *b = p; b[0] = (uint8_t)(v >> 8); b[1] = (uint8_t)v; }
void nv_set_long(void *p, int32_t v) { uint8_t *b = p; b[0] = (uint8_t)(v >> 24); b[1] = (uint8_t)(v >> 16); b[2] = (uint8_t)(v >> 8); b[3] = (uint8_t)v; }
