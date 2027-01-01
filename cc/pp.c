/* Preprocessor and lexer. */
#include "cc.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* unique strings, so that names compare by address */
typedef struct Str { struct Str *next; int n; char s[1]; } Str;
static Str *strs[1024];
const char *intern(const char *s, int n) {
    unsigned h = 0; for (int i = 0; i < n; i++) h = h * 31 + (unsigned char)s[i];
    for (Str *p = strs[h & 1023]; p; p = p->next) if (p->n == n && !memcmp(p->s, s, (size_t)n)) return p->s;
    Str *p = pmalloc(sizeof *p + (size_t)n); p->n = n; memcpy(p->s, s, (size_t)n); p->s[n] = 0; p->next = strs[h & 1023]; strs[h & 1023] = p;
    return p->s;
}
struct Macro { const char *name; int npar; bool fn, busy, vararg; const char *par[32]; Tok *body; Macro *next; };
static Macro *macros[256];
static Macro **mslot(const char *n) { unsigned h = 0; for (const char *p = n; *p; p++) h = h * 31 + (unsigned char)*p; return &macros[h & 255]; }
static Macro *mfind(const char *n) { for (Macro *m = *mslot(n); m; m = m->next) if (m->name == n) return m; return NULL; }

typedef struct Src { char *buf, *p; int line; const char *file; const char *dir; bool bol; int cond; struct Src *up; } Src;
static Src *src; static Tok *pushed, *ahead, *tfree; Tok tk;
static struct { bool on, taken, els; } cs[64]; static int ncs;
static const char *incd[32]; static int nincd, nown = 32;      /* nown: from there on the library's own folders */
void inc_library(void)
{
    nown = nincd;
}
int inc_only_library;                                   /* a file of the library: a program's headers with the same names are not for it */
void add_inc(const char *d) { if (nincd < 32) incd[nincd++] = d; }

static const struct { const char *s; int k; } kw[] = { {"auto",K_AUTO},{"break",K_BREAK},{"case",K_CASE},{"char",K_CHAR},{"const",K_CONST},{"continue",K_CONTINUE},{"default",K_DEFAULT},{"do",K_DO},{"double",K_DOUBLE},{"else",K_ELSE},
    {"enum",K_ENUM},{"extern",K_EXTERN},{"float",K_FLOAT},{"for",K_FOR},{"goto",K_GOTO},{"if",K_IF},{"int",K_INT},{"long",K_LONG},{"register",K_REGISTER},{"return",K_RETURN},{"short",K_SHORT},{"signed",K_SIGNED},{"sizeof",K_SIZEOF},
    {"static",K_STATIC},{"struct",K_STRUCT},{"switch",K_SWITCH},{"typedef",K_TYPEDEF},{"union",K_UNION},{"unsigned",K_UNSIGNED},{"void",K_VOID},{"volatile",K_VOLATILE},{"while",K_WHILE},{"asm",K_ASM},{"_Bool",K_BOOL},{"inline",K_INLINE},{"__inline",K_INLINE} };
static const char *kwname[sizeof kw / sizeof *kw];
static const char *n_defined, *n_file, *n_line, *n_va;

