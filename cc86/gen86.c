/* Trees to code for the 386 with 32 bits, one function at a time.
 * Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
 *
 * A value is in EAX, one of 8 bytes in EDX:EAX; ECX and EDX are scratch. EBX, ESI and EDI hold the variables that are used most,
 * always as whole longs, and a function gives them back as they were. Arguments are longs on the stack, the last one first. */
#include "gen86.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_bits = 32, g_x87, g_sprint;
Sym *g_fn;
int g_ret;
static int nlab;
int new_label(void)
{
    return ++nlab;
}
bool isst(Type *t)
{
    return t->k == TY_STRUCT || t->k == TY_ARRAY;
}
int log2of(int32_t v)
{
    int i;
    for (i = 0; i < 31; i++)
    {
        if (v == (int32_t)1 << i)
        {
            return i;
        }
    }
    return -1;
}
static const char *const rn[] = { "", "ebx", "esi", "edi" };
static const char *const fops[] = { "add", "sub", "mul", "div" };
static void gen(Node *n, bool need);
static void jump(Node *n, int lab, bool sense);

/* ---- looking at trees ---- */
static Node *strip(Node *n)                     /* casts that change nothing */
{
    while (n->k == N_CAST && !isfl(n->t) && !isfl(n->a->t) && n->t->size == 4 && n->a->t->size == 4 && !isst(n->a->t) && n->a->t->k != TY_FUNC)
    {
        n = n->a;
    }
    return n;
}
bool gen_mentions(Node *n, const Sym *s)
{
    Node *a;
    if (!n)
    {
        return false;
    }
    if (n->k == N_VAR)
    {
        return n->s == s;
    }
    if (n->k == N_CALL)
    {
        for (a = n->b; a; a = a->next)
        {
            if (gen_mentions(a->a, s))
            {
                return true;
            }
        }
        return gen_mentions(n->a, s);
    }
    return gen_mentions(n->a, s) || gen_mentions(n->b, s) || gen_mentions(n->c, s);
}
bool gen_effects(Node *n)
{
    if (!n)
    {
        return false;
    }
    if (n->k == N_CALL || n->k == N_ASSIGN || n->k == N_OPASSIGN || n->k == N_PREINC || n->k == N_POSTINC)
    {
        return true;
    }
    return gen_effects(n->a) || gen_effects(n->b) || gen_effects(n->c);
}
static const char *sized(Type *t)
{
    return t->size == 1 ? "byte" : t->size == 2 ? "word" : "dword";
}
static const char *part(const char *r, int size)        /* the part of a register that a type needs */
{
    static const char *const b[][3] = { { "eax", "ax", "al" }, { "ecx", "cx", "cl" }, { "edx", "dx", "dl" }, { "ebx", "bx", "bl" }, { "esi", "si", "?" }, { "edi", "di", "?" } };
    int i;
    for (i = 0; strcmp(b[i][0], r); i++)
    {
    }
    return b[i][size == 4 ? 0 : size == 2 ? 1 : 2];
}

/* ---- addresses ---- */
/* Takes an address apart. What does not fit into [base+index*scale+label+number] becomes the hole; with two of these the whole is one. */
static bool split(Node *n, Ad *d, int scale)
{
    n = strip(n);
    if (n->k == N_NUM && n->t->k != TY_LL)
    {
        d->off += n->v * scale;
        return true;
    }
    if (n->k == N_STR && scale == 1 && !d->lab)
    {
        sprintf(d->labb, "S%d_%d", g_fileno, str_label(n->str, n->v));
        d->lab = d->labb;
        return true;
    }
    if (n->k == N_ADDR && scale == 1)
    {
        Node *v = n->a;
        if (v->k == N_VAR && (v->s->k == S_GLOBAL || v->s->k == S_FUNC) && !d->lab)
        {
            d->lab = v->s->lab;
            return true;
        }
        if (v->k == N_VAR && (v->s->k == S_LOCAL || v->s->k == S_PARAM) && !d->base)
        {
            d->base = "ebp";
            d->off += v->s->v;
            return true;
        }
        if (v->k == N_DEREF)
        {
            return split(v->a, d, 1);
        }
        return false;
    }
    if (n->k == N_ADD)
    {
        Ad was = *d;
        if (split(n->a, d, scale) && split(n->b, d, scale))
        {
            return true;
        }
        *d = was;
    }
    else if (n->k == N_SUB && n->b->k == N_NUM && n->b->t->k != TY_LL)
    {
        d->off -= n->b->v * scale;
        return split(n->a, d, scale);
    }
    else if ((n->k == N_MUL || n->k == N_SHL) && n->b->k == N_NUM && n->b->t->k != TY_LL)
    {
        int32_t f = n->k == N_MUL ? n->b->v : n->b->v >= 0 && n->b->v < 4 ? (int32_t)1 << n->b->v : 0;
        if ((f == 2 || f == 4 || f == 8) && f * scale <= 8)
        {
            Ad was = *d;
            if (split(n->a, d, (int)f * scale))
            {
                return true;
            }
            *d = was;
        }
    }
    {
        Node *v = n;
        if (v->k == N_CAST && v->t->size == 4 && !isfl(v->t) && !isst(v->a->t) && v->a->t->size < 4)
        {
            v = v->a;                           /* a register holds the whole long already */
        }
        if (v->k == N_VAR && v->s->reg)
        {
            if (scale == 1 && !d->base)
            {
                d->base = rn[v->s->reg];
                return true;
            }
            if (!d->idx)
            {
                d->idx = rn[v->s->reg];
                d->scale = scale;
                return true;
            }
        }
    }
    if (!d->hole && (scale == 1 ? !d->base || !d->idx : !d->idx))
    {
        d->hole = n;
        d->hscale = scale;
        return true;
    }
    return false;
}
static void take_apart(Node *n, Ad *d)
{
    memset(d, 0, sizeof *d);
    if (!split(n, d, 1))
    {
        memset(d, 0, sizeof *d);
        d->hole = n;
        d->hscale = 1;
    }
    if (d->hole && (d->hscale != 1 || d->base) && d->idx)       /* three registers do not fit */
    {
        memset(d, 0, sizeof *d);
        d->hole = n;
        d->hscale = 1;
    }
}
static void spell(const Ad *d, const char *hole, char *b)       /* as the assembler wants it */
{
    const char *base = d->base, *idx = d->idx;
    int scale = d->scale;
    char *p = b;
    if (d->hole)
    {
        if (d->hscale == 1 && !base)
        {
            base = hole;
        }
        else
        {
            idx = hole;
            scale = d->hscale;
        }
    }
    *p++ = '[';
    if (base)
    {
        p += sprintf(p, "%s", base);
    }
    if (idx)
    {
        p += sprintf(p, "%s%s", base ? "+" : "", idx);
        if (scale != 1)
        {
            p += sprintf(p, "*%d", scale);
        }
    }
    if (d->lab)
    {
        p += sprintf(p, "%s%.150s", base || idx ? "+" : "", d->lab);
    }
    if (d->off || (!base && !idx && !d->lab))
    {
        p += sprintf(p, base || idx || d->lab ? "%+ld" : "%ld", (long)d->off);
    }
    strcpy(p, "]");
}
/* the address of a variable or of what a pointer points to */
static void lv_apart(Node *n, Ad *d)
{
    if (n->k == N_VAR)
    {
        static Type any = { TY_PTR, 4, 2 };
        Node a;
        memset(&a, 0, sizeof a);
        a.k = N_ADDR;
        a.t = &any;
        a.a = n;
        take_apart(&a, d);
    }
    else if (n->k == N_DEREF)
    {
        take_apart(n->a, d);
    }
    else                                        /* a structure that is a value: its address is */
    {
        memset(d, 0, sizeof *d);
        d->hole = n;
        d->hscale = 1;
    }
}
static bool memop(Node *n, char *b)             /* memory that needs no work first */
{
    Ad d;
    if ((n->k != N_VAR || n->s->reg) && n->k != N_DEREF)
    {
        return false;
    }
    lv_apart(n, &d);
    if (d.hole)
    {
        return false;
    }
    spell(&d, "", b);
    return true;
}
static bool operand(Node *n, char *b)           /* a long as the second operand of an instruction */
{
    Node *v;
    n = strip(n);
    if (is8(n->t))
    {
        return false;
    }
    if (n->k == N_NUM)
    {
        sprintf(b, "%ld", (long)n->v);
        return true;
    }
    if (n->k == N_STR)
    {
        sprintf(b, "S%d_%d", g_fileno, str_label(n->str, n->v));
        return true;
    }
    v = n;
    if (v->k == N_CAST && v->t->size == 4 && !isfl(v->t) && !isst(v->a->t) && v->a->t->size < 4)
    {
        v = v->a;
    }
    if (v->k == N_VAR && v->s->reg)
    {
        strcpy(b, rn[v->s->reg]);
        return true;
    }
    if (n->k == N_ADDR || (n->k == N_ADD && n->t->k == TY_PTR))
    {
        Ad d;
        take_apart(n, &d);
        if (!d.hole && !d.base && !d.idx && d.lab)
        {
            sprintf(b, d.off ? "%.150s%+ld" : "%.150s", d.lab, (long)d.off);
            return true;
        }
        return false;
    }
    if ((n->k == N_VAR || n->k == N_DEREF) && n->t->size == 4 && !isst(n->t) && n->t->k != TY_FUNC)
    {
        char m[OPL - 8];
        if (memop(n, m))
        {
            sprintf(b, "dword %s", m);
            return true;
        }
    }
    return false;
}
static bool isnum(const char *b)
{
    return b[0] != 'e' && b[0] != 'd';
}
static void load(Type *t, const char *from, const char *r)      /* from memory, to a whole long */
{
    if (t->size == 4)
    {
        out("\tmov\t%s, %s\n", r, from);
    }
    else
    {
        out("\tmov%cx\t%s, %s %s\n", t->uns ? 'z' : 's', r, sized(t), from);
    }
}
static void clean(Type *t, const char *r)       /* the low part to a whole long */
{
    if (t->size < 4 && t->k != TY_VOID && !isst(t))
    {
        out("\tmov%cx\t%s, %s\n", t->uns ? 'z' : 's', r, part(r, t->size));
    }
}
static void setreg(const char *r, int32_t v)
{
    if (v)
    {
        out("\tmov\t%s, %ld\n", r, (long)v);
    }
    else
    {
        out("\txor\t%s, %s\n", r, r);
    }
}
static const char *aluop(int k)
{
    return k == N_ADD ? "add" : k == N_SUB ? "sub" : k == N_AND ? "and" : k == N_OR ? "or" : k == N_XOR ? "xor" : NULL;
}

