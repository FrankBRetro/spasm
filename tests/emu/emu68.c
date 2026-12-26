/* Runs an Atari .PRG/.TTP/.TOS on the host: GEMDOS console and files, enough for tests.
 * emu68 [-max millions] [-gem script.txt] program.prg [arguments]
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "cpu.h"
extern uint32_t *prof;
#include "emu68.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <time.h>

uint32_t brk_, basepage; static int depth; static FILE *fh[40]; static bool running; static int retcode; static FILE *redir; static bool mint, lfn; static DIR *ld; static uint32_t envp;
#define OUT (redir ? redir : stdout)
static uint32_t dta;
void fault(int v, const char *why) {
    static const char *const n[] = { "","","bus error","address error","illegal instruction","division by zero","CHK","TRAPV","privilege violation","trace","line A","line F" };
    fflush(stdout); fprintf(stderr, "\n68000 exception %d (%s) at $%x (program+$%x)%s\n", v, v < 12 ? n[v] : "?", pc, pc - basepage - 0x100, why ? why : "");
    for (int i = 0; i < 16; i++) fprintf(stderr, "%c%d=%08x%s", i < 8 ? 'd' : 'a', i & 7, R[i], i % 8 == 7 ? "\n" : " ");
    exit(99);
}
uint32_t stk(int off, int z) { return rd(R[15] + (uint32_t)off, z); }
char *gstr(uint32_t a) { static char b[4][1024]; static int k; char *p = b[k++ & 3]; int i = 0; while (i < 1023 && (p[i] = (char)rd(a + (uint32_t)i, 1))) i++; p[i] = 0; return p; }
/* C:\DIR\NAME.EXT to a host path, any case */
/* EMU_FLOPPY=n: drive A: is a disk of so many bytes, the folder A1; the script puts another one in with  disk 2.   EMU_DATES=1: files have their real dates */
int floppy = 1; static long floppy_size(void) { const char *c = getenv("EMU_FLOPPY"); return c ? atol(c) : 0; }
static uint32_t when(const struct stat *st) { if (!getenv("EMU_DATES")) return 0x5d976000u; struct tm *t = gmtime(&st->st_mtime); return (uint32_t)((t->tm_year - 80) << 9 | (t->tm_mon + 1) << 5 | t->tm_mday) << 16 | (uint32_t)(t->tm_hour << 11 | t->tm_min << 5 | t->tm_sec / 2); }
static bool on_a(const char *g) { return floppy_size() && (g[0] & 0xdf) == 'A' && g[1] == ':'; }
static long floppy_free(void) { char d[20], f[400]; long n = floppy_size(); sprintf(d, "./A%d", floppy); DIR *q = opendir(d); struct dirent *e; struct stat st; if (q) { while ((e = readdir(q))) { snprintf(f, sizeof f, "%s/%s", d, e->d_name); if (!stat(f, &st) && S_ISREG(st.st_mode)) n -= (st.st_size + 1023) & ~1023; } closedir(q); } return n < 0 ? 0 : n; }
static uint32_t fdates[40]; static char fnames[40][300]; static bool f_on_a[40];
static char cwd_[200];                           /* the current folder: "" or "\\TEXTS" */
static char *host(const char *g) {
    static char o[1200]; char t[1024]; int n = 0; if (*g == '/') { snprintf(o, sizeof o, "%s", g); return o; }   /* a host path, from the tests */
    if (strchr(g, '/')) return strcpy(o, "./no/such/file");       /* GEMDOS has no / in a path */
    bool a_ = on_a(g); if (isalpha((unsigned char)g[0]) && g[1] == ':') g += 2; char full_[1300]; if (*cwd_ && !a_ && *g != '\\') { snprintf(full_, sizeof full_, "%s\\%s", cwd_, g); g = full_; } while (*g == '\\') g++;
    for (; *g && n < 1000; g++) t[n++] = *g == '\\' ? '/' : *g;
    t[n] = 0; strcpy(o, "./"); if (a_) sprintf(o, "./A%d/", floppy); char *p = strtok(t, "/");
    while (p) { char *q = strtok(NULL, "/"); DIR *d = opendir(o); struct dirent *e; const char *use = p; static char f[300]; if (d) { while ((e = readdir(d))) if (!strcasecmp(e->d_name, p)) { snprintf(f, sizeof f, "%s", e->d_name); use = f; if (!strcmp(f, p)) break; } closedir(d); } strcat(o, use); if (q) strcat(o, "/"); p = q; }
    return o;
}
static uint32_t alloc_(uint32_t n) { uint32_t a = (brk_ + 15) & ~15u; if (a + n > memsize - 0x10000) return 0; brk_ = a + n; return a; }
uint32_t emu_alloc(uint32_t n) { return alloc_(n); }
static struct { uint32_t a, n; } blk[4000]; static int nblk;
static uint32_t Malloc(int32_t n) {
    if (n == -1) return memsize - 0x10000 - brk_;
    n = (n + 15) & ~15; for (int i = 0; i < nblk; i++) if (blk[i].n >> 31 && (blk[i].n & 0x7fffffff) >= (uint32_t)n) { blk[i].n &= 0x7fffffff; return blk[i].a; }
    uint32_t a = alloc_((uint32_t)n); if (a && nblk < 4000) { blk[nblk].a = a; blk[nblk++].n = (uint32_t)n; } return a;
}
static int32_t load(const char *name, const char *cmd, uint32_t *bp) {     /* -33 not found, -66 not a program */
    FILE *f = fopen(host(name), "rb"); if (!f) return -33; static uint8_t h[28]; if (fread(h, 1, 28, f) != 28 || h[0] != 0x60 || h[1] != 0x1a) { fclose(f); return -66; }
#define L(o) ((uint32_t)h[o] << 24 | (uint32_t)h[o+1] << 16 | (uint32_t)h[o+2] << 8 | h[o+3])
    uint32_t t = L(2), d = L(6), b = L(10), s = L(14), base = alloc_(0x100); uint32_t top = memsize - 0x20000 * (uint32_t)(depth + 1); if (base + 0x100 + t + d + b > top) { fclose(f); return -39; }
    memset(mem + base, 0, top - base); if (fread(mem + base + 0x100, 1, t + d, f) != t + d) { fclose(f); return -66; } fseek(f, 28 + (long)(t + d + s), SEEK_SET);
    int c[4]; for (int i = 0; i < 4; i++) c[i] = fgetc(f); uint32_t o = (uint32_t)c[0] << 24 | (uint32_t)c[1] << 16 | (uint32_t)c[2] << 8 | (uint32_t)c[3];
    if (o && c[3] != EOF) { uint32_t p = base + 0x100; for (;;) { wr(p + o, rd(p + o, 4) + p, 4); int x; while ((x = fgetc(f)) == 1) o += 254; if (x <= 0) break; o += (uint32_t)x; } }
    fclose(f); wr(base, base, 4); wr(base + 4, top, 4); wr(base + 8, base + 0x100, 4); wr(base + 12, t, 4); wr(base + 16, base + 0x100 + t, 4); wr(base + 20, d, 4); wr(base + 24, base + 0x100 + t + d, 4); wr(base + 28, b, 4); wr(base + 32, base + 0x80, 4); wr(base + 0x24, basepage, 4);
    size_t cl = strlen(cmd); if (cl > 126) cl = 126; bool av = false; for (uint32_t e = envp; e && rd(e, 1) && !av; e += (uint32_t)strlen(gstr(e)) + 1) av = !strncmp(gstr(e), "ARGV=", 5); mem[base + 0x80] = (uint8_t)cl; memcpy(mem + base + 0x81, cmd, cl); if (av) mem[base + 0x80] = 127; wr(base + 0x2c, envp ? envp : 0x700, 4); envp = 0; brk_ = top; *bp = base; return 0;
}
static int run(uint32_t bp) {
    uint32_t sv[16], spc = pc, su = usp_, ss = ssp_, sb = basepage; uint16_t sr = get_sr(); bool rr = running; memcpy(sv, R, sizeof sv);
    depth++; basepage = bp; set_sr(0x2000); R[15] = 0x8000 + 0x400u * (uint32_t)depth; ssp_ = R[15]; set_sr(0); memset(R, 0, sizeof R); R[15] = rd(bp + 4, 4) - 8; wr(R[15] + 4, bp, 4); wr(R[15], 0, 4); if (depth == 1 && getenv("EMU_ACC")) { R[8] = bp; R[15] = 0x5000; } pc = bp + 0x100; running = true; retcode = 0;
    while (running) { if (steps > maxsteps) { fflush(stdout); fprintf(stderr, "\nstopped: too many instructions (pc program+$%x)\n", pc - bp - 0x100); exit(98); } step(); }
    int rc = retcode; depth--; running = rr; set_sr(0x2000); ssp_ = ss; set_sr(sr); memcpy(R, sv, sizeof sv); usp_ = su; pc = spc; basepage = sb; return rc;
}
uint64_t maxsteps = 400000000;
/* programs in the background have in truth ended before we look; EMU_PIPE=n lets only n letters at a time through their pipes, so that they seem to go on */
static struct Kid { int pid, code; bool seen; } kids[64]; static int nkid; static int piped[40]; static char pipes[40][300];
int32_t pexec(int mode, const char *name, const char *cmd, uint32_t bp) {
    uint32_t sb = brk_; int32_t e = 0; int c0 = nblk;
    if (mode == 0 || mode == 3 || mode == 100) { e = load(name, cmd, &bp); if (e) { brk_ = sb; return e; } if (mode == 3) return (int32_t)bp; }
    if (mode == 100 && !mint) { brk_ = sb; return -32; }
    if (mode == 100) { int rc = run(bp); brk_ = sb; nblk = c0; kids[nkid & 63] = (struct Kid){ 6 + nkid, rc, false }; return 6 + nkid++; }
    e = run(bp); if (mode == 0) { brk_ = sb; nblk = c0; } return e;
}
static DIR *sd; static char spat[64], sdir[1200];
static bool wild(const char *p, const char *s) { if (!*p) return !*s; if (*p == '*') { if (p[1] == '.' && !strchr(s, '.')) return wild(p + 2, ""); for (;; s++) { if (wild(p + 1, s)) return true; if (!*s) return false; } } return *s && (*p == '?' || toupper((unsigned char)*p) == toupper((unsigned char)*s)) && wild(p + 1, s + 1); }
static int32_t snext(void) {
    struct dirent *e; if (!sd) return -49;
    while ((e = readdir(sd))) { char f[1500]; struct stat st; const char *n = e->d_name; const char *dot = strrchr(n, '.'); size_t b = dot ? (size_t)(dot - n) : strlen(n); if (*n == '.' || b > 8 || (dot && strlen(dot) > 4) || !wild(spat, n)) continue; snprintf(f, sizeof f, "%s%s", sdir, n); if (stat(f, &st)) continue; wr(dta + 21, S_ISDIR(st.st_mode) ? 0x10 : 0, 1); { uint32_t w_ = when(&st); wr(dta + 22, getenv("EMU_DATES") ? w_ << 16 | w_ >> 16 : 0, 4); } wr(dta + 26, (uint32_t)st.st_size, 4); size_t i = 0; for (; n[i]; i++) wr(dta + 30 + (uint32_t)i, (uint32_t)toupper((unsigned char)n[i]), 1); wr(dta + 30 + (uint32_t)i, 0, 1); return 0; }
    closedir(sd); sd = NULL; return -49;
}
/* calls a routine and comes back */
static void subr(uint32_t a) { uint16_t sr = get_sr(); uint32_t sp, back = pc; set_sr((uint16_t)(sr | 0x2000)); sp = R[15]; R[15] -= 4; wr(R[15], 0xfffffe, 4); pc = a; while (pc != 0xfffffe) step(); R[15] = sp; set_sr(sr); pc = back; }
void emu_call(uint32_t a) { uint32_t sp = R[15], back = pc; R[15] -= 4; wr(R[15], 0xfffffe, 4); pc = a; while (pc != 0xfffffe) step(); R[15] = sp; pc = back; }     /* in user mode, as the AES does it */
static void endproc(void) { uint32_t v = rd(0x408, 4); if (v) { wr(0x408, 0, 4); subr(v); } }
static void gemdos(void) {
    int f = (int)stk(0, 2); uint32_t r = 0; int h; FILE *p;
    switch (f) {
    case 0: endproc(); running = false; break; case 0x4c: retcode = (int)(int16_t)stk(2, 2); endproc(); running = false; break;
    case 1: case 7: case 8: { fflush(stdout); int c = getchar(); r = c == EOF ? 0 : (uint32_t)c; break; }
    case 2: fputc((int)stk(2, 2) & 255, OUT); break; case 6: { int c = (int)stk(2, 2) & 255; if (c != 255) fputc(c, OUT); break; }
    case 9: fputs(gstr(stk(2, 4)), OUT); break;
    case 10: { uint32_t b = stk(2, 4); int n = 0, c, m = (int)rd(b, 1); fflush(stdout); while ((c = getchar()) != EOF && c != '\n') if (n < m) wr(b + 2 + (uint32_t)n++, (uint32_t)c, 1); wr(b + 1, (uint32_t)n, 1); break; }
    case 11: r = 0; break; case 0x19: r = 2; break; case 0x0e: r = lfn ? 12 : 4; break; case 0x1a: dta = stk(2, 4); break; case 0x2f: r = dta; break;
    case 0x20: { uint32_t a = stk(2, 4); if (a == 1) { r = fS ? 0xffffffffu : 0; break; } if (fS) { usp_ = R[15]; uint32_t sp = R[15]; R[15] = a ? a : sp; set_sr((uint16_t)(get_sr() & ~0x2000)); R[15] = sp; } else { uint32_t old = ssp_, sp = R[15]; if (a) ssp_ = a; set_sr((uint16_t)(get_sr() | 0x2000)); R[15] = sp; r = old; } break; }
    case 0x2a: r = 0x5d97; break; case 0x2c: r = getenv("EMU_TIME") ? (uint32_t)atoi(getenv("EMU_TIME")) : 0x6000; break; case 0x30: r = 0x1900; break; case 0x47: { uint32_t b = stk(2, 4); for (int i = 0; ; i++) { wr(b + (uint32_t)i, (uint8_t)cwd_[i], 1); if (!cwd_[i]) break; } break; }
    case 0x36: { uint32_t b = stk(2, 4); if (floppy_size() && stk(6, 2) == 1) { wr(b, (uint32_t)(floppy_free() / 1024), 4); wr(b + 4, (uint32_t)(floppy_size() / 1024), 4); wr(b + 8, 512, 4); wr(b + 12, 2, 4); break; } wr(b, 20000, 4); wr(b + 4, 60000, 4); wr(b + 8, 512, 4); wr(b + 12, 2, 4); break; }          /* Dfree: 60 MB, 20 of them free */
    case 0x3a: r = rmdir(host(gstr(stk(2, 4)))) ? (uint32_t)-36 : 0; break;
    case 0x39: r = mkdir(host(gstr(stk(2, 4))), 0777) ? (uint32_t)-36 : 0; break; case 0x3b: { char n[260]; struct stat st; const char *g = gstr(stk(2, 4)); r = 0; if (g[0] && g[1] == ':') g += 2; if (!strcmp(g, "..")) { char *q = strrchr(cwd_, '\\'); if (q) *q = 0; break; } if (*g == '\\') snprintf(n, sizeof n, "%s", g); else if (!*g || !strcmp(g, ".")) break; else snprintf(n, sizeof n, "%s\\%s", cwd_, g); { size_t k = strlen(n); while (k && n[k-1] == '\\') n[--k] = 0; } if (*n && (stat(host(n), &st) || !S_ISDIR(st.st_mode))) { r = (uint32_t)-34; break; } snprintf(cwd_, sizeof cwd_, "%s", n); break; }
    case 0x3c: case 0x3d: { const char *n = gstr(stk(2, 4)); int md = (int)stk(6, 2) & 7; if (!strncasecmp(n, "U:\\PIPE\\", 8)) { static char at[300]; if (!mint) { r = (uint32_t)-34; break; } snprintf(at, sizeof at, "/tmp/emupipe%d-%.100s", (int)getpid(), n + 8); for (h = 6; h < 40 && fh[h]; h++) ; if (h == 40 || !(fh[h] = fopen(at, f == 0x3c ? "w+b" : "r+b"))) { r = (uint32_t)-35; break; } if (f == 0x3c) { piped[h] = 6 + nkid; strcpy(pipes[h], at); } r = (uint32_t)h; break; } if (!strcasecmp(n, "con:")) { r = (uint32_t)-1; break; } for (h = 6; h < 40 && fh[h]; h++) ; p = h < 40 ? fopen(host(n), f == 0x3c ? "w+b" : md ? "r+b" : "rb") : NULL; struct stat st; if (p && !fstat(fileno(p), &st) && S_ISDIR(st.st_mode)) { fclose(p); p = NULL; } if (!p) r = (uint32_t)(h == 40 ? -35 : -33); else { fh[h] = p; r = (uint32_t)h; snprintf(fnames[h], sizeof fnames[h], "%s", host(n)); f_on_a[h] = on_a(n); fdates[h] = 0; } break; }
    case 0x3e: h = (int)stk(2, 2); if (h < 6 || h >= 40 || !fh[h]) r = h < 6 ? 0 : (uint32_t)-37; else { fclose(fh[h]); if (fdates[h]) { uint32_t w_ = fdates[h]; struct tm t = { 0 }; t.tm_year = (int)(w_ >> 25) + 80; t.tm_mon = (int)(w_ >> 21 & 15) - 1; t.tm_mday = (int)(w_ >> 16 & 31); t.tm_hour = (int)(w_ >> 11 & 31); t.tm_min = (int)(w_ >> 5 & 63); t.tm_sec = (int)(w_ & 31) * 2; struct timespec ts[2]; ts[0].tv_sec = ts[1].tv_sec = timegm(&t); ts[0].tv_nsec = ts[1].tv_nsec = 0; utimensat(AT_FDCWD, fnames[h], ts, 0); fdates[h] = 0; } fh[h] = NULL; if (piped[h]) unlink(pipes[h]); piped[h] = 0; } break;
    case 0x3f: case 0x40: { h = (int)stk(2, 2); uint32_t n = stk(4, 4), a = stk(8, 4); p = h < 6 ? (f == 0x3f ? stdin : h == 2 ? stderr : OUT) : h < 40 ? fh[h] : NULL; if (!p) { r = (uint32_t)-37; break; } if (a + n > memsize) { r = (uint32_t)-1; break; } if (h >= 6) fseek(p, 0, SEEK_CUR);
        if (f == 0x3f && h < 6) { fflush(stdout); int c = 0; r = 0; while (r < n && (c = getchar()) != EOF && c != '\n') mem[a + r++] = (uint8_t)c; break; } if (f == 0x40 && h >= 6 && f_on_a[h]) { fflush(p); long left = floppy_free(); if ((long)n > left) n = (uint32_t)left; } r = (uint32_t)(f == 0x3f ? fread(mem + a, 1, n, p) : fwrite(mem + a, 1, n, p)); break; }
    case 0x41: r = unlink(host(gstr(stk(2, 4)))) ? (uint32_t)-33 : 0; break;
    case 0x42: { int32_t o = (int32_t)stk(2, 4); h = (int)stk(6, 2); int w = (int)stk(8, 2); if (h < 6 || h >= 40 || !fh[h]) { r = (uint32_t)-37; break; } fseek(fh[h], o, w); r = (uint32_t)ftell(fh[h]); break; }
    case 0x43: { struct stat st; r = stat(host(gstr(stk(2, 4))), &st) ? (uint32_t)-33 : S_ISDIR(st.st_mode) ? 0x10 : 0; break; }
    case 0x44: case 0x48: r = f == 0x44 && (int32_t)stk(2, 4) == -1 ? Malloc(-1) : Malloc((int32_t)stk(2, 4)); break;
    case 0x49: { uint32_t a = stk(2, 4); r = (uint32_t)-40; for (int i = 0; i < nblk; i++) if (blk[i].a == a && !(blk[i].n >> 31)) { blk[i].n |= 0x80000000u; r = 0; break; } break; }
    case 0x4a: { uint32_t a = stk(4, 4), n = stk(8, 4); if (a == basepage) brk_ = a + n; break; }
    case 0x4b: { int m = (int)stk(2, 2); uint32_t a = stk(4, 4), c = stk(8, 4); char cmd[130] = ""; if (m != 4 && c) { int n = (int)rd(c, 1); envp = stk(12, 4); if (n > 126) n = (int)strlen(gstr(c + 1)); for (int i = 0; i < n; i++) cmd[i] = (char)rd(c + 1 + (uint32_t)i, 1); cmd[n] = 0; } char nm[300]; snprintf(nm, sizeof nm, "%s", m == 4 || m == 6 ? "" : gstr(a)); fflush(stdout); r = (uint32_t)pexec(m == 6 ? 4 : m, nm, cmd, c); break; }
    case 0x45: r = stk(2, 2) == 1 ? 30 : 31; break; case 0x46: { int h1 = (int)stk(2, 2), h2 = (int)stk(4, 2); if (h1 == 1) { if (redir) fflush(redir); redir = h2 >= 30 && h2 < 34 ? NULL : fh[h2]; } r = 0; break; }
    case 0x4e: { char t[1200]; strcpy(t, host(gstr(stk(2, 4)))); char *q = strrchr(t, '/'); snprintf(spat, sizeof spat, "%.60s", q ? q + 1 : t); if (q) q[1] = 0; strcpy(sdir, t); if (sd) closedir(sd); sd = opendir(sdir); r = sd ? (uint32_t)snext() : (uint32_t)-33; break; }
    case 0x4f: r = (uint32_t)snext(); break;
    case 0x56: { char t[1200]; strcpy(t, host(gstr(stk(4, 4)))); r = rename(t, host(gstr(stk(8, 4)))) ? (uint32_t)-33 : 0; break; }
    case 0x57: h = (int)stk(6, 2); r = 0; if (getenv("EMU_DATES") && h >= 6 && h < 40 && stk(8, 2)) { fdates[h] = rd(stk(2, 4) + 2, 2) << 16 | rd(stk(2, 4), 2); if (!fdates[h]) fdates[h] = 1; } break;
    /* long names, with EMU_LONG; without it even a multitasking system has only Fsfirst here. Drive D: has 8.3 names */
    case 0x124: r = !lfn ? (uint32_t)-32 : stk(6, 2) != 3 ? (uint32_t)-32 : (gstr(stk(2, 4))[0] & 0xdf) == 'D' ? 12 : 255; break;
    case 0x128: r = (uint32_t)-32; if (lfn) { if (ld) closedir(ld); ld = opendir(host(gstr(stk(2, 4)))); r = ld ? 0x123456 : (uint32_t)-34; } break;
    case 0x129: { struct dirent *e = ld ? readdir(ld) : NULL; uint32_t b = stk(8, 4); if (!e) { r = (uint32_t)-49; break; } if (strlen(e->d_name) + 5 > stk(2, 2)) { r = (uint32_t)-64; break; } wr(b, 1, 4); for (int i = 0; ; i++) { wr(b + 4 + (uint32_t)i, (uint8_t)e->d_name[i], 1); if (!e->d_name[i]) break; } r = 0; break; }
    case 0x12b: if (ld) closedir(ld); ld = NULL; r = 0; break;
    case 0x12c: { struct stat st; uint32_t b = stk(8, 4); r = (uint32_t)-32; if (!lfn) break; r = (uint32_t)-33; if (stat(host(gstr(stk(4, 4))), &st)) break; for (int i = 0; i < 52; i++) wr(b + (uint32_t)i, 0, 1); wr(b, S_ISDIR(st.st_mode) ? 0x41ff : 0x81ff, 2); wr(b + 16, (uint32_t)st.st_size, 4); { uint32_t w_ = when(&st); wr(b + 28, w_ & 0xffff, 2); wr(b + 30, w_ >> 16, 2); } wr(b + 40, S_ISDIR(st.st_mode) ? 0x10 : 0, 2); r = 0; break; }
    case 0x10b: r = mint ? 5 : (uint32_t)-32; break;
    case 0x13a: { int want = (int)(int16_t)stk(2, 2); r = !mint ? (uint32_t)-32 : 0; if (mint) for (h = 0; h < 64; h++) if (kids[h].pid && !kids[h].seen && (want <= 0 || want == kids[h].pid)) { bool busy = false; for (int i = 6; i < 40; i++) if (piped[i] == kids[h].pid && fh[i]) { long at = ftell(fh[i]); fseek(fh[i], 0, SEEK_END); busy = ftell(fh[i]) > at; fseek(fh[i], at, SEEK_SET); } if (busy) continue; kids[h].seen = true; r = (uint32_t)kids[h].pid << 16 | (uint32_t)(kids[h].code & 255); break; } break; }         /* as MiNT 1.0 does */
    case 0x105: { r = !mint ? (uint32_t)-32 : (uint32_t)-37; h = (int)stk(2, 2); if (h >= 6 && h < 40 && fh[h]) { long at = ftell(fh[h]), n; fseek(fh[h], 0, SEEK_END); n = ftell(fh[h]) - at; fseek(fh[h], at, SEEK_SET); if (getenv("EMU_PIPE") && n > atoi(getenv("EMU_PIPE"))) n = atoi(getenv("EMU_PIPE")); r = (uint32_t)n; } break; }
    case 0x10e: case 0x112: r = mint ? 0 : (uint32_t)-32; break;
    case 0xff: r = mint ? 0 : (uint32_t)-32; break;
    case 0x127: { static int nice_; nice_ += (int)(int16_t)stk(4, 2); printf("PRENICE %d %d\n", (int)(int16_t)stk(2, 2), (int)(int16_t)stk(4, 2)); r = (uint32_t)nice_; break; }
    case 0x111: { int who = (int)(int16_t)stk(2, 2); if (who < 0) who = -who; printf("PKILL %d %d\n", who, (int)stk(4, 2)); for (int i = 6; i < 40; i++) if (piped[i] == who && fh[i]) fseek(fh[i], 0, SEEK_END); for (h = 0; h < 64; h++) if (kids[h].pid == who) kids[h].code = 15; r = 0; break; }
    default: r = (uint32_t)-32;         /* no MiNT calls: programs must cope */
    }
    R[0] = r;
}
/* DMA sound: EMU_SOUND=1 an STE, 2 a Falcon. It plays a sixth of the ring whenever somebody asks where it is; what is played goes into the file SOUND.OUT */
static struct { uint8_t r[64]; uint32_t from, to, at; bool on; FILE *f; } snd; static int snd_kind;
static void snd_begin(uint32_t a, uint32_t b, const char *how) { snd.from = snd.at = a; snd.to = b; snd.on = true; printf("SOUND %s, ring of %u\n", how, b - a); if (!snd.f) snd.f = fopen("SOUND.OUT", "wb"); }
static void snd_go(void) { if (!snd.on) return; uint32_t n = (snd.to - snd.from) / 6 & ~3u; while (n--) { if (snd.f) fputc((int)rd(snd.at, 1), snd.f); if (++snd.at >= snd.to) snd.at = snd.from; } }
static void snd_end(void) { if (snd.on) printf("SOUND ends\n"); snd.on = false; if (snd.f) fflush(snd.f); }
static uint32_t snd_rd(uint32_t a) { a &= 63; if (a == 9 || a == 11 || a == 13) { static int k; if (k++ % 6 == 0) snd_go(); } return a == 9 ? snd.at >> 16 & 255 : a == 11 ? snd.at >> 8 & 255 : a == 13 ? snd.at & 255 : snd.r[a]; }
static void snd_wr(uint32_t a, uint8_t v) { a &= 63; snd.r[a] = v; if (a != 1) return; if (!v) { snd_end(); return; } char b[60]; static const int rate[] = { 6258, 12517, 25033, 50066 }; sprintf(b, "%d %s%s", rate[snd.r[33] & 3], snd.r[33] & 128 ? "mono" : "stereo", v == 3 ? "" : " once"); snd_begin((uint32_t)(snd.r[3] << 16 | snd.r[5] << 8 | snd.r[7]), (uint32_t)(snd.r[15] << 16 | snd.r[17] << 8 | snd.r[19]), b); }
static bool snd_xbios(int f) {
    static uint32_t a, b; static int scale;
    switch (f) { case 128: R[0] = 1; return true; case 129: case 130: case 132: case 133: case 134: case 140: R[0] = 0; return true; case 131: a = stk(4, 4); b = stk(8, 4); R[0] = 0; return true; case 139: scale = (int)stk(8, 2); R[0] = 0; return true;
    case 136: if (stk(2, 2)) { char t[40]; sprintf(t, "%d Falcon", 98340 / (scale + 1)); snd_begin(a, b, t); } else snd_end(); R[0] = 0; return true; case 141: snd_go(); wr(stk(2, 4), snd.at, 4); R[0] = 0; return true; } return false;
}
static void xbios(void) { int f = (int)stk(0, 2); if (snd_kind == 2 && f >= 128 && f <= 141 && snd_xbios(f)) return; R[0] = f == 17 ? 0x1234567 + (uint32_t)steps : f == 4 ? 2 : 0; if (f == 38) { wr(0x4ba, rd(0x4ba, 4) + 5, 4); subr(stk(2, 4)); }          /* time goes by, for whoever reads the 200 Hz counter */  }
static void bios(void) { int f = (int)stk(0, 2); R[0] = 0; if (f == 3) putchar((int)stk(4, 2) & 255); if (f == 5) { uint32_t v = stk(2, 2) & 0x3fff, n = stk(4, 4); R[0] = rd(v * 4, 4); if (n != 0xffffffffu) wr(v * 4 < 8 ? 8 : v * 4, n, 4); } }
void trap_hook(int n) {
    uint32_t v = rd((32u + (uint32_t)n) * 4, 4); if (v) { exception(32 + n); return; }
    if (n == 1) gemdos(); else if (n == 14) xbios(); else if (n == 13) bios(); else if (n == 2) gem_trap(); else fault(32 + n, " trap without a handler");
}
int main(int argc, char **argv) {
    int i = 1; const char *script = NULL;
    for (; i < argc && argv[i][0] == '-'; i += 2) { if (!strcmp(argv[i], "-max") && i + 1 < argc) maxsteps = strtoull(argv[i+1], NULL, 0) * 1000000; else if (!strcmp(argv[i], "-gem") && i + 1 < argc) script = argv[i+1]; else break; }
    if (i >= argc) { fputs("usage: emu68 [-max millions] [-gem script] program [arguments]\n", stderr); return 1; }
    memsize = 0x400000; { const char *mb = getenv("EMU_KB"); if (mb) memsize = (uint32_t)atoi(mb) * 1024; } mem = calloc(1, memsize); brk_ = 0x10000; ssp_ = 0x8000; dta = 0x780; { const char *c = getenv("EMU_CPU"); if (c) { cpu_model = atoi(c) % 100; has_fpu = cpu_model == 40 || strstr(c, "fpu"); } }      /* EMU_CPU=68030, 68030fpu or 68040; the cookies say so */
    wr(0x5a0, 0x600, 4); wr(0x600, 0x5f435055, 4); wr(0x604, (uint32_t)cpu_model, 4); wr(0x608, 0x5f465055, 4); wr(0x60c, !has_fpu ? 0 : cpu_model == 40 ? 0x80000 : 0x60000, 4); { const char *c = getenv("EMU_SOUND"); snd_kind = c ? atoi(c) : 0; if (snd_kind) { wr(0x610, 0x5f534e44, 4); wr(0x614, snd_kind == 2 ? 0x27 : 3, 4); wr(0x618, 0, 4); if (snd_kind == 1) { io_rd = snd_rd; io_wr = snd_wr; } } else wr(0x610, 0, 4); } mem[0x4f2] = 0; gem_init(script); mint = getenv("EMU_MINT") != NULL; if (mint) { uint32_t j = 0x600; while (rd(j, 4)) j += 8; wr(j, 0x4d694e54, 4); wr(j + 4, 0x10c, 4); wr(j + 8, 0, 4); } lfn = getenv("EMU_LONG") != NULL;
    const char *prog = argv[i++]; char cmd[200] = ""; for (; i < argc; i++) { if (strlen(cmd) + strlen(argv[i]) > 124) break; if (*cmd) strcat(cmd, " "); strcat(cmd, argv[i]); }
    if (getenv("EMU_PROF")) prof = calloc(0x200000, 4);
    int32_t rc = pexec(0, prog, cmd, 0); fflush(stdout); gem_done(); if (rc < 0) { fprintf(stderr, "can't run %s: error %d\n", prog, rc); return 97; } if (prof) { FILE *f = fopen(getenv("EMU_PROF"), "w"); for (uint32_t k = 0; k < 0x200000; k++) if (prof[k]) fprintf(f, "%x %u\n", k * 2, prof[k]); fclose(f); }
    if (getenv("EMU_STEPS")) fprintf(stderr, "%llu instructions\n", (unsigned long long)steps); return rc & 255;
}
