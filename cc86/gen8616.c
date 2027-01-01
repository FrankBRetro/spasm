/* Trees to code for the 8086 and every later PC in real mode, one function at a time.
 * Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
 *
 * An int has 32 bits here, too, so that programs mean the same as elsewhere: a value is in DX:AX. Much is worked out with its low half only,
 * where that is all that counts. A value of 8 bytes is in the variable __r8. Pointers are far: an offset and a segment, and
 * calculating with them changes the offset only, so nothing can be larger than 64K. DS has the variables that are numbers or pointers, and SS the stack.
 * ES, BX, CX, AX and DX are scratch. SI and DI hold variables of 16 bits or less,
 * and a function gives them back. Arguments are longs on the stack, the last one first. Functions are called far. */
#include "gen86.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const fops[] = { "add", "sub", "mul", "div" };
static const char *const rn[] = { "", "si", "di" };
static void gen(Node *n, bool need);
static void low(Node *n);
static void jump(Node *n, int lab, bool sense);
#define LO(v) ((int)((v) & 65535))
#define HI(v) ((int)((uint32_t)(v) >> 16))

static Node *strip(Node *n)
{
    while (n->k == N_CAST && !isfl(n->t) && !isfl(n->a->t) && n->t->size == 4 && n->a->t->size == 4 && !isst(n->a->t) && n->a->t->k != TY_FUNC)
    {
        n = n->a;
    }
    return n;
}
static bool isptr(Node *n)
{
    return n->t->k == TY_PTR || isst(n->t) || n->t->k == TY_FUNC;
}

/* ---- where something is ---- */
/* ready: an address that needs no register but BX (and ES): [bp-4], [es:bx+2], [es:_name] */
typedef struct
{
    char lo[OPL], hi[OPL];      /* the two halves of a long there */
    char seg[OPL];              /* what loads its segment; for its address */
    char off[OPL];
    bool es;                    /* goes by ES */
} Place;
static void at(const Place *p, int plus, char *b)       /* so many bytes on */
{
    size_t n = strlen(p->lo);
    sprintf(b, plus ? "%.*s+%d]" : "%.*s]", (int)n - 1, p->lo, plus);
}
static bool near_sym(const Sym *s)              /* in DS: numbers and pointers, but no arrays or structures. data_def in parse.c does the same */
{
    return s->k == S_GLOBAL && s->t->size <= 8 && !isst(s->t);
}
/* a variable, and a number of bytes on: without any code but the loading of ES, if es_ok */
static bool direct(Node *n, int32_t off, Place *p, bool emit)
{
    while (n->k == N_CAST || (n->k == N_ADD && n->b->k == N_NUM && n->b->t->k != TY_LL) || (n->k == N_ADDR && n->a->k == N_DEREF))
    {
        if (n->k == N_ADD)
        {
            off += n->b->v;
        }
        else if (n->k == N_CAST && (n->t->size != 4 || isfl(n->t) || n->a->t->k == TY_LL || isfl(n->a->t) || (n->a->t->size != 4 && !isst(n->a->t))))
        {
            return false;
        }
        n = n->k == N_ADDR ? n->a->a : n->a;
    }
    if (n->k != N_ADDR || n->a->k != N_VAR || n->a->s->reg)
    {
        return false;
    }
    {
        Sym *s = n->a->s;
        if (s->k == S_LOCAL || s->k == S_PARAM)
        {
            if (emit)
            {
                long o = (long)(s->v + off);
                sprintf(p->lo, "[bp%+ld]", o);
                sprintf(p->hi, "[bp%+ld]", o + 2);
                strcpy(p->seg, "ss");
                sprintf(p->off, "[bp%+ld]", o);
                p->es = false;
            }
            return true;
        }
        if (s->k != S_GLOBAL)
        {
            return false;
        }
        if (emit)
        {
            bool nr = near_sym(s);
            if (!nr)
            {
                out("\tmov\tbx, seg %s\n\tmov\tes, bx\n", s->lab);
            }
            sprintf(p->lo, "[%s%.150s%+ld]", nr ? "" : "es:", s->lab, (long)off);
            sprintf(p->hi, "[%s%.150s%+ld]", nr ? "" : "es:", s->lab, (long)off + 2);
            p->es = !nr;
        }
        return true;
    }
}
/* a pointer's value, less a number that goes into the instruction */
static Node *peel(Node *n, int32_t *off)
{
    *off = 0;
    for (;;)
    {
        n = strip(n);
        if (n->k == N_ADD && n->b->k == N_NUM && n->b->t->k != TY_LL)
        {
            *off += n->b->v;
            n = n->a;
        }
        else if (n->k == N_ADDR && n->a->k == N_DEREF)
        {
            n = n->a->a;
        }
        else
        {
            return n;
        }
    }
}
static void spell(Place *p, int32_t off)        /* at ES:BX */
{
    sprintf(p->lo, off ? "[es:bx%+ld]" : "[es:bx]", (long)(short)off);
    sprintf(p->hi, "[es:bx%+ld]", (long)(short)(off + 2));
    p->es = true;
}
static bool ready(Node *lv, Place *p, bool emit);
/* can this pointer's value go to ES:BX without AX and DX? */
static bool to_esbx(Node *q, bool emit)
{
    Place p;
    q = strip(q);
    if (q->k == N_VAR && !isst(q->t) && q->t->size == 4)
    {
        if (!ready(q, &p, emit))
        {
            return false;
        }
        if (emit)
        {
            out("\tles\tbx, %s\n", p.lo);
        }
        return true;
    }
    if (q->k == N_DEREF && !isst(q->t) && q->t->size == 4)
    {
        if (!ready(q, &p, emit))
        {
            return false;
        }
        if (emit)
        {
            out("\tles\tbx, %s\n", p.lo);
        }
        return true;
    }
    if (q->k == N_ADD && q->t->k == TY_PTR)     /* a pointer and an index that is in a register */
    {
        Node *i = strip(q->b);
        int f = 1;
        if (i->k == N_MUL && i->b->k == N_NUM && (i->b->v == 2))
        {
            f = 2;
            i = strip(i->a);
        }
        if (i->k == N_CAST && i->a->t->size == 2 && !isfl(i->a->t) && !isst(i->a->t))
        {
            i = i->a;
        }
        if (i->k == N_VAR && i->s->reg && to_esbx(q->a, false))
        {
            if (emit)
            {
                to_esbx(q->a, true);
                while (f--)
                {
                    out("\tadd\tbx, %s\n", rn[i->s->reg]);
                }
            }
            return true;
        }
        return false;
    }
    if (q->k == N_ADDR || (q->k == N_CAST && isst(q->a->t)))
    {
        if (q->k == N_ADDR && q->a->k == N_VAR && (q->a->s->k == S_LOCAL || q->a->s->k == S_PARAM))
        {
            if (emit)
            {
                out("\tlea\tbx, [bp%+ld]\n\tpush\tss\n\tpop\tes\n", (long)q->a->s->v);
            }
            return true;
        }
        if (q->k == N_ADDR && q->a->k == N_VAR && q->a->s->k == S_GLOBAL)
        {
            if (emit)
            {
                out("\tmov\tbx, seg %s\n\tmov\tes, bx\n\tmov\tbx, %s\n", q->a->s->lab, q->a->s->lab);
            }
            return true;
        }
    }
    return false;
}
/* an lvalue that can be reached without AX and DX */
static bool ready(Node *lv, Place *p, bool emit)
{
    int32_t off;
    Node *q;
    if (lv->k == N_VAR)
    {
        Node a;
        if (lv->s->reg)
        {
            return false;
        }
        memset(&a, 0, sizeof a);
        a.k = N_ADDR;
        a.a = lv;
        return direct(&a, 0, p, emit);
    }
    if (lv->k != N_DEREF)
    {
        return false;
    }
    if (direct(lv->a, 0, p, emit))
    {
        return true;
    }
    q = peel(lv->a, &off);
    if (!to_esbx(q, emit))
    {
        return false;
    }
    if (emit)
    {
        spell(p, off);
    }
    return true;
}
/* any lvalue, or a structure that is a value: AX and DX may be lost */
static void reach(Node *lv, Place *p)
{
    int32_t off = 0;
    if (ready(lv, p, false))
    {
        ready(lv, p, true);
        return;
    }
    if (lv->k == N_DEREF)
    {
        gen(peel(lv->a, &off), true);
    }
    else
    {
        gen(lv, true);
    }
    out("\tmov\tes, dx\n\tmov\tbx, ax\n");
    spell(p, off);
}
static const char *aluop(int k)
{
    return k == N_ADD ? "add" : k == N_SUB ? "sub" : k == N_AND ? "and" : k == N_OR ? "or" : k == N_XOR ? "xor" : NULL;
}
static const char *aluop2(int k)
{
    return k == N_ADD ? "adc" : k == N_SUB ? "sbb" : aluop(k);
}
static void setax(int v)
{
    if (v)
    {
        out("\tmov\tax, %d\n", v);
    }
    else
    {
        out("\txor\tax, ax\n");
    }
}
static void setlong(int32_t v)
{
    setax(LO(v));
    if (HI(v) == LO(v))
    {
        out("\tmov\tdx, ax\n");
    }
    else if (HI(v))
    {
        out(HI(v) == 65535 && (v & 32768) ? "\tcwd\n" : "\tmov\tdx, %d\n", HI(v));
    }
    else
    {
        out("\txor\tdx, dx\n");
    }
}
static void spread(Type *t)                     /* AL or AX to DX:AX, as the type says */
{
    if (t->size == 1)
    {
        out(t->uns ? "\txor\tah, ah\n" : "\tcbw\n");
    }
    if (t->size < 4)
    {
        out(t->uns ? "\txor\tdx, dx\n" : "\tcwd\n");
    }
}
static void load(Type *t, const Place *p)
{
    if (t->size == 1)
    {
        out("\tmov\tal, %s\n", p->lo);
        spread(t);
    }
    else if (t->size == 2)
    {
        out("\tmov\tax, %s\n", p->lo);
        spread(t);
    }
    else
    {
        out("\tmov\tax, %s\n\tmov\tdx, %s\n", p->lo, p->hi);
    }
}
static void store(Type *t, const Place *p)
{
    if (t->size == 4)
    {
        out("\tmov\t%s, ax\n\tmov\t%s, dx\n", p->lo, p->hi);
    }
    else
    {
        out("\tmov\t%s, %s\n", p->lo, t->size == 1 ? "al" : "ax");
    }
}
static void push4(void)
{
    out("\tpush\tdx\n\tpush\tax\n");
}
static bool whole(Type *t)                      /* an integer of up to 32 bits */
{
    return !isst(t) && !isfl(t) && t->k != TY_LL && t->k != TY_VOID && t->k != TY_FUNC;
}

