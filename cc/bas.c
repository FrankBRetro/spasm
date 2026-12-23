/* spcc: BASIC in the style of GFA-BASIC, turned into C for the rest of the compiler.
 * Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * bas_to_c gets the text of a .BAS file and returns C, with every line of BASIC on the line of the same number, so that
 * messages and the debugger show the right one. All checking happens here: the C must never fail to compile.
 * Two readings: the first collects the procedures and their parameters, the second writes the C.
 *
 *   name%  int       name&  short        name|  unsigned char      name!  true (-1) or false (0)
 *   name$  text      name#  double       name   the same as name#, or as DEFINT and its like say
 *
 * Text is a char * into a block with its length in front (lib/basic.h); NULL is empty. Results of text functions are
 * temporary: they are on a stack that goes back to where the procedure found it (_m) at the end of each statement. */
#include "cc.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef struct Var { const char *name; char ty; bool arr, ref, set, used, param; int line; struct Var *next; } Var;
typedef struct Proc { const char *name; char ty; bool fn, used, ret; int line; Var *par; int npar; struct Proc *next; } Proc;
typedef struct { char *s; size_t n, cap; } Buf;
typedef struct { char *c; char ty; } Ex;        /* C text and type: i int, d double, s text */
typedef struct { int k, line, id; const char *var; char ty; bool def; } Block;
enum { B_IF, B_FOR, B_WHILE, B_REPEAT, B_DO, B_SELECT };
static const char *const bname[] = { "IF", "FOR", "WHILE", "REPEAT", "DO", "SELECT" }, *const bend[] = { "ENDIF", "NEXT", "WEND", "UNTIL", "LOOP", "ENDSELECT" };

static Var *globals, *locals; static Proc *procs, *cur; static Block blk[40]; static int nblk, nid, nlit, ndata;
static Buf head, body, func, hoist, data, lits; static const char *p; static int pass; static size_t fstart;
static bool explicit_, checks, temps, risky, linked; static char deftype[26];
typedef struct Lab { const char *name; int data, line; bool here, wanted; const Proc *in; struct Lab *next; } Lab; static Lab *marks;

/* ---- text ---- */
static void put(Buf *b, const char *s, size_t n) {
    if (b->n + n + 1 > b->cap) { b->cap = (b->n + n) * 2 + 256; b->s = realloc(b->s, b->cap); if (!b->s) { fputs("fatal error: out of memory\n", stderr); exit(1); } }
    memcpy(b->s + b->n, s, n); b->n += n; b->s[b->n] = 0;
}
static void add(Buf *b, const char *fmt, ...) {
    va_list ap; char t[400]; va_start(ap, fmt); int n = vsnprintf(t, sizeof t, fmt, ap); va_end(ap);
    if (n < (int)sizeof t) { put(b, t, (size_t)n); return; }
    char *l = cmalloc((size_t)n + 1); va_start(ap, fmt); vsnprintf(l, (size_t)n + 1, fmt, ap); va_end(ap); put(b, l, (size_t)n);
}
static char *fm(const char *fmt, ...) {
    va_list ap; char t[200]; va_start(ap, fmt); int n = vsnprintf(t, sizeof t, fmt, ap); va_end(ap);
    char *l = cmalloc((size_t)n + 1); va_start(ap, fmt); vsnprintf(l, (size_t)n + 1, fmt, ap); va_end(ap); return l;
}
static char *one(char c) { return fm("%c", c); }
static Ex ex(char ty, char *c) { Ex e; e.c = c; e.ty = ty; return e; }

/* ---- words ---- */
static void sp(void) { while (*p == ' ' || *p == '\t') p++; }
static bool at_end(void) { sp(); return !*p || *p == '\n' || *p == '!'; }
static void finish(void) { if (!at_end()) { if (*p == ':') die("only one statement fits on a line: put the next one on a line of its own"); int n = (int)strcspn(p, "\n"); die("this can't be understood here: %.*s", n > 30 ? 30 : n, p); } }
static bool eat(char c) { sp(); if (*p != c) return false; p++; return true; }
static void need(char c, const char *where) { if (!eat(c)) die("'%c' is missing %s", c, where); }
static int wlen(const char *q) { int n = 0; if (isalpha((unsigned char)*q) || *q == '_') while (isalnum((unsigned char)q[n]) || q[n] == '_' || (q[n] == '.' && isalnum((unsigned char)q[n+1]))) n++; return n; }
/* a keyword at p, in capitals; the character after it must not go on */
static bool kw(const char *k) {
    sp(); size_t n = strlen(k);
    for (size_t i = 0; i < n; i++) if (toupper((unsigned char)p[i]) != k[i]) return false;
    if (isalnum((unsigned char)k[n-1]) && (isalnum((unsigned char)p[n]) || (p[n] && strchr("_$%&|#", p[n])) || (p[n] == '.' && isalnum((unsigned char)p[n+1])))) return false;
    p += n; return true;
}
static const char *low(const char *q, int n) { char b[64]; if (n > 60) die("this name is too long"); int k = 0; for (int i = 0; i < n; i++) b[k++] = q[i] == '.' ? '_' : (char)tolower((unsigned char)q[i]); return intern(b, k); }
/* name with its type character; 0 if there is no name. A ! only belongs to it when nothing but an operator can follow */
static const char *name(char *ty) {
    sp(); int n = wlen(p); if (!n) return NULL;
    const char *r = low(p, n); p += n; *ty = 0;
    if (*p && strchr("%&|!$#", *p)) *ty = *p++;
    else *ty = deftype[isalpha((unsigned char)*r) ? *r - 'a' : 0];
    return r;
}
static char *cvar(const Var *v) { static const char t[] = "%i&w|b!f$s#d"; return fm("%s_%c%s", v->name, strchr(t, v->ty)[1], v->arr ? "_a" : ""); }
static const char *ctype_(char ty) { return ty == '%' || ty == '!' ? "int" : ty == '&' ? "short" : ty == '|' ? "unsigned char" : ty == '$' ? "char *" : "double"; }
static char kind(char ty) { return ty == '$' ? 's' : ty == '#' ? 'd' : 'i'; }
static char *shown(const char *n, char ty, bool arr) { return fm("%s%s%s", n, ty == '#' ? "" : one(ty), arr ? "()" : ""); }

/* ---- variables ---- */
static Var *vfind(Var *l, const char *n, char ty, bool arr) { for (; l; l = l->next) if (l->name == n && l->ty == ty && l->arr == arr) return l; return NULL; }
static Var *vnew(Var **l, const char *n, char ty, bool arr) { Var *v = cmalloc(sizeof *v); memset(v, 0, sizeof *v); v->name = n; v->ty = ty; v->arr = arr; v->line = tk.line; v->next = *l; *l = v; return v; }
static Var *var(const char *n, char ty, bool arr) {
    Var *v = vfind(locals, n, ty, arr); if (!v) v = vfind(globals, n, ty, arr);
    if (!v) {
        if (arr) die("the array %s has not been set up: DIM %s%s(size) must come first", shown(n, ty, true), n, ty == '#' ? "" : one(ty));
        if (explicit_) die("%s is not declared (OPTION EXPLICIT asks for LOCAL or GLOBAL)", shown(n, ty, false));
        v = vnew(&globals, n, ty, false);
    }
    return v;
}
static char *vref(Var *v) { return v->ref ? fm("(*%s)", cvar(v)) : cvar(v); }