FILE *open_file(const char *name) {             /* for reading, with the machine's own path separator: GEMDOS knows no / */
    char fixed[300]; int k = 0;
#ifdef __atarist__
    for (; name[k] && k < 299; k++) fixed[k] = name[k] == '/' ? '\\' : name[k];
#else
    for (; name[k] && k < 299; k++) fixed[k] = name[k] == '\\' ? '/' : name[k];
#endif
    fixed[k] = 0; return fopen(fixed, "rb");
}
static char *readfile(const char *name) {
    FILE *f = open_file(name); if (!f) return NULL;
    size_t cap = 16384, n = 0, r; char *b = malloc(cap + 2);
    while (b && (r = fread(b + n, 1, cap - n, f)) > 0) { n += r; if (n == cap) b = realloc(b, (cap *= 2) + 2); }
    fclose(f); if (!b) { fputs("out of memory\n", stderr); exit(1); }
    /* tidy line ends; join lines that end in a backslash, keeping the count right with extra newlines */
    char *o = b; int extra = 0;
    for (size_t i = 0; i < n; i++) {
        char c = b[i];
        if (c == '\r') { if (i + 1 < n && b[i+1] == '\n') continue; c = '\n'; }
        if (c == 26 || !c) break;
        if (c == '\\') { size_t j = i + 1; if (j < n && b[j] == '\r') j++; if (j < n && b[j] == '\n') { extra++; i = j; continue; } }
        *o++ = c;
        if (c == '\n') while (extra && o < b + i) { *o++ = '\n'; extra--; }
    }
    if (o == b || o[-1] != '\n') *o++ = '\n';
    *o = 0; return b;
}
static void open_src(char *buf, const char *name) {
    Src *s = malloc(sizeof *s); const char *q = strrchr(name, '/'); const char *q2 = strrchr(name, '\\'); if (q2 > q) q = q2;
    s->buf = s->p = buf; s->line = 1; s->file = intern(name, (int)strlen(name)); s->dir = q ? intern(name, (int)(q - name + 1)) : ""; s->bol = true; s->cond = ncs; s->up = src; src = s;
}
static int incstart;                             /* #include_next: only the folders behind that of this file */
static void include(const char *n, bool sys) {
    char p[300]; char *b = NULL; int depth = 0; for (Src *s = src; s; s = s->up) depth++;
    if (depth > 30) die("#include nested too deeply");
    if (!sys && src) { snprintf(p, sizeof p, "%s%s", src->dir, n); b = readfile(p); }
    int first = inc_only_library && nown < nincd ? nown : incstart;
    for (int i = first; !b && i < nincd; i++) { snprintf(p, sizeof p, "%s/%s", incd[i], n); b = readfile(p); }
    if (!b && sys && strchr(n, '/')) for (int i = first; !b && i < nincd; i++) { snprintf(p, sizeof p, "%s/%s", incd[i], strrchr(n, '/') + 1); b = readfile(p); }         /* <sys/stat.h> is stat.h */
    if (!b) { if (!src) { fprintf(stderr, "fatal error: can't open <%s>\n", n); exit(1); } die("can't open <%s>", n); }
    open_src(b, p);
}
void pp_reset(void) {
    memset(macros, 0, sizeof macros); pushed = ahead = tfree = NULL; ncs = 0; src = NULL;
    for (size_t i = 0; i < sizeof kw / sizeof *kw; i++) kwname[i] = intern(kw[i].s, (int)strlen(kw[i].s));
    n_defined = intern("defined", 7); n_file = intern("__FILE__", 8); n_line = intern("__LINE__", 8); n_va = intern("__VA_ARGS__", 11);
}
void pp_open(const char *file, bool lib) {
    if (lib) { include(file, true); return; }
    char *b = readfile(file); if (!b) { fprintf(stderr, "fatal error: can't open <%s>\n", file); exit(1); }
    int above = 0; bool bas = has_ext(file, ".bas"); if (bas) { char *c = bas_to_c(b, file, &above); free(b); b = c; if (O_showc) { fputs(b, stdout); exit(0); } }
    open_src(b, file); if (bas) src->line = 1 - above;       /* so many lines are ours */
}

