/* Integer expressions, symbols, strings. */
#include "spasm.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* ---- symbol table ---- */
#ifdef __atarist__
#define HSIZE 2048
#else
#define HSIZE 65536
#endif
static Sym *htab[HSIZE];
Sym *g_syms; static Sym **symtail = &g_syms;

bool g_regsyms; bool g_symbols;                                 /* was one asked for? */
Sym *sym_find(const char *name, bool create) {
    g_symbols = true;
    uint32_t h = 5381;
    for (const char *p = name; *p; p++) h = ((h << 5) + h) ^ (unsigned char)*p;
    uint32_t full = h; h = (h ^ h >> 16) % HSIZE;
    for (Sym *s = htab[h]; s; s = s->hnext) if (s->hash == full && !strcmp(s->name, name)) return s;
    if (!create) return NULL;
    Sym *s = xmalloc(sizeof *s); memset(s, 0, sizeof *s);
    s->name = xstrdup(name); s->hash = full; s->hnext = htab[h]; htab[h] = s;
    *symtail = s; symtail = &s->next;
    return s;
}
Sym *lookup(const char *id) {
    Sym *s = sym_find(id, true);
    s->used = true;
    return s;
}

/* ---- characters ---- */
unsigned char ident_tab[256];                   /* 1: can start a name, 2: can go on in one */
void init_tables(void) { for (int c = 0; c < 256; c++) ident_tab[c] = (unsigned char)((isalpha(c) || c == '_' || c == '@' || c == '.' || c >= 128) | (isalnum(c) || c == '_' || c == '@' || c == '$' || c >= 128) << 1); }
void skipws(char **pp) { while (**pp == ' ' || **pp == '\t') (*pp)++; }

int escape_char(char **pp) {
    unsigned char *p = (unsigned char *)*pp; int c = *p++;
    if (c == '\\' && O.esc && *p) {
        c = *p++;
        switch (c) {
        case 'n': c = 10; break; case 't': c = 9; break; case 'r': c = 13; break;
        case 'b': c = 8; break; case 'f': c = 12; break; case 'e': c = 27; break;
        case '\\': case '\'': case '"': break;
        case 'x': case 'X': {
            int v = 0; while (isxdigit(*p)) { v = v*16 + (isdigit(*p) ? *p-'0' : (tolower(*p)-'a'+10)); p++; }
            c = v & 255; break; }
        default:
            if (c >= '0' && c <= '7') { int v = c-'0', n = 1; while (n < 3 && *p >= '0' && *p <= '7') { v = v*8 + *p++ - '0'; n++; } c = v & 255; }
            else { p--; c = '\\'; }             /* unknown: the backslash stands for itself */
        }
    }
    *pp = (char *)p;
    return c;
}
char *read_string(char **pp, size_t *len) {
    char *p = *pp, q = *p++; size_t n = 0;
    char *b = aalloc(strlen(p) + 1);
    for (;;) {
        if (!*p) { error("missing closing quote"); break; }
        if (*p == q) { if (p[1] == q) { b[n++] = q; p += 2; continue; } p++; break; }
        b[n++] = (char)escape_char(&p);
    }
    b[n] = 0; *len = n; *pp = p;
    return b;
}

