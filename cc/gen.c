/* Code generator: trees to 68000 assembly.
 * Values are worked out in d0, always as clean 32-bit numbers. d0-d2/a0-a1 are scratch. Local variables whose
 * address is not taken live in d3-d7 and a2-a5, most used first. Arguments are pushed as longs, last one first;
 * the caller removes them; results come back in d0. The same rules as gcc's for the Atari, so its asm routines fit. */
#include "cc.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int nlab; int new_label(void) { return ++nlab; }
static Sym *fn; static int retlab;
static const char *const rn[] = { "d0","d1","d2","d3","d4","d5","d6","d7","a0","a1","a2","a3","a4","a5","fp2","fp3","fp4","fp5","fp6","fp7" };
static bool infp(Type *t) { return g_fpu && isfl(t); }     /* its values are in fp0, not in d0 */
static char szc(Type *t) { return t->size == 1 ? 'b' : t->size == 2 ? 'w' : 'l'; }
static bool isst(Type *t) { return t->k == TY_STRUCT || t->k == TY_ARRAY; }
#define OPL 240

static void gen(Node *n, bool need);
static void jump(Node *n, int lab, bool sense);

/* ---- what every instruction goes through ----
 * The arguments of a call are not taken off the stack at once: 'pend' bytes of them wait there while nothing else is on it (depth 0), so
 * that several calls share one ADD, and the end of a function with a frame needs none at all (UNLK). Before a branch or a label they go,
 * and inside an expression that has something on the stack a call cleans up by itself.
 * A TST of d0 is left out if the instruction before it has set the flags. */
static int depth; static int32_t pend; static bool flags_d0;
static void unstack(void) { if (pend) out("\tadd.l\t#%ld,sp\n", (long)pend); pend = 0; }
static bool op_is(const char *l, const char *names) {        /* names: " bra beq " */
    char t[16]; int n = 1; t[0] = ' '; while (*l && *l != '\t' && *l != '\n' && *l != '.' && n < 14) t[n++] = *l++; t[n++] = ' '; t[n] = 0; return strstr(names, t) != NULL;
}
static void gout(const char *fmt, ...) {
    char b[700]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    for (char *l = b, *e; *l; l = e) {
        e = strchr(l, '\n'); if (e) e++; else e = l + strlen(l);
        char keep = *e; *e = 0; char *o = l; size_t n = strlen(l);
        if (*l == '.') { if (!depth) unstack(); flags_d0 = false; o = strchr(l, '\t'); }
        if (o && *o == '\t') {
            o++;
            if (flags_d0 && !strcmp(o, "tst.l\td0\n")) { *e = keep; continue; }
            if (!depth && pend && (op_is(o, " bra beq bne blt ble bgt bge blo bls bhi bhs bcc bcs bpl bmi dbra jmp rts unlk ") || (o[0] == 'f' && o[1] == 'b'))) unstack();
            int z = !strncmp(o, "movem", 5) ? 8 : o[0] == 'f' && strstr(o, ".d\t") ? 8 : o[0] == 'f' && strstr(o, ".x\t") ? 12 : 4;           /* what goes there and comes back, in bytes */
            if (op_is(o, " pea ") || strstr(o, "-(sp)")) depth += z;
            if (strstr(o, "(sp)+")) depth -= z;
            if (n > 4 && !strcmp(l + n - 4, ",sp\n")) { const char *q = strchr(o, '#'); depth -= q ? atoi(q + 1) : atoi(strchr(o, '\t') + 1); }
            flags_d0 = (n > 4 && !strcmp(l + n - 4, ",d0\n") && (!strncmp(o, "moveq", 5) || !strncmp(o, "move.l", 6) || !strncmp(o, "and.l", 5) || !strncmp(o, "or.l", 4) || !strncmp(o, "eor.l", 5))) || !strcmp(o, "ext.l\td0\n") || !strcmp(o, "extb.l\td0\n") || !strcmp(o, "not.l\td0\n");
        }
        out("%s", l); *e = keep;
    }
}
#define out gout
/* d-register r = r op a constant, or compared with it: 4 bytes in place of 6 if MOVEQ can have it. x is another register that is free */
static void withconst(const char *op, int32_t v, const char *r, const char *x) {
    bool quick = (!strcmp(op, "add") || !strcmp(op, "sub")) && v >= -8 && v <= 8;
    if (v >= -128 && v <= 127 && !quick) out("\tmoveq\t#%ld,%s\n\t%s.l\t%s,%s\n", (long)v, x, op, x, r); else out("\t%s.l\t#%ld,%s\n", op, (long)v, r);
}

/* casts between 32-bit types change nothing */
static Node *strip(Node *n) { while (n->k == N_CAST && !isfl(n->t) && !isfl(n->a->t) && n->t->size == 4 && n->a->t->size == 4 && !isst(n->a->t) && n->a->t->k != TY_FUNC && n->t->k != TY_VOID) n = n->a; return n; }
static Sym *regvar(Node *n) { n = strip(n); return n->k == N_VAR && n->s->reg ? n->s : NULL; }

/* 68020 and up: an index in a register, scaled */
static int scaled(Node **i) {                   /* takes a factor of 2, 4 or 8 off */
    Node *n = strip(*i); if (n->t->k == TY_LL) return 1;
    if (n->k == N_MUL && n->b->k == N_NUM && (n->b->v == 2 || n->b->v == 4 || n->b->v == 8)) { *i = n->a; return n->b->v; }
    if (n->k == N_SHL && n->b->k == N_NUM && n->b->v >= 1 && n->b->v <= 3) { *i = n->a; return 1 << n->b->v; }
    return 1;
}
static Sym *indexreg(Node *n) { n = strip(n); if (n->k == N_CAST && n->t->size == 4 && !isst(n->a->t) && n->a->t->size < 4) n = n->a; return n->k == N_VAR && n->s->reg >= 3 && n->s->reg <= 7 ? n->s : NULL; }      /* registers hold whole longs */
/* memory at a fixed place: fills b with its operand */
static bool place(Node *a, int32_t off, char *b) {
    a = strip(a);
    while (a->k == N_CAST && a->t->k == TY_PTR && a->a->t->k == TY_PTR) a = strip(a->a);
    if (a->k == N_ADD && a->b->k == N_NUM) return place(a->a, off + a->b->v, b);
    if (a->k == N_NUM) { snprintf(b, OPL, "$%lx", (unsigned long)(uint32_t)(a->v + off)); return true; }
    if (a->k == N_STR) { snprintf(b, OPL, off ? "S%d_%d%+ld" : "S%d_%d", g_fileno, str_label(a->str, a->v), (long)off); return true; }
    if (a->k == N_ADDR && a->a->k == N_VAR) {
        Sym *s = a->a->s;
        if (s->k == S_LOCAL || s->k == S_PARAM) { snprintf(b, OPL, "%ld(a6)", (long)(s->v + off)); return true; }
        snprintf(b, OPL, off ? "%s%+ld" : "%s", s->lab, (long)off); return true;
    }
    if (g_cpu && a->k == N_ADD && a->t->k == TY_PTR && off >= -32768 && off <= 32767) {
        Sym *q = regvar(a->a); Node *i = a->b; int k = scaled(&i); Sym *x = indexreg(i);
        if (q && q->reg >= 10 && x) { char o[20] = ""; if (off) snprintf(o, sizeof o, "%ld", (long)off); if (k > 1) snprintf(b, OPL, "%s(%s,%s.l*%d)", o, rn[q->reg], rn[x->reg], k); else snprintf(b, OPL, "%s(%s,%s.l)", o, rn[q->reg], rn[x->reg]); return true; }
    }
    Sym *r = regvar(a);
    if (r && r->reg >= 10 && off >= -32768 && off <= 32767) { if (off) snprintf(b, OPL, "%ld(%s)", (long)off, rn[r->reg]); else snprintf(b, OPL, "(%s)", rn[r->reg]); return true; }
    return false;
}
static bool memop(Node *n, char *b) {
    if (n->k == N_VAR) {
        if (n->s->reg) return false;
        if (n->s->k == S_LOCAL || n->s->k == S_PARAM) snprintf(b, OPL, "%ld(a6)", (long)n->s->v); else snprintf(b, OPL, "%s", n->s->lab);
        return true;
    }
    return n->k == N_DEREF && place(n->a, 0, b);
}
/* a whole 32-bit value that can stand in an instruction as it is */
static bool operand(Node *n, char *b) {
    n = strip(n); if (is8(n->t) || infp(n->t)) return false;
    if (n->k == N_NUM) { snprintf(b, OPL, "#%ld", (long)n->v); return true; }
    if (n->k == N_VAR && n->s->reg) { strcpy(b, rn[n->s->reg]); return true; }
    if (n->t->size == 4 && !isst(n->t) && memop(n, b)) return true;
    if (n->k == N_ADDR || n->k == N_STR || (n->k == N_ADD && n->t->k == TY_PTR)) {
        char t[OPL]; if (!place(n, 0, t)) return false;
        if (strchr(t, '(')) return false;
        snprintf(b, OPL, "#%s", t); return true;
    }
    return false;
}
/* *p++ with p in an address register */
static bool autoinc(Node *n, char *b) {
    if (n->k != N_DEREF) return false;
    Node *a = strip(n->a); if (a->k != N_POSTINC || a->v != n->t->size || isst(n->t)) return false;
    Sym *r = regvar(a->a); if (!r || r->reg < 10) return false;
    snprintf(b, OPL, "(%s)+", rn[r->reg]); return true;
}