/* ---- raw tokens: used ones are kept for the next, so memory does not grow with the source ---- */
static Tok *newtok(void) { Tok *t = tfree; if (t) tfree = t->next; else t = cmalloc(sizeof *t); return t; }
static void drop(Tok *t) { t->next = tfree; tfree = t; }
static int esc(char **pp) {
    char *p = *pp; int c = (unsigned char)*p++;
    if (c == '\\') {
        c = (unsigned char)*p++;
        switch (c) {
        case 'n': c = 10; break; case 't': c = 9; break; case 'r': c = 13; break; case 'b': c = 8; break; case 'f': c = 12; break; case 'v': c = 11; break; case 'a': c = 7; break;
        case 'x': c = 0; while (isxdigit((unsigned char)*p)) { c = c*16 + (isdigit((unsigned char)*p) ? *p - '0' : tolower((unsigned char)*p) - 'a' + 10); p++; } c &= 255; break;
        default: if (c >= '0' && c <= '7') { int n = 1; c -= '0'; while (n++ < 3 && *p >= '0' && *p <= '7') c = c*8 + *p++ - '0'; c &= 255; }
        }
    }
    *pp = p; return c;
}
static bool closed(const char *p) { char c = *p++; for (; *p && *p != '\n'; p++) { if (*p == c) return true; if (*p == '\\' && p[1]) p++; } return false; }
static Tok *raw(void) {
    Tok *t = newtok(); memset(t, 0, sizeof *t);
    char *p = src->p;
    t->bol = src->bol; src->bol = false;
    for (;;) {
        if (*p == ' ' || *p == '\t' || *p == '\f' || *p == '\v') { p++; t->ws = true; }
        else if (*p == '\n') { p++; src->line++; t->bol = t->ws = true; }
        else if (*p == '/' && p[1] == '/') { while (*p && *p != '\n') p++; }
        else if (*p == '/' && p[1] == '*') { int l = src->line; p += 2; while (*p && !(*p == '*' && p[1] == '/')) { if (*p == '\n') src->line++; p++; } if (!*p) { src->line = l; tk.line = l; tk.file = src->file; die("comment is not closed"); } p += 2; t->ws = true; }
        else break;
    }
    t->line = src->line; t->file = src->file; char *s = p; int c = (unsigned char)*p;
    if (!c) { t->k = T_EOF; src->p = p; return t; }
    if (isalpha(c) || c == '_') {
        while (isalnum((unsigned char)*p) || *p == '_') p++;
        t->k = T_ID; t->s = intern(s, (int)(p - s));
    } else if (isdigit(c) || (c == '.' && isdigit((unsigned char)p[1]))) {
        uint64_t v = 0; bool u = false; int base = 10, l = 0; t->k = T_NUM;
        if (c == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; while (isxdigit((unsigned char)*p)) { v = (v << 4) + (unsigned)(isdigit((unsigned char)*p) ? *p - '0' : tolower((unsigned char)*p) - 'a' + 10); p++; } }
        else if (c == '0') { base = 8; while (*p >= '0' && *p <= '7') v = (v << 3) + (unsigned)(*p++ - '0'); }
        else while (isdigit((unsigned char)*p)) v = (v << 3) + (v << 1) + (unsigned)(*p++ - '0');
        if (base == 16 && (*p == '.' || *p == 'p' || *p == 'P')) {      /* 0x1.8p3 */
            int e = 0, k = 0, neg = 0; Bits x;
            if (*p == '.') for (p++; isxdigit((unsigned char)*p); p++) { v = (v << 4) + (unsigned)(isdigit((unsigned char)*p) ? *p - '0' : tolower((unsigned char)*p) - 'a' + 10); e -= 4; }
            if (*p == 'p' || *p == 'P') { p++; if (*p == '-' || *p == '+') neg = *p++ == '-'; while (isdigit((unsigned char)*p)) k = k * 10 + *p++ - '0'; }
            e += neg ? -k : k; x = _fp_ull2d(v); while (e > 0) { k = e > 1000 ? 1000 : e; x = _fp_mul(x, (Bits)(1023 + k) << 52); e -= k; } while (e < 0) { k = -e > 1000 ? 1000 : -e; x = _fp_mul(x, (Bits)(1023 - k) << 52); e += k; }
            t->fl = 1; if (*p == 'f' || *p == 'F') { t->fl = 2; x = _fp_d2s(x); p++; }
            t->v = (int32_t)(uint32_t)x; t->hi = (int32_t)(uint32_t)(x >> 32); t->s = intern(s, (int)(p - s)); src->p = p; return t;
        }
        { char *q = s; while (isdigit((unsigned char)*q)) q++;
          if (base != 16 && (*q == '.' || *q == 'e' || *q == 'E')) {
            const char *e; Bits x = _fp_atod(s, &e); p = (char *)e; t->fl = 1; if (*p == 'f' || *p == 'F') { t->fl = 2; x = _fp_d2s(x); p++; } else if (*p == 'l' || *p == 'L') p++;
            t->v = (int32_t)(uint32_t)x; t->hi = (int32_t)(uint32_t)(x >> 32); t->s = intern(s, (int)(p - s)); src->p = p; return t; } }
        while (*p == 'u' || *p == 'U' || *p == 'l' || *p == 'L') { if (*p == 'u' || *p == 'U') u = true; else l++; p++; }
        t->v = (int32_t)(uint32_t)v; t->hi = (int32_t)(uint32_t)(v >> 32);
        t->ll = l > 1 || t->hi || (base == 10 && !u && t->v < 0); t->uns = u || (!t->ll && t->v < 0); t->s = intern(s, (int)(p - s));
    } else if ((c == '"' || c == '\'') && ncs && !cs[ncs-1].on && !closed(p)) {      /* somebody's words, left out with #if 0 */
        p += strcspn(p, "\n"); t->k = T_PUNCT; t->s = "";
    } else if (c == '"') {
        char *b = cmalloc(strcspn(p + 1, "\n") + 2); int n = 0; p++;
        while (*p != '"') { if (*p == '\n' || !*p) { tk = *t; die("missing closing quote"); } b[n++] = (char)esc(&p); }
        p++; b[n] = 0; t->k = T_STR; t->s = b; t->len = n; 
    } else if (c == '\'') {
        p++; uint32_t v = 0; int n = 0;
        while (*p != '\'') { if (*p == '\n' || !*p) { tk = *t; die("missing closing quote"); } v = v << 8 | (uint32_t)esc(&p); n++; }
        p++; t->k = T_NUM; t->v = n == 1 ? (int32_t)(signed char)v : (int32_t)v; t->s = intern(s, (int)(p - s));
    } else {
        static const struct { const char *s; int k; } pt[] = { {"...",P_ELL},{"<<=",P_SHLA},{">>=",P_SHRA},{"++",P_INC},{"--",P_DEC},{"->",P_ARROW},{"<<",P_SHL},{">>",P_SHR},{"<=",P_LE},{">=",P_GE},{"==",P_EQ},{"!=",P_NE},{"&&",P_ANDAND},{"||",P_OROR},{"##",P_HASH2},
            {"+=",P_ADDA},{"-=",P_SUBA},{"*=",P_MULA},{"/=",P_DIVA},{"%=",P_MODA},{"&=",P_ANDA},{"|=",P_ORA},{"^=",P_XORA} };
        t->k = T_PUNCT; t->p = c; p++;
        if (ispunct((unsigned char)*p)) for (size_t i = 0; i < sizeof pt / sizeof *pt; i++) if (*p == pt[i].s[1] && c == pt[i].s[0] && (!pt[i].s[2] || p[1] == pt[i].s[2])) { t->p = pt[i].k; p = s + strlen(pt[i].s); break; }
        if (t->p < 256 && !strchr("+-*/%&|^~!<>=?:;,.()[]{}#\\", c)) { tk = *t; die("illegal character '%c'", c); }
        t->s = intern(s, (int)(p - s));
    }
    src->p = p;
    return t;
}
/* the rest of a line that nobody reads; a comment that begins there may go on */
static void skip_line(void)
{
    while (*src->p && *src->p != '\n')
    {
        if (*src->p == '/' && src->p[1] == '/')
        {
            src->p += strcspn(src->p, "\n");
        }
        else if (*src->p == '/' && src->p[1] == '*')
        {
            for (src->p += 2; *src->p && (*src->p != '*' || src->p[1] != '/'); src->p++)
            {
                src->line += *src->p == '\n';
            }
            src->p += *src->p ? 2 : 0;
        }
        else if (*src->p == '"')
        {
            src->p += 1 + strcspn(src->p + 1, "\"\n");
            src->p += *src->p == '"';
        }
        else
        {
            src->p++;
        }
    }
}
/* the rest of a directive's line, as a list */
static Tok *line_toks(void) {
    Tok *h = NULL, **e = &h;
    for (;;) {
        char *p = src->p; int l = src->line; Tok *t = raw();
        if (t->k == T_EOF || t->bol) { src->p = p; src->line = l; src->bol = false; return h; }
        *e = t; e = &t->next;
    }
}
static Tok *copy(Tok *t) { Tok *n = newtok(); *n = *t; n->next = NULL; return n; }
static void push(Tok *l) { if (!l) return; Tok *e = l; while (e->next) e = e->next; e->next = pushed; pushed = l; }