/* ---- expressions ---- */
static Ex expr(void);
static char *as_int(Ex e) { if (e.ty == 's') die("a number is needed here, not text"); if (e.ty == 'd' && strspn(e.c, "0123456789.") == strlen(e.c) && atof(e.c) > 2147483647.0) die("%.0f is too big for a whole number (the limit is 2147483647)", atof(e.c)); return e.ty == 'd' ? fm("(int)(%s)", e.c) : e.c; }
static char *as_dbl(Ex e) { if (e.ty == 's') die("a number is needed here, not text"); return e.ty == 'i' ? fm("(double)(%s)", e.c) : e.c; }
static char *as_str(Ex e) { if (e.ty != 's') die("text is needed here, not a number (STR$ turns a number into text)"); return e.c; }
static char *iexpr(void) { return as_int(expr()); }
static char *sexpr(void) { return as_str(expr()); }
static char *truth(Ex e) { if (e.ty == 's') die("a condition is needed here, not text"); return e.ty == 'd' ? fm("((%s)!=0)", e.c) : e.c; }

static char *lit(const char *s, int n) {        /* a text constant: a block like the others, but never freed */
    if (!n) return "0";
    if (pass == 2) {
        add(&lits, "static struct{void*n;int c,l;char s[%d];}_L%d={0,0,%d,\"", n + 1, ++nlit, n);
        for (int i = 0; i < n; i++) { unsigned char c = (unsigned char)s[i]; if (c < 32 || c > 126 || c == '"' || c == '\\' || c == '?') add(&lits, "\\%03o", c); else put(&lits, s + i, 1); }
        put(&lits, "\"};", 3);
    }
    return fm("_L%d.s", nlit);
}
/* name( ... ) of an array: the element */
static char *element(Var *v) {
    char *ix[4]; int n = 0; const char *a = v->ref ? cvar(v) : fm("&%s", cvar(v));
    do { if (n == 4) die("an array has 4 dimensions at most"); ix[n++] = iexpr(); } while (eat(','));
    need(')', "after the index of the array"); v->used = true;
    if (checks) risky = true;
    char *i = !checks && n == 1 ? ix[0] : n == 1 ? fm("b_at1(%s,%s)", a, ix[0]) : fm("b_at(%s,%d,%s,%s,%s,%s)", a, n, ix[0], ix[1], n > 2 ? ix[2] : "0", n > 3 ? ix[3] : "0");
    return fm("((%s*)(%s)->p)[%s]", ctype_(v->ty), a, i);
}
/* a variable or an element to be changed */
typedef struct { char *c; char ty; Var *v; bool elem; } Lv;
static bool builtin(const char *n, char ty);
static Lv mklv(char *c, char ty, Var *v, bool elem) { Lv l; l.c = c; l.ty = ty; l.v = v; l.elem = elem; return l; }
static Lv lvalue(void) {
    char ty; const char *n = name(&ty); if (!n) die("the name of a variable is needed here");
    if (*p == '(') { p++; Var *v = var(n, ty, true); v->set = true; return mklv(element(v), ty, v, true); }
    if (builtin(n, ty)) die("%s belongs to the language: choose another name for the variable", shown(n, ty, false));
    Var *v = var(n, ty, false); v->set = true; return mklv(vref(v), ty, v, false);
}
static char *store(Lv l, Ex e) {
    if (l.ty == '$') { if (e.ty != 's') die("%s holds text, and this is a number (STR$ turns a number into text)", shown(l.v->name, l.ty, l.elem)); return fm("b_set(&%s,%s)", l.c, e.c); }
    if (e.ty == 's') die("%s holds a number, and this is text (text needs a name that ends in $, like %s$)", shown(l.v->name, l.ty, l.elem), l.v->name);
    if (l.ty == '!') return fm("%s=-(%s!=0)", l.c, e.ty == 'd' ? fm("(%s)", e.c) : fm("(%s)", e.c));
    return fm("%s=%s", l.c, l.ty == '#' ? e.c : as_int(e));
}

/* arguments of a procedure or function of the program; p is behind the name */
static char *call(Proc *f) {
    char *r = fm("p_%s(", f->name); int k = 0; f->used = true;
    if (eat('(') && !eat(')')) {
        Var *a = f->par;
        do {
            if (!a) die("%s takes %d value%s, and here are more", f->name, f->npar, f->npar == 1 ? "" : "s");
            char *c;
            if (a->ref) {
                sp(); const char *q = p; char ty; const char *n = name(&ty); bool arr = n && *p == '('; if (arr) { const char *z = p + 1; while (*z == ' ') z++; arr = *z == ')'; }
                if (!n || ty != a->ty || (a->arr && !arr)) die("%s wants a variable like %s here, because it changes it (VAR)", f->name, shown(a->name, a->ty, a->arr));
                if (a->arr) { need('(', ""); need(')', ""); Var *v = var(n, ty, true); v->used = v->set = true; c = v->ref ? cvar(v) : fm("&%s", cvar(v)); }
                else { p = q; c = fm("&%s", lvalue().c); }
            } else { Ex e = expr(); if (a->ty == '$' ? e.ty != 's' : e.ty == 's') die("%s wants %s for %s", f->name, a->ty == '$' ? "text" : "a number", shown(a->name, a->ty, false)); c = a->ty == '$' ? e.c : a->ty == '#' ? as_dbl(e) : a->ty == '!' ? fm("-((%s)!=0)", e.c) : as_int(e); }
            r = fm("%s%s%s", r, k++ ? "," : "", c); a = a->next;
        } while (eat(','));
        need(')', "after the values");
    }
    if (k < f->npar) die("%s needs %d value%s, and here %s %d", f->name, f->npar, f->npar == 1 ? "" : "s", k == 1 ? "is" : "are", k);
    if (f->ty == '$') temps = true;
    return fm("%s)", r);
}
static Proc *proc(const char *n, char ty, bool fn) { for (Proc *f = procs; f; f = f->next) if (f->name == n && f->fn == fn && (!fn || f->ty == ty)) return f; return NULL; }

/* the built-in functions. Arguments: s text, i whole number, d number, [ the rest may be left out (-1 is passed); result: s t (text, temporary) i d; t: names without brackets */
typedef struct { const char *n, *arg; char res; const char *c; } Fn;
static const Fn fns[] = {
    {"len","s",'i',"b_len"},{"left$","s[i",'t',"b_left"},{"right$","s[i",'t',"b_right"},{"mid$","si[i",'t',"b_mid"},{"chr$","i",'t',"b_chr"},{"asc","s",'i',"b_asc"},{"val","s",'d',"b_val"},
    {"upper$","s",'t',"b_upper"},{"lower$","s",'t',"b_lower"},{"trim$","s",'t',"b_trim"},{"space$","i",'t',"b_space"},{"instr","ss[i",'i',"b_instr"},{"rinstr","ss",'i',"b_rinstr"},
    {"hex$","i[i",'t',"b_hex"},{"bin$","i[i",'t',"b_bin"},{"oct$","i[i",'t',"b_oct"},{"mirror$","s",'t',"b_mirror"},{"input$","i",'t',"b_keys"},
    {"sqr","d",'d',"b_sqr"},{"sin","d",'d',"sin"},{"cos","d",'d',"cos"},{"tan","d",'d',"tan"},{"atn","d",'d',"atan"},{"asin","d",'d',"asin"},{"acos","d",'d',"acos"},{"exp","d",'d',"exp"},{"log","d",'d',"b_log"},{"log10","d",'d',"b_log10"},
    {"frac","d",'d',"b_frac"},{"deg","d",'d',"b_deg"},{"rad","d",'d',"b_rad"},{"random","i",'i',"b_random"},{"inp","i",'i',"b_inp"},{"exist","s",'i',"b_exist"},{"even","i",'i',"b_even"},{"odd","i",'i',"b_odd"},
    {"cint","d",'i',"b_cint"},{"eof","i",'i',"b_eof"},{"lof","i",'i',"b_lof"},
    {"rnd","",'d',"b_rnd()"},{"pi","",'d',"3.14159265358979323846"},{"true","",'i',"(-1)"},{"false","",'i',"0"},{"timer","",'i',"b_timer()"},{"inkey$","",'t',"b_inkey()"},{"time$","",'t',"b_time()"},{"date$","",'t',"b_date()"},{"fre","",'i',"b_fre()"},{NULL,NULL,0,NULL} };