static void clean(Type *t, const char *r) {     /* the low part of d-register r to a full value */
    if (t->size == 1) { if (t->uns) out("\tand.l\t#$ff,%s\n", r); else if (g_cpu) out("\textb.l\t%s\n", r); else out("\text.w\t%s\n\text.l\t%s\n", r, r); }
    else if (t->size == 2) { if (t->uns) out("\tand.l\t#$ffff,%s\n", r); else out("\text.l\t%s\n", r); }
}
static void load(Type *t, const char *from, const char *r) {
    if (t->size >= 4) { out("\tmove.l\t%s,%s\n", from, r); return; }
    if (t->uns && !strstr(from, r)) out("\tmoveq\t#0,%s\n\tmove.%c\t%s,%s\n", r, szc(t), from, r);
    else { out("\tmove.%c\t%s,%s\n", szc(t), from, r); clean(t, r); }              /* r can be in the address as well: (a5,d3.l*2) */
}
/* values that can be put in any register without disturbing the others */
static bool simple(Node *n) { char b[OPL]; n = strip(n); if (is8(n->t) || infp(n->t) || (n->k == N_CAST && (n->a->t->k == TY_LL || isfl(n->t) || isfl(n->a->t)))) return false; if (operand(n, b)) return true; if (n->k == N_CAST && !isst(n->a->t) && n->a->t->size < 4) n = n->a; return isst(n->t) ? false : memop(n, b) || (n->k == N_VAR && n->s->reg); }
static void loadsimple(Node *n, const char *r) {
    char b[OPL]; n = strip(n);
    if (operand(n, b)) { out("\tmove.l\t%s,%s\n", b, r); return; }
    if (n->k == N_CAST && n->a->t->size < 4) { Type *t = n->t; n = n->a; if (n->k == N_VAR && n->s->reg) out("\tmove.l\t%s,%s\n", rn[n->s->reg], r); else { memop(n, b); load(n->t, b, r); } if (t->size < n->t->size || (t->size < 4 && t->uns != n->t->uns)) clean(t, r); return; }
    memop(n, b); load(n->t, b, r);
}
static void store(Type *t, const char *to) { out("\tmove.%c\td0,%s\n", szc(t), to); }
static void push(void) { out("\tmove.l\td0,-(sp)\n"); }

static void to_a0(Node *p) {                    /* a pointer's value to a0 */
    char b[OPL]; p = strip(p);
    if (place(p, 0, b)) { out("\tlea\t%s,a0\n", b); return; }
    if (operand(p, b)) { out("\tmove.l\t%s,a0\n", b); return; }
    if (p->k == N_ADD) {
        if (p->b->k == N_NUM && p->b->v >= -32768 && p->b->v <= 32767) { to_a0(p->a); out("\tlea\t%ld(a0),a0\n", (long)p->b->v); return; }
        if (g_cpu && (simple(p->a) || place(p->a, 0, b))) {
            Node *i = p->b; int k = scaled(&i); Sym *q = regvar(p->a); gen(i, true); const char *r = "a0";
            if (q && q->reg >= 10) r = rn[q->reg]; else if (place(p->a, 0, b)) out("\tlea\t%s,a0\n", b); else loadsimple(p->a, "a0");
            if (k > 1) out("\tlea\t(%s,d0.l*%d),a0\n", r, k); else out("\tlea\t(%s,d0.l),a0\n", r); return;
        }
        if (simple(p->a) || place(p->a, 0, b)) { gen(p->b, true); if (place(p->a, 0, b)) out("\tlea\t%s,a0\n", b); else loadsimple(p->a, "a0"); out("\tadd.l\td0,a0\n"); return; }
    }
    gen(p, true); out("\tmove.l\td0,a0\n");
}
static void addr(Node *n) {                     /* the address of an lvalue or structure to a0 */
    char b[OPL];
    if (memop(n, b)) out("\tlea\t%s,a0\n", b);
    else if (n->k == N_DEREF) to_a0(n->a);
    else { gen(n, true); out("\tmove.l\td0,a0\n"); }
}

static const char *dirop(int op) { return op == N_ADD ? "add" : op == N_SUB ? "sub" : op == N_AND ? "and" : op == N_OR ? "or" : op == N_XOR ? "eor" : NULL; }
static int log2of(int32_t v) { for (int i = 0; i < 31; i++) if (v == (int32_t)1 << i) return i; return -1; }
static void shift(const char *op, int n) { while (n > 0) { int k = n > 8 ? 8 : n; if (n >= 16 && *op == 'l' && op[2] == 'l') { out("\tswap\td0\n\tclr.w\td0\n"); n -= 16; continue; } out("\t%s.l\t#%d,d0\n", op, k); n -= k; } }
static bool in16(Node *n) {                     /* is the value sure to fit a signed word? */
    n = strip(n); if (n->k == N_NUM) return n->v >= -32768 && n->v <= 32767;
    if (n->k == N_CAST) n = n->a;
    return (n->t->k == TY_CHAR || (n->t->k == TY_SHORT && !n->t->uns));
}
/* d0 = d0 op r; r is d1 or an operand that suits */
static void arith(int op, bool uns, const char *r) {
    static const char *const nm[] = { "add", "sub" };
    switch (op) {
    case N_ADD: case N_SUB: out("\t%s.l\t%s,d0\n", nm[op - N_ADD], r); return;
    case N_AND: out("\tand.l\t%s,d0\n", r); return;
    case N_OR: out("\tor.l\t%s,d0\n", r); return;
    case N_XOR: out("\teor.l\t%s,d0\n", r); return;
    }
    if (g_cpu && op <= N_MOD) {
        if (*r == 'a') { out("\tmove.l\t%s,d1\n", r); r = "d1"; }
        if (op == N_MUL) { out("\tmuls.l\t%s,d0\n", r); return; }
        if (op == N_DIV) { out("\tdiv%c.l\t%s,d0\n", uns ? 'u' : 's', r); return; }
        if (!strcmp(r, "d1")) { out("\tmove.l\td1,d2\n"); r = "d2"; }
        out("\tdiv%cl.l\t%s,d1:d0\n\tmove.l\td1,d0\n", uns ? 'u' : 's', r); return;
    }
    if (strcmp(r, "d1")) out("\tmove.l\t%s,d1\n", r);
    switch (op) {
    case N_MUL: out("\tjsr\t__mulsi\n"); return;
    case N_DIV: out("\tjsr\t%s\n", uns ? "__udivsi" : "__divsi"); return;
    case N_MOD: out("\tjsr\t%s\n", uns ? "__umodsi" : "__modsi"); return;
    case N_SHL: out("\tlsl.l\td1,d0\n"); return;
    case N_SHR: out("\t%s.l\td1,d0\n", uns ? "lsr" : "asr"); return;
    }
}
static bool arith_const(int op, bool uns, int32_t v) {      /* shorter ways with a constant */
    int k = log2of(v);
    switch (op) {
    case N_SHL: if (v < 0 || v > 31) return false; shift("lsl", (int)v); return true;
    case N_SHR: if (v < 0 || v > 31) return false; if (v >= 16) { out(uns ? "\tclr.w\td0\n\tswap\td0\n" : "\tswap\td0\n\text.l\td0\n"); v -= 16; } if (v) shift(uns ? "lsr" : "asr", (int)v); return true;
    case N_MUL:
        if (!v) { out("\tmoveq\t#0,d0\n"); return true; }
        if (k >= 0) { shift("lsl", k); return true; }
        for (int lo = 0; lo < 8 && v > 0; lo++) if (v >> lo & 1) {          /* 2^a + 2^b or 2^a - 2^b */
            int32_t m = v >> lo; int p = log2of(m - 1), q = log2of(m + 1); if (p < 0 && q < 0) return false;
            if ((p >= 0 ? p : q) > 8) return false;
            out("\tmove.l\td0,d1\n"); shift("lsl", p >= 0 ? p : q); out("\t%s.l\td1,d0\n", p >= 0 ? "add" : "sub"); shift("lsl", lo); return true;
        }
        return false;
    case N_DIV: if (uns && k >= 0) { arith_const(N_SHR, true, k); return true; } return false;
    case N_MOD: if (uns && k >= 0) { withconst("and", v - 1, "d0", "d1"); return true; } return false;
    }
    return false;
}
static void binop(Node *n) {
    char b[OPL]; Node *r = strip(n->b);
    if (r->k == N_NUM) {
        gen(n->a, true);
        if (n->k == N_MUL && in16(n->a) && in16(r) && log2of(r->v) < 0) { out("\tmuls.w\t#%ld,d0\n", (long)r->v); return; }
        if (arith_const(n->k, n->op, r->v)) return;
        if (n->k == N_ADD || n->k == N_SUB || n->k == N_AND || n->k == N_OR || n->k == N_XOR) { withconst(dirop(n->k), r->v, "d0", "d1"); return; }
        snprintf(b, sizeof b, "#%ld", (long)r->v); arith(n->k, n->op, b); return;
    }
    bool w = n->k == N_MUL && in16(n->a) && in16(n->b);
    if (simple(r)) {
        gen(n->a, true);
        bool direct = operand(r, b) && (n->k == N_ADD || n->k == N_SUB || (g_cpu && n->k <= N_MOD && !w) || ((n->k == N_AND || n->k == N_OR) && b[0] != 'a')) ;
        if (!direct) { loadsimple(r, "d1"); strcpy(b, "d1"); }
        if (w) out("\tmuls.w\td1,d0\n"); else arith(n->k, n->op, b);
        return;
    }
    if (simple(n->a) && (n->k == N_ADD || n->k == N_AND || n->k == N_OR || n->k == N_XOR || n->k == N_MUL)) { gen(r, true); loadsimple(n->a, "d1"); if (w) out("\tmuls.w\td1,d0\n"); else arith(n->k, n->op, "d1"); return; }
    gen(r, true); push(); gen(n->a, true); out("\tmove.l\t(sp)+,d1\n"); if (w) out("\tmuls.w\td1,d0\n"); else arith(n->k, n->op, "d1");
}

