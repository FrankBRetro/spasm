/* spcc: the driver. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "cc.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

bool O_debug, O_showc, O_w64; int O_forms; static bool quiet; static int nwarn;
int g_fileno;
Chunk *chunks, *ch; static Chunk **tail = &chunks;

/* ---- memory ---- */
typedef struct Blk { struct Blk *next; size_t used, size; } Blk;
static Blk *ab, *pb, *fb;
static void *alloc(Blk **l, size_t n) {
    n = (n + 7) & ~(size_t)7;
    if (!*l || (*l)->used + n > (*l)->size) {
        size_t z = n > 16000 ? n : 16000; Blk *b = malloc(sizeof *b + z);
        if (!b) { fputs("fatal error: out of memory\n", stderr); exit(1); }
        b->next = *l; b->used = 0; b->size = z; *l = b;
    }
    void *p = (char *)(*l + 1) + (*l)->used; (*l)->used += n; return p;
}
void *cmalloc(size_t n) { return alloc(&ab, n); }
void *fmalloc(size_t n) { return alloc(&fb, n); }
void ffree(void) { while (fb && fb->next) { Blk *b = fb->next; free(fb); fb = b; } if (fb) fb->used = 0; }
void *pmalloc(size_t n) { return alloc(&pb, n); }
void cfree_all(void) { ffree(); while (ab) { Blk *b = ab->next; free(ab); ab = b; } }

/* ---- messages: the same shape as spasm's ---- */
static void say(const char *what, const char *fmt, va_list ap) { bool here = !parsing || strstr(fmt, "type is expected") || strstr(fmt, "expression expected"); int l = here ? tk.line : prev_line; const char *f = here ? tk.file : prev_file; fprintf(stderr, "%s in line %d of \"%s\": ", what, l, f ? f : "?"); vfprintf(stderr, fmt, ap); fputc('\n', stderr); }
void die(const char *fmt, ...) { va_list ap; va_start(ap, fmt); say("error", fmt, ap); va_end(ap); exit(1); }
void cwarn(const char *fmt, ...) { va_list ap; nwarn++; va_start(ap, fmt); say("warning", fmt, ap); va_end(ap); }

/* ---- output ---- */
static Chunk *hash[1024];
static unsigned hs(const char *s, int n) { unsigned h = 0; for (int i = 0; i < n; i++) h = h * 31 + (unsigned char)s[i]; return h & 1023; }

static bool in_lib; static const char *srcs[201];
static Chunk *find(const char *s, int n);
Chunk *new_chunk(const char *lab, int sect, bool root) {
    if (lab && !in_lib && !sect && g_fileno < 200) { Chunk *o = find(lab, (int)strlen(lab)); if (o && !o->lib && !o->sect && o->file != g_fileno) { bool p = parsing; parsing = false; tk.file = srcs[g_fileno]; die("%s is in \"%s\" too: a routine can only be written once", lab[0] == '_' ? lab + 1 : lab, srcs[o->file]); parsing = p; } }
    Chunk *c = calloc(1, sizeof *c); if (!c) exit(1); c->lab = lab; c->sect = sect; c->root = root; c->file = g_fileno; c->lib = in_lib; *tail = c; tail = &c->next; if (lab && sect && !(sect & 1) && !in_lib) { Chunk *o = find(lab, (int)strlen(lab)); if (o && !o->lib && o->sect & 1) return ch = c; } /* another file gives it a value: that one counts */ if (lab) { unsigned h = hs(lab, (int)strlen(lab)); c->hnext = hash[h]; hash[h] = c; } return ch = c; }
