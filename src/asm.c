/* Source reading, macros, conditionals, directives, and the pass loop.
 *
 * Every pass reads the whole source again. Forward references use the value of the pass before;
 * passes repeat until no symbol, section size or instruction size changes. Instructions start in
 * their smallest form and only ever grow, so this always settles. Messages of a pass are kept
 * back and only shown if it was the last one. */
#include "spasm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include "asm.h"

int g_pass; bool g_changed;
char *g_scope;
Sect *g_sects, *cur;
static Sect **secttail = &g_sects;
Opts O, O0;

/* ---- memory ---- */
static bool forget_known(void);
void *xmalloc(size_t n) { void *p = malloc(n ? n : 1); if (!p && forget_known()) return xmalloc(n); if (!p) { fputs("out of memory\n", stderr); exit(1); } return p; }
void *xrealloc(void *q, size_t n) { void *p = realloc(q, n ? n : 1); if (!p && forget_known()) return xrealloc(q, n); if (!p) { fputs("out of memory\n", stderr); exit(1); } return p; }
char *xstrdup(const char *s) { size_t n = strlen(s) + 1; return memcpy(xmalloc(n), s, n); }
typedef struct Blk { struct Blk *next; size_t size, used; } Blk;
static Blk *afirst, *acur;
#ifdef __atarist__
#define ABLOCK 16384
#else
#define ABLOCK (1 << 20)
#endif
char *aalloc(size_t n) {
    n = (n + 15) & ~(size_t)15;
    while (acur && acur->used + n > acur->size) {
        if (!acur->next) break;
        acur = acur->next; acur->used = 0;
    }
    if (!acur || acur->used + n > acur->size) {
        size_t sz = n > ABLOCK ? n : ABLOCK;
        Blk *b = xmalloc(((sizeof(Blk) + 15) & ~(size_t)15) + sz); b->next = NULL; b->size = sz; b->used = 0;
        if (acur) acur->next = b; else afirst = b;
        acur = b;
    }
    char *p = (char *)acur + ((sizeof(Blk) + 15) & ~(size_t)15) + acur->used;
    acur->used += n;
    return p;
}
char *astrndup(const char *s, size_t n) { char *p = aalloc(n + 1); memcpy(p, s, n); p[n] = 0; return p; }
void arena_reset(void) { acur = afirst; if (acur) acur->used = 0; }
int ci_cmp(const char *a, const char *b) {
    for (;; a++, b++) { int d = tolower((unsigned char)*a) - tolower((unsigned char)*b); if (d || !*a) return d; }
}

/* ---- input frames ---- */
/* What the first pass finds out about a line of a file and the others need not: 1: nothing in it; 2: an instruction, no
 * label, no macro; the bytes too, if it mentions no symbol; 3: only a label; 4: data without symbols. */
static bool no_known;
typedef struct { uint8_t st, sz, off, n; union { struct { int16_t id; uint8_t sig, b[9]; } i; struct { Sym *s; char *scope; } l; struct { uint8_t *d; int32_t len; } p; } u; } Known;
typedef struct { char *name; char *text; char **line; int n; Known *known; int pass; } File;
typedef struct Macro { char *name; char **line; int n; struct Macro *next; } Macro;
enum { FR_FILE, FR_MACRO, FR_REPT };
#define MAXARG 36
typedef struct Frame {
    int kind; struct Frame *up;
    const char *name;
    char **line; int n, i; Known *known;
    char *arg[MAXARG]; int narg; char ext[8]; int id; int carg;     /* macro */
    int64_t count, iter; Sym *var; char **items; int nitems; bool textvar; char *varname; /* rept, irp */
    int cond;                       /* conditional depth at entry */
    int line0;                      /* line in the file where the body starts */
} Frame;
static Frame *fr;
static File **files; static int nfiles;
static char **incs; static int nincs, nincs0;
static Macro *macs[1024];
static int uniq, ustack[64], nustack;
static const char *curline = "";
static const char *mainfile;
static bool ended, stmt_err;

const char *g_file(void) { for (Frame *f = fr; f; f = f->up) if (f->kind == FR_FILE) return f->name; return mainfile; }
int g_line(void) { for (Frame *f = fr; f; f = f->up) if (f->kind == FR_FILE) return f->i; return 0; }

/* ---- messages: kept until the pass turns out to be the last ---- */
static char *msg; static size_t msgn, msgcap; static int nerr, nwarn;
int g_errcount(void) { return nerr; }
static void mput(const char *fmt, va_list ap) {
    va_list b; va_copy(b, ap); int n = vsnprintf(NULL, 0, fmt, b); va_end(b);
    if (msgn + (size_t)n + 1 > msgcap) { msgcap = (msgn + (size_t)n + 1) * 2; msg = xrealloc(msg, msgcap); }
    vsnprintf(msg + msgn, (size_t)n + 1, fmt, ap); msgn += (size_t)n;
}
static void mprintf(const char *fmt, ...) { va_list ap; va_start(ap, fmt); mput(fmt, ap); va_end(ap); }
static void where(const char *what) {
    if (!fr) { mprintf("%s: ", what); return; }
    mprintf("%s in line %d of \"%s\"", what, g_line(), g_file());
    for (Frame *f = fr; f && f->kind != FR_FILE; f = f->up)
        if (f->kind == FR_MACRO) mprintf(" (macro %s, line %d)", f->name, f->i);
    mprintf(": ");
}
void error(const char *fmt, ...) {
    if (stmt_err) return;                       /* one message a statement */
    stmt_err = true;
    if (++nerr > O.maxerr && O.maxerr) return;
    where("error"); va_list ap; va_start(ap, fmt); mput(fmt, ap); va_end(ap);
    mprintf("\n"); if (fr) mprintf(">%s\n", curline);
}
void warn(const char *fmt, ...) {
    if (O.nowarn) return;
    nwarn++;
    where("warning"); va_list ap; va_start(ap, fmt); mput(fmt, ap); va_end(ap);
    mprintf("\n"); if (fr) mprintf(">%s\n", curline);
}
void message(const char *fmt, ...) { va_list ap; va_start(ap, fmt); mput(fmt, ap); va_end(ap); }
void fatal(const char *fmt, ...) {
    if (msgn) fputs(msg, stderr);
    if (fr) fprintf(stderr, "fatal error in line %d of \"%s\": ", g_line(), g_file()); else fputs("fatal error: ", stderr);
    va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap); fputc('\n', stderr);
    exit(1);
}

/* ---- files ---- */
#ifdef __atarist__
#define SEP '\\'
#define OTHERSEP '/'
#else
#define SEP '/'
#define OTHERSEP '\\'
#endif
static FILE *open_inc(const char *name, char **path) {
    char *n = xstrdup(name);
    for (char *p = n; *p; p++) if (*p == OTHERSEP) *p = SEP;
    FILE *f = fopen(n, "rb");
    if (f || *n == SEP) { *path = n; return f; }
    for (int i = -1; i < nincs; i++) {          /* the main file's directory, then -I and incdir */
        const char *d = i < 0 ? mainfile : incs[i]; size_t l;
        if (i < 0) { const char *s = strrchr(mainfile, SEP); if (!s) continue; l = (size_t)(s - mainfile) + 1; } else l = strlen(d);
        char *q = xmalloc(l + strlen(n) + 2);
        memcpy(q, d, l); if (l && q[l-1] != SEP && q[l-1] != ':') q[l++] = SEP;
        strcpy(q + l, n);
        if ((f = fopen(q, "rb"))) { free(n); *path = q; return f; }
        free(q);
    }
    *path = n;
    return NULL;
}
void add_incdir(const char *d) { incs = xrealloc(incs, sizeof *incs * (size_t)(nincs + 1)); incs[nincs++] = xstrdup(d); }

static struct Dep { char *name; struct Dep *next; } *deps;
static void add_dep(const char *n) {
    struct Dep **d = &deps;
    for (; *d; d = &(*d)->next) if (!strcmp((*d)->name, n)) return;
    *d = xmalloc(sizeof **d); (*d)->name = xstrdup(n); (*d)->next = NULL;
}
void write_deps(FILE *f) {
    if (O.depend == 2) fprintf(f, "%s:", O.out);
    for (struct Dep *d = deps; d; d = d->next) fprintf(f, O.depend == 2 ? " %s" : "%s\n", d->name);
    if (O.depend == 2) fputc('\n', f);
}
static char *slurp(FILE *f, size_t *n) {
    long size = fseek(f, 0, SEEK_END) ? -1 : ftell(f); size_t cap = size > 0 ? (size_t)size + 1 : 65536, len = 0; char *b; if (size >= 0) rewind(f); b = xmalloc(cap + 1);       /* just as much as it needs: memory is short on an Atari */
    for (size_t r; (r = fread(b + len, 1, cap - len, f)) > 0;) { len += r; if (len == cap) b = xrealloc(b, (cap *= 2) + 1); }
    b[len] = 0; *n = len; return b;
}
static File *load(const char *name) {
    struct Alias { char *asked; File *f; }; static struct Alias *al; static int nal;
    for (int i = 0; i < nal; i++) if (!strcmp(al[i].asked, name)) return al[i].f;
    char *path; FILE *h = open_inc(name, &path);
    if (!h) return NULL;
    size_t len; char *b = slurp(h, &len);
    if (ferror(h)) { fclose(h); free(b); return NULL; }
    fclose(h);
    add_dep(path);
    File *f = xmalloc(sizeof *f); f->name = path; f->text = b; f->n = 0; f->line = NULL; f->known = NULL; f->pass = 0;
    int cap = 1; for (size_t i = 0; i < len; i++) if (b[i] == '\n' || b[i] == '\r' || !b[i]) cap++;
    f->line = xmalloc(sizeof(char *) * (size_t)cap);
    for (char *p = b, *e = b + len; p < e;) {
        char *q = p;
        while (q < e && *q != '\n' && *q != '\r' && *q) q++;
        if (f->n == cap) f->line = xrealloc(f->line, sizeof(char *) * (size_t)(cap += 256));
        f->line[f->n++] = p;
        if (q < e && *q == '\r' && q[1] == '\n') *q++ = 0;
        if (*q == 26) *q = 0;
        *q = 0; p = q + 1;
    }
    if (f->n && f->line[f->n-1][0] == 26) f->n--;        /* a CP/M / TOS end of file mark */
    f->known = no_known ? NULL : calloc((size_t)f->n + 1, sizeof(Known));        /* none: slower, no harm */
    files = xrealloc(files, sizeof *files * (size_t)(nfiles + 1)); files[nfiles++] = f;
    al = xrealloc(al, sizeof *al * (size_t)(nal + 1)); al[nal].asked = xstrdup(name); al[nal++].f = f;
    return f;
}