/* ---- values that need one register only ---- */
/* Can n be worked out in r alone, without the others and without the stack? emit: do it. */
static bool ev(Node *n, const char *r, bool emit)
{
    char b[OPL];
    Ad d;
    if (is8(n->t) || (n->k != N_STR && isst(n->t) && n->k != N_VAR && n->k != N_DEREF))
    {
        return false;
    }
    switch (n->k)
    {
    case N_NUM:
        if (emit)
        {
            setreg(r, n->v);
        }
        return true;
    case N_STR:
    case N_ADDR:
        take_apart(n, &d);
        if (n->k == N_ADDR && n->a->k != N_VAR && n->a->k != N_DEREF)
        {
            return false;
        }
        if (d.hole && (strip(d.hole) == strip(n) || !ev(d.hole, r, emit)))
        {
            return false;
        }
        if (emit)
        {
            spell(&d, r, b);
            if (!d.hole && !d.base && !d.idx)
            {
                b[strlen(b) - 1] = 0;
                out("\tmov\t%s, %s\n", r, b + 1);
            }
            else
            {
                out("\tlea\t%s, %s\n", r, b);
            }
        }
        return true;
    case N_VAR:
    case N_DEREF:
        if (n->k == N_VAR && n->s->reg)
        {
            if (emit)
            {
                out("\tmov\t%s, %s\n", r, rn[n->s->reg]);
            }
            return true;
        }
        lv_apart(n, &d);
        if (d.hole && !ev(d.hole, r, emit))
        {
            return false;
        }
        if (emit)
        {
            spell(&d, r, b);
            if (isst(n->t) || n->t->k == TY_FUNC)
            {
                if (!d.hole && !d.base && !d.idx)
                {
                    b[strlen(b) - 1] = 0;
                    out("\tmov\t%s, %s\n", r, b + 1);
                }
                else if (!d.hole || d.hscale != 1 || d.base || d.idx || d.lab || d.off)
                {
                    out("\tlea\t%s, %s\n", r, b);
                }
            }
            else
            {
                load(n->t, b, r);
            }
        }
        return true;
    case N_CAST:
        if (n->t->size == 1 && (r[1] == 's' || r[1] == 'd') && r[2] == 'i')
        {
            return false;                       /* esi and edi have no byte */
        }
        if (n->t->k == TY_VOID || isfl(n->t) != isfl(n->a->t) || (isfl(n->t) && n->t->k != n->a->t->k) || is8(n->a->t) || !ev(n->a, r, emit))
        {
            return false;
        }
        if (emit && !isst(n->a->t) && (n->t->size < n->a->t->size || (n->t->size < 4 && (n->t->uns != n->a->t->uns) && (n->t->size == n->a->t->size || n->t->uns))))
        {
            clean(n->t, r);
        }
        return true;
    case N_NEG:
    case N_NOT:
        if (isfl(n->t) || !ev(n->a, r, emit))
        {
            return false;
        }
        if (emit)
        {
            out("\t%s\t%s\n", n->k == N_NEG ? "neg" : "not", r);
        }
        return true;
    case N_ADD:
    case N_SUB:
    case N_AND:
    case N_OR:
    case N_XOR:
    case N_MUL:
        if (isfl(n->t))
        {
            return false;
        }
        if (n->k == N_ADD)                      /* LEA, where it says more than one addition */
        {
            take_apart(n, &d);
            if ((!d.hole || strip(d.hole) != strip(n)) && (d.hole || d.base || d.idx) && (!d.hole || ev(d.hole, r, false)))
            {
                int parts = (d.hole != NULL) + (d.base != NULL) + (d.idx != NULL) + (d.lab != NULL) + (d.off != 0);
                if (!emit)
                {
                    return true;
                }
                if (d.hole)
                {
                    ev(d.hole, r, true);
                }
                if (d.hole && d.hscale == 1 && parts == 2 && d.off)
                {
                    out(d.off == 1 ? "\tinc\t%s\n" : d.off == -1 ? "\tdec\t%s\n" : "\tadd\t%s, %ld\n", r, (long)d.off);
                    return true;
                }
                spell(&d, r, b);
                out("\tlea\t%s, %s\n", r, b);
                return true;
            }
        }
        if (operand(n->b, b) && ev(n->a, r, emit))
        {
            if (emit)
            {
                int l;
                if (n->k != N_MUL)
                {
                    out("\t%s\t%s, %s\n", aluop(n->k), r, b);
                }
                else if (!isnum(b))
                {
                    out("\timul\t%s, %s\n", r, b);
                }
                else if ((l = log2of((int32_t)atol(b))) >= 0)
                {
                    if (l)
                    {
                        out("\tshl\t%s, %d\n", r, l);
                    }
                }
                else
                {
                    out("\timul\t%s, %s, %s\n", r, r, b);
                }
            }
            return true;
        }
        if (n->k != N_SUB && operand(n->a, b) && !isnum(b) && ev(n->b, r, emit))
        {
            if (emit)
            {
                out("\t%s\t%s, %s\n", n->k == N_MUL ? "imul" : aluop(n->k), r, b);
            }
            return true;
        }
        return false;
    case N_SHL:
    case N_SHR:
        if (n->b->k != N_NUM || !ev(n->a, r, emit))
        {
            return false;
        }
        if (emit && (n->b->v & 31))
        {
            out("\t%s\t%s, %d\n", n->k == N_SHL ? "shl" : n->op ? "shr" : "sar", r, (int)(n->b->v & 31));
        }
        return true;
    }
    return false;
}