/* ---- the low half only ---- */
/* an operand of 16 bits with the low half of n: a number, a register, or memory that is reached with BX and ES only */
static bool lowop(Node *n, char *b, bool emit)
{
    Place p;
    n = strip(n);
    if (n->k == N_NUM && !is8(n->t))
    {
        sprintf(b, "%d", LO(n->v));
        return true;
    }
    if (n->k == N_CAST && whole(n->t) && n->t->size >= 2 && whole(n->a->t) && n->a->t->size >= 2)
    {
        n = n->a;
    }
    if (n->k == N_VAR && n->s->reg)
    {
        strcpy(b, rn[n->s->reg]);
        return true;
    }
    if ((n->k == N_VAR || n->k == N_DEREF) && !isst(n->t) && n->t->k != TY_FUNC && n->t->size >= 2 && !is8(n->t) && ready(n, &p, emit))
    {
        if (emit)
        {
            sprintf(b, "word %.200s", p.lo);
        }
        return true;
    }
    return false;
}
/* would BX or ES be needed for it? */
static bool plain(Node *n)
{
    n = strip(n);
    if (n->k == N_CAST)
    {
        n = n->a;
    }
    return n->k == N_NUM || (n->k == N_VAR && (n->s->reg || n->s->k == S_LOCAL || n->s->k == S_PARAM || near_sym(n->s)));
}
static void low(Node *n)                        /* the low half of a whole number to AX: DX may be lost */
{
    char b[OPL];
    int l;
    n = strip(n);
    if (n->k == N_NUM)
    {
        setax(LO(n->v));
        return;
    }
    if (!whole(n->t))
    {
        gen(n, true);
        return;
    }
    if (lowop(n, b, false))
    {
        lowop(n, b, true);
        out("\tmov\tax, %s\n", b);
        return;
    }
    switch (n->k)
    {
    case N_CAST:
        if (whole(n->a->t) && n->t->size >= 2 && n->a->t->size >= 2)
        {
            low(n->a);
            return;
        }
        if (whole(n->a->t) && (n->a->t->size == 1 || n->t->size == 1))
        {
            Type *t = n->t->size == 1 ? n->t : n->a->t;
            Place p;
            Node *m = n->a;
            if ((m->k == N_VAR || m->k == N_DEREF) && !(m->k == N_VAR && m->s->reg))
            {
                reach(m, &p);
                out("\tmov\tal, %s\n", p.lo);
            }
            else
            {
                low(m);
            }
            out(t->uns ? "\txor\tah, ah\n" : "\tcbw\n");
            if (n->t->size == 1 && n->a->t->size == 1 && n->t->uns != n->a->t->uns)
            {
                out(n->t->uns ? "\txor\tah, ah\n" : "\tcbw\n");
            }
            return;
        }
        break;
    case N_VAR:
    case N_DEREF:
        if (!isst(n->t))
        {
            Place p;
            reach(n, &p);
            if (n->t->size == 1)
            {
                out("\tmov\tal, %s\n", p.lo);
                out(n->t->uns ? "\txor\tah, ah\n" : "\tcbw\n");
            }
            else
            {
                out("\tmov\tax, %s\n", p.lo);
            }
            return;
        }
        break;
    case N_NEG:
    case N_NOT:
        low(n->a);
        out("\t%s\tax\n", n->k == N_NEG ? "neg" : "not");
        return;
    case N_ADD:
    case N_SUB:
    case N_AND:
    case N_OR:
    case N_XOR:
    case N_MUL:
        if (isptr(n->a) || isptr(n->b))
        {
            break;
        }
        if (n->b->k == N_NUM && n->k == N_MUL && (l = log2of(n->b->v)) >= 0 && l < 5)
        {
            low(n->a);
            while (l--)
            {
                out("\tadd\tax, ax\n");
            }
            return;
        }
        if (n->b->k == N_NUM && n->k == N_ADD && (n->b->v == 1 || n->b->v == -1))
        {
            low(n->a);
            out(n->b->v == 1 ? "\tinc\tax\n" : "\tdec\tax\n");
            return;
        }
        if (n->k != N_MUL && lowop(n->b, b, false))
        {
            low(n->a);
            lowop(n->b, b, true);
            out("\t%s\tax, %s\n", aluop(n->k), b);
            return;
        }
        if (n->k == N_MUL && n->b->k == N_NUM)
        {
            low(n->a);
            out("\tmov\tcx, %d\n\tmul\tcx\n", LO(n->b->v));
            return;
        }
        if (n->k == N_MUL && lowop(n->b, b, false))
        {
            low(n->a);
            lowop(n->b, b, true);
            out("\tmul\t%s\n", b);
            return;
        }
        low(n->b);
        out("\tpush\tax\n");
        low(n->a);
        out("\tpop\tcx\n");
        out(n->k == N_MUL ? "\tmul\tcx\n" : "\t%s\tax, cx\n", aluop(n->k));
        return;
    case N_SHL:
        if (n->b->k == N_NUM && n->b->v >= 0 && n->b->v < 16)
        {
            low(n->a);
            l = (int)n->b->v;
            if (l < 4)
            {
                while (l--)
                {
                    out("\tadd\tax, ax\n");
                }
            }
            else
            {
                out("\tmov\tcl, %d\n\tshl\tax, cl\n", l);
            }
            return;
        }
        break;
    case N_COND:
    {
        int l1 = new_label(), l2 = new_label();
        jump(n->a, l1, false);
        low(n->b);
        out("\tjmp\t.l%d\n.l%d:\n", l2, l1);
        low(n->c);
        out(".l%d:\n", l2);
        return;
    }
    }
    gen(n, true);
}
/* is the value sure to be one of 16 bits, signed (1) or not (2)? */
static int narrow(Node *n)
{
    n = strip(n);
    if (n->k == N_NUM && !is8(n->t))
    {
        return (n->v >= -32768 && n->v <= 32767 ? 1 : 0) | (n->v >= 0 && n->v <= 65535 ? 2 : 0);
    }
    if (!whole(n->t))
    {
        return 0;
    }
    if (n->t->size == 1)
    {
        return n->t->uns ? 3 : 1;
    }
    if (n->t->size == 2)
    {
        return n->t->uns ? 2 : 1;
    }
    if (n->k == N_CAST && whole(n->a->t) && n->a->t->size < 4)
    {
        return narrow(n->a);
    }
    if (n->k == N_AND && n->b->k == N_NUM && n->b->v >= 0 && n->b->v <= 65535)
    {
        return n->b->v <= 32767 ? 3 : 2;
    }
    if (n->k >= N_EQ && n->k <= N_LOR)
    {
        return 3;
    }
    return 0;
}