/* ---- conditionals ---- */
typedef struct { bool active, taken, parent, els; int line; } Cond;
static Cond cond[256]; static int ncond;

static Frame *push(int kind, const char *name, char **line, int n) {
    int d = 0; for (Frame *f = fr; f; f = f->up) d++;
    if (d > 500) fatal("too many nested includes or macros (does one call itself?)");
    Frame *f = (Frame *)aalloc(sizeof *f); memset(f, 0, sizeof *f);
    f->kind = kind; f->name = name; f->line = line; f->n = n; f->up = fr; f->cond = ncond; f->line0 = g_line();
    fr = f;
    return f;
}
static bool g_active(void) { return !ncond || cond[ncond-1].active; }

/* ---- macro argument substitution ---- */
typedef struct { char *b; size_t n, cap; } Buf;
static void bput(Buf *b, const char *s, size_t n) {
    if (b->n + n + 1 > b->cap) { char *q = aalloc(b->cap = (b->n + n + 1) * 2); if (b->n) memcpy(q, b->b, b->n); b->b = q; }
    memcpy(b->b + b->n, s, n); b->n += n; b->b[b->n] = 0;
}
static char *subst_macro(char *s, Frame *f) {
    if (!strchr(s, '\\')) return s;
    Buf b = {0}; char t[64];
    bput(&b, "", 0);
    while (*s) {
        if (*s != '\\') { char *q = s; while (*s && *s != '\\') s++; bput(&b, q, (size_t)(s - q)); continue; }
        int c = (unsigned char)s[1]; s += 2; int k = -1;
        if (!c) { bput(&b, "\\", 1); break; }
        if (c == '\\') { bput(&b, "\\", 1); if (*s == '@') bput(&b, s++, 1); continue; }
        if (c == '0') { bput(&b, f->ext, strlen(f->ext)); continue; }
        if (c >= '1' && c <= '9') k = c - '1';
        else if (isalpha(c) && !is_ident((unsigned char)*s)) k = tolower(c) - 'a' + 9;
        else if (c == '.' ) k = f->carg - 1;
        else if (c == '+') k = f->carg++ - 1;
        else if (c == '-') k = f->carg-- - 1;
        else if (c == '#') { snprintf(t, sizeof t, "%d", f->narg); bput(&b, t, strlen(t)); continue; }
        else if (c == '?' && *s) {
            int a = *s >= '1' && *s <= '9' ? *s - '1' : isalpha((unsigned char)*s) ? tolower((unsigned char)*s) - 'a' + 9 : -1;
            s++; size_t l = *(s-1) == '0' ? strlen(f->ext) : a >= 0 && a < f->narg ? strlen(f->arg[a]) : 0;
            snprintf(t, sizeof t, "%d", (int)l); bput(&b, t, strlen(t)); continue;
        }
        else if (c == '@') {
            int id = f->id;
            if (*s == '!') { s++; if (nustack < 64) ustack[nustack++] = id; }
            else if (*s == '?') { s++; if (nustack >= 2) { int x = ustack[nustack-1]; ustack[nustack-1] = ustack[nustack-2]; ustack[nustack-2] = x; } if (nustack) id = ustack[nustack-1]; }
            else if (*s == '@') { s++; if (nustack) id = ustack[--nustack]; else error("unique id stack is empty"); }
            snprintf(t, sizeof t, "_%06d", id); bput(&b, t, strlen(t)); continue;
        }
        else if (c == '<') {
            bool hex = *s == '$'; char *e = strchr(s, '>');
            if (!e) { error("missing > after \\<"); continue; }
            char *q = astrndup(s + hex, (size_t)(e - s - hex)), *q0 = q; int64_t v = const_expr(&q); (void)q0;
            snprintf(t, sizeof t, hex ? "%llX" : "%lld", (long long)v); bput(&b, t, strlen(t)); s = e + 1; continue;
        }
        if (k < 0) { char o[2] = { '\\', (char)c }; bput(&b, o, 2); continue; }
        if (k < f->narg) bput(&b, f->arg[k], strlen(f->arg[k]));
    }
    return b.b;
}
static char *subst_irp(char *s, Frame *f) {
    size_t vl = strlen(f->varname); const char *item = f->items[f->iter];
    Buf b = {0}; bput(&b, "", 0);
    while (*s) {
        if (*s == '\\' && !strncmp(s + 1, f->varname, vl) && !is_ident((unsigned char)s[1+vl])) { bput(&b, item, strlen(item)); s += vl + 1; }
        else bput(&b, s++, 1);
    }
    return b.b;
}

static void set_reptn(void) {
    Frame *f = fr; while (f && f->kind != FR_REPT) f = f->up;
    Sym *s = sym_find("REPTN", true); s->kind = K_SET; s->internal = true; s->pass = g_pass;
    memset(&s->val, 0, sizeof s->val); s->val.v = f ? f->iter : -1;
}
static void set_narg(void) {
    Frame *f = fr; while (f && f->kind != FR_MACRO) f = f->up;
    Sym *s = sym_find("NARG", true); s->kind = K_SET; s->internal = true; s->pass = g_pass;
    memset(&s->val, 0, sizeof s->val); s->val.v = f ? f->narg : 0;
}
static void pop(void) {
    int k = fr->kind;
    if (ncond > fr->cond) {
        if (k == FR_FILE) { curline = ""; stmt_err = false; error("the IF at line %d has no ENDC", cond[ncond-1].line); }
        ncond = fr->cond;
    }
    fr = fr->up;
    if (k == FR_REPT) set_reptn();
    if (k == FR_MACRO) set_narg();
}
static char *next_line(void) {
    for (;;) {
        if (!fr) return NULL;
        if (fr->i >= fr->n) {
            if (fr->kind == FR_REPT && fr->n && ++fr->iter < fr->count) { fr->i = 0; set_reptn(); continue; }
            pop(); continue;
        }
        char *s = fr->line[fr->i++];
        if (fr->kind == FR_MACRO) return subst_macro(s, fr);
        if (fr->kind == FR_REPT && fr->textvar) return subst_irp(s, fr);
        return s;
    }
}

/* the first word after any label, lower case without its size; "" if none */
static char *op_word(char *l, char *out, size_t max, char **lab) {
    if (lab) *lab = NULL;
    if (*l == '*' || *l == ';') { *out = 0; return l; }
    if (*l && *l != ' ' && *l != '\t') {
        if (lab) *lab = l;
        while (*l && *l != ' ' && *l != '\t' && *l != ':' && *l != ';') l++;
        while (*l == ':') l++;
    }
    skipws(&l);
    char *p = l; while (*p && *p != ' ' && *p != '\t' && *p != ':' && *p != ';') p++;
    if (*p == ':' && !(lab && *lab)) { l = p; while (*l == ':') l++; skipws(&l); }
    size_t n = 0;
    if (*l == '.' && isalpha((unsigned char)l[1])) l++;          /* .if is if */
    while (*l && *l != ' ' && *l != '\t' && *l != ';' && n < max - 1) out[n++] = (char)tolower((unsigned char)*l++);
    out[n] = 0;
    return l;
}
/* collect the lines up to the end word, allowing for nesting */
static char **collect(const char *const *open, const char *const *close, const char *what, int *cnt) {
    char **v = NULL; int n = 0, cap = 0, depth = 1, l0 = g_line(); char w[32];
    Frame *home = fr;
    for (;;) {
        if (home->i >= home->n) {
            stmt_err = false; error("%s at line %d has no end", what, l0); *cnt = n; return v;
        }
        char *s = next_line();
        op_word(s, w, sizeof w, NULL);
        for (int i = 0; open[i]; i++) if (!strcmp(w, open[i])) depth++;
        for (int i = 0; close[i]; i++) if (!strcmp(w, close[i])) depth--;
        if (!depth) { *cnt = n; return v; }
        if (n == cap) { int c2 = cap ? cap * 2 : 32; char **q = (char **)aalloc(sizeof(char *) * (size_t)c2); if (n) memcpy(q, v, sizeof(char *) * (size_t)n); v = q; cap = c2; }
        v[n++] = s;
    }
}

/* ---- sections ---- */
Sect *sect_get(const char *name, int type, uint32_t memf) {
    for (Sect *s = g_sects; s; s = s->next) if (s->type == type && s->memf == memf && !strcmp(s->name, name)) return s;
    Sect *s = xmalloc(sizeof *s); memset(s, 0, sizeof *s);
    s->name = xstrdup(name); s->type = type; s->memf = memf; s->align = 1; s->prevsize = (size_t)-1;
    *secttail = s; secttail = &s->next;
    return s;
}
static void use(Sect *s) {
    if (s->pass != g_pass) { s->pass = g_pass; s->size = 0; s->nrel = 0; s->rorg = false; s->drift = 0; }
    cur = s;
}
static Sect *prevsect;
static void need_sect(void) { if (!cur) use(sect_get("CODE", S_CODE, 0)); }
static int norg;
static void do_org(int64_t a, int type) {
    char n[32]; snprintf(n, sizeof n, "%s%04d", type == S_OFFSET ? "offset" : "org", ++norg);
    Sect *s = sect_get(n, type, 0); s->abs = true; if (s->org != a) { s->org = a; g_changed = true; }
    prevsect = cur; use(s);
}