/* ---- arithmetic: EAX with ECX or an operand ---- */
static void arith(int k, bool uns, const char *b)       /* eax = eax k b */
{
    bool num = isnum(b);
    int32_t v = num ? (int32_t)strtol(b, NULL, 10) : 0;
    bool real = num && (b[0] == '-' || (b[0] >= '0' && b[0] <= '9'));   /* not an address */
    int l = real ? log2of(v) : -1;
    if (aluop(k))
    {
        if (real && (v == 1 || v == -1) && (k == N_ADD || k == N_SUB))
        {
            out("\t%s\teax\n", (v == 1) == (k == N_ADD) ? "inc" : "dec");
        }
        else
        {
            out("\t%s\teax, %s\n", aluop(k), b);
        }
        return;
    }
    switch (k)
    {
    case N_MUL:
        if (l > 0)
        {
            out("\tshl\teax, %d\n", l);
        }
        else if (num)
        {
            if (l)
            {
                out("\timul\teax, eax, %s\n", b);
            }
        }
        else
        {
            out("\timul\teax, %s\n", b);
        }
        return;
    case N_SHL:
    case N_SHR:
        if (real)
        {
            if (v & 31)
            {
                out("\t%s\teax, %d\n", k == N_SHL ? "shl" : uns ? "shr" : "sar", (int)(v & 31));
            }
            return;
        }
        if (strcmp(b, "ecx"))
        {
            out("\tmov\tecx, %s\n", b);
        }
        out("\t%s\teax, cl\n", k == N_SHL ? "shl" : uns ? "shr" : "sar");
        return;
    case N_DIV:
        if (l >= 0 && uns)
        {
            if (l)
            {
                out("\tshr\teax, %d\n", l);
            }
            return;
        }
        if (l > 0)                              /* towards zero */
        {
            out("\tcdq\n");
            if (l == 1)
            {
                out("\tsub\teax, edx\n");
            }
            else
            {
                out("\tand\tedx, %ld\n\tadd\teax, edx\n", (long)(v - 1));
            }
            out("\tsar\teax, %d\n", l);
            return;
        }
        break;
    case N_MOD:
        if (l >= 0 && uns)
        {
            out("\tand\teax, %ld\n", (long)(v - 1));
            return;
        }
        break;
    }
    if (num)
    {
        out("\tmov\tecx, %s\n", b);
        b = "ecx";
    }
    if (uns)
    {
        out("\txor\tedx, edx\n\tdiv\t%s\n", b);
    }
    else
    {
        out("\tcdq\n\tidiv\t%s\n", b);
    }
    if (k == N_MOD)
    {
        out("\tmov\teax, edx\n");
    }
}
static void binop(Node *n)
{
    char b[OPL];
    Node *x = n->a, *y = n->b;
    bool turn = n->k == N_ADD || n->k == N_MUL || n->k == N_AND || n->k == N_OR || n->k == N_XOR;
    if (operand(y, b))
    {
        gen(x, true);
        arith(n->k, n->op != 0, b);
        return;
    }
    if (turn && operand(x, b))
    {
        gen(y, true);
        arith(n->k, n->op != 0, b);
        return;
    }
    if (ev(y, "ecx", false))
    {
        gen(x, true);
        ev(y, "ecx", true);
        arith(n->k, n->op != 0, "ecx");
        return;
    }
    if (ev(x, "ecx", false) && !gen_effects(y))
    {
        gen(y, true);
        if (turn)
        {
            ev(x, "ecx", true);
            arith(n->k, n->op != 0, "ecx");
            return;
        }
        if (n->k == N_SUB)
        {
            ev(x, "ecx", true);
            out("\tsub\tecx, eax\n\tmov\teax, ecx\n");
            return;
        }
        out("\tmov\tecx, eax\n");
        ev(x, "eax", true);
        arith(n->k, n->op != 0, "ecx");
        return;
    }
    gen(y, true);
    out("\tpush\teax\n");
    gen(x, true);
    out("\tpop\tecx\n");
    arith(n->k, n->op != 0, "ecx");
}

/* ---- memory that is written or changed ---- */
/* Makes the address of n ready, with ECX if it needs a register. EAX may be lost. */
static void place_ecx(Node *n, char *b)
{
    Ad d;
    lv_apart(n, &d);
    if (d.hole)
    {
        if (ev(d.hole, "ecx", false))
        {
            ev(d.hole, "ecx", true);
        }
        else
        {
            gen(d.hole, true);
            out("\tmov\tecx, eax\n");
        }
    }
    spell(&d, "ecx", b);
}
static void copy(int32_t size, const char *to, const char *from)        /* registers with addresses: not edx, and to is not esi */
{
    int32_t i;
    if (size <= 20)
    {
        for (i = 0; i + 4 <= size; i += 4)
        {
            out("\tmov\tedx, [%s+%ld]\n\tmov\t[%s+%ld], edx\n", from, (long)i, to, (long)i);
        }
        if (size & 2)
        {
            out("\tmov\tdx, [%s+%ld]\n\tmov\t[%s+%ld], dx\n", from, (long)i, to, (long)i);
        }
        return;
    }
    out("\tpush\tesi\n\tpush\tedi\n\tmov\tesi, %s\n\tmov\tedi, %s\n\tmov\tecx, %ld\n\trep\tmovsd\n", from, to, (long)(size >> 2));
    if (size & 2)
    {
        out("\tmovsw\n");
    }
    out("\tpop\tedi\n\tpop\tesi\n");
}
static bool st_assign(Node *n, bool need);
static void gen_assign(Node *n, bool need)
{
    Node *l = n->a, *r = n->b;
    Type *t = n->t;
    char b[OPL];
    Ad d;
    if (st_assign(n, need))
    {
        return;
    }
    if (t->k == TY_STRUCT)
    {
        gen(r, true);
        if (ev(l, "ecx", false))
        {
            ev(l, "ecx", true);
        }
        else
        {
            out("\tpush\teax\n");
            gen(l, true);
            out("\tmov\tecx, eax\n\tpop\teax\n");
        }
        copy(t->size, "ecx", "eax");
        return;                                 /* the address of the value is in eax still */
    }
    if (l->k == N_VAR && l->s->reg)
    {
        const char *v = rn[l->s->reg];
        if (t->size == 4 && !gen_mentions(r, l->s) && ev(r, v, false))
        {
            ev(r, v, true);
        }
        else
        {
            gen(r, true);
            clean(t, "eax");
            out("\tmov\t%s, eax\n", v);
            return;
        }
        if (need)
        {
            out("\tmov\teax, %s\n", v);
        }
        return;
    }
    lv_apart(l, &d);
    if (!need && operand(r, b) && isnum(b) && t->size == 4 && (!d.hole || ev(d.hole, "ecx", false)))
    {
        char c[OPL];
        if (d.hole)
        {
            ev(d.hole, "ecx", true);
        }
        spell(&d, "ecx", c);
        out("\tmov\tdword %s, %s\n", c, b);
        return;
    }
    if (!need && r->k == N_NUM && (!d.hole || ev(d.hole, "ecx", false)))
    {
        if (d.hole)
        {
            ev(d.hole, "ecx", true);
        }
        spell(&d, "ecx", b);
        out("\tmov\t%s %s, %ld\n", sized(t), b, (long)(t->size == 1 ? r->v & 255 : r->v & 65535));
        return;
    }
    if (!need && r->k == N_CAST && t->size < 4 && !isfl(r->a->t) && !isst(r->a->t) && r->a->t->size >= t->size && r->a->t->size <= 4)
    {
        r = r->a;                               /* only the low part is stored */
    }
    if (!d.hole || ev(d.hole, "ecx", false))
    {
        gen(r, true);
        if (d.hole)
        {
            ev(d.hole, "ecx", true);
        }
        spell(&d, "ecx", b);
        out("\tmov\t%s, %s\n", b, part("eax", t->size));
        return;
    }
    if (ev(r, "ecx", false) && !gen_effects(d.hole))
    {
        gen(d.hole, true);
        ev(r, "ecx", true);
        spell(&d, "eax", b);
        out("\tmov\t%s, %s\n", b, part("ecx", t->size));
        if (need)
        {
            out("\tmov\teax, ecx\n");
        }
        return;
    }
    gen(r, true);
    out("\tpush\teax\n");
    gen(d.hole, true);
    out("\tmov\tecx, eax\n\tpop\teax\n");
    spell(&d, "ecx", b);
    out("\tmov\t%s, %s\n", b, part("eax", t->size));
}
static void gen_opassign(Node *n, bool need);
static void gen_inc(Node *n, bool need)
{
    Node *l = n->a;
    Type *t = l->t;
    char b[OPL], s[OPL + 8];
    int32_t v = n->v;
    if (l->k == N_VAR && l->s->reg)
    {
        const char *r = rn[l->s->reg];
        if (need && n->k == N_POSTINC)
        {
            out("\tmov\teax, %s\n", r);
        }
        out(v == 1 ? "\tinc\t%s\n" : v == -1 ? "\tdec\t%s\n" : "\tadd\t%s, %ld\n", r, (long)v);
        if (t->size < 4)
        {
            if (t->size == 1 && r[1] != 'b')
            {
                out("\txchg\tecx, %s\n", r);
                clean(t, "ecx");
                out("\txchg\tecx, %s\n", r);
            }
            else
            {
                clean(t, r);
            }
        }
        if (need && n->k == N_PREINC)
        {
            out("\tmov\teax, %s\n", r);
        }
        return;
    }
    place_ecx(l, b);
    if (need && n->k == N_POSTINC)
    {
        load(t, b, "eax");
    }
    sprintf(s, "%s %s", sized(t), b);
    out(v == 1 ? "\tinc\t%s\n" : v == -1 ? "\tdec\t%s\n" : "\tadd\t%s, %ld\n", s, (long)v);
    if (need && n->k == N_PREINC)
    {
        load(t, b, "eax");
    }
}
static void opassign8(Node *n, bool need);
static void gen_opassign(Node *n, bool need)
{
    Node *l = n->a, *r = n->b;
    Type *t = l->t;
    int k = n->op;
    bool uns = n->v != 0, shift = k == N_SHL || k == N_SHR;
    char b[OPL], m[OPL];
    Ad d;
    if (t->k == TY_LL || r->t->k == TY_LL)
    {
        opassign8(n, need);
        return;
    }
    if (l->k == N_VAR && l->s->reg)
    {
        const char *v = rn[l->s->reg];
        if (aluop(k) && t->size == 4)
        {
            if (operand(r, b))
            {
                out("\t%s\t%s, %s\n", aluop(k), v, b);
            }
            else
            {
                gen(r, true);
                out("\t%s\t%s, eax\n", aluop(k), v);
            }
        }
        else if (shift && t->size == 4 && r->k == N_NUM)
        {
            out("\t%s\t%s, %d\n", k == N_SHL ? "shl" : uns ? "shr" : "sar", v, (int)(r->v & 31));
        }
        else
        {
            if (operand(r, b))
            {
                if (!strcmp(b, v))
                {
                    out("\tmov\tecx, %s\n", v);
                    strcpy(b, "ecx");
                }
                out("\tmov\teax, %s\n", v);
                arith(k, uns, b);
            }
            else
            {
                gen(r, true);
                out("\tmov\tecx, eax\n\tmov\teax, %s\n", v);
                arith(k, uns, "ecx");
            }
            clean(t, "eax");
            out("\tmov\t%s, eax\n", v);
            return;
        }
        if (need)
        {
            out("\tmov\teax, %s\n", v);
        }
        return;
    }
    lv_apart(l, &d);
    if ((aluop(k) || (shift && r->k == N_NUM && (k == N_SHL || uns == t->uns || t->size == 4))) && (!d.hole || ev(d.hole, "ecx", false) || r->k == N_NUM))
    {
        if (r->k == N_NUM)
        {
            place_ecx(l, m);
            if (shift)
            {
                out("\t%s\t%s %s, %d\n", k == N_SHL ? "shl" : uns ? "shr" : "sar", sized(t), m, (int)(r->v & 31));
            }
            else
            {
                int32_t v = t->size == 1 ? (signed char)r->v : t->size == 2 ? (short)r->v : r->v;
                if ((v == 1 || v == -1) && (k == N_ADD || k == N_SUB))
                {
                    out("\t%s\t%s %s\n", (v == 1) == (k == N_ADD) ? "inc" : "dec", sized(t), m);
                }
                else
                {
                    out("\t%s\t%s %s, %ld\n", aluop(k), sized(t), m, (long)v);
                }
            }
        }
        else
        {
            gen(r, true);
            if (d.hole)
            {
                ev(d.hole, "ecx", true);
            }
            spell(&d, "ecx", m);
            out("\t%s\t%s, %s\n", aluop(k), m, part("eax", t->size));
        }
        if (need)
        {
            load(t, m, "eax");
        }
        return;
    }
    gen(r, true);                               /* the long way: number, address, old value */
    out("\tpush\teax\n");
    place_ecx(l, m);
    if (d.hole)
    {
        out("\tpush\tecx\n");
        load(t, m, "eax");
        out("\tmov\tecx, [esp+4]\n");
    }
    else
    {
        load(t, m, "eax");
        out("\tmov\tecx, [esp]\n");
    }
    arith(k, uns, "ecx");
    if (d.hole)
    {
        out("\tpop\tecx\n");
    }
    out("\tlea\tesp, [esp+4]\n\tmov\t%s, %s\n", m, part("eax", t->size));
    if (need)
    {
        clean(t, "eax");
    }
}