static const Fn *fnfind(const char *n, char suffix) { char b[64]; snprintf(b, sizeof b, "%s%s", n, suffix == '$' ? "$" : ""); for (const Fn *f = fns; f->n; f++) if (!strcmp(f->n, b)) return f; return NULL; }
static bool builtin(const char *n, char ty) { const Fn *f = fnfind(n, ty); return f && !*f->arg; }

static Ex primary(void) {
    sp(); if (at_end()) die("something is missing at the end of the line");
    if (*p == '(') { p++; Ex e = expr(); need(')', "to go with the '('"); return ex(e.ty, fm("(%s)", e.c)); }
    if (*p == '"') {
        const char *s = ++p; while (*p && *p != '\n' && *p != '"') p++;
        if (*p != '"') die("the closing \" is missing");
        char b[1]; (void)b; int n = (int)(p - s); p++; return ex('s', lit(s, n));
    }
    if (*p == '$' || (*p == '&' && (tolower((unsigned char)p[1]) == 'h' || tolower((unsigned char)p[1]) == 'x' || isxdigit((unsigned char)p[1]) || tolower((unsigned char)p[1]) == 'o')) || (*p == '%' && (p[1] == '0' || p[1] == '1'))) {
        int base = *p == '%' ? 2 : 16; if (*p++ == '&') { int c = tolower((unsigned char)*p); if (c == 'h') p++; else if (c == 'x') { base = 2; p++; } else if (c == 'o') { base = 8; p++; } }
        uint32_t v = 0; int k = 0; for (; isxdigit((unsigned char)*p); p++, k++) { int d = isdigit((unsigned char)*p) ? *p - '0' : tolower((unsigned char)*p) - 'a' + 10; if (d >= base) break; v = v * (uint32_t)base + (uint32_t)d; }
        if (!k) die("a number is expected here");
        return ex('i', fm("(int)0x%xu", v));
    }
    if (isdigit((unsigned char)*p) || (*p == '.' && isdigit((unsigned char)p[1]))) {
        const char *s = p; bool real = false; while (isdigit((unsigned char)*p)) p++;
        if (*p == '.') { real = true; p++; while (isdigit((unsigned char)*p)) p++; }
        if ((*p == 'e' || *p == 'E') && (isdigit((unsigned char)p[1]) || ((p[1] == '-' || p[1] == '+') && isdigit((unsigned char)p[2])))) { real = true; p += 2; while (isdigit((unsigned char)*p)) p++; }
        int n = (int)(p - s); while (!real && n > 1 && *s == '0') { s++; n--; }
        if (!real && (n > 10 || (n == 10 && strncmp(s, "2147483647", 10) > 0))) return ex('d', fm("%.*s.0", n, s));
        return ex(real ? 'd' : 'i', fm("%s%.*s%s", real && *s == '.' ? "0" : "", n, s, real && s[n-1] == '.' ? "0" : ""));
    }
    bool at = eat('@'); if (!at) at = kw("FN");
    const char *q = p; int l = (sp(), wlen(p)); if (!l) die("a value is expected here, not '%c'", *p);
    char ty; const char *n = name(&ty); char sx = p[-1] == '$' ? '$' : 0; bool par = *p == '(' || (p[strspn(p, " ")] == '(' && fnfind(n, sx));
    Proc *f = proc(n, ty, true);
    if (at || (f && par)) { if (!f) die(proc(n, 0, false) ? "%s is a PROCEDURE, and only a FUNCTION has a value" : "there is no function %s", shown(n, ty, false)); return ex(kind(f->ty), call(f)); }
    if (par && (!sx || sx == '$') && vfind(locals, n, ty, true) == NULL && vfind(globals, n, ty, true) == NULL) {
        if (!strcmp(n, "abs") || !strcmp(n, "sgn") || !strcmp(n, "int") || !strcmp(n, "fix") || !strcmp(n, "trunc") || !strcmp(n, "round")) {
            need('(', ""); Ex e = expr(); if (e.ty == 's') die("a number is needed here, not text"); bool d = e.ty == 'd'; char *r;
            if (*n == 'r') { char *k = eat(',') ? iexpr() : "0"; need(')', "after ROUND"); return ex('d', fm("b_round(%s,%s)", as_dbl(e), k)); }
            need(')', "after the value"); r = *n == 'a' ? fm(d ? "fabs(%s)" : "abs(%s)", e.c) : *n == 's' ? fm(d ? "b_sgnd(%s)" : "b_sgn(%s)", e.c) : !d ? fm("(%s)", e.c) : fm(*n == 'i' ? "floor(%s)" : "trunc(%s)", e.c);
            return ex(*n == 's' ? 'i' : e.ty, r);
        }
        if (!strcmp(n, "max") || !strcmp(n, "min")) {
            need('(', ""); Ex a = expr(); while (eat(',')) { Ex b = expr(); bool d = a.ty == 'd' || b.ty == 'd'; if (a.ty == 's' || b.ty == 's') die("a number is needed here, not text"); a = ex(d ? 'd' : 'i', d ? fm("b_%sd(%s,%s)", n, as_dbl(a), as_dbl(b)) : fm("b_%s(%s,%s)", n, a.c, b.c)); }
            need(')', "after the values"); return a;
        }
        if (!strcmp(n, "str") && sx) {
            need('(', ""); Ex e = expr(); if (e.ty == 's') die("STR$ turns a number into text, and this is text already"); temps = true; char *w = "0", *d = "-1"; if (eat(',')) w = iexpr(); if (eat(',')) d = iexpr(); need(')', "after the values");
            return ex('s', e.ty == 'd' ? fm("b_strd(%s,%s,%s)", e.c, w, d) : *d == '-' ? fm("b_str(%s,%s)", e.c, w) : fm("b_strd(%s,%s,%s)", as_dbl(e), w, d));
        }
        if (!strcmp(n, "string") && sx) { need('(', ""); char *k = iexpr(); need(',', "after the number of times"); Ex e = expr(); need(')', "after the values"); temps = true; return ex('s', fm("b_string(%s,%s)", k, e.ty == 's' ? e.c : (as_int(e), fm("b_chr(%s)", as_int(e))))); }
        if (!strcmp(n, "dim?")) die("DIM? is not supported");
    }
    const Fn *b = fnfind(n, sx);
    if (b && !*b->arg) { if (b->res == 't') temps = true; if (*p == '(' && !strcmp(n, "rnd")) { p++; expr(); need(')', "after RND"); } if (!strcmp(n, "fre") && eat('(') && !eat(')')) { expr(); need(')', "after FRE"); } return ex(b->res == 't' ? 's' : b->res, (char *)b->c); }
    if (b && par) {
        char *r = fm("%s(", b->c); int k = 0; bool opt = false; need('(', "");
        if (!strcmp(n, "eof") || !strcmp(n, "lof")) eat('#');
        for (const char *a = b->arg; *a; a++) {
            if (*a == '[') { opt = true; continue; }
            char *c; if (k && !eat(',')) { sp(); if (!opt) die("%s needs another value", b->n); c = "-1"; } else { Ex e = expr(); c = *a == 's' ? as_str(e) : *a == 'i' ? as_int(e) : as_dbl(e); }
            r = fm("%s%s%s", r, k++ ? "," : "", c);
        }
        need(')', "after the values"); if (b->res == 't') temps = true; if (strstr("sqr log log10 eof lof", n)) risky = true;
        return ex(b->res == 't' ? 's' : b->res, fm("%s)", r));
    }
    if (*p == '(') {
        if (!vfind(locals, n, ty, true) && !vfind(globals, n, ty, true)) die("%s is not known: neither an array (DIM) nor a function has this name", shown(n, ty, true));
        p++; return ex(kind(ty), element(var(n, ty, true)));
    }
    if (proc(n, 0, false) && !vfind(locals, n, ty, false) && !vfind(globals, n, ty, false)) die("%s is a PROCEDURE, and only a FUNCTION has a value", n);
    (void)q; Var *v = var(n, ty, false); v->used = true; return ex(kind(ty), vref(v));
}
static void numbers(Ex a, Ex b, const char *op) { if (a.ty == 's' || b.ty == 's') die(a.ty == b.ty ? "%s does not work with text" : "%s can't join text and a number (STR$ and VAL turn one into the other)", op); }
static Ex power(void) { Ex a = primary(); while (eat('^')) { bool neg = eat('-'); Ex b = primary(); numbers(a, b, "^"); a = ex('d', fm("b_pow(%s,%s%s)", as_dbl(a), neg ? "-" : "", as_dbl(b))); risky = true; } return a; }
static Ex sign(void) { if (eat('-')) { Ex a = sign(); if (a.ty == 's') die("- does not work with text"); return ex(a.ty, fm("(-%s)", a.c)); } if (eat('+')) return sign(); return power(); }
static char *nz(Ex b, bool d) {                 /* a divisor */
    char *c = d ? as_dbl(b) : as_int(b); const char *q = b.c; while (*q == '(') q++;
    if (isdigit((unsigned char)*q) && strspn(q, "0123456789.)") == strlen(q)) { if (strspn(q, "0.)") == strlen(q)) die("this divides by zero"); return c; }
    if (!checks) return c; risky = true; return fm(d ? "b_nzd(%s)" : "b_nz(%s)", c);
}
static Ex times(void) {
    Ex a = sign();
    for (;;) {
        if (eat('*')) { Ex b = sign(); numbers(a, b, "*"); a = ex(a.ty == 'd' || b.ty == 'd' ? 'd' : 'i', fm("(%s*%s)", a.c, b.c)); }
        else if (eat('/')) { Ex b = sign(); numbers(a, b, "/"); a = ex('d', fm("(%s/%s)", as_dbl(a), nz(b, true))); }
        else return a;
    }
}
static Ex whole(void) {
    Ex a = times();
    for (;;) {
        bool m = false; if (kw("DIV") || eat('\\')) ; else if (kw("MOD")) m = true; else return a;
        Ex b = times(); numbers(a, b, m ? "MOD" : "DIV"); a = ex('i', fm("(%s%c%s)", as_int(a), m ? '%' : '/', nz(b, false)));
    }
}
static Ex sum(void) {
    Ex a = whole();
    for (;;) {
        sp(); char c = *p; if (c != '+' && c != '-') return a; p++; Ex b = whole();
        if (a.ty == 's' && b.ty == 's' && c == '+') { temps = true; a = ex('s', fm("b_cat(%s,%s)", a.c, b.c)); }
        else { numbers(a, b, c == '+' ? "+" : "-"); a = ex(a.ty == 'd' || b.ty == 'd' ? 'd' : 'i', fm("(%s%c%s)", a.c, c, b.c)); }
    }
}
static Ex compare(void) {
    Ex a = sum();
    for (;;) {
        sp(); const char *o;
        if (*p == '=') { p++; if (*p == '=') p++; o = "=="; if (*p == '<' || *p == '>') { o = *p == '<' ? "<=" : ">="; p++; } }
        else if (*p == '<') { p++; o = *p == '>' ? "!=" : *p == '=' ? "<=" : "<"; if (*p == '>' || *p == '=') p++; }
        else if (*p == '>') { p++; o = *p == '=' ? ">=" : *p == '<' ? "!=" : ">"; if (*p == '=' || *p == '<') p++; }
        else return a;
        Ex b = sum(); if ((a.ty == 's') != (b.ty == 's')) die("text can't be compared with a number");
        a = ex('i', a.ty == 's' ? fm("(-(b_cmp(%s,%s)%s0))", a.c, b.c, o) : fm("(-(%s%s%s))", a.c, o, b.c));
    }
}
static Ex not_(void) { if (kw("NOT")) return ex('i', fm("(~%s)", as_int(not_()))); return compare(); }
static Ex and_(void) { Ex a = not_(); while (kw("AND")) { Ex b = not_(); a = ex('i', fm("(%s&%s)", as_int(a), as_int(b))); } return a; }
static Ex expr(void) {
    Ex a = and_();
    for (;;) {
        char k; if (kw("OR")) k = '|'; else if (kw("XOR")) k = '^'; else if (kw("EQV")) k = 'e'; else if (kw("IMP")) k = 'i'; else return a;
        Ex b = and_(); char *x = as_int(a), *y = as_int(b); a = ex('i', k == 'e' ? fm("(~(%s^%s))", x, y) : k == 'i' ? fm("(~%s|%s)", x, y) : fm("(%s%c%s)", x, k, y));
    }
}