static void copy(int32_t size) {                /* from a1 to a0 */
    if (size <= 24) { for (; size >= 4; size -= 4) out("\tmove.l\t(a1)+,(a0)+\n"); if (size) out("\tmove.w\t(a1)+,(a0)+\n"); return; }
    int l = new_label(); int32_t c = size / 4 - 1;
    if (c > 65535) { out("\tmove.l\t#%ld,d1\n.l%d:\tmove.l\t(a1)+,(a0)+\n\tsubq.l\t#1,d1\n\tbpl\t.l%d\n", (long)c, l, l); }
    else out("\tmove.w\t#%ld,d1\n.l%d:\tmove.l\t(a1)+,(a0)+\n\tdbra\td1,.l%d\n", (long)c, l, l);
    if (size & 2) out("\tmove.w\t(a1)+,(a0)+\n");
}
static void gen64(Node *n, bool need);
static void push64(void);
static bool genf(Node *n, bool need);
static bool narrow(Node *n, int size, char *b) { /* the last bytes of a whole number in memory */
    int32_t off = n->t->size - size;
    if (n->k == N_DEREF) return place(n->a, off, b);
    if (n->k != N_VAR || n->s->reg) return false;
    if (n->s->k == S_LOCAL || n->s->k == S_PARAM) snprintf(b, OPL, "%ld(a6)", (long)(n->s->v + off)); else snprintf(b, OPL, off ? "%s%+ld" : "%s", n->s->lab, (long)off);
    return true;
}
static bool whole(Type *t) { return !isst(t) && !isfl(t) && t->k != TY_LL && t->k != TY_VOID && t->k != TY_FUNC; }
static void call(Node *n) {
    char b[OPL]; int32_t bytes = 0; const int d0 = depth;
    for (Node *a = n->b; a; a = a->next) {
        Node *v = strip(a->a);
        if (v->t->k == TY_STRUCT) {
            int32_t z = v->t->size; int l = new_label(); addr(v); out("\tlea\t%ld(a0),a0\n\tmove.w\t#%ld,d1\n.l%d:\tmove.w\t-(a0),-(sp)\n\tdbra\td1,.l%d\n", (long)z, (long)(z / 2 - 1), l, l); bytes += z; continue;
        }
        if (infp(v->t)) { gen(v, true); out("\tfmove.%c\tfp0,-(sp)\n", v->t->size == 8 ? 'd' : 's'); bytes += v->t->size; continue; }
        if (is8(v->t)) { gen(v, true); push64(); bytes += 8; continue; }
        Node *c = v; if (c->k == N_CAST && c->t->size == 4 && whole(c->t) && whole(c->a->t)) c = c->a;
        if (v->k == N_NUM && !v->v) out("\tclr.l\t-(sp)\n");
        else if (v->k == N_NUM && v->v >= -32768 && v->v <= 32767) out("\tpea\t%ld.w\n", (long)v->v);
        else if (operand(v, b)) out("\tmove.l\t%s,-(sp)\n", b);
        else if (c->k == N_VAR && c->s->reg && c->s->reg < 14 && c->t->size < 4 && whole(c->t)) out("\tmove.l\t%s,-(sp)\n", rn[c->s->reg]);        /* registers hold whole longs */
        else if (c->t->k == TY_SHORT && !c->t->uns && memop(c, b)) out("\tmove.w\t%s,a0\n\tmove.l\ta0,-(sp)\n", b);           /* a0 gets a whole long, too */
        else if ((v->k == N_ADDR || (v->k == N_ADD && v->t->k == TY_PTR)) && place(v, 0, b)) out("\tpea\t%s\n", b);
        else { gen(v, true); push(); }
        bytes += 4;
    }
    if (n->s) { out("\tpea\t%ld(a6)\n", (long)n->s->v); bytes += 4; }
    if (n->a->k == N_VAR && n->a->s->k == S_FUNC) out("\tjsr\t%s\n", n->a->s->lab);
    else if (strip(n->a)->t->k == TY_PTR && operand(n->a, b) && b[0] != '#') { if (b[0] == 'a') out("\tjsr\t(%s)\n", b); else out("\tmove.l\t%s,a0\n\tjsr\t(a0)\n", b); }
    else { gen(n->a, true); out("\tmove.l\td0,a0\n\tjsr\t(a0)\n"); }
    depth = d0;
    if (d0) { if (bytes) { out("\tadd.l\t#%ld,sp\n", (long)bytes); depth = d0; } }
    else { pend += bytes; if (pend > 64) unstack(); }
    if (n->s) out("\tlea\t%ld(a6),a0\n\tmove.l\ta0,d0\n", (long)n->s->v);
}