/* ---- calls ---- */
static void push8(void)
{
    out("\tpush\tedx\n\tpush\teax\n");
}
static bool next4(const char *b, char *to)      /* the operand 4 bytes on */
{
    size_t k = strlen(b);
    if (*b != '[')
    {
        return false;
    }
    sprintf(to, "%.*s+4]", (int)k - 1, b);
    return true;
}
static void call(Node *n)
{
    char b[OPL], c[OPL];
    int32_t bytes = 0;
    Node *a;
    for (a = n->b; a; a = a->next)
    {
        Node *v = strip(a->a);
        if (isfl(v->t))
        {
            g_usesfp = true;                    /* printf has to know */
        }
        if (v->t->k == TY_STRUCT)
        {
            int32_t z = (v->t->size + 3) & ~3;
            gen(v, true);
            out("\tsub\tesp, %ld\n\tmov\tecx, esp\n", (long)z);
            copy(v->t->size, "ecx", "eax");
            bytes += z;
            continue;
        }
        if (v->k == N_NUM && is8(v->t))
        {
            out("\tpush\t%ld\n\tpush\t%ld\n", (long)v->hi, (long)v->v);
            bytes += 8;
            continue;
        }
        if (is8(v->t))
        {
            if (memop(v, b) && next4(b, c))
            {
                out("\tpush\tdword %s\n\tpush\tdword %s\n", c, b);
            }
            else
            {
                gen(v, true);
                push8();
            }
            bytes += 8;
            continue;
        }
        if (operand(v, b))
        {
            out("\tpush\t%s\n", b);
        }
        else
        {
            gen(v, true);
            out("\tpush\teax\n");
        }
        bytes += 4;
    }
    if (n->s)
    {
        out("\tlea\teax, [ebp%+ld]\n\tpush\teax\n", (long)n->s->v);
        bytes += 4;
    }
    if (n->a->k == N_VAR && n->a->s->k == S_FUNC)
    {
        out("\tcall\t%s\n", n->a->s->lab);
    }
    else if (n->a->k == N_ADDR && n->a->a->k == N_VAR && n->a->a->s->k == S_FUNC)
    {
        out("\tcall\t%s\n", n->a->a->s->lab);
    }
    else if (operand(n->a, b) && !isnum(b))
    {
        out("\tcall\t%s\n", b);
    }
    else
    {
        gen(n->a, true);
        out("\tcall\teax\n");
    }
    if (bytes)
    {
        out("\tadd\tesp, %ld\n", (long)bytes);
    }
    if (n->s)
    {
        out("\tlea\teax, [ebp%+ld]\n", (long)n->s->v);
    }
}