void out(const char *fmt, ...) {
    va_list ap; char b[700]; va_start(ap, fmt); int n = vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    if (ch->n + (size_t)n + 1 > ch->cap) { ch->cap = (ch->n + (size_t)n + 1) * 2 + 64; ch->text = realloc(ch->text, ch->cap); if (!ch->text) { fputs("fatal error: out of memory\n", stderr); exit(1); } }
    if (n < (int)sizeof b) memcpy(ch->text + ch->n, b, (size_t)n + 1);
    else { va_start(ap, fmt); vsnprintf(ch->text + ch->n, (size_t)n + 1, fmt, ap); va_end(ap); }     /* a long asm("...") */
    ch->n += (size_t)n;
}
/* strings: equal ones share a label */
int g_cpu; bool g_fpu, g_usesfp;
#ifdef SPCC86
extern int g_bits, g_x87, g_sprint;
#endif
typedef struct SL { const char *s; int n, id; struct SL *next; } SL;
static SL *strl; static int nstr;
int str_label(const char *s, int n) {
    for (SL *p = strl; p; p = p->next) if (p->n == n && !memcmp(p->s, s, (size_t)n)) return p->id;
    SL *p = cmalloc(sizeof *p); p->s = s; p->n = n; p->id = ++nstr; p->next = strl; strl = p;
    Chunk *sv = ch; char b[32]; snprintf(b, sizeof b, "S%d_%d", g_fileno, p->id); new_chunk(intern(b, (int)strlen(b)), 1, false);
    out("%s:", b); for (int i = 0; i < n; i++) out(i % 16 ? ",%d" : i ? "\n\tdc.b\t%d" : "\tdc.b\t%d", (unsigned char)s[i]); out(n ? ",0\n" : "\tdc.b\t0\n"); ch = sv; return p->id;
}

int str_const(const char *s, int n) {
    for (SL *p = strl; p; p = p->next) if (p->n == -n && !memcmp(p->s, s, (size_t)n)) return p->id;
    SL *p = cmalloc(sizeof *p); char *q = cmalloc((size_t)n); memcpy(q, s, (size_t)n); p->s = q; p->n = -n; p->id = ++nstr; p->next = strl; strl = p;
    Chunk *sv = ch; char b[32]; snprintf(b, sizeof b, "S%d_%d", g_fileno, p->id); new_chunk(intern(b, (int)strlen(b)), 1, false); out("\teven\n%s:\tdc.b\t", b); for (int i = 0; i < n; i++) out(i ? ",%d" : "%d", (unsigned char)s[i]); out("\n"); ch = sv; return p->id;
}

/* ---- leaving out what nobody uses ---- */
static Chunk *find(const char *s, int n) { for (Chunk *c = hash[hs(s, n)]; c; c = c->hnext) if (c->lab[1] == s[1] && !strncmp(c->lab, s, (size_t)n) && !c->lab[n]) return c; return NULL; }
static char **undef; static int nundef, maxundef;
/* The program's own assembly files may have a routine that the library has, too: then theirs counts, as with any linker */
typedef struct Own { struct Own *next; const char *name; int n; } Own;
static Own *owns[256];
static bool own(const char *s, int n) { for (Own *o = owns[hs(s, n) & 255]; o; o = o->next) if (o->n == n && !memcmp(o->name, s, (size_t)n)) return true; return false; }
static int label_at(const char *t, const char *z) { int n = 0; if (t < z && *t == '_') while (t + n < z && (t[n] == '_' || t[n] == '$' || isalnum((unsigned char)t[n]))) n++; return n && t + n < z && t[n] == ':' ? n : 0; }
static void own_labels(const char *t, size_t len) {
    const char *z = t + len;
    while (t < z) { int n = label_at(t, z); if (n && !own(t, n)) { Own *o = malloc(sizeof *o); char *c = malloc((size_t)n); if (!o || !c) { fprintf(stderr, "fatal error: out of memory\n"); exit(1); } memcpy(c, t, (size_t)n); o->name = c; o->n = n; o->next = owns[hs(t, n) & 255]; owns[hs(t, n) & 255] = o; } while (t < z && *t++ != '\n') ; }
}
/* an assembly file of the library: a label that the program has gets another name */
static void put_asm(const char *t, FILE *f) {
    const char *z = t + strlen(t);
    while (t < z) {
        const char *e = memchr(t, '\n', (size_t)(z - t)); int n = label_at(t, z); e = e ? e + 1 : z;
        if (n) { Chunk *c = find(t, n); if (own(t, n) || (c && c->live && !c->lib)) fputs("__lib", f); }
        fwrite(t, 1, (size_t)(e - t), f); t = e;
    }
}
static void mark(Chunk *c);
static void scan(const char *t, size_t n) {
    for (size_t i = 0; i < n; ) {
        char c = t[i];
        if (c == '"' || c == '\'') { size_t j = i + 1; while (j < n && t[j] != c && t[j] != '\n') j++; i = j + 1; continue; }
        if (c == ';') { while (i < n && t[i] != '\n') i++; continue; }
        if (c == '_' || c == '.' || isalpha((unsigned char)c)) {
            size_t j = i; while (j < n && (t[j] == '_' || t[j] == '$' || t[j] == '.' || isalnum((unsigned char)t[j]))) { if (t[j] == '.' && j > i) break; j++; }
            if (c == '_' || (c == 'S' && isdigit((unsigned char)t[i+1]))) {
                Chunk *k = find(t + i, (int)(j - i));
                if ((!k || k->lib) && own(t + i, (int)(j - i))) ;
                else if (k) mark(k);
                else { char *s = malloc(j - i + 1); memcpy(s, t + i, j - i); s[j-i] = 0; int q = 0; while (q < nundef && strcmp(undef[q], s)) q++; if (q == nundef) { if (nundef == maxundef) { undef = realloc(undef, (maxundef = maxundef * 2 + 200) * sizeof *undef); if (!undef) { fprintf(stderr, "fatal error: out of memory\n"); exit(1); } } undef[nundef++] = s; } else free(s); }
            }
            i = j; continue;
        }
        i++;
    }
}
static void mark(Chunk *c) { if (c->live) return; c->live = true; scan(c->text, c->n); }