/* ---- long long: values in d0 (high) and d1 (low) ---- */
static void push64(void) { out("\tmovem.l\td0-d1,-(sp)\n"); }
static void op64(int k, bool uns) {             /* d0:d1 = d0:d1 op the pair on the stack, which goes; a0 and a1 are kept */
    static const char *const nm[] = { "add", "sub", "mul", "div", "mod", "and", "or", "eor", "shl", "shr" };
    if (k == N_ADD || k == N_SUB) out("\t%s.l\t4(sp),d1\n\tmove.l\t(sp),d2\n\t%sx.l\td2,d0\n\taddq.l\t#8,sp\n", nm[k - N_ADD], nm[k - N_ADD]);
    else if (k == N_AND || k == N_OR) out("\t%s.l\t(sp)+,d0\n\t%s.l\t(sp)+,d1\n", nm[k - N_ADD], nm[k - N_ADD]);
    else if (k == N_XOR) out("\tmove.l\t(sp)+,d2\n\teor.l\td2,d0\n\tmove.l\t(sp)+,d2\n\teor.l\td2,d1\n");
    else out("\tjsr\t__ll%s%s\n\taddq.l\t#8,sp\n", uns && k != N_MUL && k != N_SHL ? "u" : "", nm[k - N_ADD]);
}
static void widen(Type *t) { if (t->k == TY_LL) return; out("\tmove.l\td0,d1\n"); if (t->uns || t->k == TY_PTR) out("\tmoveq\t#0,d0\n"); else out(g_cpu ? "\tsmi\td0\n\textb.l\td0\n" : "\tsmi\td0\n\text.w\td0\n\text.l\td0\n"); }     /* MOVE has set the flags */
static void store64(Type *t, const char *to) { if (is8(t)) out("\tmovem.l\td0-d1,%s\n", to); else out("\tmove.%c\td1,%s\n", szc(t), to); }
/* the 68020 and later: a number of 32 bits that was made longer needs no routine, and shifts by a constant do not either */
static Node *was32(Node *n, bool *uns) {
    if (n->k != N_CAST || n->t->k != TY_LL) return NULL;
    Type *t = n->a->t; if (t->k == TY_LL || isfl(t) || isst(t) || t->k == TY_VOID) return NULL;
    *uns = t->uns || t->k == TY_PTR; return n->a;
}
static bool next32(const char *b, char *to) {   /* the operand 4 bytes on */
    char *e; long v = strtol(b, &e, 10); if (e != b && e[0] == '(' && e[1] == 'a') { snprintf(to, OPL, "%ld%s", v + 4, e); return true; }
    if (b[0] == '(' && b[1] == 'a' && b[3] == ')' && !b[4]) { snprintf(to, OPL, "4%s", b); return true; }
    return false;
}
static void lshift(const char *op, int n, const char *r) { for (; n > 0; n -= 8) out("\t%s.l\t#%d,%s\n", op, n > 8 ? 8 : n, r); }
static bool quick64(Node *n) {
    char b[OPL], b2[OPL]; bool ua, ub; Node *x, *y; if (!g_cpu) return false;
    if (n->k == N_MUL && (x = was32(n->a, &ua)) && (y = was32(n->b, &ub)) && ua == ub) {
        if (simple(x) && !simple(y)) { Node *z = x; x = y; y = z; }
        if (y->t->size == 4 && operand(y, b) && b[0] != 'a') { gen(x, true); out("\tmove.l\td0,d1\n\tmul%c.l\t%s,d0:d1\n", ua ? 'u' : 's', b); return true; }
        if (simple(y)) { gen(x, true); loadsimple(y, "d1"); } else { gen(y, true); push(); gen(x, true); out("\tmove.l\t(sp)+,d1\n"); }
        out("\tmul%c.l\td0,d0:d1\n", ua ? 'u' : 's'); return true;
    }
    if (n->k == N_ADD || n->k == N_SUB) {
        const char *op = n->k == N_ADD ? "add" : "sub"; x = n->a;
        y = was32(n->b, &ub); if (!(y && ub) && n->k == N_ADD) { y = was32(n->a, &ub); x = n->b; }
        if (y && ub) {
            if (y->t->size == 4 && operand(y, b)) { gen(x, true); out("\tmoveq\t#0,d2\n\t%s.l\t%s,d1\n\t%sx.l\td2,d0\n", op, b, op); return true; }
            gen(y, true); push(); gen(x, true); out("\tmoveq\t#0,d2\n\t%s.l\t(sp)+,d1\n\t%sx.l\td2,d0\n", op, op); return true;
        }
        x = n->a; y = n->b; if (n->k == N_ADD && x->k == N_VAR && y->k != N_VAR) { x = n->b; y = n->a; }
        if (y->k == N_VAR && memop(y, b) && next32(b, b2)) { gen(x, true); out("\t%s.l\t%s,d1\n\tmove.l\t%s,d2\n\t%sx.l\td2,d0\n", op, b2, b, op); return true; }
        return false;
    }
    if (n->k == N_AND && n->b->k == N_NUM && !n->b->hi) { gen(n->a, true); out("\tmoveq\t#0,d0\n\tand.l\t#%ld,d1\n", (long)n->b->v); return true; }
    if ((n->k == N_SHR || n->k == N_SHL) && n->b->k == N_NUM && n->b->v > 0 && n->b->v < 64) {
        int k = n->b->v; const char *sh = n->op ? "lsr" : "asr"; gen(n->a, true);
        if (n->k == N_SHR) {
            if (k >= 32) { out("\tmove.l\td0,d1\n"); if (n->op) out("\tmoveq\t#0,d0\n"); else out("\tsmi\td0\n\textb.l\td0\n"); lshift(sh, k - 32, "d1"); return true; }
            if (k <= 8) out("\tlsr.l\t#%d,d1\n\tbfins\td0,d1{0:%d}\n\t%s.l\t#%d,d0\n", k, k, sh, k); else out("\tmoveq\t#%d,d2\n\tlsr.l\td2,d1\n\tbfins\td0,d1{0:%d}\n\t%s.l\td2,d0\n", k, k, sh);
            return true;
        }
        if (k >= 32) { out("\tmove.l\td1,d0\n\tmoveq\t#0,d1\n"); lshift("lsl", k - 32, "d0"); return true; }
        lshift("lsl", k, "d0"); out("\tbfextu\td1{0:%d},d2\n\tor.l\td2,d0\n", k); lshift("lsl", k, "d1"); return true;
    }
    return false;
}
static void gen64(Node *n, bool need) {
    char b[OPL];
    switch (n->k) {
    case N_NUM: if (need) out("\tmove.l\t#%ld,d0\n\tmove.l\t#%ld,d1\n", (long)n->hi, (long)n->v); return;
    case N_VAR: case N_DEREF: if (memop(n, b)) { if (need) out("\tmovem.l\t%s,d0-d1\n", b); return; } to_a0(n->a); out("\tmovem.l\t(a0),d0-d1\n"); return;
    case N_CAST:
        if (isfl(n->a->t)) { Node d = *n; static Type dbl = { TY_DOUBLE, 8, 2 }; d.t = &dbl; if (!need) { gen(n->a, false); return; } gen(n->a->t->k == TY_DOUBLE ? n->a : &d, true); if (g_fpu) out("\tfmove.d\tfp0,-(sp)\n"); else push64(); out("\tjsr\t__fp_d2%s\n\taddq.l\t#8,sp\n", n->t->uns ? "ull" : "ll"); return; }
        gen(n->a, need); if (need) widen(n->a->t); return;
    case N_NEG: gen(n->a, need); if (need) out("\tneg.l\td1\n\tnegx.l\td0\n"); return;
    case N_NOT: gen(n->a, need); if (need) out("\tnot.l\td0\n\tnot.l\td1\n"); return;
    case N_ASSIGN: gen(n->b, true); if (memop(n->a, b)) { store64(n->t, b); return; } push64(); addr(n->a); out("\tmovem.l\t(sp)+,d0-d1\n\tmovem.l\td0-d1,(a0)\n"); return;
    case N_PREINC: case N_POSTINC: {
        const char *op = n->v < 0 ? "sub" : "add"; int l = new_label(); addr(n->a); if (need && n->k == N_POSTINC) out("\tmovem.l\t(a0),d0-d1\n");
        out("\t%sq.l\t#1,4(a0)\n\tbcc\t.l%d\n\t%sq.l\t#1,(a0)\n.l%d:\n", op, l, op, l); if (need && n->k == N_PREINC) out("\tmovem.l\t(a0),d0-d1\n"); return; }
    case N_CALL: call(n); return;
    }
    if (quick64(n)) return;
    gen(n->b, true); push64(); gen(n->a, true); op64(n->k, n->op != 0);
}
static void opassign64(Node *n, bool need) {    /* one side at least is long long: a op= b */
    Type *t = n->a->t; char b[OPL]; Sym *rv = n->a->k == N_VAR && n->a->s->reg ? n->a->s : NULL;
    gen(n->b, true); push64();
    if (rv) { out("\tmove.l\t%s,d0\n", rn[rv->reg]); strcpy(b, rn[rv->reg]); } else { addr(n->a); strcpy(b, "(a0)"); if (t->k == TY_LL) out("\tmovem.l\t(a0),d0-d1\n"); else load(t, "(a0)", "d0"); }
    widen(t); op64(n->op, n->v != 0);
    if (rv) { clean(t, "d1"); out("\tmove.l\td1,%s\n", b); } else store64(t, b);
    if (need && t->k != TY_LL) { if (!rv) clean(t, "d1"); out("\tmove.l\td1,d0\n"); }
}

/* ---- fractions ---- */
/* With an FPU a value is in fp0; fp0 and fp1 are scratch. Without one a double is in d0-d1, a float in d0, and the
 * library calculates. What is stored is what the type says; in between everything is a double. */