/* ---- identifiers; local labels get their scope's name put in front ---- */
extern char *g_scope;
char *read_ident(char **pp) {
    char *s = *pp, *p = s;
    bool local = false;
    if (isdigit((unsigned char)*p)) {           /* 123$ */
        while (isalnum((unsigned char)*p) || *p == '_') p++;
        if (*p != '$') return NULL;
        p++; local = true;
    } else {
        if (!is_ident1((unsigned char)*p)) return NULL;
        local = *p == '.';
        p++;
        while (is_ident((unsigned char)*p)) p++;
        if (local && p == s + 1) return NULL;
        if (p[-1] == '$') local = true;
        if (*p == '\\' && !local && (p[1] == '.' || is_ident((unsigned char)p[1]))) {  /* scope\local */
            char *sc = astrndup(s, (size_t)(p - s)), *l = ++p;
            if (*p == '.') p++;
            while (is_ident((unsigned char)*p)) p++;
            size_t a = strlen(sc), b = (size_t)(p - l);
            char *r = aalloc(a + b + 3);
            memcpy(r, sc, a); r[a] = 1; size_t o = a + 1;
            if (*l != '.' && l[b-1] != '$') r[o++] = '.';
            memcpy(r + o, l, b); r[o+b] = 0; *pp = p;
            return r;
        }
    }
    *pp = p;
    char *r;
    if (local) {
        size_t a = strlen(g_scope), b = (size_t)(p - s);
        r = aalloc(a + b + 2);
        memcpy(r, g_scope, a); r[a] = 1; memcpy(r + a + 1, s, b); r[a+b+1] = 0;
    } else r = astrndup(s, (size_t)(p - s));
    if (O.nocase) for (char *q = r; *q; q++) *q = (char)tolower((unsigned char)*q);
    return r;
}

/* ---- expressions ---- */
static int paren;
static Val num(int64_t v) { Val r; r.v = v; r.base = r.minus = NULL; r.ext = NULL; r.undef = r.fwd = false; return r; }
static Val eval(char **pp, int lvl);
static void ws(char **pp) { if (O.spaces || paren) skipws(pp); }

static bool absolute(Val a) { return !a.ext && !a.minus && (!a.base || a.base->abs); }

static Val primary(char **pp) {
    ws(pp);
    char *p = *pp;
    int c = (unsigned char)*p;
    if (c == '(') {
        *pp = p + 1; paren++;
        Val v = eval(pp, 0); ws(pp); paren--;
        if (**pp != ')') error("missing )"); else (*pp)++;
        return v;
    }
    if (c == '-' || c == '+' || c == '~' || c == '!') {
        *pp = p + 1;
        Val v = primary(pp);
        if (c == '+') return v;
        if (!v.undef && !absolute(v)) { error("illegal operation on a relocatable value"); return num(0); }
        bool u = v.undef, f = v.fwd;
        v = num(c == '-' ? (int64_t)(0 - (uint64_t)v.v) : c == '~' ? ~v.v : v.v ? 0 : -1); v.undef = u; v.fwd = f;
        return v;
    }
    if (c == '*') { *pp = p + 1; return star_val(); }
    if (c == '$' && isxdigit((unsigned char)p[1])) {
        uint64_t v = 0;
        for (p++; isxdigit((unsigned char)*p) || *p == '_'; p++) if (*p != '_') v = v*16 + (uint64_t)(isdigit((unsigned char)*p) ? *p-'0' : tolower((unsigned char)*p)-'a'+10);
        *pp = p; return num((int64_t)v);
    }
    if (c == '%' && (p[1] == '0' || p[1] == '1')) {
        uint64_t v = 0; for (p++; *p == '0' || *p == '1' || *p == '_'; p++) if (*p != '_') v = v*2 + (uint64_t)(*p-'0');
        if (isdigit((unsigned char)*p)) error("illegal binary digit");
        *pp = p; return num((int64_t)v);
    }
    if (c == '@' && isdigit((unsigned char)p[1])) {
        uint64_t v = 0; char *q = p + 1;
        for (; *q >= '0' && *q <= '7'; q++) v = v*8 + (uint64_t)(*q-'0');
        if (isdigit((unsigned char)*q)) error("illegal octal digit");
        *pp = q; return num((int64_t)v);
    }
    if (c == '\'' || c == '"') {
        size_t n; char *s = read_string(pp, &n); uint64_t v = 0;
        if (n > 8) error("string too long for a number");
        for (size_t i = 0; i < n; i++) v = v << 8 | (unsigned char)s[i];
        return num((int64_t)v);
    }
    if (isdigit(c)) {
        if (c == '0' && (p[1] == 'x' || p[1] == 'X') && isxdigit((unsigned char)p[2])) {
            uint64_t v = strtoull(p, &p, 16); *pp = p; return num((int64_t)v);
        }
        char *q = p; while (isalnum((unsigned char)*q) || *q == '_') q++;
        if (*q != '$') {
            uint64_t v = 0; if (q - p < 9) { uint32_t u = 0; for (; p < q && isdigit((unsigned char)*p); p++) u = (u << 3) + (u << 1) + (uint32_t)(*p - '0'); v = u; }      /* most of them */
            for (; isdigit((unsigned char)*p) || *p == '_'; p++) if (*p != '_') v = v*10 + (uint64_t)(*p-'0');
            *pp = p; return num((int64_t)v);
        }
    }
    char *id = read_ident(pp);
    if (!id) { error("expression expected"); if (*p && *p != ',') (*pp)++; return num(0); }
    Sym *s = lookup(id);
    if (s->pass >= g_pass - 1 && s->kind != K_NONE && s->pass > 0) {
        if (s->kind == K_EQUR || s->kind == K_REG) { error("register symbol <%s> in an expression", id); return num(0); }
        if (s->kind == K_FEQU) return num(ext_to_int(*s->f));
        Val v = s->val;
        if (s->pass != g_pass) v.fwd = true;
        return v;
    }
    Val v = num(0);
    if (s->xref) { v.ext = s; return v; }
    if (g_pass > 1 && fmt_object(O.fmt)) { s->xref = true; v.ext = s; return v; }
    v.undef = v.fwd = true;
    if (g_pass > 1) {
        char *d = strchr(id, 1);
        error("undefined symbol <%s>", d ? d + 1 : id);
    }
    return v;
}

