/* Runs an Atari .PRG/.TTP/.TOS on the host: GEMDOS console and files, enough for tests.
 * emu68 [-max millions] [-gem script.txt] program.prg [arguments]
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <math.h>
#include <fcntl.h>
#include <poll.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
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
static struct { uint32_t a, n; } blk[4000]; static int nblk, blk0;          /* blk0: those before it belong to the program that has started this one */
/* as TOS has it: what is left of a free block stays free, and free neighbours become one */
#define FREE 0x80000000u
static uint32_t Malloc(int32_t n) {
    if (n == -1) { uint32_t most = memsize - 0x10000 - brk_; for (int i = blk0; i < nblk; i++) if (blk[i].n & FREE && (blk[i].n & ~FREE) > most) most = blk[i].n & ~FREE; return most; }
    n = (n + 15) & ~15; for (int i = blk0; i < nblk; i++) if (blk[i].n & FREE && (blk[i].n & ~FREE) >= (uint32_t)n) {
        uint32_t left = (blk[i].n & ~FREE) - (uint32_t)n; if (left && nblk < 4000) { memmove(&blk[i + 2], &blk[i + 1], (size_t)(nblk - i - 1) * sizeof *blk); blk[i + 1].a = blk[i].a + (uint32_t)n; blk[i + 1].n = left | FREE; nblk++; blk[i].n = (uint32_t)n; } else blk[i].n &= ~FREE;
        return blk[i].a;
    }
    uint32_t a = alloc_((uint32_t)n); if (a && nblk < 4000) { blk[nblk].a = a; blk[nblk++].n = (uint32_t)n; } return a;
}
static int32_t Mfree(uint32_t a) {
    for (int i = blk0; i < nblk; i++) if (blk[i].a == a && !(blk[i].n & FREE)) {
        blk[i].n |= FREE;
        for (int k = i > blk0 ? i - 1 : i; k <= i && k + 1 < nblk; ) if (blk[k].n & FREE && blk[k + 1].n & FREE && blk[k].a + (blk[k].n & ~FREE) == blk[k + 1].a) { blk[k].n += blk[k + 1].n & ~FREE; memmove(&blk[k + 1], &blk[k + 2], (size_t)(nblk - k - 2) * sizeof *blk); nblk--; } else k++;
        if (nblk > blk0 && blk[nblk - 1].n & FREE && blk[nblk - 1].a + (blk[nblk - 1].n & ~FREE) == brk_) brk_ = blk[--nblk].a;
        return 0;
    }
    return -40;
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
static uint64_t beam_at, fs_away, masked; static void beam(void);   /* EMU_MASKED=us: so long a change of threads keeps all interrupts off */
static int nth; static void th_turn(void);
static int run(uint32_t bp) {
    uint32_t sv[16], spc = pc, su = usp_, ss = ssp_, sb = basepage; uint16_t sr = get_sr(); bool rr = running; memcpy(sv, R, sizeof sv);
    depth++; basepage = bp; set_sr(0x2000); R[15] = 0x8000 + 0x400u * (uint32_t)depth; ssp_ = R[15]; set_sr(0); memset(R, 0, sizeof R); R[15] = rd(bp + 4, 4) - 8; wr(R[15] + 4, bp, 4); wr(R[15], 0, 4); if (depth == 1 && getenv("EMU_ACC")) { R[8] = bp; R[15] = 0x5000; } pc = bp + 0x100; running = true; retcode = 0;
    while (running) { if (steps > maxsteps) { fflush(stdout); fprintf(stderr, "\nstopped: too many instructions (pc program+$%x)\n", pc - bp - 0x100); exit(98); } step(); if ((nth || fs_away) && steps % 701 == 0) th_turn(); if (beam_at && steps >= beam_at) beam(); }
    int rc = retcode; depth--; running = rr; set_sr(0x2000); ssp_ = ss; set_sr(sr); memcpy(R, sv, sizeof sv); usp_ = su; pc = spc; basepage = sb; return rc;
}
uint64_t maxsteps = 400000000;
/* programs in the background have in truth ended before we look; EMU_PIPE=n lets only n letters at a time through their pipes, so that they seem to go on */
static struct Kid { int pid, code; bool seen; pid_t real; } kids[64]; static int nkid; static int piped[40]; static char pipes[40][300];
/* "drop X Y PATHS" in a script: another program drops files on a window. What it says is ready in its pipe; what we answer is told */
static FILE *drop_; static int droph;
bool drop_paths(const char *t) { unsigned n = (unsigned)strlen(t) + 1; uint8_t h[18] = { 0, 16, 'A', 'R', 'G', 'S', 0, 0, (uint8_t)(n >> 8), (uint8_t)n, 'F', 0 }; if (!(drop_ = tmpfile())) return false; fwrite(h, 1, 18, drop_); fwrite(t, 1, n, drop_); rewind(drop_); return true; }
/* EMU_SHELL=command: a pseudo-terminal U:\PIPE\MSHELL.n is one of this computer, and the program that is started on it is that command; $EMU_NAME is what was to be started */
static int tty_[40]; static char tty_name[40][100], tty_slave[40][100]; static int on_tty;
static int tty_open(const char *n, bool make) {
    int h, i; if (!getenv("EMU_SHELL") || strncasecmp(n, "U:\\PIPE\\MSHELL.", 15)) return 0; for (h = 6; h < 40 && fh[h]; h++) ; if (h == 40) return -35;
    if (make) { int fd = posix_openpt(O_RDWR | O_NOCTTY); if (fd < 0 || grantpt(fd) || unlockpt(fd)) return -34; fcntl(fd, F_SETFL, O_NONBLOCK); fcntl(fd, F_SETFD, FD_CLOEXEC); tty_[h] = fd; snprintf(tty_name[h], 100, "%.99s", n); snprintf(tty_slave[h], 100, "%.99s", ptsname(fd)); }
    else { for (i = 6; i < 40 && !(tty_[i] > 0 && !strcmp(tty_name[i], n)); i++) ; if (i == 40) return -33; tty_[h] = -1; strcpy(tty_slave[h], tty_slave[i]); }
    fh[h] = fopen("/dev/null", "r+b"); return h;
}
static int tty_waits(int h) { struct pollfd p = { tty_[h], POLLIN, 0 }; int n = 0; if (poll(&p, 1, 3) > 0 && p.revents & POLLIN) ioctl(tty_[h], FIONREAD, &n); return n; }
static int32_t tty_start(const char *name) {
    const char *b = strrchr(name, '\\'); pid_t p; fflush(NULL); p = fork();
    if (!p) { int fd; setsid(); fd = open(tty_slave[on_tty], O_RDWR); ioctl(fd, TIOCSCTTY, 0); dup2(fd, 0); dup2(fd, 1); dup2(fd, 2); setenv("EMU_NAME", b ? b + 1 : name, 1); execl("/bin/sh", "sh", "-c", getenv("EMU_SHELL"), (char *)NULL); _exit(127); }
    kids[nkid & 63] = (struct Kid){ 6 + nkid, 0, false, p }; return 6 + nkid++;
}
static bool forked; static void alone(void);
int32_t pexec(int mode, const char *name, const char *cmd, uint32_t bp) {
    uint32_t sb = brk_; int32_t e = 0; int c0 = nblk, f0 = blk0;
    if (mode == 100 && mint && on_tty) return tty_start(name);
    if (mode == 0 || mode == 3 || mode == 100) { e = load(name, cmd, &bp); if (e) { brk_ = sb; return e; } if (mode == 3) return (int32_t)bp; blk0 = nblk; }
    if (mode == 100 && !mint) { brk_ = sb; blk0 = f0; return -32; }
    if (mode == 100 && getenv("EMU_FORK")) {    /* EMU_FORK=1: it runs at the same time, as a process of this computer; what it prints is seen at once */
        fflush(NULL); pid_t p = fork();
        if (!p) { setpgid(0, 0); forked = true; alone(); int rc = run(bp); fflush(NULL); _exit(rc); }
        brk_ = sb; nblk = c0; blk0 = f0; kids[nkid & 63] = (struct Kid){ 6 + nkid, 0, false, p }; return 6 + nkid++;
    }
    if (mode == 100) { int rc = run(bp); brk_ = sb; nblk = c0; blk0 = f0; kids[nkid & 63] = (struct Kid){ 6 + nkid, rc, false, 0 }; return 6 + nkid++; }
    e = run(bp); if (mode == 0) { brk_ = sb; nblk = c0; blk0 = f0; } return e;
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
static struct { bool on; char *text; int frame, rez, first; uint32_t phys, log; uint16_t pal[16]; uint8_t in[64]; int nin; uint32_t term; } fs_;
static void fs_key(void);
bool fs_busy; static uint32_t fs_t0; static uint64_t fs_ms = 1000; static void fs_clock(void);                    /* "clock" in the script: the time goes with the instructions, a million a second, or "clock 20": twenty millions; "T300 key 01": a line for a time, in 200ths since the screen was taken */
static int fs_idle; static void fs_time(int n) { if (fs_t0) { if (!nth) steps += 5 * fs_ms * (uint64_t)n; fs_clock(); return; } wr(0x4ba, rd(0x4ba, 4) + (uint32_t)n, 4); fs_idle += n; if (fs_idle > 200 && fs_.text) { char *t = strstr(fs_.text, "idle key "); fs_idle = 0; if (t) { char *q = t + 9, *z; int v; t[0] = '#'; while (*q != '\n' && (v = (int)strtol(q, &z, 16), z != q)) { fs_.in[fs_.nin++] = (uint8_t)v; q = z; if (*q == '\n') break; } fs_key(); } } }          /* idle key HEX...: when no picture has come for a second; one such line each time */
void fs_workspace(int mode) { if (fs_.on && mode & 0x4000) { fs_.rez = mode & 3; } else if (fs_.on) fs_.rez = 1; }
/* EMU_THREADS=n: SpriNT's threads (GEMDOS $1f8 to $1fd). They take turns; the first one gets on with its events when the others have had n thousand instructions, or wait */
enum { T_NONE, T_READY, T_WAIT, T_JOIN, T_ENDED };
extern uint32_t fpcr, fpsr;
static struct Thread { int state; uint32_t r[16], pc, usp, at, value, to; uint16_t sr; double f[8]; uint32_t fc, fs; uint64_t until; int who, nice; bool hog; uint32_t own; } th[16];
static int cur, in_turn; static uint64_t given, th_share;           /* in_turn: the last one that did not go first */
static void th_keep(void) { struct Thread *t = &th[cur]; memcpy(t->r, R, sizeof t->r); memcpy(t->f, F, sizeof t->f); t->fc = fpcr; t->fs = fpsr; t->pc = pc; t->usp = usp_; t->sr = get_sr(); }
static void th_take(int n) { static int us = -1; if (us < 0) us = getenv("EMU_MASKED") ? atoi(getenv("EMU_MASKED")) : 0; if (us) { masked = steps + (uint64_t)us; cycles_more += 8 * (uint32_t)us; } else cycles_more += 1500; if (steps / 5 / fs_ms > rd(0x4ba, 4)) wr(0x4ba, (uint32_t)(steps / 5 / fs_ms), 4);          /* a millisecond is a thousand instructions here */ struct Thread *t = &th[n]; uint32_t s = ssp_; set_sr(t->sr); memcpy(R, t->r, sizeof t->r); memcpy(F, t->f, sizeof t->f); fpcr = t->fc; fpsr = t->fs; pc = t->pc; usp_ = t->usp; ssp_ = s; cur = n; if (fs_t0 ? t->hog : !n || t->nice >= 0) in_turn = n; }
/* With "clock" in EMU_FULL's script as SpriNT really does it: who has just waited comes first, the best nice value of them before the others; those that used all of
 * their turn go round, and what differs is how long a turn is: 20 ms, 40 with -10, 10 with 5, 5 with 10; with 20 only when nobody else wants */
static int th_fair(int but)
{
    int best = -1, i;
    for (i = 0; i < 16; i++)
    {
        struct Thread *t = &th[i]; if (!i && steps < fs_away) continue;
        if ((t->state == T_WAIT || t->state == T_JOIN) && t->until && steps > t->until) { t->state = T_READY; t->r[0] = (uint32_t)-320; }
        if (i != but && t->state == T_READY && !t->hog && (best < 0 || t->nice < th[best].nice)) best = i;
    }
    if (best >= 0) return best;
    for (int idle = 0; idle < 2; idle++) for (i = 1; i <= 16; i++) { int n = (in_turn + i) & 15; if (n != but && th[n].state == T_READY && (th[n].nice >= 20) == idle && (n || steps >= fs_away)) return n; }
    return -1;
}
static int th_next(int but) {                   /* another one that can go on, or -1 */
    if (fs_t0) return th_fair(but);
    for (int n = 1, best = 0, least = 0; n <= 16; n++) { if (n == 16) { if (best) return best; break; } struct Thread *t = &th[n];          /* those with a nice value below 0 go first, as SpriNT has it; the first thread has its events */
        if (t->nice < least && n != but && (t->state == T_READY || (t->state == T_WAIT && t->until && steps > t->until))) { best = n; least = t->nice; if (t->state == T_WAIT) { t->state = T_READY; t->r[0] = (uint32_t)-320; } } }
    for (int i = 1; i <= 16; i++) { int n = (in_turn + i) & 15; struct Thread *t = &th[n];
        if ((t->state == T_WAIT || t->state == T_JOIN) && t->until && steps > t->until) { t->state = T_READY; t->r[0] = (uint32_t)-320; }
        if (n != but && t->state == T_READY) return n; }
    return -1;
}
static void th_block(void) { int n; th[cur].hog = false; th_keep(); while ((n = th_next(-1)) < 0) { uint64_t first = steps < fs_away ? fs_away : 0;       /* the first thread stands still until then, whatever it waits for */ for (int i = first ? 1 : 0; i < 16; i++) if ((th[i].state == T_WAIT || th[i].state == T_JOIN) && th[i].until && (!first || th[i].until < first)) first = th[i].until; if (!first) fault(0, " all threads wait for each other"); if (steps <= first) steps = first + 1; if (beam_at && steps >= beam_at && !fS) beam(); } th_take(n); }
static void th_wake(uint32_t at, uint32_t n) { for (int i = 0; i < 16 && n; i++) if (th[i].state == T_WAIT && th[i].at == at) { th[i].state = T_READY; th[i].r[0] = 0; n--; } }
static bool threads(int f) {
    static const char *on; static bool asked; if (!asked) { asked = true; on = getenv("EMU_THREADS"); if (on) { th[0].state = T_READY; th_share = strtoull(on, NULL, 0) * 1000; } } if (!on) return false;
    switch (f) {
    case 0x1f8: { int n = 1; while (n < 16 && th[n].state) n++; if (n == 16) { R[0] = (uint32_t)-326; return true; } uint32_t e = stk(2, 4), a = stk(6, 4), z = stk(14, 4), s = stk(10, 4); uint32_t own = 0; if (th[n].own) Mfree(th[n].own); th[n].own = 0; if (!s) s = own = Malloc((int32_t)z); if (!s) { R[0] = (uint32_t)-39; return true; } struct Thread *t = &th[n]; memset(t, 0, sizeof *t); t->own = own; t->state = T_READY; t->pc = e; if (fs_t0) t->nice = th[cur].nice; s = (s + z) & ~3u; s -= 4; wr(s, a, 4); s -= 4; wr(s, 0x740, 4); t->r[15] = s; wr(0x740, 0x2f00, 2); wr(0x742, 0x3f3c, 2); wr(0x744, 0x1f9, 2); wr(0x746, 0x4e41, 2); nth++; R[0] = (uint32_t)n + 100; return true; }
    case 0x1f9: { struct Thread *t = &th[cur]; if (!cur) fault(0, " the first thread ends as a thread"); t->value = stk(2, 4); t->state = T_ENDED; nth--; for (int i = 0; i < 16; i++) if (th[i].state == T_JOIN && th[i].who == cur) { if (th[i].to) wr(th[i].to, t->value, 4); th[i].state = T_READY; th[i].r[0] = 0; t->state = T_NONE; } int n = th_next(cur); if (n < 0) { th_block(); return true; } th_take(n); return true; }
    case 0x1fa: { int n = (int)stk(2, 2) - 100; uint32_t to = stk(4, 4); int32_t ms = (int32_t)stk(8, 4); if (n < 1 || n > 15 || !th[n].state) { R[0] = (uint32_t)-20; return true; } if (th[n].state == T_ENDED) { if (to) wr(to, th[n].value, 4); th[n].state = T_NONE; R[0] = 0; return true; } if (!ms) { R[0] = (uint32_t)-326; return true; } struct Thread *t = &th[cur]; t->state = T_JOIN; t->who = n; t->to = to; t->until = ms < 0 ? 0 : steps + (uint64_t)ms * fs_ms; th_block(); return true; }
    case 0x1fb: R[0] = (uint32_t)cur + 100; return true;
    case 0x1fc: { uint32_t a = stk(2, 4); int32_t ms = (int32_t)stk(10, 4); if (rd(a, 4) != stk(6, 4)) { R[0] = (uint32_t)-326; return true; } struct Thread *t = &th[cur]; t->state = T_WAIT; t->at = a; t->until = ms < 0 ? 0 : steps + (uint64_t)ms * fs_ms; th_block(); return true; }
    case 0x1fd: th_wake(stk(2, 4), stk(6, 4)); R[0] = 0; return true;
    case 0xff: if (nth) { R[0] = 0; int n = th_next(cur); if (n >= 0) { th_keep(); th_take(n); } return true; } break;
    }
    return false;
}
static void sound_off(void);
static void alone(void) { nth = 0; cur = 0; sound_off(); }
bool th_alive(void) { return nth && th_next(0) >= 0; }
static void th_turn(void) { static uint64_t since, looked; static int who; int n;
    if (steps < fs_away && !cur && !fS) { n = nth ? th_next(0) : -1; if (n >= 0) { th_keep(); th_take(n); return; } uint64_t w = fs_away; for (int i = 1; i < 16; i++) if ((th[i].state == T_WAIT || th[i].state == T_JOIN) && th[i].until && th[i].until < w) w = th[i].until; steps = w + 1; return; }
    if (fs_t0) { if (!nth || fS || steps < looked) return; looked = steps + 200; if (who != cur) { who = cur; since = steps; }
        int turn = (2 - th[cur].nice / 5) * 2; if (turn < 1) turn = 1; bool over = steps - since > (uint64_t)turn * 5 * fs_ms; if (over) th[cur].hog = true; n = th_next(cur);
        if (n >= 0 && (over || (!th[n].hog && th[n].nice < 0 && (th[cur].hog || th[n].nice < th[cur].nice))) && !(over && th[n].nice >= 20 && th[cur].nice < 20)) { th_keep(); th_take(n); } else if (over) since = steps; return; }
    if (nth && !fS && (n = th_next(cur)) >= 0 && (th[n].nice < th[cur].nice && n || (steps - since > 10000 && !(cur && th[cur].nice < 0 && th[n].nice > th[cur].nice)))) { since = steps; th_keep(); th_take(n); } }          /* a turn has 10 ms, as with SpriNT, but who has a better nice value does not wait for its end */
/* trap #2: only the first thread, but for appl_write. When it waits for events the others go on. true: later */
static bool th_gem(void) {
    if (!nth && !cur) return false;
    uint32_t c = rd(R[1], 4); int op = (int)rd(c, 2); bool aes = (R[0] & 0xffff) == 200;
    if (cur) { if (!aes || op != 12) fault(34, " a thread uses the AES or the VDI"); return false; }
    if (!aes || op != 25) return false;
    if (!given) given = steps + th_share; int n = th_next(0); if (n < 0 || steps > given) { given = 0; return false; }
    pc -= 2; th_keep(); th_take(n); return true;
}
static struct { uint8_t r[64]; uint32_t from, to, at; bool on; FILE *f; } snd; static int snd_kind;
/* SpriNTtoMac's U:\DEV\AUDIO, version 2 (EMU_SOUND=3): written from its description in AUDIO-FOR-FMIDI.txt. Time goes by with every question for MIDI, or for a program that never asks, with its timer */
static struct { uint32_t s; int h, tick; bool in, sent, midi; uint32_t vol; } aud;
static void sound_off(void) { aud.h = 0; aud.s = 0; }
static void aud_go(int n) {
    uint32_t s = aud.s, len, played; if (!s) return; len = rd(s + 4, 4); played = rd(s + 36, 4);
    while (n--) { uint32_t o = rd(s + 8, 4), i = rd(s + 12, 4), at = played & (len - 1); if (o) { bool there = (int32_t)(rd(s + 32, 4) - played) > 0; if (!there) wr(s + 40, rd(s + 40, 4) + 1, 4); if (snd.f) for (int k = 0; k < 4; k++) fputc(there ? (int)rd(o + at * 4 + (uint32_t)k, 1) : 0, snd.f); }
        if (i) { uint32_t v = played / 60 & 1 ? 6000 : 59536, w = rd(s + 16, 4); wr(i + at * 2 * w, v, 2); if (w == 2) wr(i + at * 4 + 2, v, 2); } played++; }
    wr(s + 36, played, 4); wr(s + 44, played, 4);
}
void sound_time(int ms) { static int left; if (nth && getenv("EMU_PATIENT")) for (int i = 1; i < 16; i++) if (th[i].state == T_READY) return;          /* as if they were much faster than our 68030 */ if (nth && (aud.s || getenv("EMU_PATIENT"))) { steps += (uint64_t)ms * fs_ms; if (steps / 5 / fs_ms > rd(0x4ba, 4)) wr(0x4ba, (uint32_t)(steps / 5 / fs_ms), 4); }          /* those that sleep wake up in time */ if (nat_hook) { left += ms; wr(0x4ba, rd(0x4ba, 4) + (uint32_t)(left / 5), 4); left %= 5; } if (aud.s && !aud.midi) aud_go((int)rd(aud.s, 4) / 1000 * ms); }
static void aud_port(uint32_t p, int n) { static const char *const nm[] = { "Mac's Instruments", "Test Synth", "Test Keyboard" }; wr(p, (uint32_t)n + 1, 4); wr(p + 4, n == 2, 2); wr(p + 6, 1, 2); for (int k = 0; k < 64; k++) wr(p + 8 + (uint32_t)k, k < (int)strlen(nm[n]) ? (uint8_t)nm[n][k] : 0, 1); }
static uint32_t aud_ctl(uint32_t p, int cmd) {
    uint32_t v; switch (cmd) {
    case 0x4130: wr(p, 2, 4); return 0;
    case 0x4104: v = rd(p, 4); if (v != 0xffffffffu) { if (v != aud.vol) printf("VOLUME %u %u\n", v >> 16, v & 0xffff); aud.vol = v; } wr(p, aud.vol, 4); return 0;
    case 0x4131: v = rd(p + 4, 4); if (rd(p, 4) < 8000 || rd(p, 4) > 96000 || v < 256 || v & (v - 1) || p & 3) return (uint32_t)-25; aud.s = p; wr(p + 52, 480, 4); wr(p + 56, 240, 4); wr(p + 60, rd(p + 12, 4) ? 2 : 0, 4); if (!snd.f) snd.f = fopen("SOUND.OUT", "wb"); printf("SOUND %u daemon, ring of %u%s\n", rd(p, 4), v * 4, rd(p + 12, 4) ? ", microphone" : ""); return 0;
    case 0x4140: v = rd(p, 4); if (v > 2) return 0; aud_port(p, (int)v); return 1;
    case 0x4141: v = rd(p, 4); if (v < 1 || v > 3) return (uint32_t)-33; aud.midi = true; if (v == 3) aud.in = true; printf("MIDI port %u is opened\n", v); return 0;
    case 0x4143: if (!aud.s) return (uint32_t)-32; if (aud.tick < 0) aud.tick = 0; if (aud.tick++ < 40) { printf("MIDI to %u in %d:", rd(p, 4), (int32_t)(rd(p + 4, 4) - rd(aud.s + 36, 4))); for (uint32_t k = 0; k < rd(p + 8, 4); k++) printf(" %02x", rd(rd(p + 12, 4) + k, 1)); puts(""); } return 0;
    case 0x4144: if (!aud.s) return (uint32_t)-32; aud.midi = true; v = rd(aud.s + 36, 4); if (aud.in && !aud.sent && v > 30000) { uint32_t b = rd(p + 12, 4); static const uint8_t m[] = { 0x90, 64, 100, 0x90, 67, 100, 0x80, 64, 0 }; aud.sent = true; wr(p, 3, 4); wr(p + 4, v - 100, 4); wr(p + 8, 9, 4); for (uint32_t k = 0; k < 9; k++) wr(b + k, m[k], 1); return 1; } aud_go(300); return 0;
    case 0x4145: return 0; } return (uint32_t)-32;
}
/* sockets, as SpriNTtoMac has them (FreeMiNT's calls), with EMU_NET=1. EMU_NET=8080:8443:993=9930 sends what is for port 80, 443 or 993 of any computer to those of
 * this one. Each name but none.* is 127.0.0.1 */
static int net_[40]; static uint8_t dns_[600]; static int dnsn_;
static int net_port(int port) { const char *e = getenv("EMU_NET"); int n = 0; for (; e && *e; n++) { int a = atoi(e), from = n == 0 ? 80 : n == 1 ? 443 : 0; const char *q = strpbrk(e, ":="); if (q && *q == '=') { from = a; a = atoi(q + 1); q = strchr(q, ':'); } if (from == port && a > 1) return a; e = q ? q + 1 : NULL; } return port; }
static bool net_calls(int f, uint32_t *r) {
    int h = (int)stk(2, 2), i; if (!getenv("EMU_NET")) return false;
    if (f == 0x160) { for (h = 6; h < 32 && fh[h]; h++) ; if (h == 32) { *r = (uint32_t)-35; return true; } fh[h] = fopen("/dev/null", "r+b"); net_[h] = socket(AF_INET, stk(6, 4) == 2 ? SOCK_DGRAM : SOCK_STREAM, 0); fcntl(net_[h], F_SETFD, FD_CLOEXEC); fcntl(net_[h], F_SETFL, O_NONBLOCK); *r = (uint32_t)h; return true; }
    if (f == 0x11d) {
        uint32_t ra = stk(4, 4), wa = stk(8, 4), rm = ra ? rd(ra, 4) : 0, wm = wa ? rd(wa, 4) : 0, rg = 0, wg = 0; struct pollfd p[64]; int at[64], n = 0, k = 0; bool other = false;
        for (i = 0; i < 32; i++) if ((rm | wm) >> i & 1) { if (net_[i] > 0) { p[n].fd = net_[i]; p[n].events = (short)((rm >> i & 1 ? POLLIN : 0) | (wm >> i & 1 ? POLLOUT : 0)); at[n++] = i; } else other = true; }
        if (!n || other) return false;
        poll(p, (nfds_t)n, nth ? 1 : 20); for (i = 0; i < n; i++) if (p[i].revents) { if (rm >> at[i] & 1 && p[i].revents & (POLLIN | POLLHUP | POLLERR)) rg |= 1u << at[i], k++; if (wm >> at[i] & 1 && p[i].revents & (POLLOUT | POLLERR)) wg |= 1u << at[i], k++; }
        if (ra) wr(ra, rg, 4); if (wa) wr(wa, wg, 4); if (!k) { steps += 20000; bool busy = false; for (i = 1; i < 16; i++) busy |= i != cur && th[i].state == T_READY; if (nth && cur && busy) { th[cur].state = T_WAIT; th[cur].at = 1; th[cur].until = steps + fs_ms * (uint64_t)stk(2, 2); th_block(); *r = R[0]; return true; } } /* others work: it sleeps so long */ *r = (uint32_t)k; return true;
    }
    if (h < 6 || h >= 40 || net_[h] <= 0) return false;
    switch (f) {
    case 0x104: *r = 0; return true;
    case 0x3e: close(net_[h]); net_[h] = 0; return false;
    case 0x3f: { ssize_t k = read(net_[h], mem + stk(8, 4), stk(4, 4)); *r = k < 0 ? (errno == EAGAIN ? (uint32_t)-326 : (uint32_t)-316) : (uint32_t)k; return true; }
    case 0x40: { ssize_t k = send(net_[h], mem + stk(8, 4), stk(4, 4), MSG_NOSIGNAL); *r = k < 0 ? (errno == EAGAIN ? (uint32_t)-326 : (uint32_t)-316) : (uint32_t)k; return true; }
    case 0x163: { struct sockaddr_in a; memset(&a, 0, sizeof a); uint32_t p = stk(4, 4); a.sin_family = AF_INET; memcpy(&a.sin_addr, mem + p + 4, 4); i = (int)rd(p + 2, 2); int j = net_port(i); if (i != j) a.sin_addr.s_addr = htonl(0x7f000001); a.sin_port = htons((uint16_t)j); i = connect(net_[h], (struct sockaddr *)&a, sizeof a); *r = i ? (errno == EINPROGRESS ? (uint32_t)-325 : (uint32_t)-321) : 0; return true; }
    case 0x169: { uint32_t b = stk(4, 4), n = stk(8, 4), to = stk(16, 4); if (rd(to + 2, 2) != 53 || n > 500) { *r = (uint32_t)-309; return true; } memcpy(dns_, mem + b, n); dnsn_ = (int)n; dns_[2] = 0x81; dns_[3] = 0x80; if (!memcmp(dns_ + 12, "\4none", 5)) dns_[3] = 0x83; else { static const uint8_t a[] = { 0xc0, 12, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, 127, 0, 0, 1 }; dns_[7] = 1; memcpy(dns_ + n, a, 16); dnsn_ += 16; }
        struct sockaddr_in me; socklen_t l = sizeof me; memset(&me, 0, sizeof me); me.sin_family = AF_INET; me.sin_addr.s_addr = htonl(0x7f000001); bind(net_[h], (struct sockaddr *)&me, sizeof me); getsockname(net_[h], (struct sockaddr *)&me, &l); sendto(net_[h], dns_, (size_t)dnsn_, 0, (struct sockaddr *)&me, l); *r = n; return true; }
    case 0x168: { ssize_t k = recv(net_[h], mem + stk(4, 4), stk(8, 4), 0); *r = k < 0 ? (uint32_t)-326 : (uint32_t)k; return true; }
    case 0x16b: { if (stk(4, 4) != 0xffff || stk(8, 4) != 4) { *r = (uint32_t)-304; return true; } /* SO_ERROR is 4 in FreeMiNT */ int e = 0; socklen_t l = sizeof e; getsockopt(net_[h], SOL_SOCKET, SO_ERROR, &e, &l); wr(stk(12, 4), (uint32_t)e, 4); *r = 0; return true; }
    }
    return false;
}
static void gemdos(void) {
    if ((int)stk(0, 2) >= 0xff && threads((int)stk(0, 2))) return;
    { uint32_t q; if (net_calls((int)stk(0, 2), &q)) { R[0] = q; return; } }
    int f = (int)stk(0, 2); uint32_t r = 0; int h; FILE *p;
    switch (f) {
    case 0: endproc(); running = false; break; case 0x4c: retcode = (int)(int16_t)stk(2, 2); endproc(); running = false; break;
    case 1: case 7: case 8: { fflush(stdout); int c = getchar(); r = c == EOF ? 0 : (uint32_t)c; break; }
    case 2: fputc((int)stk(2, 2) & 255, OUT); break; case 6: { int c = (int)stk(2, 2) & 255; if (c != 255) fputc(c, OUT); break; }
    case 9: fputs(gstr(stk(2, 4)), OUT); break;
    case 10: { uint32_t b = stk(2, 4); int n = 0, c, m = (int)rd(b, 1); fflush(stdout); while ((c = getchar()) != EOF && c != '\n') if (n < m) wr(b + 2 + (uint32_t)n++, (uint32_t)c, 1); wr(b + 1, (uint32_t)n, 1); break; }
    case 11: r = 0; break; case 0x19: r = 2; break; case 0x0e: r = lfn ? 12 : 4; break; case 0x1a: dta = stk(2, 4); break; case 0x2f: r = dta; break;
    case 0x20: { uint32_t a = stk(2, 4); if (a == 1) { r = fS ? 0xffffffffu : 0; break; } if (fS) { usp_ = R[15]; uint32_t sp = R[15]; R[15] = a ? a : sp; set_sr((uint16_t)(get_sr() & ~0x2000)); R[15] = sp; } else { uint32_t old = ssp_, sp = R[15]; if (a) ssp_ = a; set_sr((uint16_t)(get_sr() | 0x2000)); R[15] = sp; r = old; } break; }
    case 0x2a: case 0x2c: if (getenv("EMU_NOW")) { time_t t = time(NULL); struct tm *g = gmtime(&t); r = f == 0x2a ? (uint32_t)((g->tm_year - 80) << 9 | (g->tm_mon + 1) << 5 | g->tm_mday) : (uint32_t)(g->tm_hour << 11 | g->tm_min << 5 | g->tm_sec / 2); break; } if (f == 0x2a) { r = 0x5d97; break; } r = getenv("EMU_TIME") ? (uint32_t)atoi(getenv("EMU_TIME")) : 0x6000; break; case 0x30: r = 0x1900; break; case 0x47: { uint32_t b = stk(2, 4); for (int i = 0; ; i++) { wr(b + (uint32_t)i, (uint8_t)cwd_[i], 1); if (!cwd_[i]) break; } break; }
    case 0x36: { uint32_t b = stk(2, 4); if (floppy_size() && stk(6, 2) == 1) { wr(b, (uint32_t)(floppy_free() / 1024), 4); wr(b + 4, (uint32_t)(floppy_size() / 1024), 4); wr(b + 8, 512, 4); wr(b + 12, 2, 4); break; } wr(b, 20000, 4); wr(b + 4, 60000, 4); wr(b + 8, 512, 4); wr(b + 12, 2, 4); break; }          /* Dfree: 60 MB, 20 of them free */
    case 0x3a: r = rmdir(host(gstr(stk(2, 4)))) ? (uint32_t)-36 : 0; break;
    case 0x39: r = mkdir(host(gstr(stk(2, 4))), 0777) ? (uint32_t)-36 : 0; break; case 0x3b: { char n[260]; struct stat st; const char *g = gstr(stk(2, 4)); r = 0; if (g[0] && g[1] == ':') g += 2; if (!strcmp(g, "..")) { char *q = strrchr(cwd_, '\\'); if (q) *q = 0; break; } if (*g == '\\') snprintf(n, sizeof n, "%s", g); else if (!*g || !strcmp(g, ".")) break; else snprintf(n, sizeof n, "%s\\%s", cwd_, g); { size_t k = strlen(n); while (k && n[k-1] == '\\') n[--k] = 0; } if (*n && (stat(host(n), &st) || !S_ISDIR(st.st_mode))) { r = (uint32_t)-34; break; } snprintf(cwd_, sizeof cwd_, "%s", n); break; }
    case 0x3c: case 0x3d: { const char *n = gstr(stk(2, 4)); int md = (int)stk(6, 2) & 7; if (snd_kind == 3 && !strcasecmp(n, "U:\\DEV\\AUDIO")) { for (h = 6; h < 40 && fh[h]; h++) ; if (aud.h || h == 40) { r = (uint32_t)-36; break; } fh[h] = fopen("/dev/null", "r+b"); aud.h = h; aud.vol = 256 << 16 | 256; r = (uint32_t)h; break; } if (mint && (h = tty_open(n, f == 0x3c))) { r = (uint32_t)h; break; } if (getenv("EMU_CPUS") && !strcasecmp(n, "U:\\KERN\\cpus")) {          /* EMU_CPUS=n: as SpriNT tells how many processors there are */ for (h = 6; h < 40 && fh[h]; h++) ; if (h == 40) { r = (uint32_t)-35; break; } fh[h] = tmpfile(); for (int i = 0; i < atoi(getenv("EMU_CPUS")); i++) fprintf(fh[h], "cpu%d 10 10 80\n", i); rewind(fh[h]); r = (uint32_t)h; break; } if (drop_ && !strcasecmp(n, "U:\\PIPE\\DRAGDROP.ZZ")) { for (h = 6; h < 40 && fh[h]; h++) ; if (h == 40) { r = (uint32_t)-35; break; } fh[h] = drop_; drop_ = NULL; droph = h; r = (uint32_t)h; break; } if (!strncasecmp(n, "U:\\PIPE\\", 8)) { static char at[300]; if (!mint) { r = (uint32_t)-34; break; } snprintf(at, sizeof at, "/tmp/emupipe%d-%.100s", (int)getpid(), n + 8); for (h = 6; h < 40 && fh[h]; h++) ; if (h == 40 || !(fh[h] = fopen(at, f == 0x3c ? "w+b" : "r+b"))) { r = (uint32_t)-35; break; } if (f == 0x3c) { piped[h] = 6 + nkid; strcpy(pipes[h], at); } r = (uint32_t)h; break; } if (!strcasecmp(n, "con:")) { r = (uint32_t)-1; break; } for (h = 6; h < 40 && fh[h]; h++) ; p = h < 40 ? fopen(host(n), f == 0x3c ? "w+b" : md ? "r+b" : "rb") : NULL; struct stat st; if (p && !fstat(fileno(p), &st) && S_ISDIR(st.st_mode)) { fclose(p); p = NULL; } if (!p) r = (uint32_t)(h == 40 ? -35 : -33); else { fh[h] = p; r = (uint32_t)h; snprintf(fnames[h], sizeof fnames[h], "%s", host(n)); f_on_a[h] = on_a(n); fdates[h] = 0; } break; }
    case 0x3e: h = (int)stk(2, 2); if (h < 6 || h >= 40 || !fh[h]) r = h < 6 ? 0 : (uint32_t)-37; else { if (h == droph) droph = 0; if (h == aud.h) { if (aud.s) { printf("SOUND ends, %u missed\n", rd(aud.s + 40, 4)); if (snd.f) fflush(snd.f); } aud.h = 0; aud.s = 0; aud.in = aud.midi = false; } if (tty_[h] > 0) close(tty_[h]); tty_[h] = 0; fclose(fh[h]); if (fdates[h]) { uint32_t w_ = fdates[h]; struct tm t = { 0 }; t.tm_year = (int)(w_ >> 25) + 80; t.tm_mon = (int)(w_ >> 21 & 15) - 1; t.tm_mday = (int)(w_ >> 16 & 31); t.tm_hour = (int)(w_ >> 11 & 31); t.tm_min = (int)(w_ >> 5 & 63); t.tm_sec = (int)(w_ & 31) * 2; struct timespec ts[2]; ts[0].tv_sec = ts[1].tv_sec = timegm(&t); ts[0].tv_nsec = ts[1].tv_nsec = 0; utimensat(AT_FDCWD, fnames[h], ts, 0); fdates[h] = 0; } fh[h] = NULL; if (piped[h]) unlink(pipes[h]); piped[h] = 0; } break;
    case 0x3f: case 0x40: { h = (int)stk(2, 2); uint32_t n = stk(4, 4), a = stk(8, 4); if (droph && h == droph && f == 0x40) { if (n == 1) printf("DROP answer %d\n", mem[a]); r = n; break; } if (h >= 6 && h < 40 && tty_[h] > 0) { ssize_t k = f == 0x3f ? read(tty_[h], mem + a, n) : write(tty_[h], mem + a, n); r = k < 0 ? 0 : (uint32_t)k; break; } p = h < 6 ? (f == 0x3f ? stdin : h == 2 ? stderr : OUT) : h < 40 ? fh[h] : NULL; if (!p) { r = (uint32_t)-37; break; } if (a + n > memsize) { r = (uint32_t)-1; break; } if (h >= 6) fseek(p, 0, SEEK_CUR);
        if (f == 0x3f && h < 6) { fflush(stdout); int c = 0; r = 0; while (r < n && (c = getchar()) != EOF && c != '\n') mem[a + r++] = (uint8_t)c; break; } if (f == 0x40 && h >= 6 && f_on_a[h]) { fflush(p); long left = floppy_free(); if ((long)n > left) n = (uint32_t)left; } r = (uint32_t)(f == 0x3f ? fread(mem + a, 1, n, p) : fwrite(mem + a, 1, n, p)); if (forked && f == 0x40) fflush(p); break; }
    case 0x41: r = unlink(host(gstr(stk(2, 4)))) ? (uint32_t)-33 : 0; break;
    case 0x42: { int32_t o = (int32_t)stk(2, 4); h = (int)stk(6, 2); int w = (int)stk(8, 2); if (h < 6 || h >= 40 || !fh[h]) { r = (uint32_t)-37; break; } fseek(fh[h], o, w); r = (uint32_t)ftell(fh[h]); break; }
    case 0x43: { struct stat st; r = stat(host(gstr(stk(2, 4))), &st) ? (uint32_t)-33 : S_ISDIR(st.st_mode) ? 0x10 : 0; break; }
    case 0x44: case 0x48: r = f == 0x44 && (int32_t)stk(2, 4) == -1 ? Malloc(-1) : Malloc((int32_t)stk(2, 4)); break;
    case 0x49: r = (uint32_t)Mfree(stk(2, 4)); break;
    case 0x4a: { uint32_t a = stk(4, 4), n = stk(8, 4); if (a == basepage) brk_ = a + n; break; }
    case 0x4b: { int m = (int)stk(2, 2); uint32_t a = stk(4, 4), c = stk(8, 4); char cmd[130] = ""; if (m != 4 && c) { int n = (int)rd(c, 1); envp = stk(12, 4); if (n > 126) n = (int)strlen(gstr(c + 1)); for (int i = 0; i < n; i++) cmd[i] = (char)rd(c + 1 + (uint32_t)i, 1); cmd[n] = 0; } char nm[300]; snprintf(nm, sizeof nm, "%s", m == 4 || m == 6 ? "" : gstr(a)); fflush(stdout); r = (uint32_t)pexec(m == 6 ? 4 : m, nm, cmd, c); break; }
    case 0x45: r = stk(2, 2) == 1 ? 30 : 31; break; case 0x46: { int h1 = (int)stk(2, 2), h2 = (int)stk(4, 2); if (!h1) on_tty = h2 >= 6 && h2 < 30 && tty_[h2] < 0 ? h2 : 0; if (on_tty) { r = 0; break; } if (h1 == 1) { if (redir) fflush(redir); redir = h2 >= 30 && h2 < 34 ? NULL : fh[h2]; } r = 0; break; }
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
    case 0x104: h = (int)stk(2, 2); r = aud.h && h == aud.h ? aud_ctl(stk(4, 4), (int)stk(8, 2)) : mint && h >= 6 && h < 40 && tty_[h] > 0 && stk(8, 2) < 0x5400 ? 0 : (uint32_t)-32; break;
    case 0x11c: case 0x13a: { int want = f == 0x11c ? -1 : (int)(int16_t)stk(2, 2); for (h = 0; h < 64; h++) if (kids[h].real > 0) { int st = 0; if (waitpid(kids[h].real, &st, WNOHANG) > 0) { kids[h].code = WEXITSTATUS(st); kids[h].real = 0; } } r = !mint ? (uint32_t)-32 : 0; if (mint) for (h = 0; h < 64; h++) if (kids[h].pid && !kids[h].seen && !kids[h].real && (want <= 0 || want == kids[h].pid)) { bool busy = false; for (int i = 6; i < 40; i++) if (piped[i] == kids[h].pid && fh[i]) { long at = ftell(fh[i]); fseek(fh[i], 0, SEEK_END); busy = ftell(fh[i]) > at; fseek(fh[i], at, SEEK_SET); } if (busy) continue; kids[h].seen = true; r = (uint32_t)kids[h].pid << 16 | (uint32_t)(kids[h].code & 255); break; } break; }         /* as MiNT 1.0 does */
    case 0x105: { r = !mint ? (uint32_t)-32 : (uint32_t)-37; h = (int)stk(2, 2); if (h >= 6 && h < 40 && tty_[h] > 0) { r = (uint32_t)tty_waits(h); break; } if (h >= 6 && h < 40 && fh[h]) { long at = ftell(fh[h]), n; fseek(fh[h], 0, SEEK_END); n = ftell(fh[h]) - at; fseek(fh[h], at, SEEK_SET); if (getenv("EMU_PIPE") && n > atoi(getenv("EMU_PIPE"))) n = atoi(getenv("EMU_PIPE")); r = (uint32_t)n; } break; }
    case 0x10e: r = mint ? 0 : (uint32_t)-32; break;
    case 0x11d: if (mint && nth && !stk(4, 4) && !stk(8, 4)) { if (fs_.on) fs_time(((int)stk(2, 2) + 4) / 5); th[cur].state = T_WAIT; th[cur].at = 1; th[cur].until = steps + fs_ms * (uint64_t)stk(2, 2); th_block(); return; } r = mint ? 0 : (uint32_t)-32; if (mint && stk(4, 4)) { uint32_t a = stk(4, 4), m = rd(a, 4), got = 0; for (int k = 0; k < 20 && !got; k++) for (h = 6; h < 32; h++) if (m >> h & 1 && tty_[h] > 0 && tty_waits(h) > 0) { got |= 1u << h; r++; } wr(a, got, 4); break; } if (mint && fs_.on) fs_time(((int)stk(2, 2) + 4) / 5); break; case 0x112: if (mint && stk(2, 2) != 15) r = 0; else if (mint) { r = fs_.term; fs_.term = stk(4, 4); } else r = (uint32_t)-32; break;
    case 0xff: r = mint ? 0 : (uint32_t)-32; break;
    case 0x1fe: { FILE *f = fopen("SPRLIST", "rb"); r = (uint32_t)-32; if (f && stk(2, 2) == 1) { uint32_t a = stk(4, 4), most = stk(8, 2), i; int c; for (i = 0; i < 44 * most && (c = getc(f)) >= 0; i++) wr(a + i, (uint32_t)c, 1); r = i / 44; } if (f) fclose(f); break; }     /* SpriNT's spr_list(1, ...): the answer is in a file */
    case 0x127: { static int nice_[256]; int *n = &nice_[stk(2, 2) & 255]; if (fs_t0 && stk(2, 2) >= 100 && stk(2, 2) < 116) *n = th[stk(2, 2) - 100].nice; *n += (int)(int16_t)stk(4, 2); if (stk(2, 2) >= 100 && stk(2, 2) < 116) th[stk(2, 2) - 100].nice = *n; if (stk(4, 2)) printf("PRENICE %d %d\n", (int)(int16_t)stk(2, 2), (int)(int16_t)stk(4, 2)); r = (uint32_t)(-*n & 0xffff); break; }          /* it returns the priority: the nice value the other way round */
    case 0x111: { int who = (int)(int16_t)stk(2, 2); if (who < 0) who = -who; printf("PKILL %d %d\n", who, (int)stk(4, 2)); for (int i = 6; i < 40; i++) if (piped[i] == who && fh[i]) fseek(fh[i], 0, SEEK_END); for (h = 0; h < 64; h++) if (kids[h].pid == who) { kids[h].code = 15; if (kids[h].real > 0) kill(-kids[h].real, (int)stk(4, 2)); } r = 0; break; }
    default: r = (uint32_t)-32;         /* no MiNT calls: programs must cope */
    }
    R[0] = r;
}
/* EMU_FULL=script: the program may take the machine: Setscreen, pages in memory, the keyboard's interrupt, and time that only goes by when it waits. Each line of the script is
 *   N key HEX...   N shot FILE.PPM   N away TICKS   N term          at the Nth picture that the program shows. EMU_FULL_REZ: 0 a colour monitor (as if nothing is said), 2 monochrome; EMU_SPRINT=1: SpriNT */
static void subr(uint32_t a);
/* EMU_BLIT=1: the blitter, as the STE's works; all at once */
static uint64_t blits; static uint32_t B(int o, int z) { uint32_t v = 0; while (z--) v = v << 8 | blt[o++]; return v; }
static void blit_go(void) {
    int sx = (int16_t)B(0x20, 2), sy = (int16_t)B(0x22, 2), dx = (int16_t)B(0x2e, 2), dy = (int16_t)B(0x30, 2), xc = (int)B(0x36, 2), yc = (int)B(0x38, 2), hop = blt[0x3a] & 3, op = blt[0x3b] & 15, skew = blt[0x3d] & 15; uint32_t src = B(0x24, 4) & 0xfffffe, dst = B(0x32, 4) & 0xfffffe, buf = 0; if (!xc) xc = 65536; if (!yc) { blt[0x3c] &= 0x7f; return; }       /* it has finished: that is how a program that shares the bus knows */ if (hop & 1) fault(0, " EMU_BLIT: halftone is not simulated"); if (blt[0x3d] & 0xc0) fault(0, " EMU_BLIT: FXSR and NFSR are not simulated"); if ((get_sr() & 0x700) < 0x400) fault(0, " the blitter is used where another program could come in between"); blits++; cycles_more += (uint32_t)(xc * yc) * 16;
    bool need = hop && op != 0 && op != 5 && op != 10 && op != 15;
    for (int y = 0; y < yc; y++) for (int x = 0; x < xc; x++) { bool l = x == xc - 1; uint32_t s = 0xffff, d = rd(dst, 2), m = B(x == 0 ? 0x28 : l ? 0x2c : 0x2a, 2), r = 0; if (need) { buf = buf << 16 | rd(src, 2); s = buf >> skew & 0xffff; src += (uint32_t)(l ? sy : sx); } for (int b = 0; b < 16; b++) { int i = (int)(s >> b & 1) << 1 | (int)(d >> b & 1); r |= (uint32_t)(op >> (3 - i) & 1) << b; } wr(dst, (r & m) | (d & ~m), 2); dst += (uint32_t)(l ? dy : dx); }
    blt[0x24] = 0; for (int i = 0; i < 3; i++) { blt[0x25 + i] = (uint8_t)(src >> (16 - 8 * i)); blt[0x33 + i] = (uint8_t)(dst >> (16 - 8 * i)); } blt[0x38] = blt[0x39] = 0; blt[0x3c] &= 0x7f;
}
static uint32_t fs_rd(uint32_t a) { if (a == 0xfffc00) return fs_.nin ? 0x80 : 0; if (a == 0xfffc02) { uint32_t v = fs_.nin ? fs_.in[0] : 0; if (fs_.nin) memmove(fs_.in, fs_.in + 1, (size_t)--fs_.nin); return v; } if (a == 0xfffa01) return fs_.nin ? 0xef : 0xff; return 0; }
/* ---- with a clock in EMU_FULL: the beam, Timer B counting lines, the list of the blank's routines, and DMA sound. EMU_PCM=file: what is heard, as it comes out: signed bytes */
static uint16_t line_pal[200][16], seen_pal[200][16]; static bool beamed; static int beam_line;
static bool dma_there(void) { return getenv("EMU_PCM") != NULL; }
static uint8_t tb_ctl, tb_data, tb_main, m_iera, m_imra;
static struct { uint8_t ctl, mode, r[24]; uint32_t start, end; uint64_t t0, done; FILE *f; } pcm;
static int pcm_rate(void) { return (50066 >> (3 - (pcm.mode & 3))) * (pcm.mode & 0x80 ? 1 : 2); }
static uint32_t pcm_reg(int i) { return (uint32_t)pcm.r[i] << 16 | (uint32_t)pcm.r[i + 2] << 8 | (pcm.r[i + 4] & 0xfe); }
static uint32_t pcm_go(void)                    /* as far as it is now; where that is */
{
    if (!(pcm.ctl & 1)) return pcm_reg(3);
    uint64_t want = (steps - pcm.t0) * (uint64_t)pcm_rate() / (fs_ms * 1000);
    while (pcm.done < want) { uint32_t len = pcm.end - pcm.start, at; if (!len) break; at = (uint32_t)(pcm.done % len); if (pcm.f) fputc(mem[pcm.start + at], pcm.f); pcm.done++; if (at + 1 == len) { if (!(pcm.ctl & 2)) { pcm.ctl &= 0xfe; break; } if (pcm.start != pcm_reg(3) || pcm.end != pcm_reg(15)) { pcm.start = pcm_reg(3); pcm.end = pcm_reg(15); pcm.t0 += pcm.done * fs_ms * 1000 / (uint64_t)pcm_rate(); pcm.done = 0; want = (steps - pcm.t0) * (uint64_t)pcm_rate() / (fs_ms * 1000); } } }
    return pcm.ctl & 1 ? pcm.start + (uint32_t)(pcm.done % (pcm.end - pcm.start)) : pcm_reg(3);
}
static void pcm_off(void) { pcm_go(); pcm.ctl = 0; }
static bool device(uint32_t a, uint32_t *v, int z, bool w)
{
    if (a >= 0xff8240 && a < 0xff8260 && z == 2) { if (w) fs_.pal[(a - 0xff8240) / 2] = (uint16_t)*v; else *v = fs_.pal[(a - 0xff8240) / 2]; return true; }
    if (a >> 8 == 0xff89 && getenv("EMU_PCM"))
    {
        int i = (int)(a & 0xff);
        if (z != 1) return false;
        if (i == 1) { if (w) { pcm_go(); if (*v & 1 && !(pcm.ctl & 1)) { pcm.start = pcm_reg(3); pcm.end = pcm_reg(15); pcm.t0 = steps; pcm.done = 0; if (!pcm.f) pcm.f = fopen(getenv("EMU_PCM"), "wb"); } pcm.ctl = (uint8_t)(*v & 3); } else { pcm_go(); *v = pcm.ctl; } return true; }
        if (i == 0x21) { if (w) { pcm_go(); pcm.mode = (uint8_t)*v; } else *v = pcm.mode; return true; }
        if (i == 9 || i == 11 || i == 13) { uint32_t p = pcm_go(); *v = p >> (i == 9 ? 16 : i == 11 ? 8 : 0) & 0xff; return true; }
        if (i < 24) { if (w) pcm.r[i] = (uint8_t)*v; else *v = pcm.r[i]; return true; }
        return true;
    }
    if (z == 1 && (a == 0xfffa07 || a == 0xfffa13 || a == 0xfffa1b || a == 0xfffa21 || a == 0xfffa0f || a == 0xfffa0b))
    {
        uint8_t *r = a == 0xfffa07 ? &m_iera : a == 0xfffa13 ? &m_imra : a == 0xfffa1b ? &tb_ctl : &tb_data;
        if (a == 0xfffa0f || a == 0xfffa0b) return true;
        if (!w) { *v = a == 0xfffa21 ? tb_main : *r; return true; }
        *r = (uint8_t)*v; if (a == 0xfffa21 && !tb_ctl) tb_main = tb_data; return true;
    }
    return false;
}
static void interrupt(uint32_t vec, int level) { cycles_more += 44; uint16_t sr = get_sr(); if ((sr >> 8 & 7) >= level) return; uint32_t v = rd(vec, 4), back = pc, sp; if (!v) return; set_sr((uint16_t)(0x2000 | level << 8)); sp = R[15]; if (cpu_model >= 10) { R[15] -= 2; wr(R[15], vec, 2); } R[15] -= 4; wr(R[15], 0xfffffe, 4); R[15] -= 2; wr(R[15], 0x2700, 2); pc = v; while (pc != 0xfffffe) step(); if (R[15] != sp) fault(0, " an interrupt left something on the stack"); set_sr(sr); pc = back; }
static void beam(void)                          /* 313 lines, 50 times a second; the picture begins at the 64th */
{
    static bool busy; if (busy) return; busy = true;
    while (steps >= beam_at)
    {
        int y = beam_line - 63;
        if (fs_away) { if (steps < fs_away) { beam_at += 20 * fs_ms / 313; continue; } fs_away = 0; beam_at = steps; pcm_off(); printf("WORKSPACE back\n"); }
        if (y >= 0 && y < 200)
        {
            memcpy(line_pal[y], fs_.pal, sizeof fs_.pal);
            static bool due; if (tb_ctl == 8 && --tb_main == 0) { tb_main = tb_data; due = m_iera & m_imra & 1; }
            if (due && beam_at >= masked) { due = false; interrupt(0x120, 6); }
        }
        if (y == 200) { memcpy(seen_pal, line_pal, sizeof seen_pal); beamed = true; }
        if (++beam_line >= 313)
        {
            uint32_t q = rd(0x456, 4); uint16_t sr = get_sr(); uint32_t save[16], back = pc; bool x = fX, n = fN, zz = fZ, vv = fV, c = fC; memcpy(save, R, sizeof save);
            beam_line = 0; if (!fs_away) fs_clock(); { const char *k = getenv("EMU_CYCLES"); if (k) cycles_more += atoi(k) > 1 ? (uint32_t)atoi(k) : 4000; }          /* the system's own 200 Hz */
            for (int i = 0; i < 8; i++) { uint32_t f = rd(q + 4u * (unsigned)i, 4); if (!f) continue; set_sr(0x2400); subr(f); }
            set_sr(sr); memcpy(R, save, sizeof save); pc = back; fX = x; fN = n; fZ = zz; fV = vv; fC = c;
        }
        beam_at += 20 * fs_ms / 313;
    }
    busy = false;
}
/* another workspace is shown for $EMU_AWAY ms: the program stands still, and the DMA sound is switched off at both changes */
void fs_leave(void) { const char *c = getenv("EMU_AWAY"); pcm_off(); fs_away = steps + (uint64_t)(c ? atoi(c) : 3000) * fs_ms; }
static void fs_shot(const char *f) { FILE *o = fopen(f, "wb"); int w = fs_.rez ? 640 : 320, h = fs_.rez == 2 ? 400 : 200, np = 4 >> fs_.rez; fprintf(o, "P6 %d %d 255\n", w, h); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int c = 0; uint32_t a = fs_.phys + (uint32_t)(y * (w * np / 8) + (x >> 4) * 2 * np); for (int k = 0; k < np; k++) c |= (int)(rd(a + 2u * (unsigned)k, 2) >> (15 - (x & 15)) & 1) << k; for (int k = 8; k >= 0; k -= 4) { int v = (beamed && fs_.rez == 0 ? seen_pal[y][c] : fs_.pal[c]) >> k; fputc(beam_at ? ((v & 7) << 1 | (v >> 3 & 1)) * 17 : (v & 7) * 255 / 7, o); } } fclose(o); }
/* the keyboard's processor: $08 switches the mouse on; $12 switches it off, and so does $14, "tell about the joysticks" */
static bool ikbd_mouse = true;
static void ikbd(int c) { if (c == 8) ikbd_mouse = true; if (c == 0x12 || c == 0x14) ikbd_mouse = false; }
static void fs_key(void) { if (!ikbd_mouse) { int i, k = 0; for (i = 0; i < fs_.nin;) { int b = fs_.in[i], l = b >= 0xf8 && b <= 0xfb ? 3 : b >= 0xfe ? 2 : 1; if (l != 3) while (l-- && i < fs_.nin) fs_.in[k++] = fs_.in[i++]; else i += 3; } fs_.nin = k; if (!k) return; } uint32_t v = rd(0x118, 4); if (v == 0x5a8) { fs_.nin = 0; return; } uint16_t sr = get_sr(); uint32_t back = pc, sp; set_sr(0x2600); sp = R[15]; if (cpu_model >= 10) { R[15] -= 2; wr(R[15], 0x118, 2); } R[15] -= 4; wr(R[15], 0xfffffe, 4); R[15] -= 2; wr(R[15], 0x2600, 2); pc = v; while (pc != 0xfffffe) step(); if (R[15] != sp) fault(0, " the keyboard's interrupt left something on the stack"); set_sr(sr); pc = back; }
static void fs_line(const char *w, char *q);
static void fs_clock(void)
{
    char *t = fs_.text; if (!fs_t0) return;
    if (steps / 5 / fs_ms > rd(0x4ba, 4)) wr(0x4ba, (uint32_t)(steps / 5 / fs_ms), 4);
    if (!fs_.frame) return;
    if (fs_t0 == 1) { fs_t0 = rd(0x4ba, 4) + 2; }
    while (t && *t) { char w[20], b[200], *e = strchr(t, '\n'); int n, k = 0; if (!e) break; if (*t == 'T' && sscanf(t, "T%d %19s %n", &n, w, &k) >= 2 && n <= (int)(rd(0x4ba, 4) - fs_t0)) { *t = '#'; snprintf(b, sizeof b, "%.*s", (int)(e - t - k), t + k); fs_line(w, b); } t = e + 1; }
}
static void fs_show(uint32_t p) { char *t = fs_.text; fs_.phys = p; fs_.frame++; fs_idle = 0; while (t && *t) { char v[100], w[20] = "", *e = strchr(t, '\n'); int n = 0, k = 0; if (e) *e = 0; if (sscanf(t, "%d %19s %n", &n, w, &k) >= 2 && n == fs_.frame) { char *q = t + k; if (!strcmp(w, "shot")) fs_shot(q); else if (!strcmp(w, "away")) wr(0x4ba, rd(0x4ba, 4) + (uint32_t)atoi(q), 4); else if (!strcmp(w, "term")) { if (fs_.term) { uint32_t sp = R[15]; uint16_t sr = get_sr(); set_sr(0x2000); sp = R[15]; R[15] -= 4; wr(R[15], 15, 4); subr(fs_.term); R[15] = sp; set_sr(sr); } } else if (!strcmp(w, "key")) { for (char *z; (v[0] = 0, n = (int)strtol(q, &z, 16), z != q); q = z) fs_.in[fs_.nin++] = (uint8_t)n; fs_key(); } else fault(0, " EMU_FULL: what is that?"); } if (e) { *e = '\n'; t = e + 1; } else break; } }
static void fs_line(const char *w, char *q) { char *z; int n; if (!strcmp(w, "shot")) fs_shot(q); else if (!strcmp(w, "key")) { for (; n = (int)strtol(q, &z, 16), z != q; q = z) fs_.in[fs_.nin++] = (uint8_t)n; fs_key(); } else fault(0, " EMU_FULL: what is that?"); }
static bool fs_xbios(int f) { R[0] = 0; switch (f) { case 2: R[0] = fs_.phys; return true; case 3: R[0] = fs_.log; return true; case 4: R[0] = (uint32_t)fs_.rez; return true;
    case 5: { uint32_t l = stk(2, 4), p = stk(6, 4); int r = (int16_t)stk(10, 2); if (l != ~0u) fs_.log = l; if (r >= 0 && r != fs_.rez) { fs_.rez = r; printf("FULL rez %d\n", r); } if (p != ~0u) { if (p & 255) fault(0, " Setscreen: a page has to begin at a multiple of 256"); fs_show(p); } return true; }
    case 6: for (int i = 0; i < 16; i++) fs_.pal[i] = (uint16_t)rd(stk(2, 4) + 2u * (unsigned)i, 2); return true; case 7: { int i = (int)stk(2, 2) & 15, v = (int16_t)stk(4, 2); R[0] = fs_.pal[i]; if (v >= 0) fs_.pal[i] = (uint16_t)v; return true; } case 37: fs_time(4); return true; case 32: printf("DOSOUND\n"); return true; case 38: subr(stk(2, 4)); return true; case 24: return true; case 64: R[0] = blt_wr ? 3 : 0; return true; } return false; }
static void fs_init(void) { const char *n = getenv("EMU_FULL"); FILE *f; if (!n) return; fs_.on = true; key_rd = fs_rd; if (getenv("EMU_BLIT")) blt_wr = blit_go; wr(0x42e, memsize, 4); fs_.rez = getenv("EMU_FULL_REZ") ? atoi(getenv("EMU_FULL_REZ")) : 1; fs_.phys = fs_.log = 0xf8000 & 0; fs_.phys = fs_.log = memsize - 0x8000; for (int i = 0; i < 16; i++) fs_.pal[i] = (uint16_t)(0x100 + i); f = fopen(n, "r"); if (f) { fs_.text = calloc(1, 20000); if (fread(fs_.text, 1, 19999, f)) {} fclose(f); { char *c = strstr(fs_.text, "clock"); if (c) { fs_t0 = 1; fs_busy = true; if (atoi(c + 5)) fs_ms = 1000 * (uint64_t)atoi(c + 5); dev = device; beam_at = 1000; } wr(0x454, 8, 2); wr(0x456, 0x660, 4); } } wr(0x118, 0x5a8, 4); wr(0x5a0, 0x620, 4); wr(0x620, getenv("EMU_SPRINT") ? 0x53707254 : 0x58585858, 4); wr(0x624, 0x100, 4); for (int i = 0; i < 8; i++) wr(0x628 + 4u * (unsigned)i, rd(0x600 + 4u * (unsigned)i, 4), 4); }
void fs_done(void) { if (!fs_.on) return; if (blits) printf("BLITS %llu\n", (unsigned long long)blits); printf("FULL end: %d pictures, rez %d, keyboard %s, screen %s, colours %s\n", fs_.frame, fs_.rez, rd(0x118, 4) != 0x5a8 ? "taken" : "free", fs_.phys == memsize - 0x8000 ? "back" : "lost", fs_.pal[1] == 0x101 && fs_.pal[15] == 0x10f ? "back" : "lost"); }
/* DMA sound: EMU_SOUND=1 an STE, 2 a Falcon. It plays a sixth of the ring whenever somebody asks where it is; what is played goes into the file SOUND.OUT */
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
static void xbios(void) { if (fs_t0) fs_clock(); int f = (int)stk(0, 2); if (fs_.on && fs_xbios(f)) return; if (snd_kind == 2 && f >= 128 && f <= 141 && snd_xbios(f)) return; R[0] = f == 17 ? getenv("EMU_NOW") ? (uint32_t)(time(NULL) * 7919 + getpid()) * 2654435761u >> 8 : 0x1234567 + (uint32_t)steps : f == 4 ? 2 : 0; if (f == 38) { if (!getenv("EMU_THREADS") || !nth) wr(0x4ba, rd(0x4ba, 4) + 5, 4); subr(stk(2, 4)); }          /* time goes by, for whoever reads the 200 Hz counter */  }
static void bios(void) { int f = (int)stk(0, 2); R[0] = 0; if (f == 3) { if (stk(2, 2) == 4) ikbd((int)stk(4, 2) & 255); else putchar((int)stk(4, 2) & 255); } if (f == 5) { uint32_t v = stk(2, 2) & 0x3fff, n = stk(4, 4); R[0] = rd(v * 4, 4); if (n != 0xffffffffu) wr(v * 4 < 8 ? 8 : v * 4, n, 4); } }
void trap_hook(int n) {
    uint32_t v = rd((32u + (uint32_t)n) * 4, 4); if (v) { exception(32 + n); return; }
    if (n == 1) gemdos(); else if (n == 14) xbios(); else if (n == 13) bios(); else if (n == 2) { if (!th_gem()) gem_trap(); if (gem_later) { gem_later = false; int k = th_next(0); pc -= 2; th_keep(); th_take(k); } } else fault(32 + n, " trap without a handler");
}
#include "gl.h"
static uint32_t nat(int call, uint32_t sp) { return !call ? !strcmp(gstr(rd(sp + 4, 4)), "SPRINTTOMAC") ? 0x10000 : 0 : rd(sp + 4, 4) == 0x10000 + 112 ? gl_call(sp + 4) : 0; }
static void nat_init(void) { uint32_t j = 0x600; const char *n = getenv("EMU_GL"); if (!n) return; gl.every = atoi(n); while (rd(j, 4)) j += 8; wr(j, 0x5f5f4e46, 4); wr(j + 4, 0x740, 4); wr(j + 8, 0, 4); wr(0x740, 0x20021021, 4); wr(0x744, 0x750, 4); wr(0x748, 0x758, 4); wr(0x750, 0x73004e75, 4); wr(0x758, 0x73014e75, 4); nat_hook = nat; }
int main(int argc, char **argv) {
    int i = 1; const char *script = NULL;
    for (; i < argc && argv[i][0] == '-'; i += 2) { if (!strcmp(argv[i], "-max") && i + 1 < argc) maxsteps = strtoull(argv[i+1], NULL, 0) * 1000000; else if (!strcmp(argv[i], "-gem") && i + 1 < argc) script = argv[i+1]; else break; }
    if (i >= argc) { fputs("usage: emu68 [-max millions] [-gem script] program [arguments]\n", stderr); return 1; }
    memsize = 0x400000; { const char *mb = getenv("EMU_KB"); if (mb) memsize = (uint32_t)atoi(mb) * 1024; } mem = calloc(1, memsize); brk_ = 0x10000; ssp_ = 0x8000; dta = 0x780; { const char *c = getenv("EMU_CPU"); if (c) { cpu_model = atoi(c) % 100; has_fpu = cpu_model == 40 || strstr(c, "fpu"); } }      /* EMU_CPU=68030, 68030fpu or 68040; the cookies say so */
    wr(0x5a0, 0x600, 4); wr(0x600, 0x5f435055, 4); wr(0x604, (uint32_t)cpu_model, 4); wr(0x608, 0x5f465055, 4); wr(0x60c, !has_fpu ? 0 : cpu_model == 40 ? 0x80000 : 0x60000, 4); if (getenv("EMU_MIPS")) fs_ms = 1000 * (uint64_t)atoi(getenv("EMU_MIPS"));          /* so many million instructions a second: 1 */ { const char *c = getenv("EMU_SOUND"); snd_kind = c ? atoi(c) : 0; if (snd_kind) { wr(0x610, 0x5f534e44, 4); wr(0x614, snd_kind >= 2 ? 0x27 : 3, 4); if (dma_there()) { wr(0x618, 0x5f4d4348, 4); wr(0x61c, 0x10000, 4); wr(0x620, 0, 4); } else wr(0x618, 0, 4); if (snd_kind == 1 && !dma_there()) { io_rd = snd_rd; io_wr = snd_wr; } } else wr(0x610, 0, 4); } mem[0x4f2] = 0; gem_init(script); mint = getenv("EMU_MINT") != NULL; if (mint) { uint32_t j = 0x600; while (rd(j, 4)) j += 8; wr(j, 0x4d694e54, 4); wr(j + 4, 0x10c, 4); wr(j + 8, 0, 4); } lfn = getenv("EMU_LONG") != NULL;
    const char *prog = argv[i++]; char cmd[200] = ""; for (; i < argc; i++) { if (strlen(cmd) + strlen(argv[i]) > 124) break; if (*cmd) strcat(cmd, " "); strcat(cmd, argv[i]); }
    fs_init(); nat_init();
    cycles_on = getenv("EMU_CYCLES") != NULL;
    if (getenv("EMU_PROF")) prof = calloc(0x200000, 4);
    int32_t rc = pexec(0, prog, cmd, 0); fflush(stdout); if (nth) printf("THREADS %d still run\n", nth); fs_done(); gem_done(); if (rc < 0) { fprintf(stderr, "can't run %s: error %d\n", prog, rc); return 97; } if (prof) { FILE *f = fopen(getenv("EMU_PROF"), "w"); for (uint32_t k = 0; k < 0x200000; k++) if (prof[k]) fprintf(f, "%x %u\n", k * 2, prof[k]); fclose(f); }
    if (getenv("EMU_AES")) { extern long aes_n[256]; long all = 0; for (int i = 0; i < 256; i++) { all += aes_n[i]; if (aes_n[i]) fprintf(stderr, "%d:%ld ", i, aes_n[i]); } fprintf(stderr, "= %ld AES calls\n", all); }
    if (getenv("EMU_STEPS")) fprintf(stderr, "%llu instructions\n", (unsigned long long)steps); return rc & 255;
}