static Type t_dbl = { TY_DOUBLE, 8, 2 };
static bool fcalls(Node *n) { if (!n) return false; if (n->k == N_CALL || isfl(n->t) || (n->k == N_CAST && isfl(n->a->t))) return true; return fcalls(n->a) || fcalls(n->b) || fcalls(n->c); }       /* does it disturb fp0? */
static int fconst(int32_t hi, int32_t lo, bool dbl) {   /* a constant in memory */
    char k[9], b[32]; int id; for (int i = 0; i < 4; i++) { k[i] = (char)(hi >> (24 - 8 * i)); k[4+i] = (char)(lo >> (24 - 8 * i)); } k[8] = 0;
    id = str_const(k, dbl ? 8 : 4); (void)b; return id;
}
/* n as the source of an FPU instruction, if that needs no code before it: the size to *z */
static bool fsource(Node *n, char *z, char *b) {
    if (n->k == N_VAR && n->s->reg >= 14) { *z = 'x'; strcpy(b, rn[n->s->reg]); return true; }
    if (n->k == N_NUM) {
        Bits x = n->t->k == TY_FLOAT ? _fp_s2d((uint32_t)n->v) : (Bits)(uint32_t)n->hi << 32 | (uint32_t)n->v; int64_t w = (int64_t)_fp_d2ll(x);
        if (w >= -32768 && w < 32768 && _fp_ll2d((Bits)w) == x) { *z = w >= -128 && w < 128 ? 'b' : 'w'; snprintf(b, OPL, "#%ld", (long)w); return true; }
        if (_fp_s2d(_fp_d2s(x)) == x) { *z = 's'; snprintf(b, OPL, "S%d_%d", g_fileno, fconst((int32_t)_fp_d2s(x), 0, false)); return true; }
        *z = 'd'; snprintf(b, OPL, "S%d_%d", g_fileno, fconst(n->hi, n->v, true)); return true;
    }
    if (n->k == N_CAST && n->t->k == TY_DOUBLE) {
        Node *a = n->a; if (a->t->k == TY_FLOAT) return fsource(a, z, b); if (a->t->k == TY_LL || a->t->k == TY_PTR || isst(a->t)) return false;
        if (a->t->uns) return false; if (a->k == N_CAST && a->t->size == 4 && a->a->t->k != TY_LL && !isfl(a->a->t) && !isst(a->a->t) && !a->a->t->uns) a = a->a;
        if (a->k == N_VAR && a->s->reg >= 3 && a->s->reg <= 7) { *z = 'l'; strcpy(b, rn[a->s->reg]); return true; }
        if (!memop(a, b)) return false; *z = szc(a->t); return true;
    }
    if (isfl(n->t) && (memop(n, b) || autoinc(n, b))) { *z = n->t->size == 8 ? 'd' : 's'; return true; }
    return false;
}
static void fload(const char *op, char z, const char *b) { out("\tf%s.%c\t%s,fp0\n", op, z, b); }
static void toint(void) { if (g_cpu == 40) out("\tjsr\t__ftoi\n"); else out("\tfintrz.x\tfp0\n\tfmove.l\tfp0,d0\n"); }     /* the 68040 has no FINTRZ */
static void f2int(Node *n) {                    /* a fraction's value to a whole number in d0 */
    Type *t = n->t; Node d = *n; d.t = &t_dbl; gen(n->a->t->k == TY_DOUBLE ? n->a : &d, true);
    if (t->uns && t->size == 4) { if (g_fpu) out("\tfmove.d\tfp0,-(sp)\n"); else push64(); out("\tjsr\t__fp_d2ll\n\taddq.l\t#8,sp\n\tmove.l\td1,d0\n"); return; }
    if (g_fpu) toint(); else { push64(); out("\tjsr\t__fp_d2l\n\taddq.l\t#8,sp\n"); }
    if (t->size < 4) clean(t, "d0");
}
static const char *const fops[] = { "add", "sub", "mul", "div" };
static bool genf(Node *n, bool need) {          /* false: the ordinary code will do */
    char b[OPL], z; Node *l = n->a, *r = n->b; Type *t = n->t; g_usesfp = true;
    if (!g_fpu) {
        switch (n->k) {
        case N_NEG: gen(l, need); if (need) out("\tbchg\t#31,d0\n"); return true;
        case N_CAST: {
            Type *f = l->t; gen(l, need); if (!need || f->k == t->k) return true;
            if (f->k == TY_FLOAT) out("\tmove.l\td0,-(sp)\n\tjsr\t__fp_s2d\n\taddq.l\t#4,sp\n");
            else if (f->k == TY_LL) { push64(); out("\tjsr\t__fp_%sll2d\n\taddq.l\t#8,sp\n", f->uns ? "u" : ""); }
            else if (f->k != TY_DOUBLE) out("\tmove.l\td0,-(sp)\n\tjsr\t__fp_%sl2d\n\taddq.l\t#4,sp\n", f->uns && f->size == 4 ? "u" : "");
            if (t->k == TY_FLOAT) { push64(); out("\tjsr\t__fp_d2s\n\taddq.l\t#8,sp\n"); }
            return true; }
        case N_ADD: case N_SUB: case N_MUL: case N_DIV: if (!need) { gen(l, false); gen(r, false); return true; } gen(r, true); push64(); gen(l, true); push64(); out("\tjsr\t__fp_%s\n\tlea\t16(sp),sp\n", fops[n->k - N_ADD]); return true;
        }
        if (t->k == TY_DOUBLE) { gen64(n, need); return true; }
        return false;
    }
    switch (n->k) {
    case N_NUM: case N_VAR: if (!need) return true; fsource(n, &z, b); fload("move", z, b); return true;
    case N_DEREF: if (autoinc(n, b) || memop(n, b)) ; else { to_a0(l); strcpy(b, "(a0)"); } fload("move", t->size == 8 ? 'd' : 's', b); return true;
    case N_NEG: gen(l, need); if (need) out("\tfneg.x\tfp0\n"); return true;
    case N_CALL: call(n); return true;
    case N_CAST: {
        Type *f = l->t; if (!need) { gen(l, false); return true; }
        if (t->k == TY_DOUBLE && fsource(n, &z, b)) { fload("move", z, b); return true; }
        gen(l, true); if (f->k == t->k) return true;
        if (f->k == TY_LL) {                    /* high * 2^32 + low, both exact */
            int e = new_label(); out("\tfmove.l\td0,fp0\n"); if (f->uns) { out("\ttst.l\td0\n\tbpl\t.l%d\n\tfadd.s\t#4294967296,fp0\n.l%d:\n", e, e); e = new_label(); }
            out("\tfmul.s\t#4294967296,fp0\n\tfadd.l\td1,fp0\n\ttst.l\td1\n\tbpl\t.l%d\n\tfadd.s\t#4294967296,fp0\n.l%d:\n", e, e);
        } else if (f->k != TY_FLOAT && f->k != TY_DOUBLE) { out("\tfmove.l\td0,fp0\n"); if (f->uns && f->size == 4) { int e = new_label(); out("\ttst.l\td0\n\tbpl\t.l%d\n\tfadd.s\t#4294967296,fp0\n.l%d:\n", e, e); } }
        if (t->k == TY_FLOAT) out("\tfmove.s\tfp0,-(sp)\n\tfmove.s\t(sp)+,fp0\n");
        return true; }
    case N_ADD: case N_SUB: case N_MUL: case N_DIV:
        if (!need) { gen(l, false); gen(r, false); return true; }
        if (fsource(r, &z, b) && b[strlen(b)-1] != '+') { gen(l, true); fload(fops[n->k - N_ADD], z, b); return true; }
        if ((n->k == N_ADD || n->k == N_MUL) && fsource(l, &z, b) && b[strlen(b)-1] != '+') { gen(r, true); fload(fops[n->k - N_ADD], z, b); return true; }
        gen(r, true); if (fsource(l, &z, b) && b[strlen(b)-1] != '+') out("\tfmove.x\tfp0,fp1\n\tfmove.%c\t%s,fp0\n\tf%s.x\tfp1,fp0\n", z, b, fops[n->k - N_ADD]);
        else { out("\tfmove.d\tfp0,-(sp)\n"); gen(l, true); out("\tf%s.d\t(sp)+,fp0\n", fops[n->k - N_ADD]); }
        return true;
    case N_ASSIGN: {
        char s = t->size == 8 ? 'd' : 's'; Node *v = r; if (s == 's' && !need && r->k == N_CAST && isfl(r->a->t)) v = r->a;       /* the store rounds */
        if (l->k == N_VAR && l->s->reg >= 14) { gen(v, true); out("\tfmove.x\tfp0,%s\n", rn[l->s->reg]); return true; }
        if (memop(l, b) || autoinc(l, b)) { gen(v, true); out("\tfmove.%c\tfp0,%s\n", s, b); return true; }
        gen(v, true); if (fcalls(l)) { bool d = l->k == N_DEREF && !fcalls(l->a); if (!d) out("\tfmove.d\tfp0,-(sp)\n"); addr(l); if (!d) out("\tfmove.d\t(sp)+,fp0\n"); } else addr(l);
        out("\tfmove.%c\tfp0,(a0)\n", s); return true; }
    }
    return false;
}
static void fcompare(Node *n, int lab, bool sense) {
    static const char *const cs[] = { "eq","ne","lt","le","gt","ge" }, *const cn[] = { "ne","eq","ge","gt","le","lt" }, *const ft[] = { "eq","ne","olt","ole","ogt","oge" }, *const fn_[] = { "ne","eq","uge","ugt","ule","ult" };
    char b[OPL], z; int k = n->k - N_EQ; g_usesfp = true;
    if (!g_fpu) { gen(n->b, true); push64(); gen(n->a, true); push64(); out("\tjsr\t__fp_cmp%c\n\tlea\t16(sp),sp\n\ttst.l\td0\n\tb%s\t.l%d\n", k >= 4 ? 'g' : 'l', (sense ? cs : cn)[k], lab); return; }
    if (n->b->k == N_NUM && !n->b->v && !n->b->hi) { if (n->a->k == N_VAR && n->a->s->reg >= 14) out("\tftst.x\t%s\n", rn[n->a->s->reg]); else { gen(n->a, true); out("\tftst.x\tfp0\n"); } }
    else if (fsource(n->b, &z, b) && b[strlen(b)-1] != '+') { gen(n->a, true); fload("cmp", z, b); }
    else { gen(n->b, true); out("\tfmove.d\tfp0,-(sp)\n"); gen(n->a, true); out("\tfcmp.d\t(sp)+,fp0\n"); }
    out("\tfb%s\t.l%d\n", (sense ? ft : fn_)[k], lab);
}