/* ---- statements ---- */
static Buf *o = &func;
/* a condition: frees its temporary text and notes the line for messages */
static char *cond(void) {
    bool t = temps, r = risky; temps = risky = false; char *c = truth(expr());
    if (temps) c = fm("b_cond(_m,%s)", c);
    if (risky) { linked = true; c = fm("(b_line=%d,%s)", tk.line, c); }
    temps = t; risky = r; return c;
}
static int hoisted(const char *ty) { add(&hoist, "%s _t%d=0;", ty, ++nid); return nid; }
static void open_(int k, int id) { if (nblk == 40) die("too many blocks inside each other"); Block *b = &blk[nblk++]; b->k = k; b->line = tk.line; b->id = id; b->var = NULL; b->ty = 0; b->def = false; }
static Block *close_(int k, const char *word) {
    if (!nblk) die("%s without %s", word, bname[k]);
    Block *b = &blk[--nblk]; if (b->k != k) die("%s does not fit here: the %s in line %d needs its %s first", word, bname[b->k], b->line, bend[b->k]);
    return b;
}
static Block *inside(int k, const char *word) { if (!nblk) die("%s without %s", word, bname[k]); Block *b = &blk[nblk-1]; if (b->k != k) die("%s does not fit here: the %s in line %d needs its %s first", word, bname[b->k], b->line, bend[b->k]); return b; }
static Lab *label(const char *n) { for (Lab *l = marks; l; l = l->next) if (l->name == n) return l; Lab *l = cmalloc(sizeof *l); memset(l, 0, sizeof *l); l->name = n; l->line = tk.line; l->data = -1; l->next = marks; marks = l; return l; }

static void begin(Proc *f) { cur = f; locals = f ? f->par : NULL; fstart = func.n; hoist.n = 0; linked = false; nid = 0; }
/* the end of a procedure: what stood before its first statement can be written now */
static void end_proc(void) {
    if (nblk) { Block *b = &blk[nblk-1]; die("the %s in line %d has no %s", bname[b->k], b->line, bend[b->k]); }
    if (linked) put(&hoist, "int _l=b_line;", 14);
    for (Var *v = locals; v; v = v->next) {
        if (v->param) { if (v->ty == '$' && !v->ref) add(&hoist, "char *%s=0;b_copy(&%s,%s_p);", cvar(v), cvar(v), cvar(v)); }
        else add(&hoist, v->arr ? "b_array %s={0};" : "%s %s=0;", v->arr ? cvar(v) : ctype_(v->ty), cvar(v));
    }
    if (cur && cur->fn) add(&hoist, "%s _r=0;", ctype_(cur->ty));
    put(o, "_x:;", 4);
    for (Var *v = locals; v; v = v->next) if (!v->ref) { if (v->arr) add(o, "b_erase(&%s);", cvar(v)); else if (v->ty == '$') add(o, "b_drop(&%s);", cvar(v)); }
    if (linked) put(o, "b_line=_l;", 10);
    if (!cur) put(o, "b_end();return 0;}", 18);
    else if (cur->fn) add(o, cur->ty == '$' ? "return b_ret(_m,_r);}" : "return _r;}");
    else put(o, "}", 1);
    /* move it in */
    size_t n = func.n - fstart; char *t = malloc(n + 1); if (!t) { fputs("fatal error: out of memory\n", stderr); exit(1); } memcpy(t, func.s + fstart, n);
    put(&body, "void *_m=b_mark;", 16); put(&body, hoist.s ? hoist.s : "", hoist.n); put(&body, t, n); free(t); func.n = 0; if (func.s) *func.s = 0;
    cur = NULL; locals = NULL;
}
static bool in_main, main_done;
static void need_main(void) {
    if (cur || in_main) return;
    if (main_done) die("this line is outside every PROCEDURE: the main program ends where the first PROCEDURE or FUNCTION starts");
    in_main = true; put(&body, "int main(void){", 15); begin(NULL);
}
static void leave_main(void) { if (in_main) { int k = 0; while (func.n && func.s[func.n-1] == '\n') { func.n--; k++; } end_proc(); while (k--) put(&body, "\n", 1); in_main = false; }     /* its end belongs to its last line */ if (cur) die("the %s %s in line %d has no end (%s)", cur->fn ? "FUNCTION" : "PROCEDURE", cur->name, cur->line, cur->fn ? "ENDFUNC" : "RETURN"); main_done = true; }