/* Binding, tightest first: shifts, &, ^ ~, | !, * / // %, + -, comparisons, equality, &&, || */
enum { OP_SHL, OP_SHR, OP_AND, OP_XOR, OP_OR, OP_MUL, OP_DIV, OP_MOD, OP_ADD, OP_SUB,
       OP_LT, OP_GT, OP_LE, OP_GE, OP_EQ, OP_NE, OP_LAND, OP_LOR, OP_NONE };
static const int prec[] = { 10,10, 9, 8, 7, 6,6,6, 5,5, 4,4,4,4, 3,3, 2, 1, -1 };

static int binop(char *p, int *len) {
    *len = 1;
    switch (*p) {
    case '<': if (p[1] == '<') { *len = 2; return OP_SHL; } if (p[1] == '=') { *len = 2; return OP_LE; }
              if (p[1] == '>') { *len = 2; return OP_NE; } return OP_LT;
    case '>': if (p[1] == '>') { *len = 2; return OP_SHR; } if (p[1] == '=') { *len = 2; return OP_GE; } return OP_GT;
    case '&': if (p[1] == '&') { *len = 2; return OP_LAND; } return OP_AND;
    case '|': if (p[1] == '|') { *len = 2; return OP_LOR; } return OP_OR;
    case '!': if (p[1] == '=') { *len = 2; return OP_NE; } return OP_OR;
    case '^': case '~': return OP_XOR;
    case '*': return OP_MUL;
    case '/': if (p[1] == '/') { *len = 2; return OP_MOD; } return OP_DIV;
    case '%': return OP_MOD;
    case '+': return OP_ADD; case '-': return OP_SUB;
    case '=': if (p[1] == '=') *len = 2; return OP_EQ;
    }
    return OP_NONE;
}