static bool directive(void);
static Tok *next_raw(void) {                    /* with directives done and skipped parts left out */
    for (;;) {
        if (pushed) { Tok *t = pushed; pushed = t->next; if (t->k == T_END) { t->mac->busy = false; drop(t); continue; } return t; }
        Tok *t = raw();
        if (t->k == T_EOF) {
            if (ncs > src->cond) { tk = *t; die("#if has no #endif"); }
            if (src->up) { Src *s = src; src = s->up; free(s->buf); free(s); src->bol = true; continue; }
            return t;
        }
        if (t->bol && t->k == T_PUNCT && t->p == '#') { tk = *t; if (directive()) { drop(t); continue; } }
        if (ncs && !cs[ncs-1].on) { drop(t); continue; }
        return t;
    }
}
static Tok *stringize(Tok *a, Tok *at) {
    size_t n = 3; for (Tok *t = a; t; t = t->next) n += (t->k == T_STR ? (size_t)t->len * 2 + 2 : strlen(t->s)) + 1;
    char *b = cmalloc(n); int o = 0;
    for (Tok *t = a; t; t = t->next) {
        if (t != a && t->ws) b[o++] = ' ';
        if (t->k == T_STR) { b[o++] = '"'; for (int i = 0; i < t->len; i++) { if (t->s[i] == '"' || t->s[i] == '\\') b[o++] = '\\'; b[o++] = t->s[i]; } b[o++] = '"'; }
        else { strcpy(b + o, t->s); o += (int)strlen(t->s); }
    }
    b[o] = 0; Tok *r = copy(at); r->k = T_STR; r->s = b; r->len = o; return r;
}
static Tok *paste(Tok *a, Tok *b) {
    size_t n = strlen(a->s) + strlen(b->s); char *t = malloc(n + 3); strcpy(t, a->s); strcat(t, b->s); strcat(t, "\n");
    Src s; memset(&s, 0, sizeof s); s.buf = s.p = t; s.line = a->line; s.file = a->file; s.up = src; src = &s; Tok *r = raw(); src = s.up; free(t);
    r->line = a->line; r->ws = a->ws; r->bol = false; return r;
}
static Tok *expand_list(Tok *l);
static bool expand(Tok *t) {                    /* true if t was a macro: its expansion is pushed back */
    if (t->k != T_ID || t->noexp) return false;
    if (t->s == n_line || t->s == n_file) { Tok *r = copy(t); if (t->s == n_line) { char b[16]; snprintf(b, sizeof b, "%d", t->line); r->k = T_NUM; r->v = t->line; r->s = intern(b, (int)strlen(b)); } else { r->k = T_STR; r->s = t->file; r->len = (int)strlen(t->file); } push(r); return true; }
    Macro *m = mfind(t->s); if (!m) return false;
    if (m->busy) { t->noexp = true; return false; }
    Tok *arg[33] = {0};
    if (m->fn) {
        Tok *n = next_raw();
        if (n->k != T_PUNCT || n->p != '(') { if (n->k != T_EOF) push(copy(n)); else if (n->noexp) { n->next = NULL; push(n); } return false; }          /* the end of an argument stays: see expand_list */
        int d = 0, i = 0; Tok **e = &arg[0];
        for (;;) {
            n = next_raw(); if (n->k == T_EOF) { tk = *t; die("arguments of macro %s are not closed", t->s); }
            if (n->k == T_PUNCT) {
                if (n->p == '(') d++;
                if (n->p == ')' && !d--) break;
                if (n->p == ',' && !d && !(m->vararg && i == m->npar - 1)) { if (++i > 32) break; e = &arg[i]; continue; }
            }
            *e = copy(n); e = &(*e)->next;
        }
        if (i + 1 != m->npar && !(m->npar == 0 && !i && !arg[0]) && !(m->vararg && i + 2 == m->npar)) { tk = *t; die("macro %s needs %d argument%s", t->s, m->npar, m->npar == 1 ? "" : "s"); }
    }
    Tok *h = NULL, **e = &h, *last = NULL;
    for (Tok *b = m->body; b; b = b->next) {
        int pi = -1; Tok *part = NULL; bool hash = m->fn && b->k == T_PUNCT && b->p == '#' && b->next, raw_ = (b->next && b->next->k == T_PUNCT && b->next->p == P_HASH2);
        Tok *q = hash ? b->next : b;
        if (q->k == T_ID) for (int i = 0; i < m->npar; i++) if (m->par[i] == q->s) pi = i;
        if (b->k == T_PUNCT && b->p == P_HASH2 && last && b->next) {
            b = b->next; pi = -1; if (b->k == T_ID) for (int i = 0; i < m->npar; i++) if (m->par[i] == b->s) pi = i;
            Tok *r = pi >= 0 ? arg[pi] : b;
            if (r) { Tok *j = paste(last, r); j->next = NULL; *last = *j; if (pi >= 0) for (r = r->next; r; r = r->next) { *e = copy(r); last = *e; e = &(*e)->next; } }
            continue;
        }
        if (hash && pi >= 0) { part = stringize(arg[pi], b); b = b->next; }
        else if (pi >= 0) { Tok *l = NULL, **le = &l; for (Tok *a = arg[pi]; a; a = a->next) { *le = copy(a); le = &(*le)->next; } part = raw_ ? l : expand_list(l); if (part) part->ws = b->ws; }
        else part = copy(b);
        while (part) { Tok *n = part->next; part->next = NULL; part->line = t->line; part->file = t->file; part->bol = false; *e = part; last = part; e = &part->next; part = n; }
    }
    if (h) h->ws = t->ws;
    m->busy = true; Tok *end = copy(t); end->k = T_END; end->mac = m; *e = end; push(h);
    return true;
}
static Tok *expand_list(Tok *l) {               /* a macro argument on its own */
    Tok *save = pushed, *h = NULL, **e = &h; Tok *stop = cmalloc(sizeof *stop); memset(stop, 0, sizeof *stop); stop->k = T_EOF; stop->noexp = true;
    if (!l) return NULL;
    pushed = NULL; push(stop); push(l);
    for (;;) { Tok *t = next_raw(); if (t == stop) break; if (t->k == T_EOF) break; if (expand(t)) continue; t = copy(t); *e = t; e = &t->next; }
    pushed = save; return h;
}