Val pc_val(void) {
    g_symbols = true;
    Val v; need_sect(); v.minus = NULL; v.ext = NULL; v.undef = v.fwd = false;
    v.v = (int64_t)cur->size; if (cur->abs) v.v += cur->org; v.base = cur;
    if (cur->rorg) { v.v += cur->rorg_delta; if (!cur->abs) v.base = NULL; }
    return v;
}
/* * in an expression: where the statement started */
static size_t stmt_off; static Sect *stmt_sect;
void mark_stmt(void) { need_sect(); stmt_sect = cur; stmt_off = cur->size; }
Val star_val(void) {
    g_symbols = true;
    Val v = pc_val();
    if (stmt_sect == cur && stmt_off <= cur->size) v.v -= (int64_t)(cur->size - stmt_off);
    return v;
}
static void room(size_t n) {
    need_sect();
    if (cur->size + n > cur->cap) { cur->cap = cur->size + n + (cur->size < 65536 ? cur->size + n : cur->size / 4); cur->buf = xrealloc(cur->buf, cur->cap); }
}
void emit8(unsigned v) {
    if (cur && cur->type >= S_BSS) { if (cur->type == S_BSS && (v & 255)) error("data in a BSS section"); cur->size++; return; }
    room(1); cur->buf[cur->size++] = (uint8_t)v;
}
void emit16(unsigned v) {
    if (cur && cur->type < S_BSS && cur->size + 2 <= cur->cap) { uint8_t *b = cur->buf + cur->size; b[0] = (uint8_t)(v >> 8); b[1] = (uint8_t)v; cur->size += 2; return; }
    emit8(v >> 8); emit8(v);
}
void emit32(uint32_t v) { emit16(v >> 16); emit16(v & 0xffff); }
void emit_bytes(const uint8_t *b, size_t n) {
    if (!cur || cur->type >= S_BSS) { while (n--) emit8(*b++); return; }
    room(n); uint8_t *d = cur->buf + cur->size; cur->size += n; while (n--) *d++ = *b++;
}
void patch16(Sect *s, size_t o, unsigned v) { if (s->type < S_BSS) { s->buf[o] = (uint8_t)(v >> 8); s->buf[o+1] = (uint8_t)v; } }
void emit_space(int64_t n, int fill) {
    need_sect();
    if (n < 0) { error("negative size"); return; }
    if (n > 0x7fffffff - (int64_t)cur->size) { error("too much space"); return; }
    if (cur->type >= S_BSS) { cur->size += (size_t)n; if (fill && cur->type == S_BSS) error("data in a BSS section"); return; }
    if (!n) return;
    room((size_t)n); memset(cur->buf + cur->size, fill, (size_t)n); cur->size += (size_t)n;
}
static void add_reloc(Val v, int size, bool pcrel, int adj) {
    if (cur->type >= S_BSS) { error("data in a BSS section"); return; }
    if (cur->nrel == cur->crel) cur->rel = xrealloc(cur->rel, sizeof(Reloc) * (cur->crel = cur->crel < 4096 ? cur->crel * 2 + 256 : cur->crel + cur->crel / 4));
    Reloc *r = &cur->rel[cur->nrel++];
    r->off = (uint32_t)cur->size; r->size = (uint8_t)size; r->pcrel = pcrel; r->pcadj = (int8_t)adj;
    r->sect = v.ext ? NULL : v.base; r->ext = v.ext; r->add = v.v; r->line = g_line(); r->file = g_file();
}
void emit_val(Val v, int size) {
    need_sect();
    int64_t n = v.v;
    if (v.minus) {                              /* label in another section - here: PC relative */
        if (v.minus != cur || cur->abs) { error("difference of labels in two sections"); n = 0; }
        else { v.v += (int64_t)cur->size; v.minus = NULL; add_reloc(v, size, true, 0); n = 0; }
    } else if (v.ext || (v.base && !v.base->abs)) add_reloc(v, size, false, 0);
    else if (!v.undef && size < 4) {
        if (n > 0x7fffffffLL && n <= 0xffffffffLL) { int64_t m = (int32_t)(uint32_t)n; if (n > (size == 1 ? 255 : 65535)) n = m; }
        int64_t lo = size == 1 ? -128 : -32768, hi = size == 1 ? 255 : 65535;
        if (n < lo || n > hi) error("value %lld does not fit in %d bits", (long long)n, size * 8);
    } else if (!v.undef && size == 4 && (n < -2147483648LL || n > 0xffffffffLL)) error("value does not fit in 32 bits");
    if (size == 1) emit8((unsigned)n & 255);
    else if (size == 2) emit16((unsigned)n & 0xffff);
    else if (size == 4) emit32((uint32_t)n);
    else { emit32((uint32_t)((uint64_t)n >> 32)); emit32((uint32_t)n); }
}
/* distance from (current position + pcoff) to v, if it is known now */
bool pc_dist(Val v, int64_t pcoff, int64_t *d) {
    g_symbols = true;
    if (v.undef || v.ext || v.minus) return false;
    Val pc = pc_val();
    bool va = !v.base || v.base->abs, pa = !pc.base || pc.base->abs;
    if (va != pa || (!va && v.base != pc.base)) return false;
    *d = v.v - pc.v - pcoff;
    if (v.fwd && v.base) *d += cur->drift;      /* an address of the last pass: allow for what has moved since */
    return true;
}
void emit_pcrel(Val v, int size, int adj) {
    int64_t d;
    if (pc_dist(v, adj, &d)) {
        if (size == 1 ? d < -128 || d > 127 : size == 2 && (d < -32768 || d > 32767)) { error("PC-relative distance %lld does not fit in %d bits", (long long)d, size * 8); d = 0; }
        Val n; memset(&n, 0, sizeof n); n.v = size == 1 ? (int8_t)d : size == 2 ? (int16_t)d : (int32_t)d; emit_val(n, size); return;
    }
    if (!v.undef) {
        if (!v.ext && !v.base) error("PC-relative reference to a fixed address from a relocatable section");
        else if (v.minus) error("illegal PC-relative expression");
        else if (v.base && v.base->abs) error("PC-relative reference between org and relocatable sections");
        else add_reloc(v, size, true, adj);
    }
    if (size == 1) emit8(0); else if (size == 2) emit16(0); else emit32(0);
}

/* ---- relaxation ---- */
static uint8_t *grow; static size_t ngrow, stmt;
bool decide(int slot, bool small) {
    size_t i = stmt * 4 + (size_t)slot;
    if (i >= ngrow) { size_t n = i * 2 + 4096; grow = xrealloc(grow, n); memset(grow + ngrow, 0, n - ngrow); ngrow = n; }
    if (grow[i]) return false;
    if (small) return true;
    grow[i] = 1; g_changed = true;
    return false;
}

/* ---- symbol definition ---- */
static bool same_val(const Val *a, const Val *b) { return a->v == b->v && a->base == b->base && a->ext == b->ext && a->minus == b->minus; }
static Sym *define_sym(Sym *s, int kind, Val v) {
    const char *id = s->name;
    if (s->pass == g_pass && !(s->kind == K_SET && kind == K_SET)) {
        if (s->internal) s->internal = false;
        else { char *d = strchr(id, 1); error("symbol <%s> is already defined (line %d of %s)", d ? d + 1 : id, s->line, s->file); return s; }
    }
    if (s->xref && !s->xdef && kind != K_SET) s->xref = false;
    if (kind == K_LABEL && s->kind == kind && s->pass == g_pass - 1 && s->val.base == v.base && v.base == cur && !cur->rorg) cur->drift = v.v - s->val.v;
    if (kind != K_SET && (s->pass != g_pass - 1 || s->kind != kind || !same_val(&s->val, &v))) g_changed = true;
    if (kind == K_EQUR || kind == K_REG) g_regsyms = true;
    s->kind = kind; s->val = v; s->pass = g_pass; s->line = g_line(); s->file = g_file(); s->internal = false;
    s->val.fwd = s->val.undef = false;
    if (v.undef || v.fwd) { s->val.fwd = v.fwd; }
    return s;
}
static Sym *define(const char *id, int kind, Val v) { return define_sym(sym_find(id, true), kind, v); }
static bool is_local(const char *id) { return strchr(id, 1) != NULL; }
static Sym *define_label(const char *id, bool global) {
    need_sect();
    Sym *s = define(id, K_LABEL, pc_val());
    if (global) s->xdef = true;
    if (!is_local(id)) g_scope = s->name;
    return s;
}