static Val apply(int op, Val a, Val b) {
    Val r = num(0);
    r.undef = a.undef || b.undef; r.fwd = a.fwd || b.fwd;
    uint64_t x = (uint64_t)a.v, y = (uint64_t)b.v;
    if (op == OP_ADD) {
        if ((a.base && b.base && !a.base->abs && !b.base->abs) || (a.ext && b.ext) || (a.ext && b.base && !b.base->abs) || (b.ext && a.base && !a.base->abs)) {
            error("illegal addition of relocatable values"); return r;
        }
        r.v = (int64_t)(x + y); r.ext = a.ext ? a.ext : b.ext; r.minus = a.minus ? a.minus : b.minus;
        r.base = a.base && !a.base->abs ? a.base : b.base && !b.base->abs ? b.base : a.base ? a.base : b.base;
        if (r.ext) r.base = NULL;
        return r;
    }
    if (op == OP_SUB) {
        r.v = (int64_t)(x - y);
        if (absolute(b)) {
            r.ext = a.ext; r.minus = a.minus;
            r.base = b.base && a.base && a.base->abs ? NULL : a.base;   /* org label - org label = number */
            return r;
        }
        if (b.ext && b.ext == a.ext && !b.minus && !a.minus) return r;
        if (b.base && !b.ext && !b.minus) {
            if (a.base == b.base && !a.ext && !a.minus) return r;       /* a distance */
            if (!a.minus && (a.base || a.ext)) { r.base = a.base; r.ext = a.ext; r.minus = b.base; return r; }
        }
        if (!r.undef) error("illegal subtraction of a relocatable value");
        return r;
    }
    if (!r.undef && op >= OP_LT && op <= OP_NE && a.base == b.base && a.ext == b.ext && !a.minus && !b.minus) ;
    else if (!r.undef && !(absolute(a) && absolute(b))) { error("illegal operation on a relocatable value"); return r; }
    switch (op) {
    case OP_SHL: r.v = y < 64 ? (int64_t)(x << y) : 0; break;
    case OP_SHR: r.v = (int64_t)(y < 64 ? (a.v < 0 ? ~(~x >> y) : x >> y) : a.v < 0 ? ~(uint64_t)0 : 0); break;
    case OP_AND: r.v = a.v & b.v; break;
    case OP_XOR: r.v = a.v ^ b.v; break;
    case OP_OR:  r.v = a.v | b.v; break;
    case OP_MUL: r.v = (int64_t)(x * y); break;
    case OP_DIV: case OP_MOD:
        if (!b.v) { if (!r.undef) error("division by zero"); break; }
        if (b.v == -1) { r.v = op == OP_DIV ? (int64_t)(0 - x) : 0; break; }
        r.v = op == OP_DIV ? a.v / b.v : a.v % b.v; break;
    case OP_LT: r.v = -(a.v < b.v); break;
    case OP_GT: r.v = -(a.v > b.v); break;
    case OP_LE: r.v = -(a.v <= b.v); break;
    case OP_GE: r.v = -(a.v >= b.v); break;
    case OP_EQ: r.v = -(a.v == b.v); break;
    case OP_NE: r.v = -(a.v != b.v); break;
    case OP_LAND: r.v = -(a.v && b.v); break;
    case OP_LOR: r.v = -(a.v || b.v); break;
    }
    return r;
}

static Val eval(char **pp, int lvl) {
    Val a = primary(pp);
    for (;;) {
        char *save = *pp; int len;
        ws(pp);
        int op = binop(*pp, &len);
        if (op == OP_NONE || prec[op] <= lvl) { *pp = save; return a; }
        *pp += len;
        Val b = eval(pp, prec[op]);
        a = apply(op, a, b);
    }
}
Val expr(char **pp) {
    int sp = paren; paren = 0;
    skipws(pp);
    Val v = eval(pp, 0);
    paren = sp;
    return v;
}
int64_t const_expr(char **pp) {
    Val v = expr(pp);
    if (v.fwd) { error("expression uses a symbol that is not defined yet"); return v.undef ? 0 : v.v; }
    if (!absolute(v)) { error("constant expression expected"); return 0; }
    return v.v;
}
bool is_const(Val v) { return absolute(v) && !v.undef; }