/* ---- arithmetic with 32 bits ---- */
static void helper(int k, bool uns)             /* DX:AX = DX:AX k CX:BX, by the library */
{
    out("\tcall\tfar __%s%s\n", k == N_MUL || k == N_SHL || !uns ? "l" : "u", k == N_MUL ? "mul" : k == N_DIV ? "div" : k == N_MOD ? "mod" : k == N_SHL ? "shl" : "shr");
}
static void shift(int k, bool uns, int v)       /* DX:AX by a number */
{
    v &= 31;
    if (v >= 16)
    {
        if (k == N_SHL)
        {
            out("\tmov\tdx, ax\n\txor\tax, ax\n");
        }
        else
        {
            out("\tmov\tax, dx\n");
            out(uns ? "\txor\tdx, dx\n" : "\tcwd\n");
        }
        v -= 16;
        if (v)
        {
            if (v > 1)
            {
                out("\tmov\tcl, %d\n", v);
            }
            out("\t%s\t%s, %s\n", k == N_SHL ? "shl" : uns ? "shr" : "sar", k == N_SHL ? "dx" : "ax", v > 1 ? "cl" : "1");
        }
        return;
    }
    if (v == 8 && k == N_SHL)
    {
        out("\tmov\tdh, dl\n\tmov\tdl, ah\n\tmov\tah, al\n\txor\tal, al\n");
        return;
    }
    if (v == 8)
    {
        out("\tmov\tal, ah\n\tmov\tah, dl\n\tmov\tdl, dh\n");
        if (uns)
        {
            out("\txor\tdh, dh\n");
        }
        else
        {
            out("\tpush\tax\n\tmov\tal, dl\n\tcbw\n\tmov\tdx, ax\n\tpop\tax\n");
        }
        return;
    }
    if (v <= 3)
    {
        while (v--)
        {
            out(k == N_SHL ? "\tadd\tax, ax\n\tadc\tdx, dx\n" : uns ? "\tshr\tdx, 1\n\trcr\tax, 1\n" : "\tsar\tdx, 1\n\trcr\tax, 1\n");
        }
        return;
    }
    {
        int l = new_label();
        out("\tmov\tcx, %d\n.l%d:\n", v, l);
        out(k == N_SHL ? "\tadd\tax, ax\n\tadc\tdx, dx\n" : uns ? "\tshr\tdx, 1\n\trcr\tax, 1\n" : "\tsar\tdx, 1\n\trcr\tax, 1\n");
        out("\tloop\t.l%d\n", l);
    }
}
/* a long in memory (or a number) as second operand, with BX and ES only */
static bool longop(Node *n, char *lo, char *hi, bool emit)
{
    Place p;
    n = strip(n);
    if (n->k == N_NUM && !is8(n->t))
    {
        sprintf(lo, "%d", LO(n->v));
        sprintf(hi, "%d", HI(n->v));
        return true;
    }
    if ((n->k == N_VAR || n->k == N_DEREF) && n->t->size == 4 && !isst(n->t) && ready(n, &p, emit))
    {
        if (emit)
        {
            sprintf(lo, "word %.200s", p.lo);
            sprintf(hi, "word %.200s", p.hi);
        }
        return true;
    }
    return false;
}
static void binop(Node *n)
{
    char lo[OPL], hi[OPL], b[OPL];
    Node *x = n->a, *y = n->b;
    int k = n->k, l, a1, a2;
    bool uns = n->op != 0;
    if (x->t->k == TY_PTR && y->t->k == TY_PTR && k == N_SUB)   /* of two places in one thing: the offsets count */
    {
        if (lowop(y, b, false))
        {
            gen(x, true);
            lowop(y, b, true);
            out("\tsub\tax, %s\n\tsbb\tdx, dx\n", b);
            return;
        }
        gen(y, true);
        out("\tpush\tax\n");
        gen(x, true);
        out("\tpop\tcx\n\tsub\tax, cx\n\tsbb\tdx, dx\n");
        return;
    }
    if (n->t->k == TY_PTR && (k == N_ADD || k == N_SUB))        /* the offset changes only */
    {
        if (lowop(y, b, false))
        {
            gen(x, true);
            lowop(y, b, true);
            out("\t%s\tax, %s\n", aluop(k), b);
        }
        else if (k == N_ADD && ready(x, NULL, false))
        {
            Place p;
            low(y);
            ready(x, &p, true);
            out("\tadd\tax, %s\n\tmov\tdx, %s\n", p.lo, p.hi);
        }
        else
        {
            low(y);
            out("\tpush\tax\n");
            gen(x, true);
            out("\tpop\tcx\n\t%s\tax, cx\n", aluop(k));
        }
        return;
    }
    a1 = narrow(x);
    a2 = narrow(y);
    if (k == N_MUL && (a1 & a2))                /* 16 by 16 bits */
    {
        const char *m = a1 & a2 & 1 ? "imul" : "mul";
        if (y->k != N_NUM && lowop(y, b, false))
        {
            low(x);
            lowop(y, b, true);
            out("\t%s\t%s\n", m, b);
            return;
        }
        if (y->k == N_NUM)
        {
            low(x);
            out("\tmov\tcx, %d\n", LO(y->v));
        }
        else
        {
            low(y);
            out("\tpush\tax\n");
            low(x);
            out("\tpop\tcx\n");
        }
        out("\t%s\tcx\n", m);
        return;
    }
    if ((k == N_DIV || k == N_MOD) && (a1 & a2 & 1) && y->k == N_NUM && y->v > 0)       /* -32768 / -1 does not fit: numbers only */
    {
        low(x);
        out("\tcwd\n\tmov\tcx, %d\n\tidiv\tcx\n", LO(y->v));
        out(k == N_MOD ? "\tmov\tax, dx\n\tcwd\n" : "\tcwd\n");
        return;
    }
    if (y->k == N_NUM)
    {
        int32_t v = y->v;
        l = log2of(v);
        if (k == N_MUL && l >= 0)
        {
            gen(x, true);
            shift(N_SHL, true, l);
            return;
        }
        if ((k == N_DIV || k == N_MOD) && uns && l >= 0)
        {
            gen(x, true);
            if (k == N_DIV)
            {
                shift(N_SHR, true, l);
            }
            else
            {
                out("\tand\tax, %d\n\tand\tdx, %d\n", LO(v - 1), HI(v - 1));
            }
            return;
        }
        if (k == N_SHL || k == N_SHR)
        {
            gen(x, true);
            shift(k, uns, (int)v);
            return;
        }
        if (k == N_AND && !HI(v))
        {
            low(x);
            out("\tand\tax, %d\n\txor\tdx, dx\n", LO(v));
            return;
        }
        if ((k == N_ADD || k == N_SUB) && v == 1)
        {
            gen(x, true);
            out("\t%s\tax, 1\n\t%s\tdx, 0\n", aluop(k), aluop2(k));
            return;
        }
        if (aluop(k))
        {
            gen(x, true);
            if (k == N_ADD || k == N_SUB || LO(v) || k == N_AND)
            {
                out("\t%s\tax, %d\n", aluop(k), LO(v));
            }
            if (k == N_ADD || k == N_SUB || HI(v) || k == N_AND)
            {
                out("\t%s\tdx, %d\n", aluop2(k), HI(v));
            }
            return;
        }
        gen(x, true);
        out("\tmov\tbx, %d\n\tmov\tcx, %d\n", LO(v), HI(v));
        helper(k, uns);
        return;
    }
    if (aluop(k) && longop(y, lo, hi, false))
    {
        gen(x, true);
        longop(y, lo, hi, true);
        out("\t%s\tax, %s\n\t%s\tdx, %s\n", aluop(k), lo, aluop2(k), hi);
        return;
    }
    if (k != N_SUB && aluop(k) && longop(x, lo, hi, false) && !gen_effects(y))
    {
        gen(y, true);
        longop(x, lo, hi, true);
        out("\t%s\tax, %s\n\t%s\tdx, %s\n", aluop(k), lo, aluop2(k), hi);
        return;
    }
    gen(y, true);
    push4();
    gen(x, true);
    if (k == N_SHL || k == N_SHR || !aluop(k))
    {
        out("\tpop\tbx\n\tpop\tcx\n");
        helper(k, uns);
        return;
    }
    out("\tpop\tbx\n\tpop\tcx\n\t%s\tax, bx\n\t%s\tdx, cx\n", aluop(k), aluop2(k));
}

