/* Declarations, expressions and statements: C to trees. */
#include "cc.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static Type t_void = { TY_VOID, 1, 1 }, t_char = { TY_CHAR, 1, 1 }, t_uchar = { TY_CHAR, 1, 1, true }, t_short = { TY_SHORT, 2, 2 }, t_ushort = { TY_SHORT, 2, 2, true },
    t_int = { TY_INT, 4, 2 }, t_enum = { TY_INT, 4, 2 }, t_uint = { TY_INT, 4, 2, true }, t_ll = { TY_LL, 8, 2 }, t_ull = { TY_LL, 8, 2, true }, t_bool = { TY_CHAR, 1, 1, true }, t_float = { TY_FLOAT, 4, 2 }, t_double = { TY_DOUBLE, 8, 2 };

typedef struct Tag { const char *name; Type *t; struct Tag *next; } Tag;
typedef struct Scope { Sym *syms; Tag *tags; struct Scope *up; } Scope;
static Scope *scope, *gscope;
static Sym *locals; static int32_t frame;       /* of the function being read */
static Sym *cfunc; static int nstatic;
typedef struct Lab { const char *name; int n; bool def; Tok at; struct Lab *next; } Lab;
static Lab *labs;
static struct { int brk, cont; Node *sw; } ctx;

static Node *expr(void); static Node *assign(void); static Node *cast(void);
static Type *type_name(void); static Type *declspec(int *sc); static Type *declarator(Type *t, const char **name);

/* ---- helpers ---- */
static bool is(int p) { return tk.k == T_PUNCT && tk.p == p; }
static bool accept(int p) { if (!is(p)) return false; next(); return true; }
static void expect(int p) { if (!accept(p)) { if (p < 256) die("'%c' expected before '%s'", p, tk.k == T_EOF ? "end of file" : tk.k == T_STR ? "string" : tk.s); else die("'while' expected"); } }
static Type *newt(int k, int32_t size, Type *base) { Type *t = cmalloc(sizeof *t); memset(t, 0, sizeof *t); t->k = k; t->size = size; t->align = 2; t->base = base; return t; }
static Type *ptr(Type *b) { return newt(TY_PTR, 4, b); }
static bool isint(Type *t) { return t->k == TY_CHAR || t->k == TY_SHORT || t->k == TY_INT || t->k == TY_LL; }
static bool isscalar(Type *t) { return isint(t) || isfl(t) || t->k == TY_PTR; }
static Sym *find(const char *n) { for (Scope *s = scope; s; s = s->up) for (Sym *y = s->syms; y; y = y->next) if (y->name == n) return y; return NULL; }
/* the same name with other capitals: people mix them up */
/* the header of a well-known library function, for messages. *real: it returns a number with a fraction, so that taking it for an int would give nonsense */
static const char *header_of(const char *n, bool *real) {
    static const char *const t[] = {
        "*math.h", " fabs sqrt floor ceil trunc round fmod modf frexp ldexp sin cos tan asin acos atan atan2 sinh cosh tanh exp log log10 log2 pow hypot ", "*stdlib.h", " atof strtod ",
        "stdlib.h", " malloc calloc realloc free atoi atol strtol strtoul abs labs rand srand qsort bsearch exit ", "string.h", " strlen strcpy strncpy strcat strncat strcmp strncmp strchr strrchr strstr strtok memcpy memmove memset memcmp ",
        "stdio.h", " printf sprintf snprintf fprintf puts putchar getchar fopen fclose fread fwrite fgets fputs fseek ftell ", "ctype.h", " toupper tolower isalpha isdigit isalnum isspace isupper islower ", NULL };
    char b[80]; *real = false; if (strlen(n) > 70) return NULL; sprintf(b, " %s ", n);
    for (int i = 0; t[i]; i += 2) if (strstr(t[i+1], b)) { *real = t[i][0] == '*'; return t[i] + *real; }
    return NULL;
}
static const char *twin(const char *n) { for (Scope *s = scope; s; s = s->up) for (Sym *y = s->syms; y; y = y->next) { const char *a = n, *b = y->name; while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++; if (!*a && !*b) return y->name; } return NULL; }
static Sym *addsym(const char *n, int k, Type *t) { Sym *s = cmalloc(sizeof *s); memset(s, 0, sizeof *s); s->name = n; s->k = k; s->t = t; s->next = scope->syms; scope->syms = s; return s; }
/* a pointer may go into these two, and into no other number: see -w64 */
static void add_typedef(const char *n, Type *t) {
    if (!strcmp(n, "intptr_t") || !strcmp(n, "uintptr_t")) { Type *c = cmalloc(sizeof *c); *c = *t; c->holdsptr = true; t = c; }
    addsym(n, S_TYPEDEF, t);
}
static void enter(void) { Scope *s = cmalloc(sizeof *s); memset(s, 0, sizeof *s); s->up = scope; scope = s; }
static void leave(void) { scope = scope->up; }

static Node *node(int k, Type *t, Node *a, Node *b) {
    Node *n = fmalloc(sizeof *n); memset(n, 0, sizeof *n);
    n->k = k; n->t = t; n->a = a; n->b = b; n->line = tk.line; n->file = tk.file;
    return n;
}
static Node *num(int32_t v, Type *t) { Node *n = node(N_NUM, t, NULL, NULL); n->v = v; if (t->k == TY_LL && v < 0) n->hi = -1; return n; }
static int64_t wide(Node *n) { return n->t->k == TY_LL ? (int64_t)((uint64_t)(uint32_t)n->hi << 32 | (uint32_t)n->v) : n->t->uns ? (int64_t)(uint32_t)n->v : n->v; }
static Node *num64(int64_t v, Type *t) { Node *n = num((int32_t)(uint32_t)v, t); if (t->k == TY_LL) n->hi = (int32_t)(uint32_t)((uint64_t)v >> 32); return n; }
static bool zero(Node *n) { return n->k == N_NUM && !n->v && (n->t->k != TY_LL || !n->hi); }
static Bits fval(Node *n) { return n->t->k == TY_FLOAT ? _fp_s2d((uint32_t)n->v) : isfl(n->t) ? (Bits)(uint32_t)n->hi << 32 | (uint32_t)n->v : n->t->uns ? _fp_ull2d((Bits)wide(n)) : _fp_ll2d((Bits)wide(n)); }
static Node *fnum(Bits x, Type *t) { Node *n = node(N_NUM, t, NULL, NULL); if (t->k == TY_FLOAT) x = _fp_d2s(x); n->v = (int32_t)(uint32_t)x; n->hi = (int32_t)(uint32_t)(x >> 32); return n; }
/* the common type of two numbers */
static Type *common(Type *a, Type *b) { if (isfl(a) || isfl(b)) return &t_double; if (a->k == TY_LL || b->k == TY_LL) return (a->k == TY_LL && a->uns) || (b->k == TY_LL && b->uns) ? &t_ull : &t_ll; return a->uns || b->uns ? &t_uint : &t_int; }
static int32_t trunc_to(int32_t v, Type *t) {
    if (t->k == TY_CHAR) return t->uns ? (uint8_t)v : (int8_t)v;
    if (t->k == TY_SHORT) return t->uns ? (uint16_t)v : (int16_t)v;
    return v;
}
static bool lvalue(Node *n) { return n->k == N_VAR || n->k == N_DEREF; }
static Node *addr_of(Node *n) {
    if (n->k == N_DEREF) { if (n->a->t->k == TY_PTR && n->a->t->base == n->t) return n->a; return node(N_CAST, ptr(n->t), n->a, NULL); }
    if (n->k == N_VAR) { n->s->addr = true; return node(N_ADDR, ptr(n->t), n, NULL); }
    die("this has no address"); return n;
}
static Node *deref(Node *n) { if (n->t->base->k == TY_VOID) die("a void pointer can't be followed"); return node(N_DEREF, n->t->base, n, NULL); }
/* arrays and functions become addresses, small integers become int */
static Node *bits_read(Node *n);
static Node *decay(Node *n) {
    if (n->k == N_BITS) return bits_read(n);
    if (n->t->k == TY_ARRAY) { Node *a = n->k == N_STR ? n : addr_of(n); Type *p = ptr(n->t->base); if (a->k == N_STR) { a->t = p; return a; } return node(N_CAST, p, a, NULL); }
    if (n->t->k == TY_FUNC) return addr_of(n);
    return n;
}
static Node *binary(int k, Node *a, Node *b);
static Node *castto(Node *n, Type *t) {
    if (t->k == TY_VOID) return node(N_CAST, t, n, NULL);
    if (t->isbool && isfl(n->t)) { n = binary(N_NE, n, num(0, &t_int)); return n->k == N_NUM ? num(n->v, t) : node(N_CAST, t, n, NULL); }
    if (isfl(t) && n->k == N_NUM) return fnum(fval(n), t);
    if (isfl(n->t) && n->k == N_NUM) { Bits x = fval(n); int64_t v = t->uns && !(x >> 63) && _fp_cmpg(x, (Bits)0x43e << 52) >= 0 ? (int64_t)(_fp_d2ll(_fp_sub(x, (Bits)0x43e << 52)) ^ (Bits)1 << 63) : (int64_t)_fp_d2ll(x); if (t->k == TY_LL) return num64(v, t); if (!t->uns && v != (int32_t)v) v = v < 0 ? -0x7fffffff - 1 : 0x7fffffff; return num(trunc_to((int32_t)v, t), t); }
    if (t->isbool) { if (n->t->isbool) return n; if (n->k == N_NUM) return num(!zero(n), t); Node *c = node(N_NE, &t_int, n, num(0, n->t->k == TY_LL ? n->t : &t_int)); return node(N_CAST, t, c, NULL); }
    if (n->k == N_NUM) return t->k == TY_LL ? num64(wide(n), t) : num(trunc_to(n->v, t), t);
    if (n->t->k == t->k && n->t->uns == t->uns && t->k != TY_PTR) return n;
    return node(N_CAST, t, n, NULL);
}
static Node *promote(Node *n) { n = decay(n); if (n->t->k == TY_CHAR || n->t->k == TY_SHORT) { if (n->k == N_NUM) return num(n->v, &t_int); return node(N_CAST, &t_int, n, NULL); } return n; }
static Node *cond_of(Node *n) { n = decay(n); if (!isscalar(n->t)) die("a number or pointer is needed here"); return isfl(n->t) ? binary(N_NE, n, num(0, &t_int)) : n; }