static void gen_assign(Node *n, bool need) {
    char d[OPL], s[OPL]; Type *t = n->t; Node *l = n->a, *r = n->b;
    if (t->k == TY_STRUCT) {
        if (simple(l) || memop(l, d) || (l->k == N_DEREF && operand(l->a, d))) { gen(r, true); out("\tmove.l\td0,a1\n"); addr(l); }
        else { gen(r, true); push(); addr(l); out("\tmove.l\t(sp)+,a1\n"); }
        if (need) out("\tmove.l\ta0,-(sp)\n");
        copy(t->size); if (need) out("\tmove.l\t(sp)+,d0\n");
        return;
    }
    Sym *rv = l->k == N_VAR && l->s->reg ? l->s : NULL;
    if (rv) {
        if (!need && simple(r) && rn[rv->reg][0] == 'd') { loadsimple(r, rn[rv->reg]); return; }
        if (!need && operand(r, s)) { out("\tmove.l\t%s,%s\n", s, rn[rv->reg]); return; }
        gen(r, true); out("\tmove.l\td0,%s\n", rn[rv->reg]); return;
    }
    if (memop(l, d) || autoinc(l, d)) {
        Node *q = strip(r);
        if (!need && q->k == N_NUM) {           /* no CLR to what a pointer or a number says: it reads first on a 68000, and that may be hardware */
            if (!q->v && l->k == N_VAR) out("\tclr.%c\t%s\n", szc(t), d);
            else if (t->size == 4 && q->v >= -128 && q->v <= 127) out("\tmoveq\t#%ld,d0\n\tmove.l\td0,%s\n", (long)q->v, d);
            else out("\tmove.%c\t#%ld,%s\n", szc(t), (long)q->v, d);
            return; }
        if (!need && t->size < 4 && whole(t)) { /* only the low part is stored: nothing has to be cut off or extended before */
            Node *w = r; while (w->k == N_CAST && whole(w->t) && whole(w->a->t) && w->t->size >= t->size && w->a->t->size >= t->size) w = w->a;
            if (whole(w->t) && w->t->size > t->size && narrow(w, t->size, s)) { out("\tmove.%c\t%s,%s\n", szc(t), s, d); return; }
            if (w->k == N_VAR && w->s->reg && w->s->reg < (t->size == 1 ? 10 : 14)) { out("\tmove.%c\t%s,%s\n", szc(t), rn[w->s->reg], d); return; }
            if (w != r) { r = w; q = strip(r); }
        }
        if (!need && ((q->t->size == t->size && (memop(q, s) || autoinc(q, s))) || (t->size == 4 && operand(q, s)))) { out("\tmove.%c\t%s,%s\n", szc(t), s, d); return; }
        gen(r, true); store(t, d); return;
    }
    if (simple(r)) { addr(l); if (!need && strip(r)->k == N_NUM) out("\tmove.%c\t#%ld,(a0)\n", szc(t), (long)strip(r)->v); else { loadsimple(r, "d0"); store(t, "(a0)"); } return; }
    if (l->k == N_DEREF && simple(l->a)) { gen(r, true); loadsimple(l->a, "a0"); store(t, "(a0)"); return; }
    gen(r, true); push(); addr(l); out("\tmove.l\t(sp)+,d0\n"); store(t, "(a0)");
}
/* a constant as an instruction of this size takes it */
static long fit(int32_t v, char sz) { return sz == 'b' ? (int8_t)v : sz == 'w' ? (int16_t)v : v; }
static void gen_opassign(Node *n, bool need) {
    char d[OPL]; Type *t = n->t; Node *l = n->a; const char *op = dirop(n->op); Sym *rv = l->k == N_VAR && l->s->reg ? l->s : NULL;
    if (t->k == TY_LL || n->b->t->k == TY_LL) { opassign64(n, need); return; }
    if (rv) strcpy(d, rn[rv->reg]);
    if (rv || memop(l, d)) {
        if (op) {
            char s = rv ? 'l' : szc(t);
            if (strip(n->b)->k == N_NUM) out("\t%s.%c\t#%ld,%s\n", op, s, fit(strip(n->b)->v, s), d); else { gen(n->b, true); out("\t%s.%c\td0,%s\n", op, s, d); }
            if (rv && t->size < 4) clean(t, d);
            if (need) { if (rv) out("\tmove.l\t%s,d0\n", d); else load(t, d, "d0"); }
            return;
        }
        static Type i32 = { TY_INT, 4, 2 };
        Node *a = cmalloc(sizeof *a), *b = cmalloc(sizeof *b), *c = cmalloc(sizeof *c), *e = cmalloc(sizeof *e);
        memset(a, 0, sizeof *a); a->k = N_CAST; a->t = &i32; a->a = l; *b = *a; b->k = n->op; b->a = t->size < 4 ? a : l; b->b = n->b; b->op = (int)n->v;
        *c = *a; c->t = t; c->a = b; *e = *a; e->k = N_ASSIGN; e->t = t; e->a = l; e->b = c; gen_assign(e, need); return;
    }
    if (op && !need && strip(n->b)->k == N_NUM) { addr(l); out("\t%s.%c\t#%ld,(a0)\n", op, szc(t), fit(strip(n->b)->v, szc(t))); return; }
    if (op && !need) { gen(n->b, true); if (l->k == N_DEREF && simple(l->a)) loadsimple(l->a, "a0"); else { push(); addr(l); out("\tmove.l\t(sp)+,d0\n"); } out("\t%s.%c\td0,(a0)\n", op, szc(t)); return; }
    gen(n->b, true); push(); addr(l); load(t, "(a0)", "d0"); out("\tmove.l\t(sp)+,d1\n"); arith(n->op, n->v != 0, "d1"); clean(t, "d0"); store(t, "(a0)");
}
static void gen_inc(Node *n, bool need) {
    char d[OPL]; Type *t = n->t; Node *l = n->a; Sym *rv = l->k == N_VAR && l->s->reg ? l->s : NULL; bool post = n->k == N_POSTINC;
    if (rv) strcpy(d, rn[rv->reg]); else if (!memop(l, d)) { addr(l); strcpy(d, "(a0)"); }
    if (post && need) { if (rv) out("\tmove.l\t%s,d0\n", d); else load(t, d, "d0"); }
    out("\t%s.%c\t#%ld,%s\n", n->v < 0 ? "sub" : "add", rv ? 'l' : szc(t), (long)(n->v < 0 ? -n->v : n->v), d);
    if (rv && t->size < 4) clean(t, d);
    if (!post && need) { if (rv) out("\tmove.l\t%s,d0\n", d); else load(t, d, "d0"); }
}