/* ---- memory that is written or changed ---- */
static void copy(int32_t size)                  /* from DX:AX to ES:BX; both are kept in no register */
{
    out("\tpush\tsi\n\tpush\tdi\n\tpush\tds\n\tmov\tdi, bx\n\tmov\tsi, ax\n\tmov\tds, dx\n");
    if (size <= 8)
    {
        int32_t i;
        for (i = 0; i < size; i += 2)
        {
            out("\tmovsw\n");
        }
    }
    else
    {
        out("\tmov\tcx, %ld\n\trep\tmovsw\n", (long)(size / 2));
    }
    out("\tpop\tds\n\tpop\tdi\n\tpop\tsi\n");
}
/* makes an lvalue ready while DX:AX (or AX only) has a value that is kept */
static void reach_with(Node *lv, Place *p, bool both)
{
    int32_t off = 0;
    if (ready(lv, p, false))
    {
        ready(lv, p, true);
        return;
    }
    if (both)
    {
        out("\tpush\tdx\n");
    }
    out("\tpush\tax\n");
    if (lv->k == N_DEREF)
    {
        gen(peel(lv->a, &off), true);
    }
    else
    {
        gen(lv, true);
    }
    out("\tmov\tes, dx\n\tmov\tbx, ax\n\tpop\tax\n");
    if (both)
    {
        out("\tpop\tdx\n");
    }
    spell(p, off);
}
static void gen_assign(Node *n, bool need)
{
    Node *l = n->a, *r = n->b;
    Type *t = n->t;
    Place p;
    if (t->k == TY_STRUCT)
    {
        gen(r, true);
        push4();
        gen(l, true);
        out("\tmov\tes, dx\n\tmov\tbx, ax\n\tpop\tax\n\tpop\tdx\n");
        copy(t->size);
        return;
    }
    if (l->k == N_VAR && l->s->reg)
    {
        low(r);
        if (t->size == 1)
        {
            out(t->uns ? "\txor\tah, ah\n" : "\tcbw\n");
        }
        out("\tmov\t%s, ax\n", rn[l->s->reg]);
        if (need)
        {
            out(t->uns ? "\txor\tdx, dx\n" : "\tcwd\n");
        }
        return;
    }
    if (r->k == N_NUM && !need)
    {
        reach(l, &p);
        if (t->size == 4)
        {
            out("\tmov\tword %s, %d\n\tmov\tword %s, %d\n", p.lo, LO(r->v), p.hi, HI(r->v));
        }
        else
        {
            out("\tmov\t%s %s, %d\n", t->size == 1 ? "byte" : "word", p.lo, t->size == 1 ? (int)(r->v & 255) : LO(r->v));
        }
        return;
    }
    if (t->size < 4)
    {
        Node *v = r;
        if (v->k == N_CAST && whole(v->a->t) && v->a->t->size >= t->size)
        {
            v = v->a;                           /* only the low part is stored */
        }
        low(v);
        reach_with(l, &p, false);
        store(t, &p);
        if (need)
        {
            spread(t);
        }
        return;
    }
    gen(r, true);
    reach_with(l, &p, true);
    store(t, &p);
}
static void gen_inc(Node *n, bool need)
{
    Node *l = n->a;
    Type *t = l->t;
    Place p;
    int32_t v = n->v;
    const char *z = t->size == 1 ? "byte" : "word";
    if (l->k == N_VAR && l->s->reg)
    {
        const char *r = rn[l->s->reg];
        if (need && n->k == N_POSTINC)
        {
            out("\tmov\tax, %s\n", r);
            out(t->uns ? "\txor\tdx, dx\n" : "\tcwd\n");
        }
        out(v == 1 ? "\tinc\t%s\n" : v == -1 ? "\tdec\t%s\n" : "\tadd\t%s, %d\n", r, LO(v));
        if (t->size == 1)
        {
            out("\txchg\tax, %s\n", r);
            out(t->uns ? "\txor\tah, ah\n" : "\tcbw\n");
            out("\txchg\tax, %s\n", r);
        }
        if (need && n->k == N_PREINC)
        {
            out("\tmov\tax, %s\n", r);
            out(t->uns ? "\txor\tdx, dx\n" : "\tcwd\n");
        }
        return;
    }
    reach(l, &p);
    if (need && n->k == N_POSTINC)
    {
        load(t, &p);
    }
    if (t->k == TY_PTR || t->size < 4)
    {
        out(v == 1 ? "\tinc\t%s %s\n" : v == -1 ? "\tdec\t%s %s\n" : "\tadd\t%s %s, %d\n", z, p.lo, t->size == 1 ? (int)(v & 255) : LO(v));
    }
    else
    {
        out("\tadd\tword %s, %d\n\tadc\tword %s, %d\n", p.lo, LO(v), p.hi, HI(v));
    }
    if (need && n->k == N_PREINC)
    {
        load(t, &p);
    }
}
static void opassign8(Node *n, bool need);
static void arith4(int k, bool uns)             /* DX:AX with CX:BX */
{
    if (aluop(k))
    {
        out("\t%s\tax, bx\n\t%s\tdx, cx\n", aluop(k), aluop2(k));
    }
    else
    {
        helper(k, uns);
    }
}
static void gen_opassign(Node *n, bool need)
{
    Node *l = n->a, *r = n->b;
    Type *t = l->t;
    int k = n->op;
    bool uns = n->v != 0, sh = k == N_SHL || k == N_SHR;
    Place p;
    if (t->k == TY_LL || r->t->k == TY_LL)
    {
        opassign8(n, need);
        return;
    }
    if (l->k == N_VAR && l->s->reg)
    {
        const char *v = rn[l->s->reg];
        char b[OPL];
        if (aluop(k))
        {
            if (lowop(r, b, false))
            {
                lowop(r, b, true);
                out("\t%s\t%s, %s\n", aluop(k), v, b);
            }
            else
            {
                low(r);
                out("\t%s\t%s, ax\n", aluop(k), v);
            }
            if (t->size == 1)
            {
                out("\txchg\tax, %s\n", v);
                out(t->uns ? "\txor\tah, ah\n" : "\tcbw\n");
                out("\txchg\tax, %s\n", v);
            }
        }
        else
        {
            gen(r, true);
            out("\tmov\tbx, ax\n\tmov\tcx, dx\n\tmov\tax, %s\n", v);
            out(t->uns ? "\txor\tdx, dx\n" : "\tcwd\n");
            arith4(k, uns);
            if (t->size == 1)
            {
                out(t->uns ? "\txor\tah, ah\n" : "\tcbw\n");
            }
            out("\tmov\t%s, ax\n", v);
        }
        if (need)
        {
            out("\tmov\tax, %s\n", v);
            out(t->uns ? "\txor\tdx, dx\n" : "\tcwd\n");
        }
        return;
    }
    if (aluop(k))
    {
        bool one = t->size < 4 || t->k == TY_PTR;
        const char *z = t->size == 1 ? "byte" : "word";
        if (r->k == N_NUM)
        {
            reach(l, &p);
            if (one)
            {
                out("\t%s\t%s %s, %d\n", aluop(k), z, p.lo, t->size == 1 ? (int)(r->v & 255) : LO(r->v));
            }
            else
            {
                if (k == N_ADD || k == N_SUB || k == N_AND || LO(r->v))
                {
                    out("\t%s\tword %s, %d\n", aluop(k), p.lo, LO(r->v));
                }
                if (k == N_ADD || k == N_SUB || k == N_AND || HI(r->v))
                {
                    out("\t%s\tword %s, %d\n", aluop2(k), p.hi, HI(r->v));
                }
            }
        }
        else if (one)
        {
            low(r);
            reach_with(l, &p, false);
            out("\t%s\t%s, %s\n", aluop(k), p.lo, t->size == 1 ? "al" : "ax");
        }
        else
        {
            gen(r, true);
            reach_with(l, &p, true);
            out("\t%s\t%s, ax\n\t%s\t%s, dx\n", aluop(k), p.lo, aluop2(k), p.hi);
        }
        if (need)
        {
            load(t, &p);
        }
        return;
    }
    if (sh && r->k == N_NUM)
    {
        reach(l, &p);
        load(t, &p);
        shift(k, uns, (int)r->v);               /* keeps BX and ES */
        store(t, &p);
        if (need)
        {
            spread(t);
        }
        return;
    }
    gen(r, true);                               /* the number, then the address, then the old value */
    push4();
    reach(l, &p);
    if (p.es)
    {
        out("\tpop\tax\n\tpop\tdx\n\tpush\tes\n\tpush\tbx\n");
        push4();
    }
    load(t, &p);
    out("\tpop\tbx\n\tpop\tcx\n");
    arith4(k, uns);
    if (p.es)
    {
        out("\tpop\tbx\n\tpop\tes\n");
    }
    store(t, &p);
    if (need)
    {
        spread(t);
    }
}