/* ---- #if ---- */
static Tok *cx;
static bool cis(int p) { return cx && cx->k == T_PUNCT && cx->p == p; }
static int64_t ifexp(int lvl) {
    int64_t a;
    if (!cx) die("#if: expression expected");
    if (cx->k == T_NUM) { a = cx->hi || cx->uns ? (int64_t)((uint64_t)(uint32_t)cx->hi << 32 | (uint32_t)cx->v) : cx->v; cx = cx->next; } else if (cx->k == T_ID) { a = 0; cx = cx->next; }
    else if (cis('(')) { cx = cx->next; a = ifexp(0); if (!cis(')')) die("#if: missing )"); cx = cx->next; }
    else if (cis('!')) { cx = cx->next; a = !ifexp(20); } else if (cis('-')) { cx = cx->next; a = -ifexp(20); } else if (cis('~')) { cx = cx->next; a = ~ifexp(20); } else if (cis('+')) { cx = cx->next; a = ifexp(20); }
    else { die("#if: expression expected"); return 0; }
    for (;;) {
        static const struct { int p, l; } op[] = { {'*',10},{'/',10},{'%',10},{'+',9},{'-',9},{P_SHL,8},{P_SHR,8},{'<',7},{'>',7},{P_LE,7},{P_GE,7},{P_EQ,6},{P_NE,6},{'&',5},{'^',4},{'|',3},{P_ANDAND,2},{P_OROR,1} };
        int l = 0, p = 0; for (size_t i = 0; i < sizeof op / sizeof *op; i++) if (cis(op[i].p)) { l = op[i].l; p = op[i].p; }
        if (cis('?') && lvl == 0) { cx = cx->next; int64_t b = ifexp(0); if (!cis(':')) die("#if: missing :"); cx = cx->next; int64_t c = ifexp(0); a = a ? b : c; continue; }
        if (!l || l <= lvl) return a;
        cx = cx->next; int64_t b = ifexp(l);
        switch (p) { case '*': a *= b; break; case '/': case '%': if (!b) die("#if: division by zero"); a = p == '/' ? a / b : a % b; break; case '+': a += b; break; case '-': a -= b; break; case P_SHL: a <<= b; break; case P_SHR: a >>= b; break;
            case '<': a = a < b; break; case '>': a = a > b; break; case P_LE: a = a <= b; break; case P_GE: a = a >= b; break; case P_EQ: a = a == b; break; case P_NE: a = a != b; break; case '&': a &= b; break; case '^': a ^= b; break; case '|': a |= b; break;
            case P_ANDAND: a = a && b; break; case P_OROR: a = a || b; break; }
    }
}
static bool cond_value(Tok *l) {
    Tok *h = NULL, **e = &h;                    /* defined X is worked out before macros are expanded */
    for (Tok *t = l; t; t = t->next) {
        if (t->k == T_ID && t->s == n_defined && t->next) {
            Tok *q = t->next; bool par = q->k == T_PUNCT && q->p == '(' && q->next; if (par) q = q->next;
            if (q->k != T_ID) die("defined: name expected");
            Tok *r = copy(t); r->k = T_NUM; r->v = mfind(q->s) != NULL; *e = r; e = &r->next; t = par && q->next ? q->next : q; continue;
        }
        *e = copy(t); e = &(*e)->next;
    }
    cx = expand_list(h); int32_t v = ifexp(0); if (cx) die("#if: unexpected text"); return v != 0;
}
static void define(Tok *l) {
    if (!l || l->k != T_ID) die("#define: name expected");
    Macro **s = mslot(l->s), *m = cmalloc(sizeof *m); memset(m, 0, sizeof *m); m->name = l->s; Tok *b = l->next;
    if (b && b->k == T_PUNCT && b->p == '(' && !b->ws) {
        m->fn = true; b = b->next;
        while (b && !(b->k == T_PUNCT && b->p == ')')) {
            if (m->npar == 32) die("too many macro parameters");
            if (b->k == T_ID) m->par[m->npar++] = b->s; else if (b->k == T_PUNCT && b->p == P_ELL) { m->par[m->npar++] = n_va; m->vararg = true; } else die("#define: parameter name expected");
            b = b->next; if (b && b->k == T_PUNCT && b->p == ',') b = b->next;
        }
        if (!b) die("#define: missing )");
        b = b->next;
    }
    m->body = b;
    for (Macro **q = s; *q; q = &(*q)->next) if ((*q)->name == m->name) { *q = (*q)->next; break; }
    m->next = *s; *s = m;
}
void pp_define(const char *d) {                 /* NAME or NAME=value, from the command line */
    char *b = malloc(strlen(d) + 4); strcpy(b, d); char *q = strchr(b, '='); if (q) *q = ' '; else strcat(b, " 1"); strcat(b, "\n");
    Src *u = src; src = NULL; open_src(b, "command line"); src->bol = false; define(line_toks()); free(src); src = u; free(b);
}
static bool directive(void) {
    char *p = src->p; int l0 = src->line; Tok *d = raw(); bool on = !ncs || cs[ncs-1].on;
    if (d->bol) { src->p = p; src->line = l0; src->bol = true; return true; }     /* # alone */
    const char *n = d->k == T_ID ? d->s : ""; 
    if (!strcmp(n, "if") || !strcmp(n, "ifdef") || !strcmp(n, "ifndef")) {
        bool v = false; if (ncs == 64) die("#if nested too deeply");
        if (on) { Tok *l = line_toks(); if (n[2]) { if (!l || l->k != T_ID) die("#%s: name expected", n); v = (mfind(l->s) != NULL) == (n[2] == 'd'); } else v = cond_value(l); } else line_toks();
        cs[ncs].on = on && v; cs[ncs].taken = !on || v; cs[ncs++].els = false;
    } else if (!strcmp(n, "elif") || !strcmp(n, "else")) {
        if (ncs <= src->cond || cs[ncs-1].els) die("#%s without #if", n);
        Tok *l = line_toks(); bool e = n[2] == 's';
        if (cs[ncs-1].taken) cs[ncs-1].on = false; else cs[ncs-1].on = cs[ncs-1].taken = e || cond_value(l);
        cs[ncs-1].els = e;
    } else if (!strcmp(n, "endif")) { if (ncs <= src->cond) die("#endif without #if"); ncs--; line_toks(); }
    else if (!on) skip_line();
    else if (!strcmp(n, "define")) define(line_toks());
    else if (!strcmp(n, "undef")) { Tok *l = line_toks(); if (l && l->k == T_ID) for (Macro **q = mslot(l->s); *q; q = &(*q)->next) if ((*q)->name == l->s) { *q = (*q)->next; break; } }
    else if (!strcmp(n, "include") || !strcmp(n, "include_next")) {
        bool behind = n[7] != 0;
        while (*src->p == ' ' || *src->p == '\t') src->p++;
        char c = *src->p; char f[200]; size_t k = 0;
        if (c != '"' && c != '<') die("#include: \"file\" or <file> expected");
        for (src->p++; *src->p && *src->p != '\n' && *src->p != (c == '<' ? '>' : '"') && k < sizeof f - 1; src->p++) f[k++] = *src->p;
        f[k] = 0; if (*src->p == '"') src->p++; skip_line();
        if (behind)
        {
            for (int i = 0; i < nincd; i++)
            {
                size_t w = strlen(incd[i]);
                if (!strncmp(src->dir, incd[i], w) && (src->dir[w] == '/' || src->dir[w] == '\\'))
                {
                    incstart = i + 1;
                }
            }
        }
        include(f, c == '<' || behind);
        incstart = 0;
    } else if (!strcmp(n, "error")) { while (*src->p == ' ') src->p++; int k = (int)strcspn(src->p, "\n"); die("#error %.*s", k, src->p); }
    else if (!strcmp(n, "pragma") || !strcmp(n, "line")) skip_line();
    else die("unknown directive #%s", n);

    return true;
}