static Node *binary(int k, Node *a, Node *b);
static Node *scale(Node *i, int32_t sz) { return sz == 1 ? i : binary(N_MUL, i, num(sz, &t_int)); }
static Node *binary(int k, Node *a, Node *b) {
    a = promote(a); b = promote(b); Type *t = common(a->t, b->t);
    bool ap = a->t->k == TY_PTR, bp = b->t->k == TY_PTR, cmp = k >= N_EQ && k <= N_GE;
    if (!isscalar(a->t) || !isscalar(b->t)) die("this operator needs numbers or pointers");
    if (isfl(a->t) || isfl(b->t)) {             /* always as doubles */
        if (ap || bp) die("a pointer and a fraction do not go together");
        if (!cmp && k != N_ADD && k != N_SUB && k != N_MUL && k != N_DIV) die("this operator needs whole numbers");
        a = castto(a, &t_double); b = castto(b, &t_double);
        if (a->k == N_NUM && b->k == N_NUM) {
            Bits x = fval(a), y = fval(b);
            switch (k) { case N_ADD: return fnum(_fp_add(x, y), t); case N_SUB: return fnum(_fp_sub(x, y), t); case N_MUL: return fnum(_fp_mul(x, y), t); case N_DIV: return fnum(_fp_div(x, y), t);
            case N_EQ: return num(!_fp_cmpl(x, y), &t_int); case N_NE: return num(_fp_cmpl(x, y) != 0, &t_int); case N_LT: return num(_fp_cmpl(x, y) < 0, &t_int); case N_LE: return num(_fp_cmpl(x, y) <= 0, &t_int); case N_GT: return num(_fp_cmpg(x, y) > 0, &t_int); default: return num(_fp_cmpg(x, y) >= 0, &t_int); }
        }
        return node(k, cmp ? &t_int : t, a, b);
    }
    if (ap || bp) {
        if (a->t->k == TY_LL) a = castto(a, &t_int);
        if (b->t->k == TY_LL) b = castto(b, &t_int);
        if (k == N_ADD && ap != bp) {
            if (bp) { Node *x = a; a = b; b = x; }
            if (!a->t->base->size || a->t->base->open) die("the size of what the pointer points to is not known");
            b = scale(b, a->t->base->size);
            if (b->k == N_NUM && a->k == N_ADD && a->b->k == N_NUM) { a->b = num(a->b->v + b->v, &t_int); return a; }
            if (b->k == N_NUM && !b->v) return a;
            if (b->k == N_NUM && a->k == N_CAST && a->a->k == N_NUM && a->a->t->k != TY_LL) a = num(a->a->v, a->t);
            if (b->k == N_NUM && a->k == N_NUM) return num(a->v + b->v, a->t);
            return node(N_ADD, a->t, a, b);
        }
        if (k == N_SUB && ap && !bp) { b = scale(b, a->t->base->size); if (b->k == N_NUM) return node(N_ADD, a->t, a, num(-b->v, &t_int)); return node(N_SUB, a->t, a, b); }
        if (k == N_SUB && ap && bp) { Node *d = node(N_SUB, &t_int, a, b); return a->t->base->size == 1 ? d : binary(N_DIV, d, num(a->t->base->size, &t_int)); }
        if (!cmp) die("illegal operation on a pointer");
        t = &t_uint;
    }
    if (k == N_SHL || k == N_SHR) t = a->t;
    if (t->k == TY_LL && !ap && !bp) {          /* both sides wide, the shift count too */
        a = castto(a, t); b = castto(b, t);
        if (a->k == N_NUM && b->k == N_NUM && k != N_DIV && k != N_MOD) {
            int64_t x = wide(a), y = wide(b), z = 0; uint64_t ux = (uint64_t)x, uy = (uint64_t)y; bool u = t->uns, c = false;
            switch (k) {
            case N_ADD: z = (int64_t)(ux + uy); break; case N_SUB: z = (int64_t)(ux - uy); break; case N_MUL: z = (int64_t)(ux * uy); break;
            case N_AND: z = x & y; break; case N_OR: z = x | y; break; case N_XOR: z = x ^ y; break; case N_SHL: z = (int64_t)(ux << (int)(y & 63)); break; case N_SHR: z = u ? (int64_t)(ux >> (int)(y & 63)) : x >> (int)(y & 63); break;
            case N_EQ: c = x == y; break; case N_NE: c = x != y; break; case N_LT: c = u ? ux < uy : x < y; break; case N_LE: c = u ? ux <= uy : x <= y; break; case N_GT: c = u ? ux > uy : x > y; break; case N_GE: c = u ? ux >= uy : x >= y; break;
            }
            return cmp ? num(c, &t_int) : num64(z, t);
        }
        if (zero(b) && (k == N_DIV || k == N_MOD)) die("division by zero");
        Node *w = node(k, cmp ? &t_int : t, a, b); w->op = t->uns; return w;
    }
    if (b->t->k == TY_LL) b = castto(b, &t_int);
    if (a->k == N_NUM && b->k == N_NUM) {
        int32_t x = a->v, y = b->v, r = 0; uint32_t ux = (uint32_t)x, uy = (uint32_t)y; bool u = t->uns;
        if ((k == N_DIV || k == N_MOD) && !y) die("division by zero");
        switch (k) {
        case N_ADD: r = (int32_t)(ux + uy); break; case N_SUB: r = (int32_t)(ux - uy); break; case N_MUL: r = (int32_t)(ux * uy); break;
        case N_DIV: r = u ? (int32_t)(ux / uy) : y == -1 ? (int32_t)(0 - ux) : x / y; break; case N_MOD: r = u ? (int32_t)(ux % uy) : y == -1 ? 0 : x % y; break;
        case N_AND: r = x & y; break; case N_OR: r = x | y; break; case N_XOR: r = x ^ y; break;
        case N_SHL: r = (int32_t)(ux << (y & 31)); break; case N_SHR: r = u ? (int32_t)(ux >> (y & 31)) : x >> (y & 31); break;
        case N_EQ: r = x == y; break; case N_NE: r = x != y; break; case N_LT: r = u ? ux < uy : x < y; break; case N_LE: r = u ? ux <= uy : x <= y; break; case N_GT: r = u ? ux > uy : x > y; break; case N_GE: r = u ? ux >= uy : x >= y; break;
        }
        return num(r, cmp ? &t_int : t);
    }
    if (a->k == N_NUM && (k == N_ADD || k == N_MUL || k == N_AND || k == N_OR || k == N_XOR || k == N_EQ || k == N_NE)) { Node *x = a; a = b; b = x; }
    if (b->k == N_NUM) {
        if (!b->v && (k == N_ADD || k == N_SUB || k == N_OR || k == N_XOR || k == N_SHL || k == N_SHR)) return castto(a, t);
        if (b->v == 1 && (k == N_MUL || k == N_DIV)) return castto(a, t);
        if (k == N_SUB && !cmp) { k = N_ADD; b = num(-b->v, &t_int); }
    }
    Node *n = node(k, cmp ? &t_int : t, a, b); n->op = t->uns;  /* op: compare or divide unsigned */
    return n;
}