static void params(Proc *f) {                   /* first reading */
    Var **e = &f->par; bool ref = false;
    if (!eat('(')) return;
    if (eat(')')) return;
    do { if (kw("VAR")) ref = true; char ty; const char *n = name(&ty); if (!n) die("the name of a parameter is needed here"); bool arr = false; if (*p == '(') { p++; need(')', "after the name of the array"); arr = true; if (!ref) die("an array can only be passed with VAR: VAR %s", shown(n, ty, true)); }
        if (vfind(f->par, n, ty, arr)) die("%s is there twice", shown(n, ty, arr));
        Var *v = cmalloc(sizeof *v); memset(v, 0, sizeof *v); v->name = n; v->ty = ty; v->arr = arr; v->ref = ref; v->param = v->set = v->used = true; v->line = tk.line; *e = v; e = &v->next; f->npar++;
    } while (eat(','));
    need(')', "after the parameters");
}
static void prototype(Buf *b, const Proc *f) {
    add(b, "%s p_%s(", f->fn ? ctype_(f->ty) : "void", f->name); if (!f->par) put(b, "void", 4);
    for (Var *v = f->par; v; v = v->next) { add(b, "%s %s%s%s", v->arr ? "b_array" : ctype_(v->ty), v->ref ? "*" : "", cvar(v), v->ty == '$' && !v->ref ? "_p" : ""); if (v->next) put(b, ",", 1); }
    put(b, ")", 1);
}
static void start_proc(bool fn) {
    char ty = 0; const char *n;
    if (cur) die("%s inside %s: the %s in line %d has no end (%s)", fn ? "FUNCTION" : "PROCEDURE", cur->name, cur->fn ? "FUNCTION" : "PROCEDURE", cur->line, cur->fn ? "ENDFUNC" : "RETURN");
    n = name(&ty); if (!n) die("the name is missing");
    if (!fn) ty = 0;
    if (pass == 1) {
        if (proc(n, ty, fn)) die("there are two of %s (the first is in line %d)", shown(n, fn ? ty : '#', false), proc(n, ty, fn)->line);
        if (fn && fnfind(n, ty)) die("%s belongs to the language: choose another name", shown(n, ty, false));
        Proc *f = cmalloc(sizeof *f); memset(f, 0, sizeof *f); f->name = n; f->ty = ty; f->fn = fn; f->line = tk.line; f->next = procs; procs = f; params(f); finish(); return;
    }
    leave_main(); Proc *f = proc(n, ty, fn); prototype(&body, f); put(&body, "{", 1); begin(f); while (*p && *p != '\n') p++;
}

/* PRINT and PRINT #n: ; joins, , goes to the next column, ' is a space */
static void print(const char *file) {
    bool nl = true;
    if (kw("AT(")) { char *x = iexpr(); need(',', "after the column"); char *y = iexpr(); need(')', "after AT"); add(o, "b_at_xy(%s,%s);", x, y); nl = false; if (at_end()) return; }
    if (kw("USING")) { char *f = sexpr(); need(',', "after the pattern"); do add(o, "b_using(%s,%s,%s);", file, f, as_dbl(expr())); while (eat(',')); if (!eat(';')) add(o, "b_nl(%s);", file); return; }
    while (!at_end()) {
        nl = true;
        if (eat(';')) { nl = false; continue; }
        if (eat(',')) { add(o, "b_tab(%s,0);", file); nl = false; continue; }
        if (eat('\'')) { add(o, "b_ps(%s,b_space(1));", file); temps = true; nl = false; continue; }
        if (kw("TAB(")) { char *x = iexpr(); need(')', "after TAB"); add(o, "b_tab(%s,%s);", file, x); nl = false; continue; }
        Ex e = expr(); add(o, "b_p%c(%s,%s);", e.ty, file, e.c);
    }
    if (nl) add(o, "b_nl(%s);", file);
}
static char *channel(void) { eat('#'); char *n = iexpr(); risky = true; return n; }
static void input(bool line) {
    const char *file = "0"; bool q = true; sp();
    if (*p == '#') { file = channel(); need(',', "after the number of the file"); q = false; }
    else if (*p == '"') { add(o, "b_ps(0,%s);", primary().c); if (eat(',')) q = false; else if (!eat(';')) die("';' is missing after the question"); }
    if (q && *file == '0') add(o, "b_ps(0,%s);", lit("? ", 2));
    if (line) { Lv l = lvalue(); if (l.ty != '$') die("LINE INPUT reads text: a variable with $ is needed"); add(o, "b_set(&%s,b_line_in(%s));", l.c, file); temps = true; finish(); if (eat(',')) die("LINE INPUT reads one variable"); return; }
    add(o, "b_ask(%s);", file);
    do { Lv l = lvalue(); add(o, l.ty == '$' ? "b_set(&%s,b_field(%s));" : l.ty == '#' ? "%s=b_val(b_field(%s));" : "%s=b_vali(b_field(%s));", l.c, file); temps = true; } while (eat(','));
}
static void dim(void) {
    do {
        char ty; const char *n = name(&ty); if (!n) die("the name of the array is needed here"); need('(', "after the name of the array");
        Var *v = vfind(locals, n, ty, true); if (!v) v = vfind(globals, n, ty, true); if (!v) v = vnew(&globals, n, ty, true);
        v->set = true; char *ix[4] = { "0", "0", "0", "0" }; int k = 0; do { if (k == 4) die("an array has 4 dimensions at most"); ix[k++] = iexpr(); } while (eat(',')); need(')', "after the size");
        add(o, "b_dim(%s%s,sizeof(%s),%d,%d,%s,%s,%s,%s);", v->ref ? "" : "&", cvar(v), ctype_(ty), ty == '$', k, ix[0], ix[1], ix[2], ix[3]); risky = true;
    } while (eat(','));
}
static void data_line(void) {
    do {
        sp(); const char *s = p; int n;
        if (*p == '"') { s = ++p; while (*p && *p != '\n' && *p != '"') p++; n = (int)(p - s); if (*p != '"') die("the closing \" is missing"); p++; }
        else { while (*p && *p != '\n' && *p != ',') p++; n = (int)(p - s); while (n && s[n-1] == ' ') n--; }
        if (pass == 2) { put(&data, "\"", 1); for (int i = 0; i < n; i++) { unsigned char c = (unsigned char)s[i]; if (c < 32 || c > 126 || c == '"' || c == '\\' || c == '?') add(&data, "\\%03o", c); else put(&data, s + i, 1); } put(&data, "\",", 2); }
        ndata++;
    } while (eat(','));
}
static void declare(bool local) {               /* LOCAL and GLOBAL */
    do {
        char ty; const char *n = name(&ty); if (!n) die("the name of a variable is needed here"); bool arr = false; if (*p == '(') { p++; need(')', "after the name of the array"); arr = true; }
        Var **l = local ? &locals : &globals, *v = vfind(*l, n, ty, arr);
        if (v) { if (local || v->line != tk.line) die("%s is declared twice (the first time in line %d)", shown(n, ty, arr), v->line); }
        else if (local && locals && locals->param) { v = vnew(l, n, ty, arr); } else v = vnew(l, n, ty, arr);
        if (eat('=')) { v->set = true; add(o, "%s;", store(mklv(vref(v), ty, v, false), expr())); }
    } while (eat(','));
}
static void defs(char ty) {                     /* DEFINT "a-z" */
    if (!eat('"')) die("letters are needed here, like DEFINT \"a-z\"");
    while (isalpha((unsigned char)*p)) { int a = tolower((unsigned char)*p++), b = a; if (*p == '-') { p++; b = tolower((unsigned char)*p++); } for (; a <= b && b <= 'z' && b >= 'a'; a++) deftype[a - 'a'] = ty; if (*p == ',') p++; sp(); }
    need('"', "after the letters");
}
static bool change(void) {                      /* INC DEC ADD SUB MUL DIV */
    static const char *const w[] = { "INC", "DEC", "ADD", "SUB", "MUL", "DIV" };
    for (int i = 0; i < 6; i++) if (kw(w[i])) {
        Lv l = lvalue(); if (l.ty == '$') die("%s works with numbers", w[i]); Ex v = ex(kind(l.ty), l.c), b; l.v->used = true;
        if (i < 2) { add(o, "%s%s;", l.c, i ? "--" : "++"); return true; }
        need(',', "after the variable"); b = expr(); numbers(v, b, w[i]);
        Ex r = i == 5 ? (v.ty == 'd' ? ex('d', fm("%s/%s", v.c, nz(b, true))) : ex('i', fm("%s/%s", v.c, nz(b, false)))) : ex(v.ty == 'd' || b.ty == 'd' ? 'd' : 'i', fm("%s%c(%s)", v.c, "  +-*"[i], b.c));
        add(o, "%s;", store(l, r)); return true;
    }
    return false;
}
static void loop_end(void) { put(o, "}", 1); }