/* ---- 8 bytes: long long, and doubles as they are ---- */
static void load8(const char *b)
{
    char c[OPL];
    next4(b, c);
    out(!strncmp(b, "[eax", 4) ? "\tmov\tedx, %s\n\tmov\teax, %s\n" : "\tmov\tedx, %s\n\tmov\teax, %s\n", c, b);
}
static void store8(Type *t, const char *b)
{
    char c[OPL];
    if (!is8(t))
    {
        out("\tmov\t%s, %s\n", b, part("eax", t->size));
        return;
    }
    next4(b, c);
    out("\tmov\t%s, eax\n\tmov\t%s, edx\n", b, c);
}
static void widen(Type *t)
{
    if (is8(t))
    {
        return;
    }
    out(t->uns || t->k == TY_PTR ? "\txor\tedx, edx\n" : "\tcdq\n");
}
/* edx:eax = edx:eax k the pair on the stack, which goes */
static void op8(int k, bool uns)
{
    static const char *const nm[] = { "add", "sub", "mul", "div", "mod", "and", "or", "xor", "shl", "shr" };
    if (k == N_ADD || k == N_SUB)
    {
        out("\t%s\teax, [esp]\n\t%s\tedx, [esp+4]\n\tadd\tesp, 8\n", nm[k - N_ADD], k == N_ADD ? "adc" : "sbb");
    }
    else if (k == N_AND || k == N_OR || k == N_XOR)
    {
        out("\t%s\teax, [esp]\n\t%s\tedx, [esp+4]\n\tadd\tesp, 8\n", nm[k - N_ADD], nm[k - N_ADD]);
    }
    else
    {
        push8();
        out("\tcall\t__ll%s%s\n\tadd\tesp, 16\n", uns && k != N_MUL && k != N_SHL ? "u" : "", nm[k - N_ADD]);
    }
}
static Node *was4(Node *n, bool *uns)           /* a long that was made longer */
{
    Type *t;
    if (n->k != N_CAST || n->t->k != TY_LL)
    {
        return NULL;
    }
    t = n->a->t;
    if (t->k == TY_LL || isfl(t) || isst(t) || t->k == TY_VOID)
    {
        return NULL;
    }
    *uns = t->uns || t->k == TY_PTR;
    return n->a;
}
static bool quick8(Node *n)
{
    char b[OPL], c[OPL];
    bool ua, ub;
    Node *x = was4(n->a, &ua), *y = n->b ? was4(n->b, &ub) : NULL;
    if (n->k == N_MUL && x && y && ua == ub)
    {
        if (ev(y, "ecx", false))
        {
            gen(x, true);
            ev(y, "ecx", true);
        }
        else
        {
            gen(y, true);
            out("\tpush\teax\n");
            gen(x, true);
            out("\tpop\tecx\n");
        }
        out("\t%s\tecx\n", ua ? "mul" : "imul");
        return true;
    }
    if (n->k == N_ADD || n->k == N_SUB || n->k == N_AND || n->k == N_OR || n->k == N_XOR)
    {
        const char *lo = aluop(n->k), *hi = n->k == N_ADD ? "adc" : n->k == N_SUB ? "sbb" : lo;
        if (n->b->k == N_NUM)
        {
            gen(n->a, true);
            out("\t%s\teax, %ld\n\t%s\tedx, %ld\n", lo, (long)n->b->v, hi, (long)n->b->hi);
            return true;
        }
        if (memop(n->b, b) && next4(b, c))
        {
            gen(n->a, true);
            out("\t%s\teax, %s\n\t%s\tedx, %s\n", lo, b, hi, c);
            return true;
        }
        return false;
    }
    if ((n->k == N_SHL || n->k == N_SHR) && n->b->k == N_NUM && n->b->v > 0 && n->b->v < 64)
    {
        int v = (int)n->b->v;
        gen(n->a, true);
        if (n->k == N_SHL)
        {
            if (v >= 32)
            {
                out("\tmov\tedx, eax\n\txor\teax, eax\n");
                if (v > 32)
                {
                    out("\tshl\tedx, %d\n", v - 32);
                }
            }
            else
            {
                out("\tshld\tedx, eax, %d\n\tshl\teax, %d\n", v, v);
            }
        }
        else if (v >= 32)
        {
            out("\tmov\teax, edx\n");
            out(n->op ? "\txor\tedx, edx\n" : "\tsar\tedx, 31\n");
            if (v > 32)
            {
                out("\t%s\teax, %d\n", n->op ? "shr" : "sar", v - 32);
            }
        }
        else
        {
            out("\tshrd\teax, edx, %d\n\t%s\tedx, %d\n", v, n->op ? "shr" : "sar", v);
        }
        return true;
    }
    return false;
}
static void gen8(Node *n, bool need)
{
    char b[OPL], c[OPL];
    Ad d;
    switch (n->k)
    {
    case N_NUM:
        if (need)
        {
            setreg("eax", n->v);
            setreg("edx", n->hi);
        }
        return;
    case N_VAR:
    case N_DEREF:
        if (!need && !gen_effects(n))
        {
            return;
        }
        lv_apart(n, &d);
        if (d.hole)
        {
            gen(d.hole, true);
        }
        spell(&d, "eax", b);
        load8(b);
        return;
    case N_CAST:
        if (isfl(n->a->t))
        {
            static Type dbl = { TY_DOUBLE, 8, 2 };
            Node x = *n;
            x.t = &dbl;
            if (!need)
            {
                gen(n->a, false);
                return;
            }
            gen(n->a->t->k == TY_DOUBLE ? n->a : &x, true);
            push8();
            out("\tcall\t__fp_d2%s\n\tadd\tesp, 8\n", n->t->uns ? "ull" : "ll");
            return;
        }
        gen(n->a, need);
        if (need)
        {
            widen(n->a->t);
        }
        return;
    case N_NEG:
        gen(n->a, need);
        if (need)
        {
            out("\tneg\teax\n\tadc\tedx, 0\n\tneg\tedx\n");
        }
        return;
    case N_NOT:
        gen(n->a, need);
        if (need)
        {
            out("\tnot\teax\n\tnot\tedx\n");
        }
        return;
    case N_ASSIGN:
        if (st_assign(n, need))
        {
            return;
        }
        lv_apart(n->a, &d);
        if (!need && n->b->k == N_NUM && (!d.hole || ev(d.hole, "ecx", false)))
        {
            if (d.hole)
            {
                ev(d.hole, "ecx", true);
            }
            spell(&d, "ecx", b);
            next4(b, c);
            out("\tmov\tdword %s, %ld\n\tmov\tdword %s, %ld\n", b, (long)n->b->v, c, (long)n->b->hi);
            return;
        }
        gen(n->b, true);
        if (d.hole && ev(d.hole, "ecx", false))
        {
            ev(d.hole, "ecx", true);
        }
        else if (d.hole)
        {
            push8();
            gen(d.hole, true);
            out("\tmov\tecx, eax\n\tpop\teax\n\tpop\tedx\n");
        }
        spell(&d, "ecx", b);
        store8(n->t, b);
        return;
    case N_PREINC:
    case N_POSTINC:
        place_ecx(n->a, b);
        if (need && n->k == N_POSTINC)
        {
            load8(b);
        }
        next4(b, c);
        out("\t%s\tdword %s, %d\n\t%s\tdword %s, 0\n", n->v < 0 ? "sub" : "add", b, (int)(n->v < 0 ? -n->v : n->v), n->v < 0 ? "sbb" : "adc", c);
        if (need && n->k == N_PREINC)
        {
            load8(b);
        }
        return;
    case N_CALL:
        call(n);
        return;
    }
    if (quick8(n))
    {
        return;
    }
    gen(n->b, true);
    push8();
    gen(n->a, true);
    op8(n->k, n->op != 0);
}
static void opassign8(Node *n, bool need)       /* one side at least is long long */
{
    Type *t = n->a->t;
    Sym *v = n->a->k == N_VAR && n->a->s->reg ? n->a->s : NULL;
    char b[OPL];
    Ad d;
    gen(n->b, true);
    push8();
    if (v)
    {
        out("\tmov\teax, %s\n", rn[v->reg]);
        widen(t);
        op8(n->op, n->v != 0);
        clean(t, "eax");
        out("\tmov\t%s, eax\n", rn[v->reg]);
        return;
    }
    lv_apart(n->a, &d);
    if (!d.hole)
    {
        spell(&d, "", b);
        if (is8(t))
        {
            load8(b);
        }
        else
        {
            load(t, b, "eax");
            widen(t);
        }
        op8(n->op, n->v != 0);
    }
    else                                        /* the address goes below the number: pop that into it */
    {
        place_ecx(n->a, b);
        spell(&d, "ecx", b);
        out("\tpop\teax\n\tpop\tedx\n\tpush\tecx\n");
        push8();
        if (is8(t))
        {
            load8(b);
        }
        else
        {
            load(t, b, "eax");
            widen(t);
        }
        op8(n->op, n->v != 0);
        out("\tpop\tecx\n");
    }
    store8(t, b);
    if (need)
    {
        clean(t, "eax");
    }
}