/* checks and converts a value that is stored in, passed as or returned as type t */
static Node *convert(Node *n, Type *t, const char *what) {
    n = decay(n);
    if (t->k == TY_STRUCT) { if (n->t != t) die("%s: the structure types differ", what); return n; }
    if (!isscalar(n->t)) die("%s: a value is needed", what);
    if ((t->k == TY_PTR && isfl(n->t)) || (isfl(t) && n->t->k == TY_PTR)) die("%s: a pointer and a fraction do not go together", what);
    if (t->k == TY_PTR && n->t->k == TY_PTR) {
        Type *a = t->base, *b = n->t->base;
        if (a->k != TY_VOID && b->k != TY_VOID && (a->k != b->k || (a->k == TY_STRUCT && a != b))) cwarn("%s: the pointer types differ", what);
    } else if (t->k == TY_PTR && !(n->k == N_NUM && !n->v)) cwarn("%s: a number is used as a pointer", what);
    else if (t->k != TY_PTR && n->t->k == TY_PTR) cwarn("%s: a pointer is used as a number", what);
    return castto(n, t);
}

/* ---- expressions ---- */
static Node *var(Sym *s) { Node *n = node(N_VAR, s->t, NULL, NULL); n->s = s; return n; }
static Sym *temp(Type *t) { Sym *s = cmalloc(sizeof *s); memset(s, 0, sizeof *s); s->name = "temp"; s->k = S_LOCAL; s->t = t; s->addr = true; s->link = locals; locals = s; frame += (t->size + 1) & ~1; s->v = -frame; return s; }