/* ---- listing ---- */
typedef struct { const char *file, *text; int line; Sect *s; size_t off, len; bool sub; } LRec;
static LRec *lrec; static size_t nlrec, clrec; static bool liston;
static void list_add(const char *text, Sect *s0, size_t off0) {
    if (!O.list || !liston) return;
    if (nlrec == clrec) lrec = xrealloc(lrec, sizeof *lrec * (clrec = clrec ? clrec * 2 : 4096));
    LRec *r = &lrec[nlrec++];
    r->file = g_file(); r->text = text; r->line = g_line(); r->sub = fr && fr->kind != FR_FILE;
    if (!s0) { s0 = cur; off0 = 0; }
    r->s = cur; r->off = cur == s0 ? off0 : cur ? cur->size : 0; r->len = cur && cur == s0 && cur->size > off0 ? cur->size - off0 : 0;
}
static int symcmp(const void *a, const void *b) { return strcmp((*(Sym *const *)a)->name, (*(Sym *const *)b)->name); }
void write_listing(FILE *f) {
    const char *file = NULL;
    for (size_t i = 0; i < nlrec; i++) {
        LRec *r = &lrec[i];
        if (r->file != file) fprintf(f, "\nSource: \"%s\"\n", file = r->file);
        size_t shown = 0, n = r->s && r->s->type < S_BSS ? r->len : 0;
        do {
            if (r->s && (r->len || shown)) fprintf(f, "%08llX ", (unsigned long long)(r->off + shown + (size_t)(r->s->abs ? r->s->org : 0))); else fprintf(f, "%9s", "");
            for (size_t k = 0; k < 10; k++) if (shown + k < n) fprintf(f, "%02X", r->s->buf[r->off + shown + k]); else fputs("  ", f);
            if (!shown) fprintf(f, " %6d%c %s", r->line, r->sub ? 'M' : ':', r->text);
            fputc('\n', f);
            shown += 10;
        } while (shown < n && shown < 60);
    }
    size_t n = 0; for (Sym *s = g_syms; s; s = s->next) n++;
    Sym **v = xmalloc(sizeof *v * n); n = 0;
    for (Sym *s = g_syms; s; s = s->next) if ((s->pass == g_pass || s->xref) && !s->internal && !is_local(s->name)) v[n++] = s;
    qsort(v, n, sizeof *v, symcmp);
    fputs("\nSymbols:\n", f);
    for (size_t i = 0; i < n; i++) {
        Sym *s = v[i];
        if (s->pass != g_pass) { fprintf(f, "%-32s external\n", s->name); continue; }
        if (s->kind == K_EQUR || s->kind == K_REG) { fprintf(f, "%-32s register(s)\n", s->name); continue; }
        fprintf(f, "%-32s %08llX  %s%s\n", s->name, (unsigned long long)(s->val.v & 0xffffffff), s->val.base ? s->val.base->name : s->kind == K_SET ? "SET" : "EQU", s->xdef ? "  global" : "");
    }
    free(v);
}

/* ---- source lines for the debugger: "file",line -> address ---- */
typedef struct { char *file; int line; Sect *s; size_t off; } DLine;
static DLine *dline; static size_t ndline, cdline;
static void dbg_add(const char *file, int line) {
    if (!O.dbgfile) return;
    need_sect();
    if (ndline == cdline) dline = xrealloc(dline, sizeof *dline * (cdline = cdline ? cdline * 2 : 1024));
    DLine *d = &dline[ndline++]; static char *last; if (!last || strcmp(last, file)) last = xstrdup(file);
    d->file = last; d->line = line; d->s = cur; d->off = cur->size;
}
/* text file: the debugger reads it.  F file / L offset line / S offset name */
void write_dbg(FILE *f) {
    const char *file = NULL;
    for (size_t i = 0; i < ndline; i++) {
        DLine *d = &dline[i]; if (d->s->type != S_CODE) continue;
        if (!file || strcmp(file, d->file)) fprintf(f, "F %s\n", file = d->file);
        fprintf(f, "L %lx %d\n", (unsigned long)(d->s->addr + (int64_t)d->off), d->line);
    }
    for (Sym *s = g_syms; s; s = s->next) if ((s->kind == K_LABEL || s->kind == K_EQU) && s->pass == g_pass && !s->internal && !strchr(s->name, 1) && s->val.base) fprintf(f, "S %lx %s\n", (unsigned long)(s->val.base->addr + s->val.v), s->name);
}

/* ---- statement helpers ---- */
static bool at_end(char *p) { return !*p || *p == ' ' || *p == '\t' || *p == ';'; }
static bool comma(char **pp) {
    char *p = *pp; if (O.spaces) skipws(&p);
    if (*p != ',') return false;
    p++; skipws(&p); *pp = p; return true;
}
static void check_end(char *p) { if (!at_end(p)) error("unexpected text after the operands: %.20s", p); }
/* a file name or other text operand, quoted or not */
static char *text_arg(char **pp) {
    skipws(pp); char *p = *pp; size_t n;
    if (*p == '"' || *p == '\'') { bool e = O.esc; O.esc = false; char *s = read_string(pp, &n); O.esc = e; return s; }
    if (*p == '<') { char *q = strchr(p, '>'); if (q) { *pp = q + 1; return astrndup(p + 1, (size_t)(q - p - 1)); } }
    while (*p && *p != ' ' && *p != '\t' && *p != ',' && *p != ';') p++;
    char *s = astrndup(*pp, (size_t)(p - *pp)); *pp = p; return s;
}
static int size_of(char c) {
    switch (c) { case 'b': return 1; case 'w': return 2; case 'l': case 's': return 4; case 'q': case 'd': return 8; case 'x': case 'p': return 12; }
    return 0;
}
static void align_to(int64_t n, int64_t off) {
    need_sect();
    if (n <= 0 || n > 0x1000000) { error("bad alignment"); return; }
    int64_t pos = (int64_t)cur->size + (cur->abs ? cur->org : 0), pad = (n - pos % n) % n;
    if (n > cur->align) cur->align = (int)n;
    emit_space(pad + off, 0);
}
static void auto_even(const char *what) {
    if (cur && (cur->size + (size_t)(cur->abs ? cur->org : 0)) & 1) { emit_space(1, 0); if (what && !O.devpac) warn("%s aligned to an even address", what); }
    need_sect(); if (cur->align < 2) cur->align = 2;
}

/* ---- directives ---- */
enum { D_NONE,
    D_EQU, D_SET, D_FEQU, D_EQUR, D_REG, D_MACRO, D_RS, D_SO, D_FO,          /* these take the label */
    D_ENDM, D_MEXIT, D_REPT, D_ENDR, D_IRP, D_IRPC, D_REM, D_EREM,
    D_IF, D_IFEQ, D_IFNE, D_IFGT, D_IFGE, D_IFLT, D_IFLE, D_IFD, D_IFND, D_IFC, D_IFNC, D_IFB, D_IFNB, D_IFMD, D_IFMND, D_IIF,
    D_ELSE, D_ELIF, D_ENDC,
    D_SECTION, D_CODE, D_DATA, D_BSS, D_ORG, D_RORG, D_REND, D_OFFSET, D_POPSECT, D_PUSHSECT, D_PREVIOUS,
    D_DC, D_DCB, D_DS, D_DR, D_EVEN, D_ODD, D_CNOP, D_ALIGN, D_INCBIN, D_INCLUDE, D_INCDIR,
    D_XDEF, D_XREF, D_WEAK, D_RSSET, D_RSRESET, D_SOSET, D_SORESET, D_FOSET, D_FORESET, D_CARGS,
    D_END, D_FAIL, D_PRINTT, D_PRINTV, D_ECHO, D_ASSERT, D_OPT, D_CPU, D_MC, D_FPU, D_LIST, D_NOLIST, D_IGNORE, D_OUTPUT, D_UNSUP, D_COMM, D_DBGLINE };
typedef struct { const char *name; int id; int arg; } Dir;
static const Dir dirs[] = {
    {"equ",D_EQU,0},{"=",D_EQU,0},{"==",D_EQU,0},{"set",D_SET,0},{"fequ",D_FEQU,0},{"equr",D_EQUR,0},{"equrl",D_REG,0},{"fequr",D_EQUR,0},
    {"reg",D_REG,0},{"fequrl",D_REG,0},{"freg",D_REG,0},{"macro",D_MACRO,0},{"rs",D_RS,0},{"so",D_SO,0},{"fo",D_FO,0},
    {"endm",D_ENDM,0},{"mexit",D_MEXIT,0},{"rept",D_REPT,0},{"endr",D_ENDR,0},{"irp",D_IRP,0},{"irpc",D_IRPC,0},
    {"rem",D_REM,0},{"erem",D_EREM,0},
    {"if",D_IFNE,0},{"ifeq",D_IFEQ,0},{"ifne",D_IFNE,0},{"ifgt",D_IFGT,0},{"ifge",D_IFGE,0},{"iflt",D_IFLT,0},{"ifle",D_IFLE,0},
    {"ifd",D_IFD,0},{"ifnd",D_IFND,0},{"ifc",D_IFC,0},{"ifnc",D_IFNC,0},{"ifb",D_IFB,0},{"ifnb",D_IFNB,0},
    {"ifmacrod",D_IFMD,0},{"ifmacrond",D_IFMND,0},{"iif",D_IIF,0},
    {"else",D_ELSE,0},{"elseif",D_ELSE,0},{"elif",D_ELIF,0},{"endc",D_ENDC,0},{"endif",D_ENDC,0},
    {"section",D_SECTION,0},{"code",D_CODE,0},{"cseg",D_CODE,0},{"text",D_CODE,0},{"data",D_DATA,0},{"dseg",D_DATA,0},{"bss",D_BSS,0},
    {"code_c",D_CODE,1},{"code_f",D_CODE,2},{"data_c",D_DATA,1},{"data_f",D_DATA,2},{"bss_c",D_BSS,1},{"bss_f",D_BSS,2},
    {"org",D_ORG,0},{"rorg",D_RORG,0},{"obj",D_RORG,0},{"rend",D_REND,0},{"objend",D_REND,0},{"offset",D_OFFSET,0},
    {"pushsection",D_PUSHSECT,0},{"popsection",D_POPSECT,0},{"previous",D_PREVIOUS,0},
    {"dc",D_DC,0},{"db",D_DC,1},{"dw",D_DC,2},{"dl",D_DC,4},{"dcb",D_DCB,0},{"blk",D_DCB,0},{"ds",D_DS,0},{"dr",D_DR,0},
    {"even",D_EVEN,0},{"odd",D_ODD,0},{"cnop",D_CNOP,0},{"align",D_ALIGN,0},{"incbin",D_INCBIN,0},{"include",D_INCLUDE,0},{"incdir",D_INCDIR,0},
    {"xdef",D_XDEF,0},{"public",D_XDEF,1},{"global",D_XDEF,1},{"globl",D_XDEF,1},{"entry",D_XDEF,0},{"xref",D_XREF,0},{"extern",D_XREF,0},{"extrn",D_XREF,0},{"nref",D_XREF,0},{"weak",D_WEAK,0},
    {"rsset",D_RSSET,0},{"rsreset",D_RSRESET,0},{"clrso",D_SORESET,0},{"setso",D_SOSET,0},{"soset",D_SOSET,0},{"soreset",D_SORESET,0},
    {"clrfo",D_FORESET,0},{"setfo",D_FOSET,0},{"foset",D_FOSET,0},{"foreset",D_FORESET,0},{"cargs",D_CARGS,0},
    {"end",D_END,0},{"fail",D_FAIL,0},{"printt",D_PRINTT,0},{"printv",D_PRINTV,0},{"echo",D_ECHO,0},{"assert",D_ASSERT,0},
    {"opt",D_OPT,0},{"machine",D_CPU,0},{"cpu",D_CPU,0},{"fpu",D_FPU,0},{"pmmu",D_MC,851},
    {"mc68000",D_MC,68000},{"mc68010",D_MC,68010},{"mc68020",D_MC,68020},{"mc68030",D_MC,68030},{"mc68040",D_MC,68040},{"mc68060",D_MC,68060},{"mc68881",D_MC,68881},{"mc68882",D_MC,68881},{"mc68851",D_MC,851},
    {"list",D_LIST,0},{"nolist",D_NOLIST,0},
    {"plen",D_IGNORE,0},{"llen",D_IGNORE,0},{"ttl",D_IGNORE,0},{"title",D_IGNORE,0},{"page",D_IGNORE,0},{"nopage",D_IGNORE,0},{"spc",D_IGNORE,0},
    {"idnt",D_IGNORE,0},{"comment",D_IGNORE,0},{"format",D_IGNORE,0},{"noformat",D_IGNORE,0},{"nopage",D_IGNORE,0},{"debug",D_IGNORE,0},{"symdebug",D_IGNORE,0},{"vdebug",D_IGNORE,0},{"far",D_IGNORE,0},{"subttl",D_IGNORE,0},
    {"output",D_OUTPUT,0},{"comm",D_COMM,0},{"dbgline",D_DBGLINE,0},
    {"near",D_UNSUP,0},{"basereg",D_UNSUP,0},{"endb",D_UNSUP,0},{"inline",D_UNSUP,0},{"einline",D_UNSUP,0},{"struct",D_UNSUP,0},{"load",D_UNSUP,0},
    {NULL,0,0} };