/* ---- calls ---- */
static void push8(void)
{
    out("\tpush\tword [__r8+6]\n\tpush\tword [__r8+4]\n\tpush\tword [__r8+2]\n\tpush\tword [__r8]\n");
}
static void call(Node *n)
{
    int32_t bytes = 0;
    Node *a, *f = n->a;
    char lo[OPL], hi[OPL];
    for (a = n->b; a; a = a->next)
    {
        Node *v = strip(a->a);
        if (isfl(v->t))
        {
            g_usesfp = true;
        }
        if (v->t->k == TY_STRUCT)
        {
            int32_t z = (v->t->size + 3) & ~3;
            gen(v, true);
            out("\tsub\tsp, %ld\n\tmov\tbx, sp\n\tpush\tss\n\tpop\tes\n", (long)z);
            copy(v->t->size);
            bytes += z;
            continue;
        }
        if (is8(v->t))
        {
            Place p;
            if ((v->k == N_VAR || v->k == N_DEREF) && ready(v, &p, false))
            {
                char b[OPL];
                int i;
                ready(v, &p, true);
                for (i = 6; i >= 0; i -= 2)
                {
                    at(&p, i, b);
                    out("\tpush\tword %s\n", b);
                }
            }
            else
            {
                gen(v, true);
                push8();
            }
            bytes += 8;
            continue;
        }
        if (v->k != N_NUM && longop(v, lo, hi, false))
        {
            longop(v, lo, hi, true);
            out("\tpush\t%s\n\tpush\t%s\n", hi, lo);
        }
        else
        {
            gen(v, true);
            push4();
        }
        bytes += 4;
    }
    if (n->s)
    {
        out("\tpush\tss\n\tlea\tax, [bp%+ld]\n\tpush\tax\n", (long)n->s->v);
        bytes += 4;
    }
    if (f->k == N_ADDR && f->a->k == N_VAR && f->a->s->k == S_FUNC)
    {
        f = f->a;
    }
    if (f->k == N_VAR && f->s->k == S_FUNC)
    {
        out("\tcall\tfar %s\n", f->s->lab);
    }
    else
    {
        Node *s = strip(f);
        Place p;
        if ((s->k == N_VAR || s->k == N_DEREF) && s->t->size == 4 && !isst(s->t) && ready(s, &p, false))
        {
            ready(s, &p, true);
            out("\tcall\tfar %s\n", p.lo);
        }
        else
        {
            gen(f, true);
            out("\tmov\t[__callp], ax\n\tmov\t[__callp+2], dx\n\tcall\tfar [__callp]\n");
        }
    }
    if (bytes)
    {
        out("\tadd\tsp, %ld\n", (long)bytes);
    }
    if (n->s)
    {
        out("\tlea\tax, [bp%+ld]\n\tmov\tdx, ss\n", (long)n->s->v);
    }
}