#ifndef SPCC86
/* A call is 4 bytes if the routine is no more than 32K away, and 6 bytes and slower if it is. In a big program the routines are put near those that
 * they call and that call them: each one goes to the middle of its neighbours, again and again. */
typedef struct { Chunk *c; long len, at, want; } Place;
static int by_want(const void *a, const void *b) { const Place *p = a, *q = b; return p->want < q->want ? -1 : p->want > q->want ? 1 : p->c->no - q->c->no; }
static void neighbours(void) {
    int n = 0, m = 0, most = 0, i, turn; long all = 0; Place *v; struct { int a, b; } *e = NULL; long *sum; int *cnt, *where; Chunk *c, **t;
    for (c = chunks; c; c = c->next) if (c->live && !c->sect) n++;
    v = malloc((n + 1) * sizeof *v); sum = malloc((n + 1) * sizeof *sum); cnt = malloc((n + 1) * sizeof *cnt); where = malloc((n + 1) * sizeof *where); if (!v || !sum || !cnt || !where) return;
    for (i = 0, c = chunks; c; c = c->next) if (c->live && !c->sect) { long k = 0; for (size_t j = 0; j < c->n; j++) k += c->text[j] == '\n'; v[i].c = c; v[i].len = k * 7 / 2; all += v[i].len; c->no = i++; }        /* an instruction is about that long */
    if (all < 40000) return;
    for (i = 0; i < n; i++) for (const char *p = v[i].c->text, *z = p + v[i].c->n; (p = memchr(p, 'j', z - p)) != NULL && p + 5 < z; p++) if (!memcmp(p, "jsr\t_", 5)) {
        const char *q = p + 4; int k = 0; while (q + k < z && q[k] != '\n') k++; Chunk *o = find(q, k); if (!o || !o->live || o->sect || o == v[i].c) continue;
        if (m == most) { void *w = realloc(e, (most = most * 2 + 2000) * sizeof *e); if (!w) return; e = w; } e[m].a = i; e[m++].b = o->no; }
    for (turn = 0; turn < 30; turn++) {
        long at = 0; for (i = 0; i < n; i++) { v[i].at = at + v[i].len / 2; at += v[i].len; where[v[i].c->no] = i; sum[i] = v[i].at; cnt[i] = 1; }
        for (i = 0; i < m; i++) { int a = where[e[i].a], b = where[e[i].b]; if (cnt[a] < 4000) sum[a] += v[b].at, cnt[a]++; if (cnt[b] < 4000) sum[b] += v[a].at, cnt[b]++; }
        for (i = 0; i < n; i++) v[i].want = sum[i] / cnt[i];
        qsort(v, n, sizeof *v, by_want);
    }
    Chunk *rest = NULL, **r = &rest; for (c = chunks; c; c = c->next) if (!(c->live && !c->sect)) { *r = c; r = &c->next; }
    *r = NULL; for (t = &chunks, i = 0; i < n; i++) { *t = v[i].c; t = &v[i].c->next; } *t = rest; free(v); free(sum); free(cnt); free(where); free(e);
}
#endif