static const Dir *dirtab[512];
static uint32_t hs(const char *s) { uint32_t h = 5381; while (*s) h = ((h << 5) + h) ^ (unsigned char)*s++; return h ^ h >> 9; }
static const Dir *dir_find(const char *n) {
    for (uint32_t h = hs(n) & 511; dirtab[h]; h = (h + 1) & 511) if (!strcmp(dirtab[h]->name, n)) return dirtab[h];
    return NULL;
}
void asm_init(void) {
    for (const Dir *d = dirs; d->name; d++) if (!dir_find(d->name)) { uint32_t h = hs(d->name) & 511; while (dirtab[h]) h = (h + 1) & 511; dirtab[h] = d; }
}

static int64_t rs, so, fo;
static uint32_t macfold(const char *s) { uint32_t h = 0; while (*s) h = (h << 5) - h + (unsigned)(*s++ | 32); return h & 1023; }
static int nmac;                                /* none: no need to look */
static Macro *mac_find(const char *n) {
    if (!nmac) return NULL;
    Macro *ci = NULL;
    for (Macro *m = macs[macfold(n)]; m; m = m->next) { if (!strcmp(m->name, n)) return m; if (!ci && !ci_cmp(m->name, n)) ci = m; }
    return ci;
}

static Val abs_val(int64_t n) { Val v; v.v = n; v.base = v.minus = NULL; v.ext = NULL; v.undef = v.fwd = false; return v; }

static void do_dc(int size, char c, char *p) {
    mark_stmt();
    static const int ff[] = { F_S, F_D, F_X };
    if (at_end(p)) { error("missing operand"); return; }
    do {
        if (c == 's' || c == 'd' || c == 'x') {
            uint8_t b[12]; int n = fexpr_bytes(&p, ff[c == 's' ? 0 : c == 'd' ? 1 : 2], b);
            for (int i = 0; i < n; i++) emit8(b[i]);
            continue;
        }
        if (*p == '"' || *p == '\'') {
            char *q = p; size_t n; char *s = read_string(&q, &n); char *e = q; if (O.spaces) skipws(&e);
            if ((*e == ',' || at_end(e)) && (size == 1 || n > (size_t)size)) {
                for (size_t i = 0; i < n; i++) emit8((unsigned char)s[i]);
                while (n % (size_t)size) { emit8(0); n++; }
                p = q; continue;
            }
        }
        Val v = expr(&p);
        emit_val(v, size);
    } while (comma(&p));
    check_end(p);
}

static bool eval_if(const Dir *d, char *p) {
    int64_t v; char *q;
    skipws(&p);
    switch (d->id) {
    case D_IFD: case D_IFND: {
        char *id = read_ident(&p); if (!id) { error("symbol name expected"); return false; }
        Sym *s = sym_find(id, false); bool def = s && (s->pass == g_pass || (s->xref && s->pass == 0 && !s->used));
        return def == (d->id == D_IFD); }
    case D_IFMD: case D_IFMND: q = text_arg(&p); return (mac_find(q) != NULL) == (d->id == D_IFMD);
    case D_IFB: case D_IFNB: { char *s; bool blank = at_end(p); if (!blank) { s = text_arg(&p); blank = !*s; } return blank == (d->id == D_IFB); }
    case D_IFC: case D_IFNC: { char *a = text_arg(&p); if (!comma(&p)) { error("two strings expected"); return false; } char *b = text_arg(&p); return !strcmp(a, b) == (d->id == D_IFC); }
    }
    v = const_expr(&p); check_end(p);
    switch (d->id) {
    case D_IFEQ: return v == 0; case D_IFGT: return v > 0; case D_IFGE: return v >= 0; case D_IFLT: return v < 0; case D_IFLE: return v <= 0;
    }
    return v != 0;
}
static void push_cond(bool active, bool val) {
    if (ncond == 256) fatal("conditionals nested too deeply");
    Cond *c = &cond[ncond++]; c->parent = active; c->active = active && val; c->taken = !active || val; c->els = false; c->line = g_line();
}

static void do_opt(char *p) {
    while (!at_end(p)) {
        char *q = p; while (!at_end(q) && *q != ',' ) q++;
        char *s = astrndup(p, (size_t)(q - p)); size_t n = strlen(s);
        for (char *t = s; *t; t++) *t = (char)tolower((unsigned char)*t);
        bool on = n && s[n-1] == '+';
        if (!strcmp(s, "o+") || !strcmp(s, "o-")) O.opt = on;
        else if (!strcmp(s, "ow+") || !strcmp(s, "ow-")) ;
        else if (!strcmp(s, "w+") || !strcmp(s, "w-")) O.nowarn = !on;
        else if (!strcmp(s, "c+") || !strcmp(s, "c-")) O.nocase = !on;
        else if (!strcmp(s, "d+") || !strcmp(s, "x+")) { O0.nosym = O.nosym = false; if (*s == 'x') O0.monst = O.monst = true; }
        else if (!strcmp(s, "d-")) O0.nosym = O.nosym = true;
        else if (!strncmp(s, "p=", 2)) { if (!cpu_option(s + 2)) error("unknown processor <%s>", s + 2); }
        p = q; if (*p == ',') { p++; skipws(&p); }
    }
}

static void set_section(const char *name, int type, uint32_t memf) { prevsect = cur; use(sect_get(name, type, memf)); }
static Sect *sstack[64]; static int nsstack;

static void do_section(char *p) {
    char *name = text_arg(&p); int type = -1; uint32_t memf = 0;
    char *t = name; bool typed = false;
    if (comma(&p)) { t = text_arg(&p); typed = true; }
    char b[32]; snprintf(b, sizeof b, "%s", t); for (char *q = b; *q; q++) *q = (char)tolower((unsigned char)*q);
    char *u = strrchr(b, '_'); if (u && !u[2] && (u[1] == 'c' || u[1] == 'f' || u[1] == 'p')) { memf = u[1] == 'c' ? 0x40000000u : u[1] == 'f' ? 0x80000000u : 0; *u = 0; }
    char *k = *b == '.' ? b + 1 : b;
    if (!strcmp(k, "code") || !strcmp(k, "text") || !strcmp(k, "cseg")) type = S_CODE;
    else if (!strcmp(k, "data") || !strcmp(k, "dseg") || !strcmp(k, "rodata")) type = S_DATA;
    else if (!strcmp(k, "bss")) type = S_BSS;
    if (type < 0) { if (typed) { error("unknown section type <%s>", t); return; } type = S_CODE; memf = 0; 
        for (Sect *s = g_sects; s; s = s->next) if (s->pass == g_pass && !strcmp(s->name, name)) { type = s->type; memf = s->memf; break; } }
    if (comma(&p)) { char *m = text_arg(&p); if (!ci_cmp(m, "chip")) memf = 0x40000000u; else if (!ci_cmp(m, "fast")) memf = 0x80000000u; else if (ci_cmp(m, "public")) error("unknown memory type <%s>", m); }
    if (!typed) { static const char *const nm[] = { "CODE", "DATA", "BSS" }; if (k == b && (!ci_cmp(name, "text") || !ci_cmp(name, "code") || !ci_cmp(name, "data") || !ci_cmp(name, "bss"))) name = (char *)nm[type]; }
    set_section(name, type, memf);
}