/* ---- 8 bytes ---- */
static void load8(const Place *p)
{
    char b[OPL];
    int i;
    for (i = 0; i < 8; i += 2)
    {
        at(p, i, b);
        out("\tmov\tax, %s\n\tmov\t[__r8+%d], ax\n", b, i);
    }
}
static void store8(Type *t, const Place *p)
{
    char b[OPL];
    int i;
    if (t->size < 8)
    {
        out("\tmov\tax, [__r8]\n\tmov\tdx, [__r8+2]\n");
        store(t, p);
        return;
    }
    for (i = 0; i < 8; i += 2)
    {
        at(p, i, b);
        out("\tmov\tax, [__r8+%d]\n\tmov\t%s, ax\n", i, b);
    }
}
static void widen(Type *t)                      /* DX:AX to __r8 */
{
    if (is8(t))
    {
        return;
    }
    out("\tmov\t[__r8], ax\n\tmov\t[__r8+2], dx\n");
    if (t->uns || t->k == TY_PTR)
    {
        out("\txor\tax, ax\n\tmov\t[__r8+4], ax\n\tmov\t[__r8+6], ax\n");
    }
    else
    {
        out("\tmov\tax, dx\n\tcwd\n\tmov\t[__r8+4], dx\n\tmov\t[__r8+6], dx\n");
    }
}
static void op8(int k, bool uns)                /* __r8 = __r8 k the pair on the stack, which goes */
{
    static const char *const nm[] = { "add", "sub", "mul", "div", "mod", "and", "or", "xor", "shl", "shr" };
    push8();
    out("\tcall\tfar __ll%s%s\n\tadd\tsp, 16\n", uns && (k == N_DIV || k == N_MOD || k == N_SHR) ? "u" : "", nm[k - N_ADD]);
}
static void gen8(Node *n, bool need)
{
    Place p;
    int i;
    char b[OPL];
    switch (n->k)
    {
    case N_NUM:
        if (need)
        {
            out("\tmov\tword [__r8], %d\n\tmov\tword [__r8+2], %d\n\tmov\tword [__r8+4], %d\n\tmov\tword [__r8+6], %d\n", LO(n->v), HI(n->v), LO(n->hi), HI(n->hi));
        }
        return;
    case N_VAR:
    case N_DEREF:
        if (!need && !gen_effects(n))
        {
            return;
        }
        reach(n, &p);
        load8(&p);
        return;
    case N_CAST:
        if (isfl(n->a->t))
        {
            gen(n->a, need);
            if (!need)
            {
                return;
            }
            if (n->a->t->k == TY_FLOAT)
            {
                push4();
                out("\tcall\tfar __fp_s2d\n\tadd\tsp, 4\n");
            }
            push8();
            out("\tcall\tfar __fp_d2%s\n\tadd\tsp, 8\n", n->t->uns ? "ull" : "ll");
            return;
        }
        gen(n->a, need);
        if (need)
        {
            widen(n->a->t);
        }
        return;
    case N_NEG:
    case N_NOT:
        gen(n->a, need);
        if (need)
        {
            for (i = 0; i < 8; i += 2)
            {
                out("\tnot\tword [__r8+%d]\n", i);
            }
            if (n->k == N_NEG)
            {
                out("\tadd\tword [__r8], 1\n\tadc\tword [__r8+2], 0\n\tadc\tword [__r8+4], 0\n\tadc\tword [__r8+6], 0\n");
            }
        }
        return;
    case N_ASSIGN:
        if (!need && n->b->k == N_NUM)
        {
            reach(n->a, &p);
            for (i = 0; i < 8; i += 2)
            {
                at(&p, i, b);
                out("\tmov\tword %s, %d\n", b, i < 4 ? i ? HI(n->b->v) : LO(n->b->v) : i == 4 ? LO(n->b->hi) : HI(n->b->hi));
            }
            return;
        }
        gen(n->b, true);
        if (ready(n->a, &p, false))
        {
            ready(n->a, &p, true);
        }
        else
        {
            push8();
            reach(n->a, &p);
            out("\tpop\tword [__r8]\n\tpop\tword [__r8+2]\n\tpop\tword [__r8+4]\n\tpop\tword [__r8+6]\n");
        }
        store8(n->t, &p);
        return;
    case N_PREINC:
    case N_POSTINC:
        reach(n->a, &p);
        if (need && n->k == N_POSTINC)
        {
            load8(&p);
        }
        for (i = 0; i < 8; i += 2)
        {
            at(&p, i, b);
            out("\t%s\tword %s, %d\n", i ? n->v < 0 ? "sbb" : "adc" : n->v < 0 ? "sub" : "add", b, i ? 0 : (int)(n->v < 0 ? -n->v : n->v));
        }
        if (need && n->k == N_PREINC)
        {
            load8(&p);
        }
        return;
    case N_CALL:
        call(n);
        return;
    }
    gen(n->b, true);
    push8();
    gen(n->a, true);
    op8(n->k, n->op != 0);
}
static void opassign8(Node *n, bool need)
{
    Type *t = n->a->t;
    Place p;
    gen(n->b, true);
    push8();
    if (n->a->k == N_VAR && n->a->s->reg)
    {
        const char *v = rn[n->a->s->reg];
        out("\tmov\tax, %s\n", v);
        out(t->uns ? "\txor\tdx, dx\n" : "\tcwd\n");
        widen(t);
        op8(n->op, n->v != 0);
        out("\tmov\tax, [__r8]\n");
        if (t->size == 1)
        {
            out(t->uns ? "\txor\tah, ah\n" : "\tcbw\n");
        }
        out("\tmov\t%s, ax\n", v);
        if (need)
        {
            out(t->uns ? "\txor\tdx, dx\n" : "\tcwd\n");
        }
        return;
    }
    reach(n->a, &p);
    if (p.es)
    {
        out("\tpop\tword [__r8]\n\tpop\tword [__r8+2]\n\tpop\tword [__r8+4]\n\tpop\tword [__r8+6]\n\tpush\tes\n\tpush\tbx\n");
        push8();
    }
    if (is8(t))
    {
        load8(&p);
    }
    else
    {
        load(t, &p);
        widen(t);
    }
    op8(n->op, n->v != 0);
    if (p.es)
    {
        out("\tpop\tbx\n\tpop\tes\n");
    }
    store8(t, &p);
    if (need && !is8(t))
    {
        out("\tmov\tax, [__r8]\n\tmov\tdx, [__r8+2]\n");
        spread(t);
    }
}

/* ---- fractions: a double is in __r8, a float in DX:AX, and the library calculates ---- */
static void genf(Node *n, bool need)
{
    Node *l = n->a, *r = n->b;
    Type *t = n->t, *f;
    g_usesfp = true;
    if (n->k == N_NEG)
    {
        gen(l, need);
        if (need)
        {
            out(t->k == TY_DOUBLE ? "\txor\tbyte [__r8+7], 128\n" : "\txor\tdh, 128\n");
        }
        return;
    }
    if (n->k == N_CAST)
    {
        f = l->t;
        gen(l, need);
        if (!need || f->k == t->k)
        {
            return;
        }
        if (f->k == TY_FLOAT)
        {
            push4();
            out("\tcall\tfar __fp_s2d\n\tadd\tsp, 4\n");
        }
        else if (f->k == TY_LL)
        {
            push8();
            out("\tcall\tfar __fp_%sll2d\n\tadd\tsp, 8\n", f->uns ? "u" : "");
        }
        else if (f->k != TY_DOUBLE)
        {
            push4();
            out("\tcall\tfar __fp_%sl2d\n\tadd\tsp, 4\n", f->uns && f->size == 4 ? "u" : "");
        }
        if (t->k == TY_FLOAT)
        {
            push8();
            out("\tcall\tfar __fp_d2s\n\tadd\tsp, 8\n");
        }
        return;
    }
    if (!need)
    {
        gen(l, false);
        gen(r, false);
        return;
    }
    gen(r, true);
    push8();
    gen(l, true);
    push8();
    out("\tcall\tfar __fp_%s\n\tadd\tsp, 16\n", fops[n->k - N_ADD]);
}