/* ---- tokens for the parser ---- */

static Tok *fetch(void) {
    for (;;) {
        Tok *t = next_raw();
        if (expand(t)) { drop(t); continue; }
        if (t->k == T_ID) for (size_t i = 0; i < sizeof kw / sizeof *kw; i++) if (kwname[i] == t->s) { t->k = T_PUNCT; t->p = kw[i].k; break; }
        return t;
    }
}
int prev_line; const char *prev_file; bool parsing;       /* errors are about the token before the one read ahead */
void next(void) {
    parsing = false; prev_line = tk.line; prev_file = tk.file;
    Tok *t = ahead ? ahead : fetch(); ahead = NULL;
    if (t->k == T_STR) {                        /* "a" "b" is one string */
        for (;;) {
            Tok *n = fetch(); if (n->k != T_STR) { ahead = n; break; }
            char *b = cmalloc((size_t)(t->len + n->len + 1)); memcpy(b, t->s, (size_t)t->len); memcpy(b + t->len, n->s, (size_t)n->len + 1); Tok *j = copy(t); j->s = b; j->len += n->len; t = j;
        }
    }
    tk = *t; if (t->k != T_EOF) drop(t);
    parsing = prev_line > 0 && prev_file;
}
bool peek_is(int p) { if (!ahead) ahead = fetch(); return ahead->k == T_PUNCT && ahead->p == p; }