/* n's value to d0 (a structure's: its address); if not needed, only what it does */
static void gen(Node *n, bool need) {
    char b[OPL]; int l1, l2;
    if (n->t->k == TY_LL && n->k != N_COMMA && n->k != N_COND && n->k != N_OPASSIGN) { gen64(n, need); return; }
    if (isfl(n->t) && n->k != N_COMMA && n->k != N_COND && genf(n, need)) return;
    switch (n->k) {
    case N_NUM: if (need) out("\tmove.l\t#%ld,d0\n", (long)n->v); return;
    case N_STR: if (need) out("\tmove.l\t#S%d_%d,d0\n", g_fileno, str_label(n->str, n->v)); return;
    case N_ADDR: if (!need) return; if (operand(n, b)) out("\tmove.l\t%s,d0\n", b); else { addr(n->a); out("\tmove.l\ta0,d0\n"); } return;
    case N_VAR: case N_DEREF:
        if (!need && n->k == N_VAR) return;
        if (isst(n->t)) { addr(n); out("\tmove.l\ta0,d0\n"); return; }
        if (n->k == N_VAR && n->s->reg) { out("\tmove.l\t%s,d0\n", rn[n->s->reg]); return; }
        if (memop(n, b) || autoinc(n, b)) { load(n->t, b, "d0"); return; }
        to_a0(n->a); load(n->t, "(a0)", "d0"); return;
    case N_CAST:
        if (need && n->t->k != TY_VOID && isfl(n->a->t) && !isfl(n->t)) { f2int(n); return; }
        gen(n->a, need && n->t->k != TY_VOID); if (!need || n->t->k == TY_VOID || isst(n->a->t)) return;
        if (n->a->t->k == TY_LL) out("\tmove.l\td1,d0\n");
        if (n->t->size < n->a->t->size || (n->t->size < 4 && n->t->size == n->a->t->size && n->t->uns != n->a->t->uns)) clean(n->t, "d0");
        else if (n->t->size == 2 && n->a->t->size == 1 && n->t->uns && !n->a->t->uns) clean(n->t, "d0");
        return;
    case N_NEG: gen(n->a, need); if (need) out("\tneg.l\td0\n"); return;
    case N_NOT: gen(n->a, need); if (need) out("\tnot.l\td0\n"); return;
    case N_COMMA: gen(n->a, false); gen(n->b, need); return;
    case N_ASSIGN: gen_assign(n, need); return;
    case N_OPASSIGN: gen_opassign(n, need); return;
    case N_PREINC: case N_POSTINC: gen_inc(n, need); return;
    case N_CALL: call(n); if (need && n->t->size < 4 && n->t->k != TY_VOID && !isst(n->t)) clean(n->t, "d0"); return;
    case N_COND: l1 = new_label(); l2 = new_label(); jump(n->a, l1, false); gen(n->b, need); out("\tbra\t.l%d\n.l%d:\n", l2, l1); gen(n->c, need); out(".l%d:\n", l2); return;
    case N_LNOT: case N_LAND: case N_LOR: case N_EQ: case N_NE: case N_LT: case N_LE: case N_GT: case N_GE:
        l1 = new_label(); if (!need) { jump(n, l1, false); out(".l%d:\n", l1); return; }
        l2 = new_label(); jump(n, l1, false); out("\tmoveq\t#1,d0\n\tbra\t.l%d\n.l%d:\tmoveq\t#0,d0\n.l%d:\n", l2, l1, l2); return;
    default:
        if (!need) { gen(n->a, false); gen(n->b, false); return; }
        binop(n);
    }
}
static void compare(Node *n, int lab, bool sense) {
    static const char *const cs[] = { "eq","ne","lt","le","gt","ge" }, *const cu[] = { "eq","ne","lo","ls","hi","hs" }; static const int inv[] = { 1, 0, 5, 4, 3, 2 };
    char b[OPL]; int k = n->k - N_EQ; bool uns = n->op != 0; Node *a = strip(n->a), *r = strip(n->b);
    if (!sense) k = inv[k];
    if (isfl(n->a->t)) { fcompare(n, lab, sense); return; }
    if (n->a->t->k == TY_LL) { gen(n->b, true); push64(); gen(n->a, true); out("\tjsr\t__ll%scmp\n\taddq.l\t#8,sp\n\ttst.l\td0\n\tb%s\t.l%d\n", uns ? "u" : "", cs[k], lab); return; }
    if (r->k == N_NUM && a->k == N_CAST && a->t->size == 4 && a->a->t->size < 4 && !isst(a->a->t) && a->a->k != N_CALL) {      /* a small variable against a constant: compare it as it is */
        Node *m = a->a; int32_t v = r->v; Type *t = m->t; bool fit = t->size == 1 ? (t->uns ? v >= 0 && v < 256 : v >= -128 && v < 128) : t->uns ? v >= 0 && v < 65536 : v >= -32768 && v < 32768;
        if (fit && (memop(m, b) || (autoinc(m, b)))) { if (v) out("\tcmp.%c\t#%ld,%s\n", szc(t), (long)v, b); else out("\ttst.%c\t%s\n", szc(t), b); out("\tb%s\t.l%d\n", (t->uns ? cu : cs)[k], lab); return; }
    }
    if (r->k == N_NUM && !r->v) { if (operand(a, b) && b[0] != 'a' && b[0] != '#') out("\ttst.l\t%s\n", b); else { gen(a, true); out("\ttst.l\td0\n"); } }
    else if (r->k == N_NUM && r->v >= -128 && r->v <= 127) {
        char c[OPL]; static const int turn[] = { 0, 1, 4, 5, 2, 3 };
        if (!operand(a, c) || c[0] == '#') { gen(a, true); withconst("cmp", r->v, "d0", "d1"); }
        else { out("\tmoveq\t#%ld,d0\n", (long)r->v); if ((c[0] == 'd' || c[0] == 'a') && !c[2]) out("\tcmp.l\td0,%s\n", c); else { out("\tcmp.l\t%s,d0\n", c); k = turn[k]; } }
    }
    else if (r->k == N_NUM && !uns && in16(r) && in16(a) && a->k != N_VAR) { gen(a, true); out("\tcmp.w\t#%ld,d0\n", (long)r->v); }
    else if (operand(r, b)) { char c[OPL]; if (operand(a, c) && (c[0] == 'd' || (c[0] == 'a' && c[1] != '6') || b[0] == '#') && c[0] != '#') out("\tcmp.l\t%s,%s\n", b, c); else { gen(a, true); out("\tcmp.l\t%s,d0\n", b); } }
    else if (simple(r)) { gen(a, true); loadsimple(r, "d1"); out("\tcmp.l\td1,d0\n"); }
    else { gen(r, true); push(); gen(a, true); out("\tcmp.l\t(sp)+,d0\n"); }
    out("\tb%s\t.l%d\n", (uns ? cu : cs)[k], lab);
}
static void jump(Node *n, int lab, bool sense) {
    char b[OPL]; int l;
    switch (n->k) {
    case N_NUM: if ((n->v || (n->t->k == TY_LL && n->hi)) == sense) out("\tbra\t.l%d\n", lab); return;
    case N_LNOT: jump(n->a, lab, !sense); return;
    case N_LAND: case N_LOR:
        if ((n->k == N_LOR) == sense) { jump(n->a, lab, sense); jump(n->b, lab, sense); }
        else { l = new_label(); jump(n->a, l, !sense); jump(n->b, lab, sense); out(".l%d:\n", l); }
        return;
    case N_EQ: case N_NE: case N_LT: case N_LE: case N_GT: case N_GE: compare(n, lab, sense); return;
    case N_COMMA: gen(n->a, false); jump(n->b, lab, sense); return;
    }
    if (n->t->k == TY_LL) { gen(n, true); out("\tor.l\td1,d0\n\tb%s\t.l%d\n", sense ? "ne" : "eq", lab); return; }
    Node *m = strip(n); while (m->k == N_CAST && m->a->t->k != TY_LL && m->t->size >= m->a->t->size && !isst(m->a->t)) m = strip(m->a);
    if ((memop(m, b) || autoinc(m, b)) && !isst(m->t)) out("\ttst.%c\t%s\n", szc(m->t), b);
    else if (operand(m, b) && b[0] == 'd') out("\ttst.l\t%s\n", b);
    else { gen(n, true); out("\ttst.l\td0\n"); }
    out("\tb%s\t.l%d\n", sense ? "ne" : "eq", lab);
}