/* ---- comparing ---- */
static const char *const cs[] = { "e", "ne", "l", "le", "g", "ge" }, *const cu[] = { "e", "ne", "b", "be", "a", "ae" };
static const int inv[] = { 1, 0, 5, 4, 3, 2 }, turned[] = { 0, 1, 4, 5, 2, 3 };
static void compare(Node *n, int lab, bool sense)
{
    int k = n->k - N_EQ, a1, a2;
    bool uns = n->op != 0;
    Node *a = strip(n->a), *r = strip(n->b);
    char b[OPL], lo[OPL], hi[OPL];
    if (isfl(n->a->t))
    {
        g_usesfp = true;
        gen(n->b, true);
        push8();
        gen(n->a, true);
        push8();
        out("\tcall\tfar __fp_cmp%c\n\tadd\tsp, 16\n\ttest\tax, ax\n\tj%s\t.l%d\n", k >= 4 ? 'g' : 'l', cs[sense ? k : inv[k]], lab);
        return;
    }
    if (!sense)
    {
        k = inv[k];
    }
    if (n->a->t->k == TY_LL)
    {
        gen(n->b, true);
        push8();
        gen(n->a, true);
        push8();
        out("\tcall\tfar __ll%scmp\n\tadd\tsp, 16\n\ttest\tax, ax\n\tj%s\t.l%d\n", uns ? "u" : "", cs[k], lab);
        return;
    }
    if (isptr(a) && isptr(r) && k >= 2)         /* before and behind are only told inside one thing */
    {
        a1 = a2 = 2;
    }
    else
    {
        a1 = narrow(a);
        a2 = narrow(r);
    }
    if (a1 & a2)                                /* 16 bits are enough */
    {
        bool u = !(a1 & a2 & 1);
        Node *m = a->k == N_CAST ? a->a : a;
        if (isptr(a))
        {
            gen(r, true);
            out("\tpush\tax\n");
            gen(a, true);
            out("\tpop\tcx\n\tcmp\tax, cx\n\tj%s\t.l%d\n", cu[k], lab);
            return;
        }
        if (r->k == N_NUM && whole(m->t) && m->t->size == 1 && (m->k == N_DEREF || (m->k == N_VAR && !m->s->reg)) && (m->t->uns ? r->v >= 0 && r->v < 256 : r->v >= -128 && r->v < 128))
        {
            Place p;
            reach(m, &p);
            out("\tcmp\tbyte %s, %d\n\tj%s\t.l%d\n", p.lo, (int)(r->v & 255), (m->t->uns ? cu : cs)[k], lab);
            return;
        }
        if (r->k == N_NUM && lowop(a, b, false))
        {
            lowop(a, b, true);
            out("\tcmp\t%s, %d\n", b, LO(r->v));
        }
        else if (lowop(r, b, false))
        {
            low(a);
            lowop(r, b, true);
            out("\tcmp\tax, %s\n", b);
        }
        else
        {
            low(r);
            out("\tpush\tax\n");
            low(a);
            out("\tpop\tcx\n\tcmp\tax, cx\n");
        }
        out("\tj%s\t.l%d\n", (u ? cu : cs)[k], lab);
        return;
    }
    if (k < 2)                                  /* both halves the same? */
    {
        if (r->k == N_NUM && !r->v)
        {
            if (longop(a, lo, hi, false))
            {
                longop(a, lo, hi, true);
                out("\tmov\tax, %s\n\tor\tax, %s\n", lo, hi);
            }
            else
            {
                gen(a, true);
                out("\tor\tax, dx\n");
            }
        }
        else
        {
            if (longop(r, lo, hi, false))
            {
                gen(a, true);
                longop(r, lo, hi, true);
                out("\txor\tax, %s\n\txor\tdx, %s\n", lo, hi);
            }
            else
            {
                gen(r, true);
                push4();
                gen(a, true);
                out("\tpop\tbx\n\tpop\tcx\n\txor\tax, bx\n\txor\tdx, cx\n");
            }
            out("\tor\tax, dx\n");
        }
        out("\tj%s\t.l%d\n", cs[k], lab);
        return;
    }
    if (r->k == N_NUM && !r->v && !uns && (k == 2 || k == 5))   /* the sign says it */
    {
        if (longop(a, lo, hi, false))
        {
            longop(a, lo, hi, true);
            out("\tcmp\t%s, 0\n", hi);
        }
        else
        {
            gen(a, true);
            out("\ttest\tdx, dx\n");
        }
        out("\tj%s\t.l%d\n", k == 2 ? "l" : "ge", lab);
        return;
    }
    if (k == 3 || k == 4)                       /* x > y is y < x */
    {
        Node *t = a;
        a = r;
        r = t;
        k = turned[k];
    }
    if (longop(r, lo, hi, false))
    {
        gen(a, true);
        longop(r, lo, hi, true);
        out("\tcmp\tax, %s\n\tsbb\tdx, %s\n", lo, hi);
    }
    else
    {
        gen(r, true);
        push4();
        gen(a, true);
        out("\tpop\tbx\n\tpop\tcx\n\tcmp\tax, bx\n\tsbb\tdx, cx\n");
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
        out("\tmov\tax, [__r8]\n\tor\tax, [__r8+2]\n\tor\tax, [__r8+4]\n\tor\tax, [__r8+6]\n\tj%s\t.l%d\n", sense ? "nz" : "z", lab);
        return;
    }
    {
        static Type i = { TY_INT, 4, 2 };
        Node z, c;
        memset(&z, 0, sizeof z);
        memset(&c, 0, sizeof c);
        z.k = N_NUM;
        z.t = &i;
        m = n;
        while (m->k == N_CAST && whole(m->t) && whole(m->a->t) && m->t->size >= m->a->t->size)
        {
            m = m->a;
        }
        c.k = N_NE;
        c.t = &i;
        c.a = m;
        c.b = &z;
        compare(&c, lab, sense);
    }
}