static void statement(void) {
    char ty; const char *q = p; int n = wlen(p);
    /* a label */
    if (n && p[n] == ':' ) { need_main(); Lab *l = label(low(p, n)); if (l->here) die("the label %s is there twice (first in line %d)", l->name, l->line); l->here = true; l->line = tk.line; l->data = ndata; l->in = cur; p += n + 1; add(o, "l_%s:;", l->name); return; }
    /* name = ... comes before everything else, so that a variable may have the name of a statement */
    if (n) {
        const char *z = p + n; if (*z && strchr("%&|!$#", *z)) z++; while (*z == ' ' || *z == '\t') z++;
        if (*z == '=' || ((*z == '+' || *z == '-' || *z == '*' || *z == '/') && z[1] == '=')) {
            need_main(); Lv l = lvalue(); sp(); char c = *p; if (c != '=') { p += 2; l.v->used = true; Ex b = expr(), v = ex(kind(l.ty), l.c); if (l.ty == '$' && c == '+') { temps = true; add(o, "b_set(&%s,b_cat(%s,%s));", l.c, l.c, as_str(b)); return; } numbers(v, b, one(c)); add(o, "%s;", store(l, c == '/' ? ex('d', fm("(double)%s/%s", v.c, nz(b, true))) : ex(v.ty == 'd' || b.ty == 'd' ? 'd' : 'i', fm("%s%c(%s)", v.c, c, b.c)))); return; }
            p++; add(o, "%s;", store(l, expr())); return;
        }
    }
    if (kw("PROCEDURE") || kw("SUB ")) { start_proc(false); return; }
    if (kw("FUNCTION")) { start_proc(true); return; }
    if (kw("DEFINT")) { defs('%'); return; } if (kw("DEFWRD")) { defs('&'); return; } if (kw("DEFBYT")) { defs('|'); return; } if (kw("DEFBIT")) { defs('!'); return; } if (kw("DEFSTR")) { defs('$'); return; } if (kw("DEFFLT")) { defs('#'); return; }
    if (kw("OPTION")) { eat('"'); if (kw("EXPLICIT")) explicit_ = true; else if (kw("CHECK")) { if (kw("OFF")) checks = false; else if (kw("ON")) checks = true; else die("OPTION CHECK ON or OFF"); } else die("the options are EXPLICIT and CHECK ON or OFF"); eat('"'); return; }
    if (kw("DATA")) { data_line(); return; }
    need_main();
    if (kw("LET")) { Lv l = lvalue(); need('=', "after the variable"); add(o, "%s;", store(l, expr())); return; }
    if (kw("PRINT")) { sp(); const char *f = "0"; if (*p == '#') { f = channel(); if (!eat(',') && !at_end()) die("',' is missing after the number of the file"); } print(f); return; }
    if (*p == '?') { p++; print("0"); return; }
    if (kw("LINE INPUT")) { input(true); return; }
    if (kw("INPUT")) { input(false); return; }
    if (kw("LOCAL")) { if (!cur) die("LOCAL belongs in a PROCEDURE or FUNCTION"); declare(true); return; }
    if (kw("GLOBAL")) { declare(false); return; }
    if (kw("DIM")) { dim(); return; }
    if (kw("ERASE")) { do { bool br = eat('('); const char *a = name(&ty); if (!a) die("the name of an array is needed here"); if (*p == '(') { p++; need(')', "after the name of the array"); } if (br) need(')', ""); Var *v = var(a, ty, true); add(o, "b_erase(%s%s);", v->ref ? "" : "&", cvar(v)); } while (eat(',')); return; }
    if (kw("ARRAYFILL")) { const char *a = name(&ty); if (!a || *p++ != '(') die("ARRAYFILL needs an array, like a%%()"); need(')', "after the name of the array"); need(',', "after the array"); if (ty == '$') die("ARRAYFILL works with numbers"); Var *v = var(a, ty, true); char *w = v->ref ? cvar(v) : fm("&%s", cvar(v)); int c = hoisted("int"); Ex e = expr(); int t = hoisted(e.ty == 'd' ? "double" : "int"); if (e.ty == 's') die("a number is needed here, not text"); add(o, "_t%d=%s;for(_t%d=0;_t%d<(%s)->n;_t%d++)((%s*)(%s)->p)[_t%d]=_t%d;", t, e.c, c, c, w, c, ctype_(ty), w, c, t); return; }
    if (kw("IF")) { add(o, "if(%s){", cond()); kw("THEN"); open_(B_IF, 0); if (!at_end()) die("what is to be done goes on the next line, and ENDIF after it"); return; }
    if (kw("ELSE")) { Block *b = inside(B_IF, "ELSE"); if (b->def) die("the IF in line %d has had its ELSE", b->line); if (kw("IF")) { add(o, "}else if(%s){", cond()); kw("THEN"); } else { b->def = true; put(o, "}else{", 6); } return; }
    if (kw("ENDIF")) { close_(B_IF, "ENDIF"); loop_end(); return; }
    if (kw("FOR")) {
        Lv l = lvalue(); if (l.ty == '$') die("FOR counts with a number"); if (l.elem) die("FOR needs a simple variable"); l.v->used = true; need('=', "after the variable"); Ex a = expr(); bool down = false; if (kw("DOWNTO")) down = true; else if (!kw("TO")) die("TO is missing"); Ex b = expr(), s = ex('i', down ? "(-1)" : "1"); bool st = kw("STEP"); if (st) s = expr();
        bool d = l.ty == '#'; const char *t = d ? "double" : "int"; char *(*as)(Ex) = d ? as_dbl : as_int; int to = hoisted(t), by = 0, c = d ? 0 : hoisted("int"); const char *k = s.c; while (*k == '(' || *k == ' ') k++;
        bool neg = *k == '-', fixed = strspn(k + neg, "0123456789.()") == strlen(k + neg); char *sv = as(s); if (!fixed) { by = hoisted(t); add(o, "_t%d=%s;", by, sv); sv = fm("_t%d", by); }
        add(o, "_t%d=%s;", to, as(b)); char *cv = d ? l.c : fm("_t%d", c), *test = fixed ? fm("%s%s_t%d", cv, neg ? ">=" : "<=", to) : fm("(_t%d<0?%s>=_t%d:%s<=_t%d)", by, cv, to, cv, to);
        if (d) add(o, "for(%s=%s;%s;%s+=%s){", l.c, as(a), test, l.c, sv); else add(o, "for(%s=_t%d=%s;%s;%s=_t%d=%s+%s){", l.c, c, as(a), test, l.c, c, l.c, sv);
        open_(B_FOR, 0); blk[nblk-1].var = l.v->name; blk[nblk-1].ty = l.ty; return;
    }
    if (kw("NEXT")) { Block *b = close_(B_FOR, "NEXT"); if (!at_end()) { const char *v = name(&ty); if (v != b->var || ty != b->ty) die("this NEXT is for %s (the FOR in line %d)", shown(b->var, b->ty, false), b->line); } loop_end(); return; }
    if (kw("WHILE")) { add(o, "while(%s){", cond()); open_(B_WHILE, 0); return; }
    if (kw("WEND")) { close_(B_WHILE, "WEND"); loop_end(); return; }
    if (kw("REPEAT")) { put(o, "do{", 3); open_(B_REPEAT, 0); return; }
    if (kw("UNTIL")) { close_(B_REPEAT, "UNTIL"); add(o, "}while(!(%s));", cond()); return; }
    if (kw("DO")) { if (kw("WHILE")) add(o, "while(%s){", cond()); else if (kw("UNTIL")) add(o, "while(!(%s)){", cond()); else put(o, "for(;;){", 8); open_(B_DO, 0); return; }
    if (kw("LOOP")) { close_(B_DO, "LOOP"); if (kw("WHILE")) add(o, "if(!(%s))break;", cond()); else if (kw("UNTIL")) add(o, "if(%s)break;", cond()); loop_end(); return; }
    if (kw("EXIT")) { bool l = false; for (int i = 0; i < nblk; i++) if (blk[i].k != B_IF && blk[i].k != B_SELECT) l = true; if (!l) die("EXIT IF leaves a loop, and here is none"); if (!kw("IF")) die("EXIT IF and a condition are needed"); add(o, "if(%s)break;", cond()); return; }
    if (kw("SELECT")) { Ex e = expr(); int t = hoisted(e.ty == 's' ? "char *" : e.ty == 'd' ? "double" : "int"); if (e.ty == 's') { Var *v = vnew(&locals, intern(fm("_%d", t), (int)strlen(fm("_%d", t))), '$', false); v->set = v->used = true; add(o, "b_copy(&%s,%s);", cvar(v), e.c); t = -t; } else add(o, "_t%d=%s;", t, e.c); put(o, "{if(0){", 7); open_(B_SELECT, t); blk[nblk-1].ty = e.ty; return; }
    if (kw("CASE")) {
        Block *b = inside(B_SELECT, "CASE"); if (b->def) die("DEFAULT must be the last case"); char *c = NULL, *v = b->id < 0 ? fm("_%d_s", -b->id) : fm("_t%d", b->id); bool r = risky, t = temps; risky = temps = false;
        do { char *k; sp(); if (kw("TO")) { Ex z = expr(); k = b->ty == 's' ? fm("b_cmp(%s,%s)<=0", v, as_str(z)) : (numbers(z, z, "CASE"), fm("%s<=%s", v, z.c)); }
            else { Ex a = expr(); if ((a.ty == 's') != (b->ty == 's')) die(b->ty == 's' ? "this SELECT is about text, and this CASE is a number" : "this SELECT is about a number, and this CASE is text");
                if (kw("TO")) { if (at_end() || *p == ',') k = b->ty == 's' ? fm("b_cmp(%s,%s)>=0", v, a.c) : fm("%s>=%s", v, a.c); else { Ex z = expr(); k = b->ty == 's' ? fm("(b_cmp(%s,%s)>=0&&b_cmp(%s,%s)<=0)", v, a.c, v, as_str(z)) : (numbers(z, z, "CASE"), fm("(%s>=%s&&%s<=%s)", v, a.c, v, z.c)); } }
                else k = b->ty == 's' ? fm("b_cmp(%s,%s)==0", v, a.c) : fm("%s==%s", v, a.c); }
            c = c ? fm("%s||%s", c, k) : k; } while (eat(','));
        if (temps) c = fm("b_cond(_m,%s)", c); if (risky) { linked = true; c = fm("(b_line=%d,%s)", tk.line, c); } risky = r; temps = t; add(o, "}else if(%s){", c); return;
    }
    if (kw("DEFAULT") || kw("OTHERWISE")) { Block *b = inside(B_SELECT, "DEFAULT"); if (b->def) die("DEFAULT is there twice"); b->def = true; put(o, "}else{", 6); return; }
    if (kw("ENDSELECT")) { close_(B_SELECT, "ENDSELECT"); put(o, "}}", 2); return; }
    if (kw("RETURN")) {
        if (!cur) die("RETURN belongs in a PROCEDURE or FUNCTION (END ends the main program)");
        if (cur->fn) { if (at_end()) die("RETURN needs a value in a FUNCTION"); Var r; memset(&r, 0, sizeof r); r.name = ""; r.ty = cur->ty; Ex e = expr(); if (cur->ty == '$' && e.ty != 's') die("the function %s must return text", shown(cur->name, '$', false)); if (cur->ty != '$' && e.ty == 's') die("the function %s must return a number", shown(cur->name, cur->ty, false)); add(o, "%s;", store(mklv("_r", cur->ty, &r, false), e)); if (temps) put(o, "b_free(_m);", 11); temps = false; put(o, "goto _x;", 8); cur->ret = true; return; }
        finish(); if (nblk) { put(o, "goto _x;", 8); return; }
        end_proc(); return;
    }
    if (kw("ENDFUNC")) { if (!cur || !cur->fn) die("ENDFUNC without FUNCTION"); if (!nblk && !cur->ret) die("the FUNCTION %s has no RETURN with its result", cur->name); end_proc(); return; }
    if (kw("GOTO")) { n = (sp(), wlen(p)); if (!n) die("a label is needed here"); Lab *l = label(low(p, n)); p += n; if (l->wanted && !l->here && l->in != cur) die("the label %s is wanted in two procedures", l->name); if (l->here && l->in != cur) die("GOTO can't jump into another procedure"); if (!l->here) l->in = cur; l->wanted = true; add(o, "goto l_%s;", l->name); return; }
    if (kw("READ")) { do { Lv l = lvalue(); risky = true; add(o, l.ty == '$' ? "b_set(&%s,b_new(b_read(_data)));" : l.ty == '#' ? "%s=b_val(b_new(b_read(_data)));" : "%s=b_vali(b_new(b_read(_data)));", l.c); temps = true; } while (eat(',')); return; }
    if (kw("RESTORE")) { n = (sp(), wlen(p)); if (n) { add(o, "b_next=_d_%s;", label(low(p, n))->name); label(low(p, n))->data = label(low(p, n))->data < 0 ? -2 : label(low(p, n))->data; p += n; } else put(o, "b_next=0;", 9); return; }
    if (change()) return;
    if (kw("SWAP")) { Lv a = lvalue(); need(',', "after the first variable"); Lv b = lvalue(); if (a.ty != b.ty) die("SWAP needs two variables of the same type"); a.v->used = b.v->used = true; int t = hoisted(ctype_(a.ty)); add(o, "_t%d=%s;%s=%s;%s=_t%d;", t, a.c, a.c, b.c, b.c, t); return; }
    if (kw("OPEN")) { char *m = sexpr(); need(',', "after the kind of access"); char *c = channel(); need(',', "after the number"); add(o, "b_open(%s,%s,%s);", m, c, sexpr()); return; }
    if (kw("CLOSE")) { if (at_end()) put(o, "b_close(-1);", 12); else add(o, "b_close(%s);", channel()); return; }
    if (kw("KILL")) { risky = true; add(o, "b_kill(%s);", sexpr()); return; }
    if (kw("CLS")) { add(o, "b_ps(0,%s);", lit("\033E", 2)); return; }
    if (kw("LOCATE")) { char *x = iexpr(); need(',', "after the first number"); add(o, "b_at_xy(%s,%s);", x, iexpr()); return; }
    if (kw("PAUSE")) { add(o, "b_pause(%s);", iexpr()); return; }
    if (kw("RANDOMIZE")) { add(o, "b_randomize(%s);", at_end() ? "0" : iexpr()); return; }
    if (kw("END") || kw("STOP")) { put(o, "b_end();exit(0);", 16); return; }
    if (kw("QUIT") || kw("SYSTEM")) { char *c = at_end() ? "0" : iexpr(); add(o, "b_end();exit(%s);", c); return; }
    if (kw("ERROR")) { risky = true; add(o, "b_error(%s);", sexpr()); return; }
    /* a procedure of the program */
    bool at = kw("GOSUB") || eat('@'); q = p; n = (sp(), wlen(p));
    if (n) {
        const char *f = low(p, n); Proc *r = proc(f, 0, false);
        if (r) { p += n; add(o, "%s;", call(r)); return; }
        const char *z = p + n; if (*z && strchr("%&|!$#", *z)) z++;
        if (*z == '(' && !at) { const char *a = name(&ty); if (vfind(locals, a, ty, true) || vfind(globals, a, ty, true)) { p = q; Lv l = lvalue(); sp(); char c = *p; if (c && c != '=' && strchr("+-*/", c) && p[1] == '=') { p += 2; Ex b = expr(), v = ex(kind(l.ty), l.c); if (l.ty == '$' && c == '+') { temps = true; add(o, "b_set(&%s,b_cat(%s,%s));", l.c, l.c, as_str(b)); return; } numbers(v, b, one(c)); add(o, "%s;", store(l, c == '/' ? ex('d', fm("(double)%s/%s", v.c, nz(b, true))) : ex(v.ty == 'd' || b.ty == 'd' ? 'd' : 'i', fm("%s%c(%s)", v.c, c, b.c)))); return; } need('=', "after the array element"); add(o, "%s;", store(l, expr())); return; } p = q; }
        if (*z == '(' && z[strcspn(z, "=\n")] == '=') { const char *a = name(&ty); var(a, ty, true); }       /* says that DIM is missing */
        for (Proc *g = procs; g; g = g->next) if (g->name == f && g->fn) die("%s is a FUNCTION: its result must be used, as in x=%s(...)", f, f);
        die(at ? "there is no PROCEDURE %.*s" : "%.*s is not known: neither a statement nor a PROCEDURE has this name", n, p);
    }
    int k = (int)strcspn(p, "\n"); die("this can't be understood: %.*s", k > 30 ? 30 : k, p);
}