/* a changed by k with b, where fractions are involved: written out as a = a k b, the address worked out once */
static Node *through(Node *a, Node **pre) { *pre = NULL; if (a->k == N_VAR) return a; Sym *s = temp(ptr(a->t)); s->addr = false; *pre = node(N_ASSIGN, s->t, var(s), addr_of(a)); return deref(var(s)); }
static Node *change(Node *a, int k, Node *b, bool post) {
    Node *pre, *l = through(a, &pre), *r;
    if (post) { Sym *o = temp(a->t); o->addr = false; r = node(N_COMMA, a->t, node(N_ASSIGN, a->t, var(o), l), node(N_COMMA, a->t, node(N_ASSIGN, a->t, l, castto(binary(k, var(o), b), a->t)), var(o))); }
    else r = node(N_ASSIGN, a->t, l, castto(binary(k, l, b), a->t));
    return pre ? node(N_COMMA, a->t, pre, r) : r;
}
/* bit fields: read and written with masks */
static Node *bits_read(Node *n) {
    int w = n->hi, up = n->v; Node *x = castto(n->a, &t_uint);
    if (n->t->uns) return castto(binary(N_AND, binary(N_SHR, x, num(up, &t_int)), num(w == 32 ? -1 : (int32_t)(((uint32_t)1 << w) - 1), &t_uint)), w < 32 ? &t_int : &t_uint);
    return binary(N_SHR, castto(binary(N_SHL, x, num(32 - up - w, &t_int)), &t_int), num(32 - w, &t_int));
}
static bool still(Node *n) { return n->k == N_VAR || n->k == N_NUM || n->k == N_ADDR || ((n->k == N_CAST || n->k == N_DEREF) && still(n->a)) || (n->k == N_ADD && still(n->a) && still(n->b)); }        /* the same each time */
static Node *bits_set(Node *n, Node *v) {
    int w = n->hi, up = n->v; uint32_t m = w == 32 ? 0xffffffff : ((uint32_t)1 << w) - 1; Node *pre = NULL, *l = still(n->a) ? n->a : through(n->a, &pre), *r;
    if (n->t->isbool) v = castto(v, n->t);
    v = binary(N_SHL, binary(N_AND, castto(v, &t_uint), num((int32_t)m, &t_uint)), num(up, &t_int));
    r = node(N_ASSIGN, l->t, l, castto(binary(N_OR, binary(N_AND, castto(l, &t_uint), num((int32_t)~(m << up), &t_uint)), v), l->t));      /* the new value is worked out before the old one is read: it may change its neighbours */
    if (pre) r = node(N_COMMA, l->t, pre, r);
    Node *f = node(N_BITS, n->t, l, NULL); f->v = up; f->hi = w; f = bits_read(f); return node(N_COMMA, f->t, r, f);
}
static Node *call(Node *f) {
    Type *ft = f->t->k == TY_PTR ? f->t->base : f->t; Node *args = NULL; int n = 0;
    if (ft->k != TY_FUNC) die("this is not a function");
    Param *p = ft->par; const char *nm = f->k == N_VAR ? f->s->name : "function";
    if (!accept(')')) {
        do {
            Node *a = assign(); n++;
            if (p) { a = convert(a, p->t, "argument"); p = p->next; }
            else if (!ft->vararg && !ft->old) die("too many arguments for %s", nm);
            else { a = promote(a); if (a->t->k == TY_FLOAT) a = castto(a, &t_double); }
            Node *l = node(N_NOP, a->t, a, NULL); l->next = args; args = l;     /* last argument first, as they are pushed */
        } while (accept(','));
        expect(')');
    }
    if (p) die("not enough arguments for %s", nm);
    Node *c = node(N_CALL, ft->base, f, args); c->op = n;
    if (ft->base->k == TY_STRUCT) c->s = temp(ft->base);
    return c;
}
static Node *member(Node *n, bool arrow) {
    if (arrow) { n = decay(n); if (n->t->k != TY_PTR || n->t->base->k != TY_STRUCT) die("a structure pointer is needed before ->"); n = deref(n); }
    if (n->t->k != TY_STRUCT) die("a structure is needed before .");
    if (tk.k != T_ID) die("member name expected");
    if (n->t->open) die("the structure is not defined yet");
    for (Member *m = n->t->mem; m; m = m->next) if (m->name == tk.s) {
        next();
        if (m->bits) { Member u = *m; u.t = m->unit; u.bits = 0; Node *x = n->k == N_CALL ? node(N_CAST, ptr(n->t), n, NULL) : addr_of(n); x = node(N_CAST, ptr(u.t), x, NULL); if (m->off) x = node(N_ADD, x->t, x, num(m->off, &t_int)); x = node(N_BITS, m->t, node(N_DEREF, u.t, x, NULL), NULL); x->v = m->shift; x->hi = m->bits; return x; }
        Node *a = n->k == N_CALL ? node(N_CAST, ptr(n->t), n, NULL) : addr_of(n); if (a->k == N_CAST && a->a->k == N_NUM && a->a->t->k != TY_LL) a = a->a;
        if (a->k == N_NUM) return node(N_DEREF, m->t, num(a->v + m->off, ptr(m->t)), NULL);      /* offsetof */
        a = node(N_CAST, ptr(m->t), a, NULL);
        if (m->off) { if (a->a->k == N_ADD && a->a->b->k == N_NUM) a = node(N_ADD, a->t, a->a->a, num(a->a->b->v + m->off, &t_int)); else a = node(N_ADD, a->t, a, num(m->off, &t_int)); }
        return node(N_DEREF, m->t, a, NULL);
    }
    die("there is no member %s", tk.s); return n;
}
static Node *postfix_of(Node *n);
static Node *postfix(void) {
    Node *n;
    if (tk.k == T_NUM && tk.fl) { n = node(N_NUM, tk.fl == 2 ? &t_float : &t_double, NULL, NULL); n->v = tk.v; n->hi = tk.hi; next(); }
    else if (tk.k == T_NUM) { n = num(tk.v, tk.ll ? (tk.uns ? &t_ull : &t_ll) : tk.uns ? &t_uint : &t_int); n->hi = tk.hi; next(); }
    else if (tk.k == T_STR) { Type *t = newt(TY_ARRAY, tk.len + 1, &t_char); t->align = 1; n = node(N_STR, t, NULL, NULL); n->str = tk.s; n->v = tk.len; next(); }
    else if (accept('(')) { n = expr(); expect(')'); }
    else if (tk.k == T_ID) {
        const char *id = tk.s; Sym *s = find(id); next();
        if (!s) {
            const char *t = twin(id);
            if (!is('(')) { if (t) die("%s is not declared. Did you mean %s? Capitals count", id, t); if (!strncmp(id, "frm_", 4)) die("%s is not declared: the project has no form called %s", id, id + 4); die("%s is not declared", id); }
            { bool real; const char *h = header_of(id, &real); if (h && real) die("%s needs #include <%s>", id, h); if (h) cwarn("%s needs #include <%s>", id, h);
            else if (t) cwarn("%s is not declared. Did you mean %s? Capitals count", id, t); else cwarn("%s is not declared: taken as a function returning int", id); }
            Type *ft = newt(TY_FUNC, 1, &t_int); ft->old = true; Scope *sv = scope; scope = gscope; s = addsym(id, S_FUNC, ft); scope = sv; char b[200]; snprintf(b, sizeof b, "_%s", id); s->lab = intern(b, (int)strlen(b));
        }
        if (s->k == S_TYPEDEF) die("%s is a type", id);
        n = s->k == S_ENUMC ? num(s->v, &t_int) : var(s);
    } else { die("expression expected before '%s'", tk.k == T_EOF ? "end of file" : tk.s); return NULL; }
    return postfix_of(n);
}
static Node *postfix_of(Node *n) {              /* what follows a value */
    for (;;) {
        if (accept('[')) { Node *i = expr(); expect(']'); n = binary(N_ADD, n, i); if (n->t->k != TY_PTR) die("this is not an array"); n = deref(n); }
        else if (accept('(')) n = call(n);
        else if (accept('.')) n = member(n, false);
        else if (accept(P_ARROW)) n = member(n, true);
        else if (n->k == N_BITS && (is(P_INC) || is(P_DEC))) { int k = is(P_INC) ? N_ADD : N_SUB; next(); n = binary(k == N_ADD ? N_SUB : N_ADD, bits_set(n, binary(k, n, num(1, &t_int))), num(1, &t_int)); }
        else if (is(P_INC) || is(P_DEC)) {
            if (!lvalue(n) || !isscalar(n->t)) die("this can't be changed");
            if (isfl(n->t)) { n = change(n, is(P_INC) ? N_ADD : N_SUB, num(1, &t_int), true); next(); continue; }
            Node *r = node(N_POSTINC, n->t, n, NULL); r->v = (n->t->k == TY_PTR ? n->t->base->size : 1) * (is(P_INC) ? 1 : -1); n = r; next();
        } else return n;
    }
}
static bool is_type(void) {
    if (tk.k == T_ID) { Sym *s = find(tk.s); return s && s->k == S_TYPEDEF; }
    if (tk.k != T_PUNCT) return false;
    switch (tk.p) { case K_CHAR: case K_CONST: case K_DOUBLE: case K_ENUM: case K_FLOAT: case K_INT: case K_LONG: case K_SHORT: case K_SIGNED: case K_STRUCT: case K_UNION: case K_UNSIGNED: case K_VOID: case K_VOLATILE: case K_BOOL: return true; }
    return false;
}
static Node *unary(void) {
    if (accept('-')) { Node *n = promote(cast()); if (isfl(n->t)) return n->k == N_NUM ? fnum(fval(n) ^ (Bits)1 << 63, n->t) : node(N_NEG, n->t, n, NULL); if (!isint(n->t)) die("a number is needed after -"); return n->k == N_NUM ? num64((int64_t)(0 - (uint64_t)wide(n)), n->t) : node(N_NEG, n->t, n, NULL); }
    if (accept('+')) return promote(cast());
    if (accept('~')) { Node *n = promote(cast()); if (!isint(n->t)) die("a number is needed after ~"); return n->k == N_NUM ? num64(~wide(n), n->t) : node(N_NOT, n->t, n, NULL); }
    if (accept('!')) { Node *n = cond_of(cast()); return n->k == N_NUM ? num(zero(n), &t_int) : node(N_LNOT, &t_int, n, NULL); }
    if (accept('*')) { Node *n = decay(cast()); if (n->t->k != TY_PTR) die("a pointer is needed after *"); return n->t->base->k == TY_FUNC ? n : deref(n); }
    if (accept('&')) { Node *n = cast(); return addr_of(n); }
    if (is(P_INC) || is(P_DEC)) {
        int s = is(P_INC) ? 1 : -1; next(); Node *n = unary(); if (n->k == N_BITS) return bits_set(n, binary(N_ADD, n, num(s, &t_int))); if (!lvalue(n) || !isscalar(n->t)) die("this can't be changed");
        if (isfl(n->t)) return change(n, s > 0 ? N_ADD : N_SUB, num(1, &t_int), false);
        Node *r = node(N_PREINC, n->t, n, NULL); r->v = s * (n->t->k == TY_PTR ? n->t->base->size : 1); return r;
    }
    if (accept(K_SIZEOF)) {
        Type *t;
        if (is('(')) { next(); if (is_type()) { t = type_name(); expect(')'); } else { Node *n = expr(); expect(')'); t = postfix_of(n)->t; } }
        else t = unary()->t;
        if (t->open || t->k == TY_FUNC || (t->k == TY_ARRAY && !t->size)) die("the size is not known");
        return num(t->size, &t_uint);
    }
    return postfix();
}
static Node *cast(void) {
    if (is('(')) {
        next();
        if (is_type()) {
            Type *t = type_name(); expect(')'); Node *n = decay(cast());
            if (t->k == TY_STRUCT && n->t == t) return n;
            if (t->k != TY_VOID && (!isscalar(t) || !isscalar(n->t))) die("illegal cast");
            if (O_w64 && !inc_only_library && n->t->k == TY_PTR && (t->k == TY_CHAR || t->k == TY_SHORT || t->k == TY_INT) && !t->holdsptr && !t->isbool)
                cwarn("a pointer is stored in a long or int. In a native program it has 64 bits: use intptr_t");
            return castto(n, t);
        }
        /* a bracketed expression: carry on as postfix would */
        Node *n = expr(); expect(')');
        for (;;) {
            if (accept('[')) { Node *i = expr(); expect(']'); n = binary(N_ADD, n, i); if (n->t->k != TY_PTR) die("this is not an array"); n = deref(n); }
            else if (accept('(')) n = call(n);
            else if (accept('.')) n = member(n, false);
            else if (accept(P_ARROW)) n = member(n, true);
            else if (is(P_INC) || is(P_DEC)) { if (!lvalue(n) || !isscalar(n->t)) die("this can't be changed"); if (isfl(n->t)) { n = change(n, is(P_INC) ? N_ADD : N_SUB, num(1, &t_int), true); next(); continue; } Node *r = node(N_POSTINC, n->t, n, NULL); r->v = (n->t->k == TY_PTR ? n->t->base->size : 1) * (is(P_INC) ? 1 : -1); n = r; next(); }
            else return n;
        }
    }
    return unary();
}
static int binlevel(int *op) {
    static const struct { int p, l, k; } t[] = { {'*',10,N_MUL},{'/',10,N_DIV},{'%',10,N_MOD},{'+',9,N_ADD},{'-',9,N_SUB},{P_SHL,8,N_SHL},{P_SHR,8,N_SHR},{'<',7,N_LT},{'>',7,N_GT},{P_LE,7,N_LE},{P_GE,7,N_GE},
        {P_EQ,6,N_EQ},{P_NE,6,N_NE},{'&',5,N_AND},{'^',4,N_XOR},{'|',3,N_OR},{P_ANDAND,2,N_LAND},{P_OROR,1,N_LOR} };
    if (tk.k == T_PUNCT) for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (t[i].p == tk.p) { *op = t[i].k; return t[i].l; }
    return 0;
}
static Node *bin(int lvl) {
    Node *a = cast(); int k = 0, l;
    while ((l = binlevel(&k)) > lvl) {
        next(); Node *b = bin(l);
        if (k == N_LAND || k == N_LOR) {
            a = cond_of(a); b = cond_of(b);
            if (a->k == N_NUM) { if (!zero(a) == (k == N_LOR)) a = num(k == N_LOR, &t_int); else a = b->k == N_NUM ? num(!zero(b), &t_int) : castto(castto(b, &t_bool), &t_int); }
            else a = node(k, &t_int, a, b);
        } else a = binary(k, a, b);
    }
    return a;
}
static Node *ternary(void) {
    Node *c = bin(0);
    if (!accept('?')) return c;
    c = cond_of(c); Node *a = expr(); expect(':'); Node *b = ternary(); Type *t;
    if (a->t->k == TY_VOID || b->t->k == TY_VOID) t = &t_void;
    else {
        a = promote(a); b = promote(b);
        if (a->t->k == TY_STRUCT) { if (a->t != b->t) die("the two sides of ?: differ"); t = a->t; }
        else if (a->t->k == TY_PTR) { t = b->t->k == TY_PTR && a->t->base->k == TY_VOID ? b->t : a->t; b = convert(b, t, "?:"); }
        else if (b->t->k == TY_PTR) { t = b->t; a = convert(a, t, "?:"); }
        else { t = common(a->t, b->t); a = castto(a, t); b = castto(b, t); }
    }
    if (c->k == N_NUM) return zero(c) ? b : a;
    Node *n = node(N_COND, t, c, a); n->c = b; return n;
}
static Node *assign(void) {
    static const int ops[] = { N_ADD, N_SUB, N_MUL, N_DIV, N_MOD, N_AND, N_OR, N_XOR, N_SHL, N_SHR };
    Node *a = ternary();
    if (a->k == N_BITS && is('=')) { next(); Node *v = decay(assign()); if (!isscalar(v->t)) die("a number is needed here"); return bits_set(a, castto(v, v->t->k == TY_LL || isfl(v->t) ? &t_int : v->t)); }
    if (a->k == N_BITS && tk.k == T_PUNCT && tk.p >= P_ADDA && tk.p <= P_SHRA) { int k = ops[tk.p - P_ADDA]; next(); return bits_set(a, castto(binary(k, a, assign()), &t_int)); }
    if (is('=')) {
        if (!lvalue(a) || a->t->k == TY_ARRAY || a->t->k == TY_FUNC) die("this can't be assigned to");
        next(); return node(N_ASSIGN, a->t, a, convert(assign(), a->t, "assignment"));
    }
    if (tk.k == T_PUNCT && tk.p >= P_ADDA && tk.p <= P_SHRA) {
        int k = ops[tk.p - P_ADDA]; if (!lvalue(a) || !isscalar(a->t)) die("this can't be assigned to");
        next(); Node *b = promote(assign()); if ((isfl(a->t) || isfl(b->t)) && a->t->k != TY_PTR && isscalar(b->t)) return change(a, k, b, false); if (!isint(b->t)) die("a number is needed here");
        if (a->t->k == TY_PTR) { if (k != N_ADD && k != N_SUB) die("illegal operation on a pointer"); b = castto(b, &t_int); b = scale(b, a->t->base->size); }
        if (a->t->isbool) return node(N_ASSIGN, a->t, a, castto(binary(k, a, b), a->t));        /* (its address must have no side effects) */
        if (k == N_SHL || k == N_SHR) b = castto(b, a->t->k == TY_LL ? &t_ll : &t_int);
        else if (a->t->k == TY_LL || b->t->k == TY_LL) b = castto(b, common(promote(a)->t, b->t));
        if (b->k == N_NUM && k == N_SUB && b->t->k != TY_LL) { k = N_ADD; b = num(-b->v, &t_int); }
        if (zero(b) && (k == N_DIV || k == N_MOD)) die("division by zero");
        Node *n = node(N_OPASSIGN, a->t, a, b); n->op = k;
        n->v = (b->t->k == TY_LL && b->t->uns) || (a->t->k >= TY_INT && a->t->uns) || (b->t->uns && k != N_SHR && k != N_SHL) || a->t->k == TY_PTR;     /* worked out unsigned? */
        return n;
    }
    return a;
}
static Node *expr(void) { Node *a = assign(); while (accept(',')) { Node *b = decay(assign()); a = node(N_COMMA, b->t, a, b); } return a; }
static int32_t const_int(void) { Node *n = ternary(); if (n->k != N_NUM || isfl(n->t)) die("a whole constant is needed here"); return n->v; }