/* ---- with a 387: whole expressions stay on its stack ---- */
static int st_live;                             /* values there that are still wanted */
enum { ST_MOST = 4 };                           /* of eight: the rest is for what comes in between */
static void st_gen(Node *n);
static bool st_call(Node *n)                    /* is a function called in there? It wants the whole stack */
{
    return n && (n->k == N_CALL || st_call(n->a) || st_call(n->b) || st_call(n->c));
}
static bool st_sum(Node *n)
{
    return n->k == N_ADD || n->k == N_SUB || n->k == N_MUL || n->k == N_DIV;
}
static bool st_fits(Node *n)
{
    return g_x87 && st_live < ST_MOST && !st_call(n);
}
static Node *st_inner(Node *n)                  /* a float that is made a double is the same number */
{
    while (n->k == N_CAST && n->t->k == TY_DOUBLE && (n->a->t->k == TY_DOUBLE || n->a->t->k == TY_FLOAT))
    {
        n = n->a;
    }
    return n;
}
static void st_load(Type *t)                    /* from the registers */
{
    if (t->k == TY_FLOAT)
    {
        out("\tpush\teax\n\tfld\tdword [esp]\n\tadd\tesp, 4\n");
    }
    else
    {
        push8();
        out("\tfld\tqword [esp]\n\tadd\tesp, 8\n");
    }
}
static void st_out(Type *t)                     /* to the registers */
{
    out(t->k == TY_FLOAT ? "\tpush\teax\n\tfstp\tdword [esp]\n\tpop\teax\n" : "\tsub\tesp, 8\n\tfstp\tqword [esp]\n\tpop\teax\n\tpop\tedx\n");
}
static void st_round(void)                      /* to what a float can have */
{
    out("\tpush\teax\n\tfstp\tdword [esp]\n\tfld\tdword [esp]\n\tpop\teax\n");
}
static void st_place(Node *n, char *b)          /* the address of a fraction in memory; eax may be a part of it */
{
    Ad d;
    lv_apart(n, &d);
    if (d.hole)
    {
        gen(d.hole, true);
    }
    spell(&d, "eax", b);
}
static bool st_memory(Node *n)
{
    return (n->k == N_VAR && !n->s->reg) || n->k == N_DEREF;
}
static void st_gen(Node *n)
{
    char b[OPL];
    Node *l, *r;
    Type *f;
    n = st_inner(n);
    l = n->a;
    if (st_memory(n))
    {
        st_place(n, b);
        out("\tfld\t%s %s\n", n->t->k == TY_FLOAT ? "dword" : "qword", b);
        return;
    }
    if (n->k == N_NUM && n->t->k == TY_DOUBLE && !n->v && (!n->hi || n->hi == 0x3ff00000))
    {
        out(n->hi ? "\tfld1\n" : "\tfldz\n");
        return;
    }
    if (n->k == N_NUM)
    {
        if (n->t->k == TY_DOUBLE)
        {
            out("\tpush\t%ld\n\tpush\t%ld\n\tfld\tqword [esp]\n\tadd\tesp, 8\n", (long)n->hi, (long)n->v);
        }
        else
        {
            out("\tpush\t%ld\n\tfld\tdword [esp]\n\tadd\tesp, 4\n", (long)n->v);
        }
        return;
    }
    if (n->k == N_NEG)
    {
        st_gen(l);
        out("\tfchs\n");
        return;
    }
    if (n->k == N_CAST)
    {
        f = l->t;
        if (isfl(f))
        {
            st_gen(l);
            if (n->t->k == TY_FLOAT && f->k == TY_DOUBLE)
            {
                st_round();
            }
            return;
        }
        if (f->k != TY_LL)
        {
            if (!f->uns && st_memory(l) && (f->size == 4 || f->size == 2))
            {
                st_place(l, b);
                out("\tfild\t%s %s\n", f->size == 4 ? "dword" : "word", b);
            }
            else
            {
                gen(l, true);
                out(f->uns && f->size == 4 ? "\tpush\t0\n\tpush\teax\n\tfild\tqword [esp]\n\tadd\tesp, 8\n" : "\tpush\teax\n\tfild\tdword [esp]\n\tadd\tesp, 4\n");
            }
            if (n->t->k == TY_FLOAT && f->size == 4)
            {
                st_round();
            }
            return;
        }
    }
    if (st_sum(n) && st_live < ST_MOST && !st_call(n))
    {
        r = st_inner(n->b);
        st_gen(l);
        st_live++;
        if (st_memory(r))
        {
            st_place(r, b);
            out("\tf%s\t%s %s\n", fops[n->k - N_ADD], r->t->k == TY_FLOAT ? "dword" : "qword", b);
        }
        else
        {
            st_gen(r);
            out("\tf%sp\tst1, st0\n", fops[n->k - N_ADD]);
        }
        st_live--;
        return;
    }
    gen(n, true);
    st_load(n->t);
}
static bool st_assign(Node *n, bool need)       /* a fraction that has to be computed, straight into memory */
{
    Node *r = n->b;
    char b[OPL];
    int size = n->t->k == TY_FLOAT;
    if (!isfl(n->t) || r->t->k != n->t->k || !(st_sum(r) || r->k == N_NEG || r->k == N_CAST) || !st_fits(n) || !st_memory(n->a))
    {
        return false;
    }
    g_usesfp = true;
    st_gen(size && r->k == N_CAST && r->a->t->k == TY_DOUBLE ? r->a : r);
    st_live++;
    st_place(n->a, b);
    st_live--;
    out("\tf%s\t%s %s\n", need ? "st" : "stp", size ? "dword" : "qword", b);
    if (need)
    {
        st_out(n->t);
    }
    return true;
}
static void st_compare(Node *n, int lab, bool sense)
{
    int k = n->k, e;
    bool turn = k == N_LT || k == N_LE;         /* a < b is b > a: "above" is false if one of them is not a number */
    st_gen(turn ? n->a : n->b);
    st_live++;
    st_gen(turn ? n->b : n->a);
    st_live--;
    out("\tfcompp\n\tfnstsw\tax\n\tsahf\n");
    if (k == N_EQ || k == N_NE)
    {
        if ((k == N_EQ) == sense)
        {
            e = new_label();
            out("\tjp\t.l%d\n\tje\t.l%d\n.l%d:\n", e, lab, e);
        }
        else
        {
            out("\tjp\t.l%d\n\tjne\t.l%d\n", lab, lab);
        }
        return;
    }
    out("\tj%s\t.l%d\n", k == N_LT || k == N_GT ? sense ? "a" : "be" : sense ? "ae" : "b", lab);
}

/* ---- fractions: a double is in EDX:EAX and a float in EAX, and the library calculates, or a 387 ---- */
static void genf(Node *n, bool need)
{
    Node *l = n->a, *r = n->b;
    Type *t = n->t, *f;
    char b[OPL];
    g_usesfp = true;
    switch (n->k)
    {
    case N_NEG:
        gen(l, need);
        if (need)
        {
            out("\txor\t%s, -2147483648\n", t->k == TY_DOUBLE ? "edx" : "eax");
        }
        return;
    case N_CAST:
        f = l->t;
        if (need && st_fits(l) && ((isfl(f) && f->k != t->k) || (!isfl(f) && f->k != TY_LL)))
        {
            st_gen(n);
            st_out(t);
            return;
        }
        gen(l, need);
        if (!need || f->k == t->k)
        {
            return;
        }
        if (g_x87)
        {
            if (f->k == TY_FLOAT || f->k == TY_DOUBLE || f->k == TY_LL)
            {
                if (f->k == TY_FLOAT)
                {
                    out("\tpush\teax\n\tpush\teax\n\tfld\tdword [esp]\n");
                }
                else
                {
                    push8();
                    out(f->k == TY_DOUBLE ? "\tfld\tqword [esp]\n" : "\tfild\tqword [esp]\n");
                    if (f->k == TY_LL && f->uns)
                    {
                        int e = new_label();
                        out("\ttest\tedx, edx\n\tjns\t.l%d\n\tpush\t1602224128\n\tfadd\tdword [esp]\n\tpop\tecx\n.l%d:\n", e, e);
                    }
                }
            }
            else
            {
                out(f->uns && f->size == 4 ? "\tpush\t0\n\tpush\teax\n\tfild\tqword [esp]\n" : "\tpush\teax\n\tpush\teax\n\tfild\tdword [esp]\n");
            }
            if (t->k == TY_FLOAT)
            {
                out("\tfstp\tdword [esp]\n\tpop\teax\n\tpop\tecx\n");
            }
            else
            {
                out("\tfstp\tqword [esp]\n\tpop\teax\n\tpop\tedx\n");
            }
            return;
        }
        if (f->k == TY_FLOAT)
        {
            out("\tpush\teax\n\tcall\t__fp_s2d\n\tpop\tecx\n");
        }
        else if (f->k == TY_LL)
        {
            push8();
            out("\tcall\t__fp_%sll2d\n\tadd\tesp, 8\n", f->uns ? "u" : "");
        }
        else if (f->k != TY_DOUBLE)
        {
            out("\tpush\teax\n\tcall\t__fp_%sl2d\n\tpop\tecx\n", f->uns && f->size == 4 ? "u" : "");
        }
        if (t->k == TY_FLOAT)
        {
            push8();
            out("\tcall\t__fp_d2s\n\tadd\tesp, 8\n");
        }
        return;
    case N_ADD:
    case N_SUB:
    case N_MUL:
    case N_DIV:
        if (!need)
        {
            gen(l, false);
            gen(r, false);
            return;
        }
        if (st_fits(n))
        {
            st_gen(n);
            st_out(t);
            return;
        }
        if (g_x87)
        {
            if (memop(r, b))
            {
                gen(l, true);
                push8();
                out("\tfld\tqword [esp]\n\tf%s\tqword %s\n", fops[n->k - N_ADD], b);
            }
            else
            {
                gen(r, true);
                push8();
                gen(l, true);
                push8();
                out("\tfld\tqword [esp]\n\tf%s\tqword [esp+8]\n\tadd\tesp, 8\n", fops[n->k - N_ADD]);
            }
            out("\tfstp\tqword [esp]\n\tpop\teax\n\tpop\tedx\n");
            return;
        }
        gen(r, true);
        push8();
        gen(l, true);
        push8();
        out("\tcall\t__fp_%s\n\tadd\tesp, 16\n", fops[n->k - N_ADD]);
        return;
    }
}
static void f2int(Node *n)                      /* to a whole number in eax */
{
    Type *f = n->a->t;
    if (st_fits(n->a))
    {
        st_gen(n->a);
        out("\tsub\tesp, 8\n\tfstp\tqword [esp]\n\tcall\t__fp_d2%s\n\tadd\tesp, 8\n", n->t->uns && n->t->size == 4 ? "ull" : "l");
        clean(n->t, "eax");
        return;
    }
    gen(n->a, true);
    if (f->k == TY_FLOAT)
    {
        out("\tpush\teax\n\tcall\t__fp_s2d\n\tpop\tecx\n");
    }
    push8();
    out("\tcall\t__fp_d2%s\n\tadd\tesp, 8\n", n->t->uns && n->t->size == 4 ? "ull" : "l");
    clean(n->t, "eax");
}