static char *slurp(const char *name, size_t *n) {
    FILE *f = open_file(name); if (!f) return NULL;
    size_t cap = 8192, k; char *b = malloc(cap + 1); *n = 0; while (b && (k = fread(b + *n, 1, cap - *n, f)) > 0) { *n += k; if (*n == cap) b = realloc(b, (cap *= 2) + 1); }
    fclose(f); if (b) b[*n] = 0; return b;
}
#ifdef SPCC86
static const char *pname(const char *s) { return strcpy(pmalloc(strlen(s) + 1), s); }
#endif
static const char *defs[32]; static int ndefs;
const char *before;                      /* -include: read before every source of the program */
static void compile(const char *name, bool lib) {
    inc_only_library = lib;
    g_fileno++; if (!lib && g_fileno < 200) srcs[g_fileno] = name; strl = NULL; nstr = 0; pp_reset(); pp_define("__SPCC__=1");
#ifdef SPCC86
    pp_define("__SPCC86__=1"); pp_define("__MSDOS__=1"); pp_define("__LITTLE_ENDIAN__=1"); if (g_sprint) { pp_define("__SPRINT__=1"); pp_define("__MINT__=1"); } pp_define(g_bits == 16 ? "__I86__=1" : g_bits == 64 ? "__X64__=1" : "__i386__=1"); if (g_x87) pp_define("__HAVE_FPU__=1");
#else
    pp_define("__atarist__=1"); pp_define("__m68k__=1"); if (g_cpu) pp_define("__mc68020__=1"); if (g_cpu == 30) pp_define("__mc68030__=1"); if (g_cpu == 40) pp_define("__mc68040__=1"); if (g_fpu) pp_define("__HAVE_FPU__=1"); if (g_fpu && g_cpu != 40) pp_define("__HAVE_68881__=1");
#endif
    for (int i = 0; i < ndefs; i++) pp_define(defs[i]);
    bool g = O_debug; if (lib) O_debug = false;          /* no source lines for the library */
    in_lib = lib; compile_file(name, lib); in_lib = false; cfree_all(); O_debug = g;
}
/* The library's C modules ready compiled: NAME.lib next to NAME.c, made by spcc -mklib. Its first line has the size of
 * the source, so that one that is out of date is not used. Then for each chunk: \1 section root label, text. */