/* ---- types ---- */
static Type *struct_spec(bool un) {
    const char *tag = NULL; Type *t = NULL;
    if (tk.k == T_ID) { tag = tk.s; next(); }
    if (tag) for (Scope *s = scope; s && !t; s = is('{') ? NULL : s->up) for (Tag *g = s->tags; g; g = g->next) if (g->name == tag) { t = g->t; break; }
    if (!t) {
        t = newt(TY_STRUCT, 0, NULL); t->open = true; t->isunion = un; t->tag = tag;
        if (tag) { Tag *g = cmalloc(sizeof *g); g->name = tag; g->t = t; Scope *s = is('{') || is(';') ? scope : scope; g->next = s->tags; s->tags = g; }
    }
    if (!accept('{')) { if (!tag) die("structure name or { expected"); return t; }
    if (!t->open) die("structure %s is already defined", tag ? tag : "");
    Member **e = &t->mem; int32_t off = 0, max = 0; int used = 0; Type *unit = NULL; int32_t uoff = 0;      /* unit: the number that takes bit fields now, and how many it has */
    while (!accept('}')) {
        Type *b = declspec(NULL);
        if (is(';') && b->k == TY_STRUCT) {                         /* nameless inner struct or union: its members are ours */
            if (!un) off = (off + 1) & ~1;
            for (Member *m = b->mem; m; m = m->next) { Member *c = cmalloc(sizeof *c); *c = *m; c->off += un ? 0 : (int)off; c->next = NULL; *e = c; e = &c->next; }
            if (b->size > max) max = b->size;
            if (!un) off += b->size;
            unit = NULL;
        } else do {
            const char *n = NULL; Type *mt = is(':') ? b : declarator(b, &n);
            if (accept(':')) {
                int w = const_int(); if (!isint(mt) || mt->k == TY_LL || w < 0 || w > mt->size * 8 || (n && !w)) die("illegal bit field");
                if (!w) { unit = NULL; continue; }
                if (un || !unit || used + w > unit->size * 8) {
                    unit = mt->size == 1 ? &t_uchar : mt->size == 2 ? &t_ushort : &t_uint; used = 0; if (!un && mt->size > 1) off = (off + 1) & ~1; uoff = un ? 0 : off; if (!un) off += unit->size; if (unit->size > max) max = unit->size;
                }
                if (n) { Member *m = cmalloc(sizeof *m); memset(m, 0, sizeof *m); m->name = n; m->t = mt == &t_enum ? &t_uint : mt; m->off = (int)uoff; m->bits = w; m->shift = used; m->unit = unit; *e = m; e = &m->next; }
                used += w; continue;
            }
            unit = NULL; if (!n) die("member name expected");
            if (mt->k == TY_ARRAY && mt->open && !un && is(';')) { mt = newt(TY_ARRAY, 0, mt->base); mt->align = mt->base->align; }            /* as many as there is memory for */
            if (mt->open || mt->k == TY_FUNC || mt->k == TY_VOID) die("member %s has no size", n);
            Member *m = cmalloc(sizeof *m); memset(m, 0, sizeof *m); m->name = n; m->t = mt;
            if (!un && mt->align > 1) off = (off + 1) & ~1;
            m->off = un ? 0 : (int)off; if (!un) off += mt->size; if (mt->size > max) max = mt->size;
            *e = m; e = &m->next;
        } while (accept(','));
        expect(';');
    }
    t->size = ((un ? max : off) + 1) & ~1; t->open = false; return t;
}
static Type *enum_spec(void) {
    if (tk.k == T_ID) next();
    if (accept('{')) {
        int32_t v = 0;
        while (!is('}')) { if (tk.k != T_ID) die("name expected"); const char *n = tk.s; next(); if (accept('=')) v = const_int(); addsym(n, S_ENUMC, &t_int)->v = v++; if (!accept(',')) break; }
        expect('}');
    }
    return &t_enum;
}
static Type *declspec(int *sc) {                /* sc: 0 none, or K_STATIC, K_EXTERN, K_TYPEDEF */
    Type *t = NULL; bool u = false, s = false, i = false; int size = 0; bool any = false;
    if (sc) *sc = 0;
    for (;;) {
        if (tk.k == T_ID) { if (t || u || s || i || size) break; Sym *y = find(tk.s); if (!y || y->k != S_TYPEDEF) break; t = y->t; next(); any = true; continue; }
        if (tk.k != T_PUNCT) break;
        switch (tk.p) {
        case K_CONST: case K_VOLATILE: case K_AUTO: case K_REGISTER: case K_INLINE: next(); any = true; continue;
        case K_STATIC: case K_EXTERN: case K_TYPEDEF: if (!sc) die("%s is not allowed here", tk.s); *sc = tk.p; next(); any = true; continue;
        case K_UNSIGNED: u = true; break; case K_SIGNED: s = true; break; case K_INT: i = true; break;
        case K_CHAR: size = 1; break; case K_SHORT: size = 2; break; case K_LONG: size = size == 4 ? 8 : 4; break;
        case K_BOOL: t = &t_bool; break;
        case K_VOID: t = &t_void; break;
        case K_STRUCT: case K_UNION: { bool un = tk.p == K_UNION; next(); t = struct_spec(un); any = true; continue; }
        case K_ENUM: next(); t = enum_spec(); any = true; continue;
        case K_FLOAT: t = &t_float; break; case K_DOUBLE: t = &t_double; break;
        default: goto done;
        }
        next(); any = true;
    }
done:
    if (t == &t_double && size == 4) size = 0;  /* long double is no longer */
    if (t) { if (u || s || i || size) die("illegal combination of types"); return t; }
    if (!any) die("a type is expected before '%s'", tk.k == T_EOF ? "end of file" : tk.k == T_STR ? "string" : tk.s);
    return size == 1 ? (u ? &t_uchar : &t_char) : size == 2 ? (u ? &t_ushort : &t_short) : size == 8 ? (u ? &t_ull : &t_ll) : u ? &t_uint : &t_int;
}
/* gcc's assembler in C sources: __asm__("d0") behind a name, or __asm__ volatile ("..." : ...). It is read over */
static bool skip_asm(void) {
    int deep = 0; if (tk.k != T_ID || strcmp(tk.s, "__asm__")) return false;
    next(); accept(K_VOLATILE); if (!is('(')) die("( expected after __asm__");
    do { if (tk.k == T_EOF) die(") expected before the end of the file"); if (is('(')) deep++; if (is(')')) deep--; next(); } while (deep);
    return true;
}
static Type *suffix(Type *t) {
    if (accept('[')) {
        int32_t n = -1; if (!is(']')) { n = const_int(); if (n < 0) die("negative array size"); }
        expect(']'); Type *b = suffix(t); if (b->open || b->k == TY_FUNC || b->k == TY_VOID || (b->k == TY_ARRAY && !b->size)) die("the array's elements have no size");
        Type *a = newt(TY_ARRAY, n < 0 ? 0 : n * b->size, b); a->align = b->align; a->open = n < 0; return a;
    }
    if (accept('(')) {
        Type *f = newt(TY_FUNC, 1, NULL); Param **e = &f->par;
        if (accept(')')) f->old = true;
        else if (is(K_VOID) && peek_is(')')) { next(); next(); }
        else {
            enter();
            for (;;) {
                if (accept(P_ELL)) { f->vararg = true; break; }
                const char *n = NULL; Type *p = declarator(declspec(NULL), &n);
                if (p->k == TY_ARRAY) p = ptr(p->base); else if (p->k == TY_FUNC) p = ptr(p);
                if (p->k == TY_VOID || p->open) die("a parameter has no size");
                Param *q = cmalloc(sizeof *q); q->name = n; q->t = p; q->next = NULL; *e = q; e = &q->next;
                if (!accept(',')) break;
            }
            leave(); expect(')');
        }
        f->base = suffix(t); if (f->base->k == TY_ARRAY || f->base->k == TY_FUNC) die("a function can't return this"); return f;
    }
    return t;
}
static Type *declarator(Type *t, const char **name) {
    while (accept('*')) { t = ptr(t); while (accept(K_CONST) || accept(K_VOLATILE)) ; }
    if (is('(') && !peek_is(')')) {             /* (*name)(...) */
        next();
        if (is_type()) {                        /* no: it is the parameter list of a nameless function */
            Tok sv = tk; (void)sv; die("a name is needed here");
        }
        Type *hole = newt(TY_VOID, 1, NULL), *in = declarator(hole, name); expect(')'); Type *o = suffix(t);
        if (in == hole) return o;
        *hole = *o; return in;                  /* the outer type goes where the inner one ended */
    }
    if (tk.k == T_ID) { if (!name) die("no name is allowed here"); *name = tk.s; next(); }
    return suffix(t);
}
static Type *type_name(void) { const char *n = NULL; Type *t = declarator(declspec(NULL), &n); if (n) die("no name is allowed here"); return t; }