/* ---- comparing ---- */
static const char *const cs[] = { "e", "ne", "l", "le", "g", "ge" }, *const cu[] = { "e", "ne", "b", "be", "a", "ae" };
static const int inv[] = { 1, 0, 5, 4, 3, 2 }, turned[] = { 0, 1, 4, 5, 2, 3 };
static void compare(Node *n, int lab, bool sense)
{
    int k = n->k - N_EQ;
    bool uns = n->op != 0;
    Node *a = strip(n->a), *r = strip(n->b);
    char b[OPL], c[OPL];
    if (isfl(n->a->t))                          /* l and g differ in what they answer for a NaN, so that every comparison with one fails */
    {
        g_usesfp = true;
        if (st_fits(n))
        {
            st_compare(n, lab, sense);
            return;
        }
        gen(n->b, true);
        push8();
        gen(n->a, true);
        push8();
        out("\tcall\t__fp_cmp%c\n\tadd\tesp, 16\n\ttest\teax, eax\n\tj%s\t.l%d\n", k >= 4 ? 'g' : 'l', cs[sense ? k : inv[k]], lab);
        return;
    }
    if (!sense)
    {
        k = inv[k];
    }
    if (n->a->t->k == TY_LL)
    {
        Node *x = n->a, *y = n->b;
        if (k == 3 || k == 4)                   /* x > y is y < x */
        {
            x = n->b;
            y = n->a;
            k = turned[k];
        }
        gen(y, true);
        push8();
        gen(x, true);
        if (k < 2)
        {
            out("\txor\teax, [esp]\n\txor\tedx, [esp+4]\n\tadd\tesp, 8\n\tor\teax, edx\n");
        }
        else
        {
            out("\tcmp\teax, [esp]\n\tsbb\tedx, [esp+4]\n\tlea\tesp, [esp+8]\n");
        }
        out("\tj%s\t.l%d\n", (uns ? cu : cs)[k], lab);
        return;
    }
    if (r->k == N_NUM && a->k == N_CAST && a->t->size == 4 && a->a->t->size < 4 && !isst(a->a->t) && (a->a->k == N_DEREF || (a->a->k == N_VAR && !a->a->s->reg)))
    {                                           /* a small variable against a number: as it is */
        Node *m = a->a;
        Type *t = m->t;
        int32_t v = r->v;
        bool fits = t->size == 1 ? (t->uns ? v >= 0 && v < 256 : v >= -128 && v < 128) : t->uns ? v >= 0 && v < 65536 : v >= -32768 && v < 32768;
        if (fits)
        {
            Ad d;
            lv_apart(m, &d);
            if (d.hole)
            {
                gen(d.hole, true);
            }
            spell(&d, "eax", b);
            out("\tcmp\t%s %s, %ld\n\tj%s\t.l%d\n", sized(t), b, (long)v, (t->uns ? cu : cs)[k], lab);
            return;
        }
    }
    if (operand(a, c) && !isnum(c) && operand(r, b) && (isnum(b) || c[0] == 'e' || b[0] == 'e'))
    {
        if (c[0] == 'e' && isnum(b) && !strcmp(b, "0"))
        {
            out("\ttest\t%s, %s\n", c, c);
        }
        else
        {
            out("\tcmp\t%s, %s\n", c, b);
        }
    }
    else if (operand(r, b))
    {
        gen(a, true);
        if (isnum(b) && !strcmp(b, "0"))
        {
            out("\ttest\teax, eax\n");
        }
        else
        {
            out("\tcmp\teax, %s\n", b);
        }
    }
    else if (operand(a, b) && !isnum(b))
    {
        gen(r, true);
        out("\tcmp\teax, %s\n", b);
        k = turned[k];
    }
    else if (ev(r, "ecx", false))
    {
        gen(a, true);
        ev(r, "ecx", true);
        out("\tcmp\teax, ecx\n");
    }
    else
    {
        gen(r, true);
        out("\tpush\teax\n");
        gen(a, true);
        out("\tpop\tecx\n\tcmp\teax, ecx\n");
    }
    out("\tj%s\t.l%d\n", (uns ? cu : cs)[k], lab);
}
static void jump(Node *n, int lab, bool sense)
{
    Node *m;
    int l;
    switch (n->k)
    {
    case N_NUM:
        if ((n->v || (n->t->k == TY_LL && n->hi)) == sense)
        {
            out("\tjmp\t.l%d\n", lab);
        }
        return;
    case N_LNOT:
        jump(n->a, lab, !sense);
        return;
    case N_LAND:
    case N_LOR:
        if ((n->k == N_LOR) == sense)
        {
            jump(n->a, lab, sense);
            jump(n->b, lab, sense);
        }
        else
        {
            l = new_label();
            jump(n->a, l, !sense);
            jump(n->b, lab, sense);
            out(".l%d:\n", l);
        }
        return;
    case N_EQ:
    case N_NE:
    case N_LT:
    case N_LE:
    case N_GT:
    case N_GE:
        compare(n, lab, sense);
        return;
    case N_COMMA:
        gen(n->a, false);
        jump(n->b, lab, sense);
        return;
    }
    if (n->t->k == TY_LL)
    {
        gen(n, true);
        out("\tor\teax, edx\n\tj%s\t.l%d\n", sense ? "nz" : "z", lab);
        return;
    }
    m = strip(n);
    while (m->k == N_CAST && m->a->t->k != TY_LL && !isfl(m->a->t) && m->t->size >= m->a->t->size && !isst(m->a->t))
    {
        m = strip(m->a);
    }
    if (m->k == N_VAR && m->s->reg)
    {
        out("\ttest\t%s, %s\n", rn[m->s->reg], rn[m->s->reg]);
    }
    else if ((m->k == N_VAR || m->k == N_DEREF) && !isst(m->t) && m->t->k != TY_FUNC)
    {
        char b[OPL];
        Ad d;
        lv_apart(m, &d);
        if (d.hole)
        {
            gen(d.hole, true);
        }
        spell(&d, "eax", b);
        out("\tcmp\t%s %s, 0\n", sized(m->t), b);
    }
    else if (m->k == N_AND && m->b->k == N_NUM)
    {
        gen(m->a, true);
        out(m->b->v > 0 && m->b->v < 256 ? "\ttest\tal, %ld\n" : "\ttest\teax, %ld\n", (long)m->b->v);
    }
    else
    {
        gen(n, true);
        out("\ttest\teax, eax\n");
    }
    out("\tj%s\t.l%d\n", sense ? "nz" : "z", lab);
}

/* ---- any expression ---- */
static void gen(Node *n, bool need)
{
    int l1, l2;
    if (isfl(n->t) && (n->k == N_NEG || (n->k == N_CAST && n->t->k != TY_VOID) || n->k == N_ADD || n->k == N_SUB || n->k == N_MUL || n->k == N_DIV))
    {
        genf(n, need);
        return;
    }
    if (isfl(n->t))
    {
        g_usesfp = true;
    }
    if (is8(n->t) && n->k != N_COMMA && n->k != N_COND && n->k != N_OPASSIGN)
    {
        gen8(n, need);
        return;
    }
    if (need && ev(n, "eax", false))
    {
        ev(n, "eax", true);
        return;
    }
    switch (n->k)
    {
    case N_NUM:
    case N_STR:
        return;
    case N_ADDR:
    {
        Ad d;
        char b[OPL];
        if (!need)
        {
            return;
        }
        take_apart(n, &d);
        if (d.hole && strip(d.hole) == strip(n))
        {
            gen(n->a, true);                    /* a structure's value is its address */
            return;
        }
        gen(d.hole, true);
        spell(&d, "eax", b);
        if (strcmp(b, "[eax]"))
        {
            out("\tlea\teax, %s\n", b);
        }
        return;
    }
    case N_VAR:
    case N_DEREF:
    {
        Ad d;
        char b[OPL];
        if (!need && !gen_effects(n))
        {
            return;
        }
        lv_apart(n, &d);
        gen(d.hole, true);
        spell(&d, "eax", b);
        if (isst(n->t) || n->t->k == TY_FUNC)
        {
            if (strcmp(b, "[eax]"))
            {
                out("\tlea\teax, %s\n", b);
            }
        }
        else if (need)
        {
            load(n->t, b, "eax");
        }
        return;
    }
    case N_CAST:
        if (need && n->t->k != TY_VOID && isfl(n->a->t) && !isfl(n->t))
        {
            f2int(n);
            return;
        }
        gen(n->a, need && n->t->k != TY_VOID);
        if (!need || n->t->k == TY_VOID || isst(n->a->t) || isst(n->t))
        {
            return;
        }
        if (n->t->size < n->a->t->size || (n->t->size < 4 && n->t->uns != n->a->t->uns && (n->t->size == n->a->t->size || n->t->uns)))
        {
            clean(n->t, "eax");
        }
        return;
    case N_NEG:
    case N_NOT:
        gen(n->a, need);
        if (need)
        {
            out("\t%s\teax\n", n->k == N_NEG ? "neg" : "not");
        }
        return;
    case N_COMMA:
        gen(n->a, false);
        gen(n->b, need);
        return;
    case N_ASSIGN:
        gen_assign(n, need);
        return;
    case N_OPASSIGN:
        gen_opassign(n, need);
        return;
    case N_PREINC:
    case N_POSTINC:
        gen_inc(n, need);
        return;
    case N_CALL:
        call(n);
        if (need && n->t->size < 4 && n->t->k != TY_VOID && !isst(n->t))
        {
            clean(n->t, "eax");
        }
        return;
    case N_COND:
        l1 = new_label();
        l2 = new_label();
        jump(n->a, l1, false);
        gen(n->b, need);
        out("\tjmp\t.l%d\n.l%d:\n", l2, l1);
        gen(n->c, need);
        out(".l%d:\n", l2);
        return;
    case N_LNOT:
    case N_LAND:
    case N_LOR:
    case N_EQ:
    case N_NE:
    case N_LT:
    case N_LE:
    case N_GT:
    case N_GE:
        l1 = new_label();
        if (!need)
        {
            jump(n, l1, false);
            out(".l%d:\n", l1);
            return;
        }
        l2 = new_label();
        jump(n, l1, false);
        out("\tmov\teax, 1\n\tjmp\t.l%d\n.l%d:\txor\teax, eax\n.l%d:\n", l2, l1, l2);
        return;
    default:
        if (!need)
        {
            gen(n->a, false);
            gen(n->b, false);
            return;
        }
        if (n->k == N_ADD)                      /* part of it may fit into one LEA */
        {
            Ad d;
            char b[OPL];
            take_apart(n, &d);
            if (d.hole && strip(d.hole) != strip(n))
            {
                gen(d.hole, true);
                spell(&d, "eax", b);
                out("\tlea\teax, %s\n", b);
                return;
            }
        }
        binop(n);
    }
}