static void one_line(void) {
    sp(); if (at_end() || *p == '\'' || (p[0] == '/' && p[1] == '/')) return;
    if (kw("REM")) return;
    if (pass == 1) {                            /* only what must be known beforehand */
        if (kw("PROCEDURE")) start_proc(false); else if (kw("FUNCTION")) start_proc(true);
        else if (kw("DEFINT")) defs('%'); else if (kw("DEFWRD")) defs('&'); else if (kw("DEFBYT")) defs('|'); else if (kw("DEFBIT")) defs('!'); else if (kw("DEFSTR")) defs('$'); else if (kw("DEFFLT")) defs('#');
        else if (kw("DIM")) do { char ty; const char *n = name(&ty); if (!n || *p != '(') break; Var *v = vfind(globals, n, ty, true); if (!v) vnew(&globals, n, ty, true); int d = 0; bool s = false; for (; *p && *p != '\n'; p++) { if (*p == '"') s = !s; if (s) continue; if (*p == '(') d++; if (*p == ')' && !--d) { p++; break; } } } while (eat(','));
        return;
    }
    temps = risky = false; bool was = cur || in_main; size_t at = func.n; statement(); if (cur || in_main || was) { if (temps) put(func.n ? &func : &body, "b_free(_m);", func.n ? 11 : 0); }
    if (risky && func.n >= at && (cur || in_main)) {        /* the line's number goes in front of it */
        char b[40]; int k = snprintf(b, sizeof b, "b_line=%d;", tk.line); linked = true; put(&func, b, (size_t)k); memmove(func.s + at + k, func.s + at, func.n - (size_t)k - at); memcpy(func.s + at, b, (size_t)k);
    }
    finish();
}
static void reading(const char *src) {
    memset(deftype, '#', sizeof deftype); ndata = 0; nlit = 0; explicit_ = false; checks = true; p = src; tk.line = 1;
    while (*p) {
        one_line(); while (*p && *p != '\n') p++;
        if (*p) p++;
        if (pass == 2) put(cur || in_main ? &func : &body, "\n", 1);
        tk.line++;
    }
}
char *bas_to_c(const char *src, const char *file) {
    memset(&head, 0, sizeof head); memset(&body, 0, sizeof body); memset(&func, 0, sizeof func); memset(&hoist, 0, sizeof hoist); memset(&data, 0, sizeof data); memset(&lits, 0, sizeof lits);
    globals = locals = NULL; procs = cur = NULL; marks = NULL; nblk = 0; in_main = main_done = false; tk.file = intern(file, (int)strlen(file)); bool sv = parsing; parsing = false;
    pass = 1; reading(src); for (Var *v = globals; v; v = v->next) v->line = 0;
    pass = 2; reading(src); tk.line--;
    if (cur) die("the %s %s in line %d has no end (%s)", cur->fn ? "FUNCTION" : "PROCEDURE", cur->name, cur->line, cur->fn ? "ENDFUNC" : "RETURN");
    if (!procs) need_main();
    leave_main(); put(&body, "\n", 1);
    for (Lab *l = marks; l; l = l->next) { tk.line = l->line; if (!l->here) die("there is no label %s", l->name); }
    for (Var *v = globals; v; v = v->next) if (!v->set && v->used && !v->arr) { tk.line = v->line; cwarn("%s never gets a value - is it spelled right?", shown(v->name, v->ty, false)); }
    add(&head, "#include <basic.h>\nconst char *const b_file=\""); for (const char *q = file; *q; q++) if (*q == '\\' || *q == '"') add(&head, "\\%c", *q); else put(&head, q, 1); put(&head, "\";", 2);
    put(&head, lits.s ? lits.s : "", lits.n); add(&head, "static const char *const _data[]={%s0};", data.s ? data.s : "");
    for (Lab *l = marks; l; l = l->next) add(&head, "enum{_d_%s=%d};", l->name, l->data < 0 ? 0 : l->data);
    for (Var *v = globals; v; v = v->next) add(&head, "static %s %s;", v->arr ? "b_array" : ctype_(v->ty), cvar(v));
    for (Proc *f = procs; f; f = f->next) { prototype(&head, f); put(&head, ";", 1); }
    put(&head, "\n", 1); put(&head, body.s, body.n); free(body.s); free(func.s); free(hoist.s); free(data.s); free(lits.s); parsing = sv;
    return head.s;
}