/* ---- initial values of globals ---- */
static void zeros(int32_t n) { if (n > 0) out("\tdcb.b\t%ld,0\n", (long)n); }
/* a constant address: label + offset */
static bool const_addr(Node *n, const char **lab, int32_t *off, int *str) {
    switch (n->k) {
    case N_NUM: *off += n->v; return true;
    case N_STR: *str = str_label(n->str, n->v); return true;
    case N_CAST: if (n->t->size != 4 || n->a->t->k == TY_LL) return false; return const_addr(n->a, lab, off, str);
    case N_ADDR: if (n->a->k == N_VAR && (n->a->s->k == S_GLOBAL || n->a->s->k == S_FUNC)) { *lab = n->a->s->lab; return true; } return false;
    case N_ADD: { if (n->b->k != N_NUM) return false; if (!const_addr(n->a, lab, off, str)) return false; *off += n->b->v; return true; }
    }
    return false;
}
static void init_value(Type *t);
/* .name = and [number] = in a list */
static Member *named(Type *t, Member *m) {
    if (!accept('.')) return m;
    if (tk.k != T_ID) die("member name expected");
    for (m = t->mem; m && m->name != tk.s; m = m->next) ;
    if (!m) die("there is no member %s", tk.s);
    next(); expect('='); return m;
}
static bool str_init(Type *t) { return t->k == TY_ARRAY && t->base->k == TY_CHAR && tk.k == T_STR; }
static void init_list(Type *t, bool brace) {    /* the inside of { }, or as many values as the type takes */
    int32_t n = 0;
    if (t->k == TY_ARRAY) {
        int32_t max = t->open ? 0x7fffffff : t->size / t->base->size;
        while (n < max && !is('}')) { if (brace && accept('[')) { int32_t k = const_int(); expect(']'); expect('='); if (k < n || k >= max) die("the elements have to be in order"); zeros((k - n) * t->base->size); n = k; } init_value(t->base); n++; if (brace || n < max) { if (!accept(',')) break; } }
        if (t->open) { t->size = n * t->base->size; t->open = false; } else zeros((max - n) * t->base->size);
    } else {
        /* the text of each member is kept apart until all are there: with names they come in any order */
        int32_t at = 0; bool first = true, mixed = false; struct { Member *m; size_t from, to; bool bits; uint32_t v; } p[100]; int k = 0; size_t base = ch->n;
        for (Member *m = t->mem; (m || (brace && is(','))) && !is('}'); m = m ? m->next : NULL) {
            if (!first && !accept(',')) break;
            if (is('}')) break;
            if (brace) m = named(t, m); if (!m) die("too many initial values"); if (k == 100) die("too many members with an initial value");
            if (m->bits) {
                bool br = accept('{'); int32_t v = const_int(); int i = 0; if (br) expect('}');
                if (m->t->isbool) v = v != 0;
                while (i < k && !(p[i].bits && p[i].m->off == m->off)) i++;
                if (i == k) { p[k].m = m; p[k].bits = true; p[k++].v = 0; }
                p[i].v |= ((uint32_t)v & (m->bits == 32 ? 0xffffffff : ((uint32_t)1 << m->bits) - 1)) << m->shift;
                mixed = true; first = false; if (t->isunion) break; continue;
            }
            p[k].bits = false; mixed |= m->off < at; p[k].m = m; if (!mixed) zeros(m->off - at); p[k].from = ch->n; init_value(m->t); p[k++].to = ch->n; at = m->off + m->t->size; first = false;
            if (t->isunion) break;
        }
        if (brace) accept(',');
        if (mixed) {
            size_t z = ch->n - base; char *s = cmalloc(z + 1); memcpy(s, ch->text + base, z); ch->n = base; at = 0;
            for (int i = 0; i < k; i++) {
                int b = -1; for (int j = 0; j < k; j++) if (p[j].m && (b < 0 || p[j].m->off < p[b].m->off)) b = j;
                if (p[b].bits) { Type *u = p[b].m->unit; zeros(p[b].m->off - at); out("\tdc.%c\t$%lx\n", u->size == 1 ? 'b' : u->size == 2 ? 'w' : 'l', (unsigned long)p[b].v); at = p[b].m->off + u->size; p[b].m = NULL; continue; }
                char *q = s + p[b].from - base; size_t n = p[b].to - p[b].from; q[n - 1] = 0;
                zeros(p[b].m->off - at); out("%s\n", q); at = p[b].m->off + p[b].m->t->size; p[b].m = NULL;
            }
        }
        zeros(t->size - at);
    }
}
static void init_value(Type *t) {
    if (str_init(t)) {
        int32_t n = tk.len + 1; if (t->open) { t->size = n; t->open = false; }
        if (tk.len > t->size) die("the string is too long");
        for (int32_t i = 0; i < tk.len; i++) out(i % 16 ? ",%d" : "\n\tdc.b\t%d", (unsigned char)tk.s[i]);
        out("\n"); zeros(t->size - tk.len); next(); return;
    }
    if (t->k == TY_ARRAY || t->k == TY_STRUCT) {
        if (accept('{')) { if (str_init(t)) { init_value(t); } else init_list(t, true); accept(','); if (!is('}')) die("too many initial values"); next(); }
        else init_list(t, false);
        return;
    }
    bool br = accept('{'); Node *n = convert(assign(), t, "initial value"); if (br) { accept(','); expect('}'); }
    if (t->k == TY_LL || isfl(t)) { if (n->k != N_NUM) die("a constant is needed here"); if (t->k == TY_FLOAT) out("\tdc.l\t$%lx\n", (unsigned long)(uint32_t)n->v); else
#ifdef SPCC86
        out("\tdc.l\t%ld,%ld\n", (long)n->v, (long)n->hi);
#else
        out("\tdc.l\t%ld,%ld\n", (long)n->hi, (long)n->v);
#endif
        return; }
    const char *lab = NULL; int32_t off = 0; int str = 0; static const char sz[] = " bw l";
    if (!const_addr(n, &lab, &off, &str)) die("a constant is needed here");
    if (lab) out("\tdc.l\t%s+%ld\n", lab, (long)off); else if (str) out("\tdc.l\tS%d_%d+%ld\n", g_fileno, str, (long)off); else out("\tdc.%c\t%ld\n", sz[t->size], (long)off);
}