static void do_incbin(char *p) {
    char *name = text_arg(&p); int64_t off = 0, len = -1;
    if (comma(&p)) { if (*p != ',') off = const_expr(&p); if (comma(&p)) len = const_expr(&p); }
    struct Bin { char *name; char *b; size_t n; struct Bin *next; }; static struct Bin *bins;
    struct Bin *b; for (b = bins; b; b = b->next) if (!strcmp(b->name, name)) break;
    if (!b) {
        char *path; FILE *f = open_inc(name, &path); if (!f) { error("can't open <%s>", name); return; }
        b = xmalloc(sizeof *b); b->name = xstrdup(name); b->b = slurp(f, &b->n); fclose(f); b->next = bins; bins = b; add_dep(path);
    }
    if (off < 0 || (size_t)off > b->n) { error("incbin offset is beyond the end of the file"); return; }
    size_t n = b->n - (size_t)off;
    if (len > 0) { if ((size_t)len > n) { error("incbin length is beyond the end of the file"); return; } n = (size_t)len; }
    need_sect();
    if (cur->type >= S_BSS) { error("data in a BSS section"); return; }
    if (!n) return;
    room(n); memcpy(cur->buf + cur->size, b->b + off, n); cur->size += n;
}

static void do_repeat(int id, char *p, char *label) {
    static const char *const op[] = { "rept", "irp", "irpc", NULL }, *const cl[] = { "endr", NULL };
    int64_t count = 0; char *var = NULL; char **items = NULL; int ni = 0;
    if (label) define_label(label, false);
    if (id == D_REPT) { count = const_expr(&p); check_end(p); if (count < 0) count = 0; }
    else {
        char *s = p; while (is_ident((unsigned char)*p) || *p == '.') p++;
        var = astrndup(s, (size_t)(p - s)); if (!*var) error("name expected");
        items = (char **)aalloc(sizeof(char *) * (strlen(p) + 2));
        if (*p == ',' ) { p++; skipws(&p);
            if (id == D_IRP) do items[ni++] = text_arg(&p); while (comma(&p));
            else for (char *t = text_arg(&p); *t; t++) items[ni++] = astrndup(t, 1);
        }
        count = ni;
    }
    int n; char **body = collect(op, cl, "the REPT", &n);
    if (count > 0 && n) {
        Frame *f = push(FR_REPT, "rept", body, n); f->count = count;
        if (var) { f->textvar = true; f->varname = var; f->items = items; }
        set_reptn();
    }
}

static void do_macro_def(char *name) {
    static const char *const op[] = { "macro", NULL }, *const cl[] = { "endm", NULL };
    int l0 = 0; (void)l0; Frame *home = fr;
    /* the body is kept as written: arguments go in when the macro is called */
    char **raw = home->line + home->i; int k = home->kind, n;
    char **body;
    if (k == FR_FILE) {                         /* no copying needed */
        int depth = 1, i = home->i; char w[32];
        for (; i < home->n; i++) { op_word(home->line[i], w, sizeof w, NULL); if (!strcmp(w, "macro")) depth++; else if (!strcmp(w, "endm") && !--depth) break; }
        if (i >= home->n) { error("MACRO has no ENDM"); home->i = home->n; return; }
        body = raw; n = i - home->i; home->i = i + 1;
    } else body = collect(op, cl, "the MACRO", &n);
    if (!name || !*name) { error("macro has no name"); return; }
    Macro *m = NULL; for (m = macs[macfold(name)]; m; m = m->next) if (!strcmp(m->name, name)) break;
    if (!m) { uint32_t h = macfold(name); m = (Macro *)aalloc(sizeof *m); m->name = name; m->next = macs[h]; macs[h] = m; nmac++; }
    m->line = body; m->n = n;
}
static void call_macro(Macro *m, const char *ext, char *p) {
    char *arg[MAXARG]; int n = 0;
    skipws(&p);
    while (*p && *p != ';' && n < MAXARG) {
        char *s = p;
        if (*p == '<') {                        /* <a,b> with >> for > */
            Buf b = {0}; bput(&b, "", 0); p++;
            for (;;) { if (!*p) { error("missing >"); break; } if (*p == '>') { if (p[1] == '>') { bput(&b, ">", 1); p += 2; continue; } p++; break; } bput(&b, p++, 1); }
            arg[n++] = b.b;
        } else {
            int par = 0;
            while (*p) {
                if (*p == '"' || *p == '\'') { char q = *p++; while (*p && *p != q) p++; if (*p) p++; continue; }
                if (*p == '(') par++; else if (*p == ')') { if (par) par--; }
                else if (!par && (*p == ',' || *p == ';')) break;
                else if (*p == ' ' || *p == '\t') { if (!O.spaces && !par) break; if (O.spaces) { char *q = p; skipws(&q); if (!*q || *q == ';' || *q == ',') break; } }
                p++;
            }
            arg[n++] = astrndup(s, (size_t)(p - s));
        }
        if (O.spaces) skipws(&p);
        if (*p != ',') break;
        p++; skipws(&p);
        if (!*p || *p == ';') { if (n < MAXARG) arg[n++] = astrndup("", 0); break; }
    }
    int id = uniq++;
    Frame *f = push(FR_MACRO, m->name, m->line, m->n);
    memcpy(f->arg, arg, sizeof(char *) * (size_t)n); f->narg = n; f->id = id; f->carg = 1;
    snprintf(f->ext, sizeof f->ext, "%s", ext);
    set_narg();
}

static void statement(char *line);