/* ---- any expression ---- */
static void gen(Node *n, bool need)
{
    int l1, l2;
    Place p;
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
    switch (n->k)
    {
    case N_NUM:
        if (need)
        {
            setlong(n->v);
        }
        return;
    case N_STR:
        if (need)
        {
            int s = str_label(n->str, n->v);
            out("\tmov\tax, S%d_%d\n\tmov\tdx, seg S%d_%d\n", g_fileno, s, g_fileno, s);
        }
        return;
    case N_ADDR:
        if (!need)
        {
            return;
        }
        if (n->a->k == N_VAR)
        {
            Sym *s = n->a->s;
            if (s->k == S_LOCAL || s->k == S_PARAM)
            {
                out("\tlea\tax, [bp%+ld]\n\tmov\tdx, ss\n", (long)s->v);
            }
            else
            {
                out("\tmov\tax, %s\n\tmov\tdx, seg %s\n", s->lab, s->lab);
            }
            return;
        }
        gen(n->a->k == N_DEREF ? n->a->a : n->a, true);
        return;
    case N_VAR:
    case N_DEREF:
        if (!need && !gen_effects(n))
        {
            return;
        }
        if (isst(n->t) || n->t->k == TY_FUNC)   /* its value is its address */
        {
            if (n->k == N_DEREF)
            {
                gen(n->a, need);
            }
            else
            {
                Node a;
                memset(&a, 0, sizeof a);
                a.k = N_ADDR;
                a.t = n->t;
                a.a = n;
                gen(&a, need);
            }
            return;
        }
        if (n->k == N_VAR && n->s->reg)
        {
            out("\tmov\tax, %s\n", rn[n->s->reg]);
            out(n->t->uns ? "\txor\tdx, dx\n" : "\tcwd\n");
            return;
        }
        reach(n, &p);
        load(n->t, &p);
        return;
    case N_CAST:
        if (need && n->t->k != TY_VOID && isfl(n->a->t) && !isfl(n->t))
        {
            gen(n->a, true);
            if (n->a->t->k == TY_FLOAT)
            {
                push4();
                out("\tcall\tfar __fp_s2d\n\tadd\tsp, 4\n");
            }
            push8();
            if (n->t->uns && n->t->size == 4)
            {
                out("\tcall\tfar __fp_d2ull\n\tadd\tsp, 8\n\tmov\tax, [__r8]\n\tmov\tdx, [__r8+2]\n");
            }
            else
            {
                out("\tcall\tfar __fp_d2l\n\tadd\tsp, 8\n");
                spread(n->t);
            }
            return;
        }
        if (need && whole(n->t) && whole(n->a->t) && (n->a->t->size < 4 || n->t->size < 4) && !(n->t->size == 4 && (n->a->k == N_CALL || n->a->k == N_ASSIGN || n->a->k == N_OPASSIGN)))
        {
            low(n->a);                          /* then as the narrower type says */
            if (n->t->size >= n->a->t->size)
            {
                spread(n->a->t);
                if (n->t->size == 2 && n->a->t->size < 4)
                {
                    spread(n->t);
                }
                else if (n->t->size == 1 && n->t->uns != n->a->t->uns)
                {
                    spread(n->t);
                }
            }
            else
            {
                spread(n->t);
            }
            return;
        }
        gen(n->a, need && n->t->k != TY_VOID);
        if (!need || n->t->k == TY_VOID || isst(n->a->t) || isst(n->t))
        {
            return;
        }
        if (n->a->t->k == TY_LL)
        {
            out("\tmov\tax, [__r8]\n\tmov\tdx, [__r8+2]\n");
        }
        spread(n->t);
        return;
    case N_NEG:
        gen(n->a, need);
        if (need)
        {
            out("\tneg\tdx\n\tneg\tax\n\tsbb\tdx, 0\n");
        }
        return;
    case N_NOT:
        gen(n->a, need);
        if (need)
        {
            out("\tnot\tax\n\tnot\tdx\n");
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
        if (need && whole(n->t))
        {
            spread(n->t);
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
        out("\tmov\tax, 1\n\tjmp\t.l%d\n.l%d:\txor\tax, ax\n.l%d:\txor\tdx, dx\n", l2, l1, l2);
        return;
    default:
        if (!need)
        {
            gen(n->a, false);
            gen(n->b, false);
            return;
        }
        binop(n);
    }
}

/* ---- statements ---- */
static void gswitch(Node *n)
{
    int cnt = 0, def = n->op ? n->op : n->lab, l, nar = narrow(n->a);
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
            out("\tsub\tax, %d\n\tsbb\tdx, %d\n", LO(lo), HI(lo));
        }
        out("\ttest\tdx, dx\n\tjne\t.l%d\n\tcmp\tax, %ld\n\tja\t.l%d\n\tmov\tbx, ax\n\tadd\tbx, bx\n\tjmp\tword [cs:bx+.l%d]\n.l%d:\n", def, (long)(hi - lo), def, t, t);
        for (v = lo; ; v++)
        {
            l = def;
            for (c = n->d; c; c = c->d)
            {
                l = c->v == v ? c->lab : l;
            }
            out("\tdc.w\t.l%d\n", l);
            if (v == hi)
            {
                break;
            }
        }
        return;
    }
    (void)nar;
    for (c = n->d; c; c = c->d)
    {
        int s = new_label();
        out("\tcmp\tax, %d\n\tjne\t.l%d\n\tcmp\tdx, %d\n\tje\t.l%d\n.l%d:\n", LO(c->v), s, HI(c->v), c->lab, s);
    }
    out("\tjmp\t.l%d\n", def);
}
static void ret(Node *n)
{
    gen(n->a, true);
    if (n->t->k == TY_STRUCT)
    {
        out("\tles\tbx, [bp+6]\n");
        copy(n->t->size);
        out("\tmov\tax, [bp+6]\n\tmov\tdx, [bp+8]\n");
    }
}
static void clear(Sym *s)
{
    int32_t z = (s->t->size + 1) / 2;
    out("\tpush\tdi\n\tpush\tss\n\tpop\tes\n\tlea\tdi, [bp%+ld]\n\txor\tax, ax\n\tmov\tcx, %ld\n\trep\tstosw\n\tpop\tdi\n", (long)s->v, (long)z);
}
static const Target target = { gen, jump, gswitch, ret, clear };
void gen_func16(Sym *f, Node *body, Sym *locals, int32_t frame, Node *at_, Node *end)
{
    Sym *s, *m;
    int used = 0, i, k;
    char e[40];
    (void)at_;
    (void)end;
    g_fn = f;
    g_ret = new_label();
    if (frame > 32000)
    {
        die("%s: more than 32K of local variables", f->name);
    }
    for (s = locals; s; s = s->link)            /* BP and the far return address: two bytes less than elsewhere */
    {
        if (s->k == S_PARAM)
        {
            s->v -= 2;
        }
    }
    gen_count(body, 1);
    while (used < 2)
    {
        m = NULL;
        for (s = locals; s; s = s->link)
        {
            if (!s->reg && !s->addr && whole(s->t) && s->t->size <= 2 && s->use > 2 && (!m || s->use > m->use))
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
    out("%s:\n\tpush\tbp\n\tmov\tbp, sp\n", f->lab);
    if (frame)
    {
        out("\tsub\tsp, %ld\n", (long)((frame + 1) & ~1));
    }
    for (i = 1; i <= used; i++)
    {
        out("\tpush\t%s\n", rn[i]);
    }
    for (s = locals; s; s = s->link)
    {
        if (s->k == S_PARAM && s->reg)
        {
            if (s->t->size == 1)
            {
                out("\tmov\tal, [bp+%ld]\n\t%s\n\tmov\t%s, ax\n", (long)s->v, s->t->uns ? "xor\tah, ah" : "cbw", rn[s->reg]);
            }
            else
            {
                out("\tmov\t%s, [bp+%ld]\n", rn[s->reg], (long)s->v);
            }
        }
    }
    gen_stmt(&target, body);
    k = sprintf(e, "\tjmp\t.l%d\n", g_ret);
    if (ch->n >= (size_t)k && !memcmp(ch->text + ch->n - k, e, (size_t)k))
    {
        ch->n -= (size_t)k;
    }
    out(".l%d:\n", g_ret);
    for (i = used; i > 0; i--)
    {
        out("\tpop\t%s\n", rn[i]);
    }
    out(frame ? "\tmov\tsp, bp\n\tpop\tbp\n\tretf\n" : "\tpop\tbp\n\tretf\n");
}