/* ---- statements ---- */
static Node *stmt(void);
static Node *seq(Node *a, Node *b) { if (!a) return b; if (!b) return a; return node(N_BLOCK, &t_void, a, b); }
static Node *estmt(Node *e) { return node(N_EXPR, &t_void, e, NULL); }
#define UNKNOWN 0x40000000                      /* the size of a local array until its list has been read */
static Node *local_init(Node *lv);
static Node *local_list(Node *lv, bool brace) {
    Node *r = NULL; Type *t = lv->t; int32_t n = 0;
    if (t->k == TY_ARRAY) {
        int32_t max = t->size / t->base->size;
        while (n < max && !is('}')) { if (brace && accept('[')) { n = const_int(); expect(']'); expect('='); if (n < 0 || n >= max) die("there is no such element"); } r = seq(r, local_init(deref(binary(N_ADD, lv, num(n, &t_int))))); n++; if (brace || n < max) { if (!accept(',')) break; } }
        if (t->size == UNKNOWN) t->size = n * t->base->size;
    } else { bool first = true; for (Member *m = t->mem; (m || (brace && is(','))) && !is('}'); m = m ? m->next : NULL) {
        if (!first && !accept(',')) break;
        if (is('}')) break;
        if (brace) m = named(t, m); if (!m) die("too many initial values");
        if (m->bits) {
            Node *b = node(N_CAST, ptr(m->unit), addr_of(lv), NULL); if (m->off) b = node(N_ADD, b->t, b, num(m->off, &t_int)); b = node(N_BITS, m->t, node(N_DEREF, m->unit, b, NULL), NULL); b->v = m->shift; b->hi = m->bits;
            r = seq(r, estmt(bits_set(b, castto(decay(assign()), &t_int)))); first = false; if (t->isunion) break; continue;
        }
        Node *a = node(N_ADD, ptr(m->t), node(N_CAST, ptr(m->t), addr_of(lv), NULL), num(m->off, &t_int)); r = seq(r, local_init(node(N_DEREF, m->t, a, NULL))); first = false; if (t->isunion) break; } if (brace) accept(','); }
    return r;
}
static Node *local_init(Node *lv) {
    Type *t = lv->t;
    if (str_init(t)) { Node *r = NULL; if (tk.len > t->size) die("the string is too long"); for (int32_t i = 0; i < tk.len; i++) r = seq(r, estmt(node(N_ASSIGN, &t_char, deref(binary(N_ADD, lv, num(i, &t_int))), num((signed char)tk.s[i], &t_char)))); next(); return r; }
    if (t->k == TY_ARRAY) { if (accept('{')) { Node *r = str_init(t) ? local_init(lv) : local_list(lv, true); accept(','); if (!is('}')) die("too many initial values"); next(); return r; } return local_list(lv, false); }
    if (t->k == TY_STRUCT && accept('{')) { Node *r = local_list(lv, true); if (!is('}')) die("too many initial values"); next(); return r; }
    bool br = accept('{'); Node *n = estmt(node(N_ASSIGN, t, lv, convert(assign(), t, "initial value"))); if (br) expect('}'); return n;
}
#ifdef SPCC86
#define STATIC_LABEL "_%s__st%d"                /* a name like colours_s20 may be the program's own */
#else
#define STATIC_LABEL "_%s_s%d"
#endif
static const char *mklab(const char *fmt, const char *n, int i) { char b[260]; snprintf(b, sizeof b, fmt, n, i); return intern(b, (int)strlen(b)); }

#ifdef SPCC86
extern int g_bits;
#define SECT(s, n) (g_bits == 16 && (s)->t->k != TY_ARRAY && (s)->t->k != TY_STRUCT ? (n) + 2 : (n))         /* 16 bits: near data; gen8616.c counts on it */
#else
#define SECT(s, n) (n)
#endif
static void data_def(Sym *s, bool root) {       /* after the name; = has been taken if there is one */
    bool init = accept('=');
    if (!init) {
        if (s->t->open) die("the size of %s is not known", s->name);
        new_chunk(s->lab, SECT(s, 2), root); if (s->t->align > 1 || s->t->size > 1) out("\teven\n"); out("%s:\tds.b\t%ld\n", s->lab, (long)s->t->size); s->defined = true; return;
    }
    if (s->t->k == TY_ARRAY && s->t->open) { Type *t = cmalloc(sizeof *t); *t = *s->t; s->t = t; }      /* its own copy: the size is found here */
    new_chunk(s->lab, SECT(s, 1), root); if (s->t->align > 1) out("\teven\n"); out("%s:\n", s->lab); init_value(s->t); s->defined = true;
}
static Node *local_decl(void) {
    int sc; Type *b = declspec(&sc); Node *r = NULL;
    if (accept(';')) return NULL;
    do {
        const char *n = NULL; Type *t = declarator(b, &n); if (!n) die("name expected"); skip_asm();
        for (Sym *y = scope->syms; y; y = y->next) if (y->name == n) die("%s is already declared here", n);
        if (sc == K_TYPEDEF) { add_typedef(n, t); continue; }
        if (t->k == TY_FUNC || sc == K_EXTERN) { Sym *s = addsym(n, t->k == TY_FUNC ? S_FUNC : S_GLOBAL, t); s->lab = mklab("_%s", n, 0); continue; }
        if (sc == K_STATIC) { Sym *s = addsym(n, S_GLOBAL, t); s->lab = mklab("_%s_L%d", n, ++nstatic * 100 + g_fileno); s->isstatic = true; Chunk *sv = ch; data_def(s, false); ch = sv; continue; }
        if (t->k == TY_VOID || (t->open && t->k != TY_ARRAY)) die("%s has no size", n);
        Sym *s = addsym(n, S_LOCAL, t);
        if (t->open) { if (!is('=')) die("the size of %s is not known", n); 
            next(); Type *c = cmalloc(sizeof *c); *c = *t; c->open = false; s->t = t = c;
            if (tk.k != T_STR || t->base->k != TY_CHAR) {       /* as big as its list */
                if (!is('{')) die("give the size of %s", n);
                c->size = UNKNOWN; Node *z = node(N_ASM, t, NULL, NULL); z->s = s; s->addr = true; Node *v = local_init(var(s)); if (c->size == UNKNOWN) c->size = c->base->size;
                frame += (c->size + 1) & ~1; s->v = -frame; s->link = locals; locals = s; r = seq(r, seq(z, v)); continue;
            }
            c->size = tk.len + 1;
            frame += (t->size + 1) & ~1; s->v = -frame; s->addr = true; s->link = locals; locals = s;
            Node *z = node(N_ASSIGN, &t_char, deref(binary(N_ADD, var(s), num(tk.len, &t_int))), num(0, &t_char)); r = seq(r, seq(estmt(z), local_init(var(s)))); continue; }
        frame += (t->size + 1) & ~1; s->v = -frame; s->link = locals; locals = s; if (t->k == TY_ARRAY || t->k == TY_STRUCT) s->addr = true;
        if (accept('=')) {
            if (t->k == TY_ARRAY || (t->k == TY_STRUCT && is('{'))) { Node *z = node(N_ASM, t, NULL, NULL); z->s = s; r = seq(r, z); }     /* cleared first: str is NULL */
            r = seq(r, local_init(var(s)));
        }
    } while (accept(','));
    expect(';'); return r;
}
static Node *block(void) {
    Node *r = NULL; enter();
    while (!accept('}')) {
        if (tk.k == T_EOF) die("} expected before the end of the file");
        r = seq(r, (is_type() && !(tk.k == T_ID && peek_is(':'))) || is(K_STATIC) || is(K_EXTERN) || is(K_TYPEDEF) || is(K_REGISTER) || is(K_AUTO) ? local_decl() : stmt());
    }
    leave(); return r;
}
static Lab *label(const char *n) { for (Lab *l = labs; l; l = l->next) if (l->name == n) return l; Lab *l = cmalloc(sizeof *l); l->name = n; l->n = new_label(); l->def = false; l->at = tk; l->next = labs; labs = l; return l; }
static Node *jump(int k, int lab) { Node *n = node(k, &t_void, NULL, NULL); n->lab = lab; return n; }
static Node *loop_body(int *brk, int *cont) { int b = ctx.brk, c = ctx.cont; *brk = ctx.brk = new_label(); *cont = ctx.cont = new_label(); Node *s = stmt(); ctx.brk = b; ctx.cont = c; return s; }