static void directive(const Dir *d, char sz, char *p, char *label, bool global) {
    int size = sz ? size_of(sz) : 2;
    Val v; char *id;
    if (sz && !size) { error("unknown size .%c", sz); return; }
    if (d->arg && d->id == D_DC) size = d->arg;
    switch (d->id) {
    case D_EQU: case D_SET:
        if (!label) { error("missing symbol name"); return; }
        if (sz == 's' || sz == 'd' || sz == 'x') goto fequ;
        v = expr(&p); check_end(p);
        { Sym *s = define(label, d->id == D_SET ? K_SET : K_EQU, v); if (global) s->xdef = true; }
        return;
    case D_FEQU: fequ: {
        if (!label) { error("missing symbol name"); return; }
        Ext f = fexpr(&p); check_end(p); Sym *s = define(label, K_FEQU, abs_val(0)); if (!s->f) s->f = xmalloc(sizeof f); *s->f = f; return; }
    case D_EQUR: {
        if (!label) { error("missing symbol name"); return; }
        int r = parse_reg(&p); if (r < 0) error("register expected"); define(label, K_EQUR, abs_val(r))->reg = r; return; }
    case D_REG: {
        if (!label) { error("missing symbol name"); return; }
        long m = 0; if (!at_end(p) && !parse_reglist(&p, &m)) error("register list expected"); check_end(p); define(label, K_REG, abs_val(m))->reg = m; return; }
    case D_MACRO: { char *n = label; if (!n) n = text_arg(&p); else { char *l = strchr(n, 1); if (l) n = l + 1; } do_macro_def(n); return; }
    case D_RS: case D_SO: case D_FO: {
        int64_t *c = d->id == D_RS ? &rs : d->id == D_SO ? &so : &fo, n = at_end(p) ? 1 : const_expr(&p); check_end(p);
        if (d->id != D_FO && size > 1 && (*c & 1) && n) ++*c;
        if (d->id == D_FO) *c -= n * size;
        if (label) define(label, K_EQU, abs_val(*c));
        if (d->id != D_FO) *c += n * size;
        return; }
    default: break;
    }
    if (label && d->id == D_COMM) { error("COMM takes no label"); return; }
    if (d->id == D_REPT || d->id == D_IRP || d->id == D_IRPC) { do_repeat(d->id, p, label); return; }
    if (d->id == D_SECTION || d->id == D_CODE || d->id == D_DATA || d->id == D_BSS || d->id == D_ORG || d->id == D_OFFSET || d->id == D_RORG || d->id == D_REND) ;
    else {
        if ((d->id == D_DC || d->id == D_DCB || d->id == D_DS || d->id == D_DR) && size > 1 && cur && (cur->size + (size_t)(cur->abs ? cur->org : 0)) & 1) {
            if (O.align) auto_even(NULL); else if (d->id != D_DS) warn("word data at an odd address");
        }
        if (label) define_label(label, global);
        label = NULL;
    }
    switch (d->id) {
    case D_ENDM: error("ENDM without MACRO"); break;
    case D_ENDR: error("ENDR without REPT"); break;
    case D_EREM: error("EREM without REM"); break;
    case D_MEXIT: { while (fr && fr->kind == FR_REPT) pop(); if (fr && fr->kind == FR_MACRO) pop(); else error("MEXIT outside a macro"); break; }
    case D_REM: { static const char *const o[] = { NULL }, *const c[] = { "erem", NULL }; int n; collect(o, c, "the REM", &n); break; }
    case D_IIF: { v = abs_val(const_expr(&p)); skipws(&p); if (v.v) { char *l = aalloc(strlen(p) + 2); l[0] = ' '; strcpy(l + 1, p); statement(l); } break; }
    case D_SECTION: do_section(p); break;
    case D_CODE: case D_DATA: case D_BSS: {
        static const char *const nm[3][3] = { { "CODE", "CODE_C", "CODE_F" }, { "DATA", "DATA_C", "DATA_F" }, { "BSS", "BSS_C", "BSS_F" } };
        int t = d->id == D_CODE ? S_CODE : d->id == D_DATA ? S_DATA : S_BSS;
        set_section(nm[t][d->arg], t, d->arg == 1 ? 0x40000000u : d->arg == 2 ? 0x80000000u : 0); break; }
    case D_ORG: v = expr(&p); check_end(p); if (!v.undef && !is_const(v)) error("constant expression expected"); do_org(v.v, S_CODE); break;
    case D_OFFSET: do_org(at_end(p) ? 0 : const_expr(&p), S_OFFSET); break;
    case D_RORG: { int64_t a = const_expr(&p); need_sect(); cur->rorg = true; cur->rorg_delta = a - (int64_t)cur->size - (cur->abs ? cur->org : 0); break; }
    case D_REND: need_sect(); cur->rorg = false; break;
    case D_PUSHSECT: if (nsstack < 64) sstack[nsstack++] = cur; break;
    case D_POPSECT: if (nsstack) { prevsect = cur; cur = sstack[--nsstack]; } else error("section stack is empty"); break;
    case D_PREVIOUS: if (prevsect) { Sect *s = cur; cur = prevsect; prevsect = s; } else error("no previous section"); break;
    case D_DC: do_dc(size, sz, p); break;
    case D_DR:
        need_sect();
        { Val base = pc_val(); do { v = expr(&p); int64_t back = (int64_t)cur->size - (base.v - (cur->abs ? cur->org : 0) - (cur->rorg ? cur->rorg_delta : 0)); (void)back; emit_pcrel(v, size, 0); } while (comma(&p)); } break;
    case D_DCB: {
        int64_t n = const_expr(&p); if (n < 0) { error("negative count"); break; }
        if (sz == 's' || sz == 'd' || sz == 'x') {
            uint8_t b[12] = {0}; int k = size; if (comma(&p)) k = fexpr_bytes(&p, sz == 's' ? F_S : sz == 'd' ? F_D : F_X, b);
            while (n-- > 0) for (int i = 0; i < k; i++) emit8(b[i]);
            break;
        }
        v = abs_val(0); if (comma(&p)) v = expr(&p);
        check_end(p);
        if (size == 1 && is_const(v) && v.v >= -128 && v.v < 256) emit_space(n, (int)(v.v & 255));
        else while (n-- > 0 && !stmt_err) emit_val(v, size);
        break; }
    case D_DS: { if (at_end(p)) { error("missing operand"); break; } int64_t n = const_expr(&p); check_end(p); if (n > 0x7fffffff / size) error("too much space"); else emit_space(n * size, 0); break; }
    case D_EVEN: align_to(2, 0); break;
    case D_ODD: need_sect(); if (!((cur->size + (size_t)(cur->abs ? cur->org : 0)) & 1)) emit_space(1, 0); break;
    case D_CNOP: { int64_t o = const_expr(&p); if (!comma(&p)) { error("CNOP needs offset,alignment"); break; } int64_t a = const_expr(&p); align_to(a, o); break; }
    case D_ALIGN: { int64_t a = const_expr(&p); if (a < 0 || a > 24) { error("bad alignment"); break; } align_to((int64_t)1 << a, 0); break; }
    case D_INCBIN: do_incbin(p); break;
    case D_INCLUDE: { char *n = text_arg(&p); File *f = load(n); if (!f) fatal("can't open <%s>", n); push(FR_FILE, f->name, f->line, f->n); if (f->pass == g_pass) f->known = NULL; f->pass = g_pass; fr->known = f->known; break; }      /* included twice: its local labels are others each time */
    case D_INCDIR: do add_incdir(text_arg(&p)); while (comma(&p)); break;
    case D_XDEF: case D_XREF: case D_WEAK:
        do { skipws(&p); id = read_ident(&p); if (!id) { error("symbol name expected"); break; }
            Sym *s = sym_find(id, true);
            if (sz && *p == '.') p += 2;
            if (d->id == D_XREF || (d->id == D_XDEF && d->arg && g_pass > 1 && s->pass < g_pass - 1)) { if (s->pass < g_pass - 1 || !s->pass) s->xref = true; else if (d->id == D_XREF) s->xdef = true; }
            else { s->xdef = true; s->line = s->line ? s->line : g_line(); }
            if (d->id == D_WEAK) s->weak = true;
            if (*p == '.') p += 2;                /* xref.l name.w: the size is not needed */
        } while (comma(&p));
        break;
    case D_RSSET: rs = const_expr(&p); break; case D_RSRESET: rs = 0; break;
    case D_SOSET: so = const_expr(&p); break; case D_SORESET: so = 0; break;
    case D_FOSET: fo = const_expr(&p); break; case D_FORESET: fo = 0; break;
    case D_CARGS: {
        int64_t o = 4;
        if (*p == '#') { p++; o = const_expr(&p); if (!comma(&p)) break; }
        do { id = read_ident(&p); if (!id) { error("symbol name expected"); break; } int n = 2; if (*p == '.') { n = size_of((char)tolower((unsigned char)p[1])); p += 2; if (n == 1) n = 2; } define(id, K_EQU, abs_val(o)); o += n; } while (comma(&p));
        break; }
    case D_END: ended = true; break;
    case D_FAIL: error("%s", *p ? p : "FAIL"); break;
    case D_PRINTT: case D_ECHO: do { char *t; if (*p == '"' || *p == '\'') { size_t n; t = read_string(&p, &n); } else t = text_arg(&p); message("%s\n", t); } while (comma(&p)); break;
    case D_PRINTV: do { v = expr(&p); message("$%llX %lld\n", (unsigned long long)(v.v & 0xffffffff), (long long)v.v); } while (comma(&p)); break;
    case D_ASSERT: { char *s = p; v = expr(&p); char *e = p; if (!v.undef && !v.v) { char *t = comma(&p) ? text_arg(&p) : ""; error("assertion failed: %.*s %s", (int)(e - s), s, t); } break; }
    case D_OPT: do_opt(p); break;
    case D_CPU: { char *t = text_arg(&p); if (!cpu_option(t)) error("unknown processor <%s>", t); break; }
    case D_MC: O.cpu = d->arg == 68881 ? O.cpu | CFPU : d->arg == 851 ? O.cpu | CMMU : O.cpu; if (d->arg > 1000 && d->arg != 68881) { char t[16]; snprintf(t, sizeof t, "%d", d->arg); cpu_option(t); } break;
    case D_FPU: { int64_t n = at_end(p) ? 1 : const_expr(&p); if (n) O.cpu |= CFPU; else O.cpu &= ~(unsigned)CFPU; break; }
    case D_LIST: liston = true; break; case D_NOLIST: liston = false; break;
    case D_OUTPUT: if (!O0.out) O0.out = O.out = xstrdup(text_arg(&p)); break;
    case D_DBGLINE: { char *n = text_arg(&p); if (comma(&p)) { int64_t l = const_expr(&p); dbg_add(n, (int)l); } break; }
    case D_COMM: error("COMM is not supported: use DS in a BSS section and XDEF"); break;
    case D_UNSUP: error("directive <%s> is not supported", d->name); break;
    default: break;
    }
}