#ifdef SPCC86
#define LIBEXT (g_bits == 16 ? ".l16" : g_bits == 64 ? ".l64" : g_x87 ? ".l87" : ".l32")
#else
#define LIBEXT ".lib"
#endif
static long size_of_file(const char *n) { FILE *f = open_file(n); long r; if (!f) return -1; fseek(f, 0, SEEK_END); r = ftell(f); fclose(f); return r; }
#ifdef SPCC86
/* what PCs share with the Atari is in a folder of its own (a second -L); what is made from it goes to the PC's */
static const char *lib2;
static void lib_name(const char *dir, const char *file, char *src, char *pre) {
    FILE *f; sprintf(pre, "%.200s/%.60s", dir, file); strcpy(src, pre); f = open_file(src); if (f) fclose(f); else if (lib2) sprintf(src, "%.200s/%.60s", lib2, file); strcpy(strrchr(pre, '.'), LIBEXT);
}
#else
static void lib_name(const char *dir, const char *file, char *src, char *pre) { sprintf(src, "%.200s/%.60s", dir, file); strcpy(pre, src); strcpy(strrchr(pre, '.'), LIBEXT); }
#endif
static bool load_lib(const char *dir, const char *file) {
    char src[300], pre[300]; size_t n; if (g_fpu && (!strcmp(file, "math.c") || !strcmp(file, "basfp.c"))) return false;     /* these are made for the FPU */
    if (g_cpu && !strcmp(file, "fine.c")) return false;         /* for the 68000, and so the ST, there is nothing in it */
    lib_name(dir, file, src, pre); char *b = slurp(pre, &n), *p, *e; if (!b) return false;
    if (strncmp(b, "spcc1 ", 6) || atol(b + 6) != size_of_file(src)) { free(b); return false; }
    in_lib = true;
    for (p = strchr(b, 1); p; p = e) { int sect = p[1] - '0'; bool root = p[2] == '1'; char *lab = p + 3, *t = strchr(lab, '\n'); *t++ = 0; e = strchr(t, 1); Chunk *c = new_chunk(*lab ? lab : NULL, sect, root); c->text = t; c->n = e ? (size_t)(e - t) : strlen(t); }
    in_lib = false; return true;
}
static int make_lib(const char *dir, const char *file, int no) {
    char src[300], pre[300]; lib_name(dir, file, src, pre); g_fileno = 100 + no; compile(file, true); if (nwarn) return 1;
    FILE *f = fopen(pre, "wb"); if (!f) { fprintf(stderr, "can't write <%s>\n", pre); return 1; } fprintf(f, "spcc1 %ld\n", size_of_file(src));
    for (Chunk *c = chunks; c; c = c->next) { fprintf(f, "\1%d%d%s\n", c->sect, c->root, c->lab ? c->lab : ""); fwrite(c->text, 1, c->n, f); }
    return fclose(f) ? 1 : 0;
}
static bool is_asm(const char *n);
bool has_ext(const char *n, const char *e) { size_t a = strlen(n), b = strlen(e); if (a < b) return false; for (size_t i = 0; i < b; i++) if (tolower((unsigned char)n[a-b+i]) != e[i]) return false; return true; }

static bool is_asm(const char *n)
{
#ifdef SPCC86
    return has_ext(n, ".s") || has_ext(n, ".a86");
#else
    return has_ext(n, ".s");
#endif
}