/* ---- statements ---- */
static void gswitch(Node *n) {
    int cnt = 0; int32_t lo = 0x7fffffff, hi = -0x7fffffff - 1; int def = n->op ? n->op : n->lab;
    for (Node *c = n->d; c; c = c->d) { cnt++; if (c->v < lo) lo = c->v; if (c->v > hi) hi = c->v; }
    gen(n->a, true);
    if (cnt >= 5 && (uint32_t)hi - (uint32_t)lo < (uint32_t)cnt * 3) {
        int t = new_label(); if (lo) out("\tsub.l\t#%ld,d0\n", (long)lo);
        out("\tcmp.l\t#%ld,d0\n\tbhi\t.l%d\n\tadd.w\td0,d0\n\tmove.w\t.l%d(pc,d0.w),d0\n\tjmp\t.l%d(pc,d0.w)\n.l%d:\n", (long)(hi - lo), def, t, t, t);
        for (int32_t v = lo;; v++) { int l = def; for (Node *c = n->d; c; c = c->d) if (c->v == v) l = c->lab; out("\tdc.w\t.l%d-.l%d\n", l, t); if (v == hi) break; }
    } else { for (Node *c = n->d; c; c = c->d) { if (c->v) withconst("cmp", c->v, "d0", "d1"); else out("\ttst.l\td0\n"); out("\tbeq\t.l%d\n", c->lab); } out("\tbra\t.l%d\n", def); }
}
static void line(Node *n) { if (O_debug && n->line) out("\tdbgline\t\"%s\",%d\n", n->file, n->line); }
static void stmt(Node *n) {
    int l;
    if (!n) return;
    switch (n->k) {
    case N_BLOCK: stmt(n->a); stmt(n->b); return;
    case N_EXPR: line(n); gen(n->a, false); return;
    case N_IF: {
        line(n); l = new_label(); if (n->a->k != N_NUM) jump(n->a, l, false); else if (!(n->a->v || (n->a->t->k == TY_LL && n->a->hi))) out("\tbra\t.l%d\n", l);
        stmt(n->b); if (n->c) { int e = new_label(); out("\tbra\t.l%d\n.l%d:\n", e, l); stmt(n->c); out(".l%d:\n", e); } else out(".l%d:\n", l); return; }
    case N_LOOP: {                              /* the test at the bottom: one branch a turn */
        l = new_label(); int t = new_label(); bool always = !n->a || (n->a->k == N_NUM && (n->a->v || (n->a->t->k == TY_LL && n->a->hi)));
        if (!always) out("\tbra\t.l%d\n", t);
        out(".l%d:\n", l); stmt(n->b); out(".l%d:\n", (int)n->v); if (n->c) stmt(n->c);
        if (always) out("\tbra\t.l%d\n", l); else { out(".l%d:\n", t); line(n); jump(n->a, l, true); }
        out(".l%d:\n", n->lab); return; }
    case N_DO: l = new_label(); out(".l%d:\n", l); stmt(n->b); out(".l%d:\n", (int)n->v); jump(n->a, l, true); out(".l%d:\n", n->lab); return;
    case N_SWITCH: line(n); gswitch(n); stmt(n->b); out(".l%d:\n", n->lab); return;
    case N_CASE: case N_LABEL: out(".l%d:\n", n->lab); return;
    case N_GOTO: line(n); out("\tbra\t.l%d\n", n->lab); return;
    case N_RETURN:
        line(n);
        if (n->a) {
            if (n->t->k == TY_STRUCT) { gen(n->a, true); out("\tmove.l\td0,a1\n\tmove.l\t8(a6),a0\n"); copy(n->t->size); out("\tmove.l\t8(a6),d0\n"); }
            else gen(n->a, true);
        }
        out("\tbra\t.l%d\n", retlab); return;
    case N_ASM:
        if (n->str) { line(n); unstack(); flags_d0 = false; (out)("%s%s\n", *n->str == ' ' || *n->str == '\t' || strchr(n->str, ':') ? "" : "\t", n->str); return; }
        l = new_label(); out("\tlea\t%ld(a6),a0\n\tmove.w\t#%ld,d1\n.l%d:\tclr.w\t(a0)+\n\tdbra\td1,.l%d\n", (long)n->s->v, (long)((n->s->t->size + 1) / 2 - 1), l, l); return;
    }
}

/* ---- which variables go in registers ---- */
static void count(Node *n, long w) {
    if (!n) return;
    if (n->k == N_VAR) n->s->use += w;
    if (n->k == N_CALL) { count(n->a, w); for (Node *a = n->b; a; a = a->next) count(a->a, w); return; }
    if (n->k == N_LOOP || n->k == N_DO) w = w < 10000 ? w * 8 : w;
    count(n->a, w); count(n->b, w); count(n->c, w);
}
static void allocate(Sym *locals) {
    int d = 3, a = 10, f = 14;
    for (;;) {
        Sym *m = NULL;
        for (Sym *s = locals; s; s = s->link) if (!s->reg && !s->addr && !isst(s->t) && (s->t->size <= 4 || infp(s->t)) && s->use > 2 && (!m || s->use > m->use) && (infp(s->t) ? s->t->k == TY_DOUBLE && f <= 19 : s->t->k == TY_PTR ? a <= 13 || d <= 7 : d <= 7)) m = s;
        if (!m) return;
        m->reg = infp(m->t) ? f++ : m->t->k == TY_PTR && a <= 13 ? a++ : d++;
    }
}
void gen_func(Sym *f, Node *body, Sym *locals, int32_t frame, Node *at, Node *end) {
    char list[24] = "", flist[12] = ""; int hd = 2, ha = 9, hf = 13; bool link = frame != 0;
    fn = f; retlab = new_label();
    if (frame > 32760) die("%s: more than 32K of local variables", f->name);
    count(body, 1); allocate(locals);
    for (Sym *s = locals; s; s = s->link) { if (s->reg >= 14) { if (s->reg > hf) hf = s->reg; } else if (s->reg >= 10) { if (s->reg > ha) ha = s->reg; } else if (s->reg > hd) hd = s->reg; if (s->k == S_PARAM) link = true; }
    if (f->t->base->k == TY_STRUCT) link = true;
    if (hd > 2) strcpy(list, hd == 3 ? "d3" : "d3-"); if (hd > 3) strcat(list, rn[hd]);
    if (ha > 9) { if (*list) strcat(list, "/"); strcat(list, "a2"); if (ha > 10) { strcat(list, "-"); strcat(list, rn[ha]); } }
    if (hf > 13) { strcpy(flist, "fp2"); if (hf > 14) { strcat(flist, "-"); strcat(flist, rn[hf]); } }
    (out)("%s:\n", f->lab); line(at);
    if (link) out("\tlink\ta6,#%ld\n", (long)-frame);
    if (*list) out("\tmovem.l\t%s,-(sp)\n", list);
    if (*flist) out("\tfmovem.x\t%s,-(sp)\n", flist);
    for (Sym *s = locals; s; s = s->link) if (s->k == S_PARAM && s->reg) { char b[32]; snprintf(b, sizeof b, "%ld(a6)", (long)s->v); if (s->reg >= 14) out("\tfmove.d\t%s,%s\n", b, rn[s->reg]); else if (s->reg >= 10) out("\tmove.l\t%s,%s\n", b, rn[s->reg]); else load(s->t, b, rn[s->reg]); }
    depth = 0; pend = 0; flags_d0 = false; stmt(body);
    char e[40]; int k = snprintf(e, sizeof e, "\tbra\t.l%d\n", retlab);         /* a last return just falls through */
    if (ch->n >= (size_t)k && !memcmp(ch->text + ch->n - k, e, (size_t)k)) ch->n -= (size_t)k;
    if (link && !*list && !*flist) pend = 0;    /* UNLK does it */
    unstack(); (out)(".l%d:\n", retlab); line(end);
    if (*flist) out("\tfmovem.x\t(sp)+,%s\n", flist);
    if (*list) out("\tmovem.l\t(sp)+,%s\n", list);
    if (link) out("\tunlk\ta6\n");
    out("\trts\n");
}