/* compiler output has its own DBGLINEs; only hand-written files get a line for each instruction */
static bool in_generated(void) { for (Frame *f = fr; f; f = f->up) if (f->kind == FR_FILE) return f->n && !strncmp(f->line[0], "; made by", 9); return false; }
static Known *learn;
/* memory is short: do without */
static bool forget_known(void) {
    bool r = false; for (int i = 0; i < nfiles; i++) if (files[i]->known) { free(files[i]->known); files[i]->known = NULL; r = true; }
    for (Frame *f = fr; f; f = f->up) f->known = NULL; if (r) no_known = true; return r;
}
/* after the last pass, before the output is made: its room comes from this */
void forget_sources(void) {
    forget_known(); for (int i = 0; i < nfiles; i++) { free(files[i]->text); files[i]->text = NULL; free(files[i]->line); files[i]->line = NULL; files[i]->n = 0; }
}
static uint8_t opt_sig(void) { return (uint8_t)(O.cpu ^ O.cpu >> 7 ^ O.cpu >> 14 ^ (unsigned)O.opt << 7); }
static void insn(int id, char sz, char *p, Known *k) {
    if (cur->type >= S_BSS) { error("instruction in a BSS section"); return; }
    if (O.dbgsrc && fr && !in_generated()) dbg_add(g_file(), g_line());
    mark_stmt(); if (k && k->n && k->u.i.sig == opt_sig()) { emit_bytes(k->u.i.b, k->n); return; }
    Sect *s = cur; size_t o = cur->size, r = cur->nrel; int m = nerr + nwarn; g_symbols = false; Blk *ac = acur; size_t au = acur ? acur->used : 0;
    cpu_insn(id, sz, p); if (ac) { acur = ac; acur->used = au; }         /* what an instruction needed is free again */
    if (k && !no_known && !g_symbols && m == nerr + nwarn && s == cur && r == cur->nrel && cur->size - o <= sizeof k->u.i.b) { k->n = (uint8_t)(cur->size - o); k->u.i.sig = opt_sig(); memcpy(k->u.i.b, cur->buf + o, k->n); }
}
static void label_only(char *l) { char *p = l, *n = read_ident(&p); bool g = *p == ':' && p[1] == ':'; if (n) define_label(n, g); else error("illegal label"); }
static void statement(char *line) {
    char *p = line, *label = NULL; bool global = false;
    Known *k = line == curline ? learn : NULL; learn = NULL;
    if (*p == '*' || *p == ';' || !*p) { if (k) k->st = 1; return; }
    if (*p != ' ' && *p != '\t') {
        char *s = p; label = read_ident(&p);
        if (!label) { if (*p == '#') return; error("illegal label"); return; }
        if (*p == ':') { p++; if (*p == ':') { p++; global = true; } }
        else if (*p && *p != ' ' && *p != '\t' && *p != '=' && *p != ';') { error("illegal character in label <%.20s>", s); return; }
    } else {
        skipws(&p);
        if (*p == '*' || *p == ';' || !*p) { if (k) k->st = 1; return; }
        char *q = p; while (is_ident((unsigned char)*q) || *q == '.') q++;
        if (*q == ':' && q > p) { label = read_ident(&p); if (!label || *p != ':') { error("illegal label"); return; } p++; if (*p == ':') { p++; global = true; } }
    }
    skipws(&p);
    if (!*p || *p == ';') { if (label) { int m = nerr; char *sc = g_scope; Sym *l = define_label(label, global); if (k && !no_known && !global && m == nerr) { k->st = 3; k->sz = is_local(l->name); k->u.l.s = l; k->u.l.scope = sc; } } return; }
    /* the operation */
    char op[64], low[64], full[64]; char *s = p; size_t n = 0;
    if (*p == '=') { op[n++] = *p++; if (*p == '=') p++; if (*p == '.') { op[n++] = *p++; op[n++] = *p++; } }
    else while (*p && *p != ' ' && *p != '\t' && *p != ';' && !(n && *p == '=')) { if (n < sizeof op - 1) op[n++] = *p; p++; }
    op[n] = 0; memcpy(full, op, n + 1);
    if (*p == '*' && 0) return;
    char *dot = n > 1 ? strrchr(op + 1, '.') : NULL; char ext[8] = ""; char sz = 0;
    if (dot && strlen(dot) < sizeof ext) { strcpy(ext, dot + 1); }
    skipws(&p);
    Macro *m = mac_find(full);
    if (m) { if (label) define_label(label, global); call_macro(m, "", p); return; }
    if (dot && (m = mac_find((*dot = 0, op)))) { if (label) define_label(label, global); call_macro(m, ext, p); return; }
    if (dot) { if (strlen(ext) == 1) sz = (char)tolower((unsigned char)ext[0]); else { error("unknown operation <%s>", full); return; } }
    n = strlen(op); for (size_t i = 0; i <= n; i++) low[i] = op[i] >= 'A' && op[i] <= 'Z' ? op[i] + 32 : op[i];
    const Dir *d = dir_find(*low == '.' ? low + 1 : low);        /* .even and so on are accepted too */
    if (d && d->id == D_DC && !label && k && !no_known && cur && cur->type < S_BSS) {
        int z = d->arg ? d->arg : sz ? size_of(sz) : 2, m = nerr + nwarn; Sect *c = cur; size_t r = cur->nrel, o = cur->size; bool odd = z != 1 && (o + (size_t)(cur->abs ? cur->org : 0)) & 1; g_symbols = false;
        directive(d, sz, p, label, global);
        if (!no_known && !odd && !g_symbols && m == nerr + nwarn && c == cur && r == cur->nrel && cur->size > o && (k->u.p.d = malloc(cur->size - o)) != NULL) { k->st = 4; k->sz = z != 1; k->u.p.len = (int32_t)(cur->size - o); memcpy(k->u.p.d, cur->buf + o, cur->size - o); }
        return;
    }
    if (d) { directive(d, sz, p, label, global); return; }
    int id = cpu_find(low);
    if (id < 0 && *low == '.' && isdigit((unsigned char)low[1]) && cpu_option(low + 1)) return;      /* .68030 */
    if (id < 0) { if (label) define_label(label, global); error("unknown operation <%s>", full); (void)s; return; }
    auto_even("instruction"); if (label) define_label(label, global);
    if (label || p - line > 255 || no_known) k = NULL; else if (k) { k->st = 2; k->u.i.id = (int16_t)id; k->sz = (uint8_t)sz; k->off = (uint8_t)(p - line); }
    insn(id, sz, p, k);
}

static char *cond_label;                        /* a label in front of a conditional */
static const Dir *cond_dir(char *line, char **args) {
    if (*line == ' ' || *line == '\t') {         /* most lines: a quick look will do */
        char *q = line; while (*q == ' ' || *q == '\t') q++; if (*q == '.') q++;
        if ((*q | 32) != 'i' && (*q | 32) != 'e') { while (*q && *q != ' ' && *q != '\t' && *q != ':') q++; if (*q != ':') return NULL; }
    } else if (!*line || *line == '*' || *line == ';') return NULL;
    else { char *q = line; while (is_ident((unsigned char)*q) || *q == '.') q++; if (*q == ':' && !q[1]) return NULL; }        /* a label alone */
    char w[16]; char *lab; char *p = op_word(line, w, sizeof w, &lab);
    if (*w != 'i' && *w != 'e') return NULL;
    const Dir *d = dir_find(w);
    if (!d || d->id < D_IF || d->id > D_ENDC || d->id == D_IIF) return NULL;
    skipws(&p); *args = p; cond_label = lab;
    return d;
}
static void conditional(const Dir *d, char *p) {
    if (d->id < D_IIF) { bool a = g_active(); push_cond(a, a && eval_if(d, p)); return; }
    if (ncond <= (fr ? fr->cond : 0)) { error("%s without IF", d->id == D_ENDC ? "ENDC" : "ELSE"); return; }
    Cond *c = &cond[ncond-1];
    if (d->id == D_ENDC) ncond--;
    else if (c->els) error("ELSE after ELSE");
    else if (c->taken) { c->active = false; if (d->id == D_ELSE) c->els = true; }
    else if (d->id == D_ELSE) { c->active = c->taken = true; c->els = true; }
    else { bool v = eval_if(dir_find("if"), p); c->active = c->taken = v; }
}

/* ---- the passes ---- */
static struct { char *name; char *val; } *defs; static int ndefs;
void add_define(const char *s) {
    defs = xrealloc(defs, sizeof *defs * (size_t)(ndefs + 1));
    char *n = xstrdup(s), *e = strchr(n, '='); defs[ndefs].val = e ? e + 1 : (char *)"1"; if (e) *e = 0; defs[ndefs++].name = n;
}

static void one_pass(File *f) {
    arena_reset(); O = O0;
    g_changed = false; msgn = 0; if (msg) *msg = 0; nerr = nwarn = 0; nlrec = 0; liston = true;
    fr = NULL; cur = prevsect = NULL; ncond = 0; norg = 0; nsstack = 0; nustack = 0; uniq = 1; stmt = 0; ended = false; ndline = 0;
    rs = so = fo = 0; nincs = nincs0; g_scope = "";
    memset(macs, 0, sizeof macs); nmac = 0;
    set_reptn(); set_narg();
    { Sym *s = sym_find("__SPASM", true); s->kind = K_EQU; s->internal = true; s->pass = g_pass; s->val = abs_val(1); }
    { Sym *s = sym_find("__VASM", true); s->kind = K_EQU; s->internal = true; s->pass = g_pass; s->val = abs_val(1);
      s = sym_find("__G2", true); s->internal = true; }
    for (int i = 0; i < ndefs; i++) { char *p = defs[i].val; stmt_err = false; Val v = expr(&p); Sym *s = sym_find(defs[i].name, true); s->kind = K_SET; s->val = v; s->pass = g_pass; s->file = "command line"; s->internal = true; }
    push(FR_FILE, f->name, f->line, f->n); fr->known = f->known; f->pass = g_pass;
    for (char *l; !ended && (l = next_line());) {
        curline = l; stmt_err = false; stmt++; stmt_sect = NULL;
        Sect *s0 = cur; size_t o0 = cur ? cur->size : 0; char *a; const Dir *d; Known *k = fr->known ? &fr->known[fr->i-1] : NULL;
        if (k && k->st && !(k->st == 3 && k->sz && k->u.l.scope != g_scope) && !(k->st == 4 && (!cur || cur->type >= S_BSS || (k->sz && (cur->size + (size_t)(cur->abs ? cur->org : 0)) & 1)))) { if (!g_active()) continue; if (k->st == 3) { Sym *y = k->u.l.s; bool loc = k->sz; define_sym(y, K_LABEL, pc_val()); if (!loc) g_scope = y->name; } else if (k->st == 4) { uint8_t *b = k->u.p.d; size_t n = (size_t)k->u.p.len; mark_stmt(); emit_bytes(b, n); } else if (k->st == 2) { auto_even("instruction"); insn(k->u.i.id, (char)k->sz, l + k->off, k); } if (fr && O.list) list_add(l, s0, o0); continue; }
        learn = k; d = cond_dir(l, &a);
        if (d) {
            char *lab = cond_label; bool on = g_active();
            if (lab && d->id != D_ENDC && on) label_only(lab); conditional(d, a); if (lab && d->id == D_ENDC && g_active()) label_only(lab);
        }
        else if (g_active()) statement(l);
        else continue;
        if (fr && O.list) list_add(l, s0, o0);
    }
    fr = NULL; stmt_err = false;
    for (Sect *s = g_sects; s; s = s->next) {
        size_t z = s->pass == g_pass ? s->size : 0;
        if (z != s->prevsize) { s->prevsize = z; g_changed = true; }
    }
}
bool assemble(const char *name) {
    mainfile = name; nincs0 = nincs;
    File *f = load(name); if (!f) { fprintf(stderr, "fatal error: can't open <%s>\n", name); return false; }
    int errs = -1, same = 0;
    for (g_pass = 1;; g_pass++) {
        one_pass(f);
        if (g_pass > 1 && !g_changed) break;
        same = nerr && nerr == errs ? same + 1 : 0; errs = nerr;
        if (g_pass > 60 || (same > 6 && g_pass > 8)) { if (!nerr) error("the source does not settle: a size depends on itself"); break; }
    }
    if (!nerr) for (Sym *s = g_syms; s; s = s->next) if (s->xdef && s->pass != g_pass && !s->weak) { error("exported symbol <%s> is not defined", s->name); stmt_err = false; }
    flush_messages();
    return !nerr;
}
void flush_messages(void) {
    if (msgn) fputs(msg, nerr || nwarn ? stderr : stdout);
    msgn = 0;
    if (nerr) fprintf(stderr, "%d error%s\n", nerr, nerr == 1 ? "" : "s");
}
int warn_count(void) { return nwarn; }
void clear_stmt(void) { stmt_err = false; }