static Node *stmt1(void) {
    Node *n; int brk, cont;
    if (skip_asm()) { cwarn("the assembler of gcc is left out here"); accept(';'); return NULL; }
    if (accept('{')) return block();
    if (accept(';')) return NULL;
    if (tk.k == T_ID && peek_is(':')) { Lab *l = label(tk.s); if (l->def) die("label %s is already defined", tk.s); l->def = true; next(); next(); return seq(jump(N_LABEL, l->n), is('}') ? NULL : stmt()); }
    if (tk.k == T_PUNCT) switch (tk.p) {
    case K_IF: { next(); expect('('); Node *c = cond_of(expr()); expect(')'); n = node(N_IF, &t_void, c, stmt()); if (accept(K_ELSE)) n->c = stmt(); return n; }
    case K_WHILE: { next(); expect('('); Node *c = cond_of(expr()); expect(')'); n = node(N_LOOP, &t_void, c, NULL); n->b = loop_body(&brk, &cont); n->lab = brk; n->v = cont; return n; }
    case K_DO: { next(); n = node(N_DO, &t_void, NULL, NULL); n->b = loop_body(&brk, &cont); n->lab = brk; n->v = cont; expect(K_WHILE); expect('('); n->a = cond_of(expr()); expect(')'); expect(';'); return n; }
    case K_FOR: {
        next(); expect('('); enter(); Node *i = NULL, *c = NULL, *s = NULL;
        if (is_type()) i = local_decl(); else if (!accept(';')) { i = estmt(expr()); expect(';'); }
        if (!is(';')) c = cond_of(expr());
        expect(';'); if (!is(')')) s = estmt(expr());
        expect(')'); n = node(N_LOOP, &t_void, c, NULL); n->b = loop_body(&brk, &cont); n->c = s; n->lab = brk; n->v = cont; leave(); return seq(i, n); }
    case K_SWITCH: {
        next(); expect('('); Node *c = promote(expr()); expect(')'); if (!isint(c->t)) die("switch needs a number"); c = castto(c, c->t->k == TY_LL ? &t_int : c->t);
        n = node(N_SWITCH, &t_void, c, NULL); Node *sw = ctx.sw; int b = ctx.brk; ctx.sw = n; n->lab = ctx.brk = new_label(); n->b = stmt(); ctx.sw = sw; ctx.brk = b; return n; }
    case K_CASE: case K_DEFAULT: {
        bool def = tk.p == K_DEFAULT; if (!ctx.sw) die("%s outside a switch", tk.s); next();
        n = jump(N_CASE, new_label()); if (def) { if (ctx.sw->op) die("two defaults"); ctx.sw->op = n->lab; } else { n->v = const_int(); for (Node *q = ctx.sw->d; q; q = q->d) if (q->v == n->v) die("case %ld is there twice", (long)n->v); n->d = ctx.sw->d; ctx.sw->d = n; }
        expect(':'); return seq(n, is('}') ? NULL : stmt()); }
    case K_BREAK: if (!ctx.brk) die("break outside a loop or switch"); next(); expect(';'); return jump(N_GOTO, ctx.brk);
    case K_CONTINUE: if (!ctx.cont) die("continue outside a loop"); next(); expect(';'); return jump(N_GOTO, ctx.cont);
    case K_GOTO: { next(); if (tk.k != T_ID) die("label expected"); Lab *l = label(tk.s); next(); expect(';'); return jump(N_GOTO, l->n); }
    case K_RETURN: {
        next(); Type *t = cfunc->t->base; n = node(N_RETURN, t, NULL, NULL);
        if (!is(';')) { if (t->k == TY_VOID) die("this function returns nothing"); n->a = convert(expr(), t, "return"); } else if (t->k != TY_VOID) cwarn("return without a value");
        expect(';'); return n; }
    case K_ASM: { next(); expect('('); if (tk.k != T_STR) die("asm needs a string"); n = node(N_ASM, &t_void, NULL, NULL); n->str = tk.s; next(); expect(')'); expect(';'); return n; }
    }
    n = estmt(expr()); expect(';'); return n;
}
static Node *stmt(void) { int l = tk.line; const char *f = tk.file; Node *n = stmt1(); if (n) { n->line = l; n->file = f; } return n; }

/* ---- the whole file ---- */
static void function(Sym *s, Type *t) {
    s->t = t; s->defined = true; cfunc = s; locals = NULL; frame = 0; labs = NULL; memset(&ctx, 0, sizeof ctx);
    enter(); int32_t off = t->base->k == TY_STRUCT ? 12 : 8; Sym *pars = NULL, **pe = &pars;
    for (Param *p = t->par; p; p = p->next) {
        if (!p->name) die("a parameter has no name");
        Sym *y = addsym(p->name, S_PARAM, p->t); int32_t z = p->t->size;
#ifdef SPCC86
        y->v = off; if (p->t->k == TY_STRUCT) z = (z + 3) & ~3;      /* the low part comes first */
#else
        y->v = p->t->k == TY_CHAR ? off + 3 : p->t->k == TY_SHORT ? off + 2 : off;      /* small ones are pushed as longs */
#endif
        if (p->t->k == TY_STRUCT) y->addr = true;
        off += p->t->k == TY_STRUCT ? (z + 1) & ~1 : z == 8 ? 8 : 4; *pe = y; pe = &y->link;
    }
    *pe = NULL; if (pars) { Sym *q = pars; while (q->link) q = q->link; q->link = NULL; }
    Node at = { 0 }, end; at.line = tk.line; at.file = tk.file; next(); Node *b = block(); end = at; end.line = prev_line;
    for (Lab *l = labs; l; l = l->next) if (!l->def) { tk = l->at; parsing = false; die("label %s is not defined", l->name); }
    leave();
    for (Sym *q = pars, *n; q; q = n) { n = q->link; q->link = locals; locals = q; }
    new_chunk(s->lab, 0, !s->isstatic && !strcmp(s->name, "main"));
    gen_func(s, b, locals, frame, &at, &end); ffree();
}
void compile_file(const char *name, bool lib) {
    static Scope g; memset(&g, 0, sizeof g); t_bool.isbool = true; scope = gscope = &g; nstatic = 0;
    pp_open(name, lib); if (before && !lib) pp_open(before, false); next();
    while (tk.k != T_EOF) {
        if (accept(';')) continue;
        if (is(K_ASM)) { next(); expect('('); if (tk.k != T_STR) die("asm needs a string"); new_chunk(NULL, 0, true); out("%s\n", tk.s); next(); expect(')'); expect(';'); continue; }
        int sc; Type *b = declspec(&sc);
        if (accept(';')) continue;
        for (;;) {
            const char *n = NULL; Type *t = declarator(b, &n); if (!n) die("name expected before '%s'", tk.k == T_EOF ? "end of file" : tk.s);
            Sym *s = NULL; for (Sym *y = g.syms; y; y = y->next) if (y->name == n) { s = y; break; }
            if (sc == K_TYPEDEF) { if (s && s->k != S_TYPEDEF) die("%s is already declared", n); add_typedef(n, t); }
            else {
                int k = t->k == TY_FUNC ? S_FUNC : S_GLOBAL;
                if (s && s->k != k) die("%s is already declared as something else", n);
                if (s && (s->t->k != t->k || (t->k != TY_FUNC && t->k != TY_ARRAY && s->t->size != t->size))) die("%s is declared with two different types", n);
                if (!s) { s = addsym(n, k, t); s->isstatic = sc == K_STATIC; s->lab = s->isstatic ? mklab(STATIC_LABEL, n, g_fileno) : mklab("_%s", n, 0); }
                else if (k == S_FUNC && t->old && !s->t->old && !is('{')) t = s->t;
                else if (t->k == TY_ARRAY && t->open && !s->t->open) t = s->t;
                s->t = t;
                if (k == S_FUNC) { if (is('{')) { if (s->defined) die("%s is already defined", n); function(s, t); break; } }
                else if (is('=') || sc != K_EXTERN) {
                    if (t->k == TY_VOID) die("%s has no type", n);
                    if (is('=')) { if (s->defined) die("%s is already defined", n); data_def(s, false); }
                    else s->v = 1;              /* tentative: made at the end if nothing better comes */
                }
            }
            if (accept(',')) continue;
            expect(';'); break;
        }
    }
    for (Sym *s = g.syms; s; s = s->next) if (s->k == S_GLOBAL && s->v && !s->defined) { tk.k = T_EOF; tk.s = ""; data_def(s, false); }
}
