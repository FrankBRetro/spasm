/* Runs a program with 64 bits for SpriNTtoDOS on Linux, on the processor itself: x64run PROGRAM arguments. For the compiler's tests.
 * INT $81, a GEMDOS call, is not allowed there: Linux sends a signal, and we do what it asks for. Copyright (c) 2027 Francis C Bullen. MIT licence. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#ifndef X64_ENGINE
#include <signal.h>
#include <ucontext.h>
#endif

#define TPA 0x10000000u                         /* where the program is, and its memory */
#define SIZE 0x04000000u
static uint32_t heap_at = TPA + SIZE;
static uint32_t *page;
static int rd16(uint32_t a)
{
    return *(int16_t *)(uintptr_t)a;
}
static uint32_t rd32(uint32_t a)
{
    return *(uint32_t *)(uintptr_t)a;
}
static const char *path(uint32_t a)
{
    static char b[2][300];
    static int k;
    char *p = b[k ^= 1];
    const char *s = (const char *)(uintptr_t)a;
    if (s[0] && s[1] == ':')
    {
        s += 2 + (s[2] == '\\');
    }
    strncpy(p, s, 299);
    for (s = p; *s; s++)
    {
        p[s - p] = *s == '\\' ? '/' : *s >= 'a' && *s <= 'z' ? *s - 32 : *s;       /* (only for names in the folder that the tests run in) */
    }
    return p;
}
static long answer(long r)
{
    return r >= 0 ? r : errno == ENOENT ? -33 : errno == EBADF ? -37 : -36;
}
static long opened(int h)                       /* below 6 they are devices */
{
    long r = h < 0 ? answer(h) : fcntl(h, F_DUPFD, 6);
    if (h >= 0)
    {
        close(h);
    }
    return r;
}
static long gemdos(uint32_t a)                  /* a: its words on the stack */
{
    int f = rd16(a);
    uint32_t n;
    struct timeval t;
    struct tm *m;
    time_t now = time(NULL);
    unsigned char c;
    switch (f)
    {
    case 0:
        _exit(0);
    case 1:
    case 7:
    case 8:
        return read(0, &c, 1) == 1 ? c : 26;
    case 2:
        c = (unsigned char)rd16(a + 2);
        return write(1, &c, 1);
    case 9:
        return write(1, (void *)(uintptr_t)rd32(a + 2), strlen((char *)(uintptr_t)rd32(a + 2)));
    case 25:
        return 2;
    case 71:
        *(char *)(uintptr_t)rd32(a + 2) = 0;
        return 0;
    case 42:
        m = localtime(&now);
        return (m->tm_year - 80) << 9 | (m->tm_mon + 1) << 5 | m->tm_mday;
    case 44:
        m = localtime(&now);
        return m->tm_hour << 11 | m->tm_min << 5 | m->tm_sec / 2;
    case 48:
        return 0x4000;
    case 60:
        return opened(open(path(rd32(a + 2)), O_RDWR | O_CREAT | O_TRUNC, 0644));
    case 61:
        return opened(open(path(rd32(a + 2)), rd16(a + 6) & 3));
    case 62:
        return answer(close(rd16(a + 2)));
    case 63:
        return answer(read(rd16(a + 2), (void *)(uintptr_t)rd32(a + 8), rd32(a + 4)));
    case 64:
        return answer(write(rd16(a + 2), (void *)(uintptr_t)rd32(a + 8), rd32(a + 4)));
    case 65:
        return answer(unlink(path(rd32(a + 2))));
    case 66:
        return answer(lseek(rd16(a + 6), (int32_t)rd32(a + 2), rd16(a + 8)));
    case 68:
    case 72:
        n = rd32(a + 2);
        if (n == 0xffffffffu)
        {
            return 0x10000000;
        }
        n = (n + 4095) & ~4095u;
        if (mmap((void *)(uintptr_t)heap_at, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED)
        {
            return 0;
        }
        heap_at += n + 4096;
        return heap_at - n - 4096;
    case 73:
    case 74:
        return 0;
    case 76:
        _exit(rd16(a + 2) & 255);
    case 86:
        return answer(rename(path(rd32(a + 4)), path(rd32(a + 8))));
    case 0x1f2:
        gettimeofday(&t, NULL);
        page[0] = (uint32_t)(t.tv_sec * 200 + t.tv_usec / 5000);
        return (long)(uintptr_t)page;
    }
    return -32;
}
long x64_trap(int n, uint32_t sp)               /* INT n */
{
    return n == 0x81 ? gemdos(sp) : n == 0x8e && rd16(sp) == 17 ? random() & 0xffffff : 0;
}
#ifdef X64_ENGINE
int engine(uint32_t text, uint32_t sp);         /* another processor than the real one: Doze's, which has this in its tests */
#else
static void trap(int sig, siginfo_t *i, void *v)
{
    greg_t *g = ((ucontext_t *)v)->uc_mcontext.gregs;
    const unsigned char *p = (const unsigned char *)g[REG_RIP];
    (void)i;
    if (sig == SIGSEGV && (uint64_t)g[REG_RIP] - TPA < SIZE && p[0] == 0xcd && p[1] >= 0x81 && p[1] <= 0x8e)
    {
        g[REG_RIP] += 2;
        g[REG_RAX] = (uint32_t)x64_trap(p[1], (uint32_t)g[REG_RSP]);
        return;
    }
    fprintf(stderr, "signal %d at %llx (%llx in the program), rax %llx rcx %llx rdx %llx rbx %llx rsi %llx rdi %llx rbp %llx rsp %llx, address %p\n", sig, (long long)g[REG_RIP], (long long)g[REG_RIP] - TPA - 256, (long long)g[REG_RAX], (long long)g[REG_RCX],
        (long long)g[REG_RDX], (long long)g[REG_RBX], (long long)g[REG_RSI], (long long)g[REG_RDI], (long long)g[REG_RBP], (long long)g[REG_RSP], i->si_addr);
    _exit(98);
}
#endif
int main(int argc, char **argv)
{
#ifndef X64_ENGINE
    static unsigned char stack[65536];
    stack_t s = { stack, 0, sizeof stack };
    struct sigaction act;
#endif
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    unsigned char h[28], *tpa, *text, *rel;
    uint32_t *bp, at, len;
    long size;
    int i;
    if (!f || fread(h, 1, 28, f) != 28 || h[0] != 0x1a || h[1] != 0x60)
    {
        fprintf(stderr, "x64run: no program\n");
        return 99;
    }
    tpa = mmap((void *)(uintptr_t)TPA, SIZE, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    page = mmap((void *)(uintptr_t)(TPA - 0x10000), 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    if (tpa == MAP_FAILED || (void *)page == MAP_FAILED)
    {
        fprintf(stderr, "x64run: no memory there\n");
        return 99;
    }
    bp = (uint32_t *)tpa;
    text = tpa + 256;
    len = *(uint32_t *)(h + 2) + *(uint32_t *)(h + 6);
    if (fread(text, 1, len, f) != len)
    {
        return 99;
    }
    at = ftell(f);
    fseek(f, 0, SEEK_END);
    size = ftell(f) - at;
    rel = malloc(size + 1);
    fseek(f, at, SEEK_SET);
    size = (long)fread(rel, 1, size, f);
    rel[size] = 0;
    at = *(uint32_t *)rel;
    if (at)
    {
        *(uint32_t *)(text + at) += TPA + 256;
        for (rel += 4; *rel; rel++)
        {
            at += *rel == 1 ? 254 : *rel == 3 ? 251 : *rel;
            if (*rel != 1 && *rel != 3)
            {
                *(uint32_t *)(text + at) += TPA + 256;
            }
        }
    }
    bp[0] = TPA;
    bp[1] = TPA + SIZE;
    bp[2] = TPA + 256;
    bp[3] = *(uint32_t *)(h + 2);
    bp[4] = bp[2] + bp[3];
    bp[5] = *(uint32_t *)(h + 6);
    bp[6] = bp[4] + bp[5];
    bp[7] = *(uint32_t *)(h + 10);
    for (i = 2, at = 0x81; i < argc && at < 0xf0; i++)
    {
        at += snprintf((char *)tpa + at, 0xf8 - at, strchr(argv[i], ' ') || !*argv[i] ? " \"%s\"" : " %s", argv[i]);
    }
    tpa[0x80] = (unsigned char)(at - 0x81);
#ifndef X64_ENGINE
    sigaltstack(&s, NULL);
    memset(&act, 0, sizeof act);
    act.sa_sigaction = trap;
    act.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
    sigaction(SIGSEGV, &act, NULL);
    sigaction(SIGILL, &act, NULL);
    sigaction(SIGFPE, &act, NULL);
    sigaction(SIGBUS, &act, NULL);
    sigaction(SIGTRAP, &act, NULL);
#endif
    alarm(20);
    *(uint64_t *)(tpa + SIZE - 8) = TPA;
#ifdef X64_ENGINE
    return engine((uint32_t)(uintptr_t)text, TPA + SIZE - 16);
#else
    __asm__ volatile("mov %0, %%rsp\n\tjmp *%1" : : "r"((uint64_t)(TPA + SIZE - 16)), "r"((uint64_t)(uintptr_t)text));
    return 0;
#endif
}