/* ---- statements ---- */
static void gswitch(Node *n)
{
    int cnt = 0, def = n->op ? n->op : n->lab, l;
    int32_t lo = 0x7fffffff, hi = -0x7fffffff - 1, v;
    Node *c;
    for (c = n->d; c; c = c->d)
    {
        cnt++;
        lo = c->v < lo ? c->v : lo;
        hi = c->v > hi ? c->v : hi;
    }
    gen(n->a, true);
    if (cnt >= 5 && (uint32_t)hi - (uint32_t)lo < (uint32_t)cnt * 3)
    {
        int t = new_label();
        if (lo)
        {
            out("\tsub\teax, %ld\n", (long)lo);
        }
        out("\tcmp\teax, %ld\n\tja\t.l%d\n\tjmp\tdword [eax*4+.l%d]\n.l%d:\n", (long)(hi - lo), def, t, t);
        for (v = lo; ; v++)
        {
            l = def;
            for (c = n->d; c; c = c->d)
            {
                l = c->v == v ? c->lab : l;
            }
            out("\tdc.l\t.l%d\n", l);
            if (v == hi)
            {
                break;
            }
        }
        return;
    }
    for (c = n->d; c; c = c->d)
    {
        if (c->v)
        {
            out("\tcmp\teax, %ld\n\tje\t.l%d\n", (long)c->v, c->lab);
        }
        else
        {
            out("\ttest\teax, eax\n\tje\t.l%d\n", c->lab);
        }
    }
    out("\tjmp\t.l%d\n", def);
}
static void ret(Node *n)
{
    gen(n->a, true);
    if (n->t->k == TY_STRUCT)
    {
        out("\tmov\tecx, [ebp+8]\n");
        copy(n->t->size, "ecx", "eax");
        out("\tmov\teax, [ebp+8]\n");
    }
}
static void clear(Sym *s)
{
    int32_t z = (s->t->size + 1) & ~1, i;
    if (z <= 24)
    {
        for (i = 0; i + 4 <= z; i += 4)
        {
            out("\tmov\tdword [ebp%+ld], 0\n", (long)(s->v + i));
        }
        if (z & 2)
        {
            out("\tmov\tword [ebp%+ld], 0\n", (long)(s->v + i));
        }
        return;
    }
    out("\tpush\tedi\n\tlea\tedi, [ebp%+ld]\n\txor\teax, eax\n\tmov\tecx, %ld\n\trep\tstosd\n", (long)s->v, (long)(z >> 2));
    if (z & 2)
    {
        out("\tstosw\n");
    }
    out("\tpop\tedi\n");
}
static const Target target = { gen, jump, gswitch, ret, clear };
void gen_stmt(const Target *t, Node *n)
{
    int l, e;
    bool always;
    while (n && n->k == N_BLOCK)
    {
        gen_stmt(t, n->a);
        n = n->b;
    }
    if (!n)
    {
        return;
    }
    switch (n->k)
    {
    case N_EXPR:
        t->gen(n->a, false);
        return;
    case N_IF:
        l = new_label();
        if (n->a->k != N_NUM)
        {
            t->jump(n->a, l, false);
        }
        else if (!(n->a->v || (n->a->t->k == TY_LL && n->a->hi)))
        {
            out("\tjmp\t.l%d\n", l);
        }
        gen_stmt(t, n->b);
        if (n->c)
        {
            e = new_label();
            out("\tjmp\t.l%d\n.l%d:\n", e, l);
            gen_stmt(t, n->c);
            l = e;
        }
        out(".l%d:\n", l);
        return;
    case N_LOOP:                                /* the test at the bottom: one branch a turn */
        l = new_label();
        e = new_label();
        always = !n->a || (n->a->k == N_NUM && (n->a->v || (n->a->t->k == TY_LL && n->a->hi)));
        if (!always)
        {
            out("\tjmp\t.l%d\n", e);
        }
        out(".l%d:\n", l);
        gen_stmt(t, n->b);
        out(".l%d:\n", (int)n->v);
        gen_stmt(t, n->c);
        if (always)
        {
            out("\tjmp\t.l%d\n", l);
        }
        else
        {
            out(".l%d:\n", e);
            t->jump(n->a, l, true);
        }
        out(".l%d:\n", n->lab);
        return;
    case N_DO:
        l = new_label();
        out(".l%d:\n", l);
        gen_stmt(t, n->b);
        out(".l%d:\n", (int)n->v);
        t->jump(n->a, l, true);
        out(".l%d:\n", n->lab);
        return;
    case N_SWITCH:
        t->gswitch(n);
        gen_stmt(t, n->b);
        out(".l%d:\n", n->lab);
        return;
    case N_CASE:
    case N_LABEL:
        out(".l%d:\n", n->lab);
        return;
    case N_GOTO:
        out("\tjmp\t.l%d\n", n->lab);
        return;
    case N_RETURN:
        if (n->a)
        {
            t->ret(n);
        }
        out("\tjmp\t.l%d\n", g_ret);
        return;
    case N_ASM:
        if (n->str)
        {
            out("%s%s\n", *n->str == ' ' || *n->str == '\t' || strchr(n->str, ':') ? "" : "\t", n->str);
        }
        else
        {
            t->clear(n->s);
        }
        return;
    }
}
void gen_count(Node *n, long w)
{
    Node *a;
    if (!n)
    {
        return;
    }
    if (n->k == N_VAR)
    {
        n->s->use += w;
    }
    if (n->k == N_CALL)
    {
        gen_count(n->a, w);
        for (a = n->b; a; a = a->next)
        {
            gen_count(a->a, w);
        }
        return;
    }
    if (n->k == N_LOOP || n->k == N_DO)
    {
        w = w < 10000 ? w * 8 : w;
    }
    gen_count(n->a, w);
    gen_count(n->b, w);
    gen_count(n->c, w);
}
void gen_func(Sym *f, Node *body, Sym *locals, int32_t frame, Node *at, Node *end)
{
    static const char *const order[] = { "", "ebx", "esi", "edi" };
    Sym *s, *m;
    int used = 0, i, k;
    char e[40];
    if (g_bits == 16)
    {
        gen_func16(f, body, locals, frame, at, end);
        return;
    }
    if (g_bits == 64)
    {
        gen_func64(f, body, locals, frame, at, end);
        return;
    }
    g_fn = f;
    g_ret = new_label();
    gen_count(body, 1);
    while (used < 3)
    {
        m = NULL;
        for (s = locals; s; s = s->link)
        {
            if (!s->reg && !s->addr && !isst(s->t) && !isfl(s->t) && s->t->size <= 4 && s->use > 2 && (!m || s->use > m->use))
            {
                m = s;
            }
        }
        if (!m)
        {
            break;
        }
        m->reg = ++used;
    }
    out("%s:\n\tpush\tebp\n\tmov\tebp, esp\n", f->lab);
    if (frame)
    {
        out("\tsub\tesp, %ld\n", (long)((frame + 3) & ~3));
    }
    for (i = 1; i <= used; i++)
    {
        out("\tpush\t%s\n", order[i]);
    }
    for (s = locals; s; s = s->link)
    {
        if (s->k == S_PARAM && s->reg)
        {
            char b[32];
            sprintf(b, "[ebp+%ld]", (long)s->v);
            load(s->t, b, rn[s->reg]);
        }
    }
    gen_stmt(&target, body);
    k = sprintf(e, "\tjmp\t.l%d\n", g_ret);     /* a last return just falls through */
    if (ch->n >= (size_t)k && !memcmp(ch->text + ch->n - k, e, (size_t)k))
    {
        ch->n -= (size_t)k;
    }
    out(".l%d:\n", g_ret);
    for (i = used; i > 0; i--)
    {
        out("\tpop\t%s\n", order[i]);
    }
    out("\tleave\n\tret\n");
}