/* @file: more arguments, one or several a line, "with spaces" */
static char **response(int *argc, char **argv) {
    static char *av[400]; int n = 0;
    for (int i = 0; i < *argc && n < 399; i++) {
        if (i == 0 || argv[i][0] != '@') { av[n++] = argv[i]; continue; }
        FILE *f = fopen(argv[i] + 1, "r"); int c; if (!f) { fprintf(stderr, "can't open <%s>\n", argv[i] + 1); exit(1); }
        while ((c = fgetc(f)) != EOF && n < 399) {
            if (c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
            char b[300]; int k = 0; bool q = false;
            for (; c != EOF && (q || (c != ' ' && c != '\n' && c != '\r' && c != '\t')); c = fgetc(f)) { if (c == '"') q = !q; else if (k < 299) b[k++] = (char)c; }
            b[k] = 0; av[n] = malloc((size_t)k + 1); if (!av[n]) exit(1); strcpy(av[n++], b);
        }
        fclose(f);
    }
    av[n] = NULL; *argc = n; return av;
}
#ifdef SPCC86
#define VARS "near"                            /* (with 32 bits that is data) */
#else
#define VARS "data"
#endif
#define NOSRC "\tdbgline\t\"\",0\n"          /* tells the debugger: no source from here on */
int main(int argc, char **argv) {
    argv = response(&argc, argv);
    const char *in[200], *o = NULL, *lib = NULL; int nin = 0; bool startup = true, mk = false, acc = false; const char *dbg = NULL, *prog = NULL;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (*a != '-') { if (nin == 199) { fprintf(stderr, "fatal error: more than 199 files\n"); return 1; } in[nin++] = a; }
        else if (!strcmp(a, "-o") && i + 1 < argc) o = argv[++i];
        else if (!strncmp(a, "-I", 2)) add_inc(a[2] ? a + 2 : i + 1 < argc ? argv[++i] : ".");
        else if (!strcmp(a, "-include") && i + 1 < argc) before = argv[++i];
        else if (!strncmp(a, "-D", 2)) { if (ndefs < 32) defs[ndefs++] = a + 2; }
        #ifdef SPCC86
        else if (!strncmp(a, "-L", 2) && a[2]) { if (lib) lib2 = a + 2; else lib = a + 2; }
        else if (!strcmp(a, "-m16")) g_bits = 16;
        else if (!strcmp(a, "-m32")) g_bits = 32;
        else if (!strcmp(a, "-m64")) { g_bits = 64; g_sprint = true; }          /* long mode, with pointers of 4 bytes; only SpriNTtoDOS has it */
        else if (!strcmp(a, "-m387")) g_x87 = 1;
#else
        else if (!strncmp(a, "-L", 2)) lib = a[2] ? a + 2 : i + 1 < argc ? argv[++i] : NULL;
#endif
        else if (!strcmp(a, "-g")) O_debug = true;
        else if (!strncmp(a, "-dbg=", 5)) { dbg = a + 5; scan("_dbg_start", 10); }
        else if (!strcmp(a, "-m68000")) { g_cpu = 0; g_fpu = false; }
        else if (!strcmp(a, "-m68030") || !strcmp(a, "-m68020")) g_cpu = 30;
        else if (!strcmp(a, "-m68881") || !strcmp(a, "-m68882")) { if (!g_cpu) g_cpu = 30; g_fpu = true; }
        else if (!strcmp(a, "-m68040")) { g_cpu = 40; g_fpu = true; }
        else if (!strcmp(a, "-forms")) O_forms = 1;
        else if (!strcmp(a, "-c")) O_showc = true;             /* the C that a BASIC file becomes */
        else if (!strcmp(a, "-mklib")) mk = true;
        else if (!strcmp(a, "-name") && i + 1 < argc) prog = argv[++i];     /* what the settings' file is called */
        else if (!strcmp(a, "-acc")) acc = true;        /* a desk accessory; it runs as a program too */
        else if (!strcmp(a, "-w64")) O_w64 = true;            /* says where a program would go wrong if its pointers had 64 bits */
        else if (!strcmp(a, "-quiet")) quiet = true;
        else if (!strcmp(a, "-nostart")) startup = false;
#ifdef SPCC86
        else if (!strcmp(a, "-msprint")) g_sprint = true;     /* for SpriNTtoDOS */
#endif
        else { fprintf(stderr, "unknown option <%s>\n", a); return 1; }
    }
#ifdef SPCC86
    if (!quiet) puts("spcc86 1.0 (c) 2026-2027 Francis C Bullen");
    if (!nin) { puts("usage: spcc86 [-m16 | -m32 | -m64] [-m387] [-o out.s] [-Idir] [-Dname[=value]] [-Llibdir] [-Lshared libdir] [-w64] [-nostart] [-msprint] file.c ... file.s ...\nC and BASIC files are compiled; .s files are included in the result. spasm86 makes the program from it."); return 1; }
#else
    if (!quiet) puts("spcc 1.0 (c) 2026 Francis C Bullen");
    if (!nin) { puts("usage: spcc [-o out.s] [-Idir] [-Dname[=value]] [-Llibdir] [-m68030] [-m68882] [-m68040] [-g] [-w64] [-nostart] file.c ... file.s ...\nC files are compiled; .s files are included in the result, so that C and assembly can use each other's _names."); return 1; }
#endif
    inc_library();
    if (lib) add_inc(lib);
#ifdef SPCC86
    if (lib2) add_inc(lib2);
#endif
    if (mk) { const char *q = strrchr(in[0], '.'); int no = 0; for (const char *k = in[0]; k < q; k++) no = no * 31 + *k; return make_lib(lib ? lib : ".", in[0], (no & 1023) + 1); }
    { int n = 0; for (int i = 0; i < nin; i++) n += has_ext(in[i], ".bas"); if (n > 1) { fprintf(stderr, "error: a program can have only one BASIC file (and as many C and assembler files as you like)\n"); return 1; } if (O_forms && n == 1 && nin == 2) O_forms = 2; }
    for (int i = 0; i < nin; i++) if (!is_asm(in[i])) compile(in[i], false);
    /* what main needs, what the assembly files mention, then library modules until nothing is missing */
    for (int i = 0; i < nin; i++) if (is_asm(in[i])) { size_t n; char *b = slurp(in[i], &n); if (!b) { fprintf(stderr, "fatal error: can't open <%s>\n", in[i]); return 1; } own_labels(b, n); free(b); }
    for (Chunk *c = chunks; c; c = c->next) if (c->root || !startup) mark(c);
    for (int i = 0; i < nin; i++) if (is_asm(in[i])) { size_t n; char *b = slurp(in[i], &n); if (b) scan(b, n); free(b); }
    if (dbg && g_fpu) g_usesfp = true;          /* the debugger shows fp0-fp7 */
    if (g_usesfp) scan("__fp_format", 11);       /* printf needs it only then */
    const bool prints_fp = g_usesfp;            /* library modules compiled below (all of them, with an FPU) may calculate too: that doesn't count */
    char *asmmod[200]; int nasm = 0;
    if (lib) {
        char p[300]; size_t n; snprintf(p, sizeof p,
#ifdef SPCC86
            g_bits == 16 ? "%s/index16.txt" : g_bits == 64 ? "%s/indexspr64.txt" : g_sprint ? "%s/indexspr.txt" : "%s/index32.txt",
#else
            "%s/index.txt",
#endif
            lib); char *ix = slurp(p, &n); if (!ix) { fprintf(stderr, "fatal error: can't open <%s>\n", p); return 1; }
        struct { char *file, *syms; bool done; } mod[200]; int nm = 0;
        for (char *l = strtok(ix, "\r\n"); l; l = strtok(NULL, "\r\n")) { char *c = strchr(l, ':'); if (c && nm < 100) { *c = 0; mod[nm].file = l; mod[nm].syms = c + 1; mod[nm++].done = false; } }
        for (bool again = true; again; ) {
            again = false;
            for (int i = 0; i < nm; i++) if (!mod[i].done) {
                bool want = startup && !strncmp(mod[i].file, "start", 5);
                for (int u = 0; u < nundef && !want; u++) { char *s = strstr(mod[i].syms, undef[u]); size_t k = strlen(undef[u]); while (s && !((s[k] == ' ' || !s[k]) && (s == mod[i].syms || s[-1] == ' '))) s = strstr(s + 1, undef[u]); if (s) want = true; }
                if (!want) continue;
                mod[i].done = again = true; snprintf(p, sizeof p, "%s/%s", lib, mod[i].file);
                if (has_ext(mod[i].file, ".s")) { char *b = slurp(p, &n); if (!b) { fprintf(stderr, "fatal error: can't open <%s>\n", p); return 1; } asmmod[nasm++] = b; scan(b, n); }
                else { if (!load_lib(lib, mod[i].file))
#ifdef SPCC86
                    { char q[300]; lib_name(lib, mod[i].file, p, q); compile(pname(p), true); }
#else
                    compile(mod[i].file, true);
#endif
                     int k = nundef; for (int u = 0; u < k; u++) { Chunk *c = find(undef[u], (int)strlen(undef[u])); if (c) mark(c); } }
            }
        }
    }
    FILE *f = o ? fopen(o, "wb") : stdout; if (!f) { fprintf(stderr, "fatal error: can't write <%s>\n", o); return 1; }
#ifdef SPCC86
    fprintf(f, "; made by spcc86\n\tcpu\t%d\n%s", g_bits == 16 ? 86 : 386, g_bits == 16 ? "" : g_bits == 64 ? "__64\tequ\t1\n" : "__32\tequ\t1\n"); if (g_x87) fprintf(f, "__FPU\tequ\t1\n");
#else
    fprintf(f, "; made by spcc\n"); if (acc) fprintf(f, "ACC\tequ\t1\n"); if (g_cpu) fprintf(f, "\tmc680%d\n__CPU\tequ\t%d\n", g_cpu, g_cpu); if (g_fpu) fprintf(f, "%s__FPU\tequ\t1\n", g_cpu == 40 ? "" : "\tmc68882\n");
#endif
    fprintf(f, "\tsection\ttext\n");
    for (int i = 0; i < nundef; i++) if (!strcmp(undef[i], "__fp_hook")) fprintf(f, "\tsection\t" VARS "\n\teven\n__fp_hook:\tdc.l\t%s\n\tsection\ttext\n", prints_fp ? "__fp_format" : "0");
    for (int i = 0; i < nundef; i++) if (!strcmp(undef[i], "__prog_name")) { const char *n = prog ? prog : in[0], *q; for (q = n; *q; q++) if (*q == '/' || *q == '\\' || *q == ':') n = q + 1; fprintf(f, "\tsection\tdata\n__prog_name:\tdc.b\t\""); for (int k = 0; n[k] && n[k] != '.' && k < 8; k++) fputc(toupper((unsigned char)n[k]), f); fprintf(f, "\",0\n\teven\n\tsection\ttext\n"); }
    if (dbg) {                                  /* the debugger starts first; the names keep start.s free of it */
        fprintf(f, "DEBUG\tequ\t1\nDBGSTART\tequ\t_dbg_start\n__text0:%s\n\tsection\tdata\n_dbg_file:\tdc.b\t", startup ? "" : "\tjsr\tDBGSTART");
        for (const char *q = dbg; *q; q++) fprintf(f, "%d,", (unsigned char)*q);
        Chunk *ar = find("_app_run", 8); fprintf(f, "0\n\teven\n_dbg_gemvar:\tdc.l\t%s\n\tsection\ttext\n", ar && ar->live ? "_app_vdi" : "0");
    }
    if (!startup) for (int i = 0; i < nin; i++) if (is_asm(in[i])) fprintf(f, "\tsection\ttext\n\tinclude\t\"%s\"\n", in[i]);     /* a program of its own starts with its first file */
#ifndef SPCC86
    if (!dbg && !O_debug) neighbours();
#endif
    static const char *const sn[] = { "\tsection\ttext\n", "\tsection\tdata\n", "\tsection\tbss\n", "\tsection\tnear\n", "\tsection\tnearbss\n" };
#ifdef SPCC86
#define SECTS 5
#else
#define SECTS 3
#endif
    for (int i = 0; i < nasm; i++) if (!strncmp(asmmod[i], ";start", 6)) { if (dbg) fputs(NOSRC, f); put_asm(asmmod[i], f); }
    bool wl = false;
    for (int s = 0; s < SECTS; s++) { bool h = false; for (Chunk *c = chunks; c; c = c->next) if (c->live && c->sect == s) { if (!h) { fputs(sn[s], f); h = true; } if (dbg && !s && c->lib != wl) { wl = c->lib; if (wl) fputs(NOSRC, f); }
#ifdef SPCC86
        if (g_bits == 16 && s < 3) fputs("\tpiece\n", f);
#endif
        fwrite(c->text, 1, c->n, f); } }
    for (int i = 0; i < nasm; i++) if (strncmp(asmmod[i], ";start", 6)) { if (dbg) fputs("\tsection\ttext\n" NOSRC, f); put_asm(asmmod[i], f); }
    if (startup) for (int i = 0; i < nin; i++) if (is_asm(in[i])) fprintf(f, "\tsection\ttext\n\tinclude\t\"%s\"\n", in[i]);
    if (dbg) fprintf(f, "\tsection\ttext\n__text1:\n");
    if (f != stdout && fclose(f)) { fprintf(stderr, "fatal error: can't write <%s>\n", o); return 1; }
    return 0;
}
