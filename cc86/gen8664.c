/* Trees to code for x86 processors with 64 bits, one function at a time.
 * Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
 *
 * Pointers have 4 bytes here, too: programs live below 4 GB, and structures look as they do with 32 bits. What is new are numbers of 64 bits
 * in one register, and twice as many registers.
 *
 * A whole number or an address is in RAX, a fraction in XMM0. The upper half of a register that has 4 bytes or less is always zero.
 * RCX and RDX are scratch, R8 to R11 and XMM2 to XMM7 hold what is in between, as long as no function is called.
 * RBX, RSI, RDI and R12 to R15 hold the variables that are used most, and a function gives them back as they were.
 * Arguments are on the stack, 8 bytes each, the last one first. */
#include "gen86.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RAX, RCX, RDX, RBX, RSP, RBP, RSI, RDI, R8, XNONE = -1 };
static const signed char vars[] = { -1, RBX, RSI, RDI, 12, 13, 14, 15 };        /* Sym.reg 1 to 7 */
enum { NVARS = 7, NTEMPS = 4, NFTEMPS = 6 };
static int temps, ftemps;                       /* how many are in use */
static void gen(Node *n, bool need);
static void jump(Node *n, int lab, bool sense);
static void fgen(Node *n);

static const char *rn(int r, int size)          /* the part of a register that a type needs */
{
    static const char *const t[][4] = { { "al", "ax", "eax", "rax" }, { "cl", "cx", "ecx", "rcx" }, { "dl", "dx", "edx", "rdx" }, { "bl", "bx", "ebx", "rbx" }, { "spl", "sp", "esp", "rsp" }, { "bpl", "bp", "ebp", "rbp" },
        { "sil", "si", "esi", "rsi" }, { "dil", "di", "edi", "rdi" }, { "r8b", "r8w", "r8d", "r8" }, { "r9b", "r9w", "r9d", "r9" }, { "r10b", "r10w", "r10d", "r10" }, { "r11b", "r11w", "r11d", "r11" },
        { "r12b", "r12w", "r12d", "r12" }, { "r13b", "r13w", "r13d", "r13" }, { "r14b", "r14w", "r14d", "r14" }, { "r15b", "r15w", "r15d", "r15" } };
    return t[r][size == 1 ? 0 : size == 2 ? 1 : size == 4 ? 2 : 3];
}
static const char *sized(int size)
{
    return size == 1 ? "byte" : size == 2 ? "word" : size == 4 ? "dword" : "qword";
}
static int wide(Type *t)                        /* how many bytes calculate with it */
{
    return t->k == TY_LL ? 8 : 4;
}
static bool whole(Type *t)                      /* a number or a pointer */
{
    return !isfl(t) && !isst(t) && t->k != TY_FUNC && t->k != TY_VOID;
}
static bool uns4(Type *t)
{
    return t->uns || t->k == TY_PTR;
}
static long long value(Node *n)
{
    return n->t->k == TY_LL ? (long long)((unsigned long long)(uint32_t)n->hi << 32 | (uint32_t)n->v) : (long long)n->v;
}
static bool calls(Node *n)
{
    return n && (n->k == N_CALL || calls(n->a) || calls(n->b) || calls(n->c));
}

/* ---- looking at trees ---- */
static Node *strip(Node *n)                     /* casts that change nothing */
{
    while (n->k == N_CAST && whole(n->t) && whole(n->a->t) && n->t->size == n->a->t->size && n->t->size >= 4)
    {
        n = n->a;
    }
    return n;
}
static Node *held(Node *n)                      /* a small variable in a register: that has the whole long already */
{
    if (n->k == N_CAST && n->t->size == 4 && whole(n->t) && whole(n->a->t) && n->a->t->size < 4 && n->a->k == N_VAR && n->a->s->reg)
    {
        return n->a;
    }
    return n;
}

/* ---- addresses ---- */
typedef struct                                  /* base + index * scale + label + number, and one part that has to be worked out first */
{
    int base, idx, scale, hscale;
    const char *lab;
    char labb[24];
    int32_t off;
    Node *hole;
} At;
static bool split(Node *n, At *d, int scale)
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
        if (v->k == N_VAR && (v->s->k == S_LOCAL || v->s->k == S_PARAM) && d->base < 0)
        {
            d->base = RBP;
            d->off += v->s->v;
            return true;
        }
        return v->k == N_DEREF ? split(v->a, d, 1) : false;
    }
    if (n->k == N_ADD)
    {
        At was = *d;
        if (split(n->a, d, scale) && split(n->b, d, scale))
        {
            return true;
        }
        *d = was;
    }
    else if (n->k == N_SUB && n->b->k == N_NUM && n->b->t->k != TY_LL)
    {
        At was = *d;
        d->off -= n->b->v * scale;
        if (split(n->a, d, scale))
        {
            return true;
        }
        *d = was;
    }
    else if ((n->k == N_MUL || n->k == N_SHL) && n->b->k == N_NUM && n->b->t->k != TY_LL)
    {
        int32_t f = n->k == N_MUL ? n->b->v : n->b->v >= 0 && n->b->v < 4 ? (int32_t)1 << n->b->v : 0;
        if ((f == 2 || f == 4 || f == 8) && f * scale <= 8)
        {
            At was = *d;
            if (split(n->a, d, (int)f * scale))
            {
                return true;
            }
            *d = was;
        }
    }
    {
        Node *v = held(n);
        if (v->k == N_VAR && v->s->reg)
        {
            if (scale == 1 && d->base < 0)
            {
                d->base = vars[v->s->reg];
                return true;
            }
            if (d->idx < 0)
            {
                d->idx = vars[v->s->reg];
                d->scale = scale;
                return true;
            }
        }
    }
    if (!d->hole && (scale == 1 ? d->base < 0 || d->idx < 0 : d->idx < 0))
    {
        d->hole = n;
        d->hscale = scale;
        return true;
    }
    return false;
}
static void nothing(At *d)
{
    memset(d, 0, sizeof *d);
    d->base = d->idx = -1;
    d->scale = 1;
}
static void take_apart(Node *n, At *d)
{
    nothing(d);
    if (!split(n, d, 1) || (d->hole && (d->hscale != 1 || d->base >= 0) && d->idx >= 0))        /* three registers do not fit */
    {
        nothing(d);
        d->hole = n;
        d->hscale = 1;
    }
    if (d->lab == d->labb)                      /* (d may be a copy) */
    {
        d->lab = d->labb;
    }
}
/* As the assembler wants it. In memory an index may be negative: then the sum has to have 32 bits, and its registers, too.
 * LEA keeps the lower half of the sum only, so that it can always have the wide ones, which are a byte shorter */
static void spell(const At *d, int hole, bool lea, char *b)
{
    int base = d->base, idx = d->idx, scale = d->scale, z;
    char *p = b;
    if (d->hole)
    {
        if (d->hscale == 1 && base < 0)
        {
            base = hole;
        }
        else
        {
            idx = hole;
            scale = d->hscale;
        }
    }
    z = lea || (idx < 0 && !(base >= 0 && d->lab)) ? 8 : 4;
    *p++ = '[';
    if (base >= 0)
    {
        p += sprintf(p, "%s", rn(base, z));
    }
    if (idx >= 0)
    {
        p += sprintf(p, "%s%s", base >= 0 ? "+" : "", rn(idx, z));
        if (scale != 1)
        {
            p += sprintf(p, "*%d", scale);
        }
    }
    if (d->lab)
    {
        p += sprintf(p, "%s%.150s", base >= 0 || idx >= 0 ? "+" : "", d->lab);
    }
    if (d->off || (base < 0 && idx < 0 && !d->lab))
    {
        p += sprintf(p, base >= 0 || idx >= 0 || d->lab ? "%+ld" : "%ld", (long)d->off);
    }
    strcpy(p, "]");
}
static void lv_apart(Node *n, At *d)            /* the address of a variable, or of what a pointer points to */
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
        nothing(d);
        d->hole = n;
        d->hscale = 1;
    }
}
static bool in_memory(Node *n)
{
    return (n->k == N_VAR && !n->s->reg) || n->k == N_DEREF;
}
static bool memop(Node *n, char *b)             /* memory that needs no work first */
{
    At d;
    if (!in_memory(n))
    {
        return false;
    }
    lv_apart(n, &d);
    if (d.hole)
    {
        return false;
    }
    spell(&d, 0, false, b);
    return true;
}
static void lea(const At *d, int hole, int r)   /* the address itself */
{
    char b[OPL];
    spell(d, hole, true, b);
    if (!d->hole && d->base < 0 && d->idx < 0)
    {
        b[strlen(b) - 1] = 0;
        out("\tmov\t%s, %s\n", rn(r, 4), b + 1);
    }
    else if (!d->hole || d->hscale != 1 || d->base >= 0 || d->idx >= 0 || d->lab || d->off || hole != r)
    {
        if (!d->lab && !d->off && d->idx < 0 && (!d->hole || (d->hscale == 1 && d->base < 0)))
        {
            out("\tmov\t%s, %s\n", rn(r, 4), rn(d->hole ? hole : d->base, 4));
        }
        else
        {
            out("\tlea\t%s, %s\n", rn(r, 4), b);
        }
    }
}

/* ---- the second operand of an instruction ---- */
enum { OP_NO, OP_NUM, OP_LAB, OP_REG, OP_MEM };
static int operand(Node *n, char *b)            /* as wide as n calculates */
{
    Node *v;
    char m[OPL - 8];
    n = strip(n);
    if (!whole(n->t) && n->k != N_STR)
    {
        return OP_NO;
    }
    if (n->k == N_NUM)
    {
        if (n->t->k == TY_LL && n->hi != (n->v < 0 ? -1 : 0))
        {
            return OP_NO;
        }
        sprintf(b, "%ld", (long)n->v);
        return OP_NUM;
    }
    if (n->k == N_STR)
    {
        sprintf(b, "S%d_%d", g_fileno, str_label(n->str, n->v));
        return OP_LAB;
    }
    v = held(n);
    if (v->k == N_VAR && v->s->reg)
    {
        strcpy(b, rn(vars[v->s->reg], wide(n->t)));
        return OP_REG;
    }
    if (n->k == N_ADDR || (n->k == N_ADD && n->t->k == TY_PTR))
    {
        At d;
        take_apart(n, &d);
        if (!d.hole && d.base < 0 && d.idx < 0 && d.lab)
        {
            sprintf(b, d.off ? "%.150s%+ld" : "%.150s", d.lab, (long)d.off);
            return OP_LAB;
        }
        return OP_NO;
    }
    if (n->t->size >= 4 && memop(n, m))
    {
        sprintf(b, "%s %s", sized(n->t->size), m);
        return OP_MEM;
    }
    return OP_NO;
}
static void load(Type *t, const char *from, int r)      /* from memory: a whole long, or 8 bytes */
{
    if (t->size >= 4)
    {
        out("\tmov\t%s, %s\n", rn(r, t->size), from);
    }
    else
    {
        out("\tmov%cx\t%s, %s %s\n", t->uns ? 'z' : 's', rn(r, 4), sized(t->size), from);
    }
}
static void clean(Type *t, int r)               /* the low part to a whole long */
{
    if (t->size < 4 && whole(t))
    {
        out("\tmov%cx\t%s, %s\n", t->uns ? 'z' : 's', rn(r, 4), rn(r, t->size));
    }
}
static void setreg(int r, long long v, bool ll)
{
    if (!v)
    {
        out("\txor\t%s, %s\n", rn(r, 4), rn(r, 4));
    }
    else if (!ll || (v > 0 && v <= 0xffffffffLL))
    {
        out("\tmov\t%s, %ld\n", rn(r, 4), (long)(int32_t)v);
    }
    else if (v < 0 && v >= -0x7fffffffLL - 1)
    {
        out("\tmov\t%s, %ld\n", rn(r, 8), (long)v);
    }
    else
    {
        out("\tmov\t%s, %ld:%ld\n", rn(r, 8), (long)(int32_t)(v >> 32), (long)(int32_t)v);
    }
}
static const char *aluop(int k)
{
    return k == N_ADD ? "add" : k == N_SUB ? "sub" : k == N_AND ? "and" : k == N_OR ? "or" : k == N_XOR ? "xor" : NULL;
}
static int log2ll(long long v)
{
    int i;
    for (i = 0; i < 63; i++)
    {
        if (v == 1LL << i)
        {
            return i;
        }
    }
    return -1;
}

/* ---- casts between whole numbers ---- */
static bool from_low(Node *n)                   /* (short)x of something in memory: that is where its low part is */
{
    return n->k == N_CAST && whole(n->t) && whole(n->a->t) && n->t->size <= n->a->t->size && in_memory(n->a);
}
static void cast(Type *to, Type *from, int r)
{
    if (!whole(to) || !whole(from))
    {
        return;
    }
    if (to->size == 8 && from->size < 8)
    {
        if (!uns4(from))                        /* (one that has no sign has zeros above already) */
        {
            if (r == RAX)
            {
                out("\tcdqe\n");
            }
            else
            {
                out("\tmovsxd\t%s, %s\n", rn(r, 8), rn(r, 4));
            }
        }
    }
    else if (to->size == 4 && from->size == 8)
    {
        out("\tmov\t%s, %s\n", rn(r, 4), rn(r, 4));
    }
    else if (to->size < 4 && (to->size < from->size || (to->uns != from->uns && (to->size == from->size || to->uns))))
    {
        clean(to, r);
    }
}

/* ---- values that need one register only ---- */
/* Can n be worked out in r alone, without the others and without the stack? emit: do it. */
static bool ev(Node *n, int r, bool emit)
{
    char b[OPL];
    At d;
    int z = wide(n->t), k;
    if (isfl(n->t) || (n->k != N_STR && isst(n->t) && n->k != N_VAR && n->k != N_DEREF))
    {
        return false;
    }
    switch (n->k)
    {
    case N_NUM:
        if (emit)
        {
            setreg(r, value(n), z == 8);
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
            lea(&d, r, r);
        }
        return true;
    case N_VAR:
    case N_DEREF:
        if (n->k == N_VAR && n->s->reg)
        {
            if (emit)
            {
                out("\tmov\t%s, %s\n", rn(r, z), rn(vars[n->s->reg], z));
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
            if (isst(n->t) || n->t->k == TY_FUNC)
            {
                lea(&d, r, r);
            }
            else
            {
                spell(&d, r, false, b);
                load(n->t, b, r);
            }
        }
        return true;
    case N_CAST:
        if (n->t->k == TY_VOID || isfl(n->a->t))
        {
            return false;
        }
        if (from_low(n))
        {
            Node low = *n->a;
            low.t = n->t;
            return ev(&low, r, emit);
        }
        if (n->t->size == 8 && n->a->t->size < 8 && !uns4(n->a->t) && whole(n->a->t) && in_memory(n->a))        /* straight to 8 bytes */
        {
            lv_apart(n->a, &d);
            if (d.hole && !ev(d.hole, r, emit))
            {
                return false;
            }
            if (emit)
            {
                spell(&d, r, false, b);
                out("\tmovsx%s\t%s, %s %s\n", n->a->t->size == 4 ? "d" : "", rn(r, 8), sized(n->a->t->size), b);
            }
            return true;
        }
        if (!ev(n->a, r, emit))
        {
            return false;
        }
        if (emit)
        {
            cast(n->t, n->a->t, r);
        }
        return true;
    case N_NEG:
    case N_NOT:
        if (!ev(n->a, r, emit))
        {
            return false;
        }
        if (emit)
        {
            out("\t%s\t%s\n", n->k == N_NEG ? "neg" : "not", rn(r, z));
        }
        return true;
    case N_ADD:
    case N_SUB:
    case N_AND:
    case N_OR:
    case N_XOR:
    case N_MUL:
        if (n->k == N_ADD && z == 4)            /* LEA, where it says more than one addition */
        {
            take_apart(n, &d);
            if ((!d.hole || strip(d.hole) != strip(n)) && (d.hole || d.base >= 0 || d.idx >= 0) && (!d.hole || ev(d.hole, r, false)))
            {
                int parts = (d.hole != NULL) + (d.base >= 0) + (d.idx >= 0) + (d.lab != NULL) + (d.off != 0);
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
                    out("\tadd\t%s, %ld\n", rn(r, 4), (long)d.off);
                    return true;
                }
                lea(&d, r, r);
                return true;
            }
        }
        if ((k = operand(n->b, b)) != OP_NO && ev(n->a, r, emit))
        {
            if (emit)
            {
                int l;
                if (n->k != N_MUL)
                {
                    out("\t%s\t%s, %s\n", aluop(n->k), rn(r, z), b);
                }
                else if (k != OP_NUM)
                {
                    out("\timul\t%s, %s\n", rn(r, z), b);
                }
                else if ((l = log2ll(atol(b))) >= 0)
                {
                    if (l)
                    {
                        out("\tshl\t%s, %d\n", rn(r, z), l);
                    }
                }
                else
                {
                    out("\timul\t%s, %s, %s\n", rn(r, z), rn(r, z), b);
                }
            }
            return true;
        }
        if (n->k != N_SUB && (k = operand(n->a, b)) >= OP_REG && ev(n->b, r, emit))
        {
            if (emit)
            {
                out("\t%s\t%s, %s\n", n->k == N_MUL ? "imul" : aluop(n->k), rn(r, z), b);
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
        if (emit && (n->b->v & (z * 8 - 1)))
        {
            out("\t%s\t%s, %d\n", n->k == N_SHL ? "shl" : n->op ? "shr" : "sar", rn(r, z), (int)(n->b->v & (z * 8 - 1)));
        }
        return true;
    }
    return false;
}

/* ---- what is kept in between ---- */
static int keep(Node *next)                     /* RAX, while next is worked out. -1: on the stack */
{
    if (temps < NTEMPS && !calls(next))
    {
        out("\tmov\t%s, rax\n", rn(R8 + temps, 8));
        return R8 + temps++;
    }
    out("\tpush\trax\n");
    return -1;
}
static int back(int t)                          /* in which register it is now: RCX if it has been on the stack */
{
    if (t < 0)
    {
        out("\tpop\trcx\n");
        return RCX;
    }
    temps--;
    return t;
}

/* ---- arithmetic: RAX with an operand ---- */
static void arith(int k, bool uns, int z, int kind, const char *b)
{
    const char *a = rn(RAX, z);
    long long v = kind == OP_NUM ? strtol(b, NULL, 10) : 0;
    int l = kind == OP_NUM ? log2ll(v) : -1;
    if (aluop(k))
    {
        if (kind == OP_NUM && (v == 1 || v == -1) && (k == N_ADD || k == N_SUB))
        {
            out("\t%s\t%s\n", (v == 1) == (k == N_ADD) ? "inc" : "dec", a);
        }
        else
        {
            out("\t%s\t%s, %s\n", aluop(k), a, b);
        }
        return;
    }
    switch (k)
    {
    case N_MUL:
        if (l > 0)
        {
            out("\tshl\t%s, %d\n", a, l);
        }
        else if (kind == OP_NUM || kind == OP_LAB)
        {
            if (l)
            {
                out("\timul\t%s, %s, %s\n", a, a, b);
            }
        }
        else
        {
            out("\timul\t%s, %s\n", a, b);
        }
        return;
    case N_SHL:
    case N_SHR:
        if (kind == OP_NUM)
        {
            if (v & (z * 8 - 1))
            {
                out("\t%s\t%s, %d\n", k == N_SHL ? "shl" : uns ? "shr" : "sar", a, (int)(v & (z * 8 - 1)));
            }
            return;
        }
        if (strcmp(b, "ecx") && strcmp(b, "rcx"))
        {
            out("\tmov\t%s, %s\n", kind == OP_MEM && b[0] == 'q' ? "rcx" : kind == OP_REG && (b[0] == 'r' && b[strlen(b) - 1] != 'd') ? "rcx" : "ecx", b);
        }
        out("\t%s\t%s, cl\n", k == N_SHL ? "shl" : uns ? "shr" : "sar", a);
        return;
    case N_DIV:
        if (l >= 0 && uns)
        {
            if (l)
            {
                out("\tshr\t%s, %d\n", a, l);
            }
            return;
        }
        if (l > 0)                              /* towards zero */
        {
            out(z == 8 ? "\tcqo\n" : "\tcdq\n");
            if (l == 1)
            {
                out("\tsub\t%s, %s\n", a, rn(RDX, z));
            }
            else
            {
                out("\tand\t%s, %ld\n\tadd\t%s, %s\n", rn(RDX, z), (long)(v - 1), a, rn(RDX, z));
            }
            out("\tsar\t%s, %d\n", a, l);
            return;
        }
        if (l == 0)
        {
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
    if (kind == OP_NUM || kind == OP_LAB)
    {
        out("\tmov\t%s, %s\n", rn(RCX, z), b);
        b = rn(RCX, z);
    }
    if (uns)
    {
        out("\txor\tedx, edx\n\tdiv\t%s\n", b);
    }
    else
    {
        out(z == 8 ? "\tcqo\n\tidiv\t%s\n" : "\tcdq\n\tidiv\t%s\n", b);
    }
    if (k == N_MOD)
    {
        out("\tmov\t%s, %s\n", a, rn(RDX, z));
    }
}
static void binop(Node *n)
{
    char b[OPL];
    Node *x = n->a, *y = n->b;
    bool turn = n->k == N_ADD || n->k == N_MUL || n->k == N_AND || n->k == N_OR || n->k == N_XOR, shift = n->k == N_SHL || n->k == N_SHR;
    int z = wide(n->t), zy = shift ? wide(y->t) : z, k, t;
    if ((k = operand(y, b)) != OP_NO)
    {
        gen(x, true);
        arith(n->k, n->op != 0, z, k, b);
        return;
    }
    if (turn && (k = operand(x, b)) != OP_NO)
    {
        gen(y, true);
        arith(n->k, n->op != 0, z, k, b);
        return;
    }
    if (ev(y, RCX, false))
    {
        gen(x, true);
        ev(y, RCX, true);
        arith(n->k, n->op != 0, z, OP_REG, rn(RCX, zy));
        return;
    }
    if (ev(x, RCX, false) && !gen_effects(y))
    {
        gen(y, true);
        if (turn)
        {
            ev(x, RCX, true);
            arith(n->k, n->op != 0, z, OP_REG, rn(RCX, z));
            return;
        }
        out("\tmov\trcx, rax\n");
        ev(x, RAX, true);
        arith(n->k, n->op != 0, z, OP_REG, rn(RCX, zy));
        return;
    }
    gen(y, true);
    t = keep(x);
    gen(x, true);
    t = back(t);
    arith(n->k, n->op != 0, z, OP_REG, rn(t, zy));
}

/* ---- memory that is written or changed ---- */
static void copy(int32_t size, int to, int from)        /* registers with addresses: not rdx, and to is not rsi */
{
    int32_t i;
    if (size <= 40)
    {
        for (i = 0; i + 8 <= size; i += 8)
        {
            out("\tmov\trdx, [%s+%ld]\n\tmov\t[%s+%ld], rdx\n", rn(from, 8), (long)i, rn(to, 8), (long)i);
        }
        if (size & 4)
        {
            out("\tmov\tedx, [%s+%ld]\n\tmov\t[%s+%ld], edx\n", rn(from, 8), (long)i, rn(to, 8), (long)i);
            i += 4;
        }
        if (size & 2)
        {
            out("\tmov\tdx, [%s+%ld]\n\tmov\t[%s+%ld], dx\n", rn(from, 8), (long)i, rn(to, 8), (long)i);
        }
        return;
    }
    out("\tpush\trsi\n\tpush\trdi\n\tmov\tesi, %s\n\tmov\tedi, %s\n\tmov\tecx, %ld\n\trep\tmovsq\n", rn(from, 4), rn(to, 4), (long)(size >> 3));
    if (size & 4)
    {
        out("\tmovsd\n");
    }
    if (size & 2)
    {
        out("\tmovsw\n");
    }
    out("\tpop\trdi\n\tpop\trsi\n");
}
/* Makes the address of n ready, with RCX if it needs a register. RAX may be lost. */
static void place_rcx(Node *n, char *b)
{
    At d;
    lv_apart(n, &d);
    if (d.hole)
    {
        if (ev(d.hole, RCX, false))
        {
            ev(d.hole, RCX, true);
        }
        else
        {
            gen(d.hole, true);
            out("\tmov\tecx, eax\n");
        }
    }
    spell(&d, RCX, false, b);
}
static void fstore(Type *t, const char *b)
{
    out("\tmovs%c\t%s, xmm0\n", t->k == TY_FLOAT ? 's' : 'd', b);
}
static void gen_assign(Node *n, bool need)
{
    Node *l = n->a, *r = n->b;
    Type *t = n->t;
    char b[OPL], c[OPL];
    At d;
    int k, s;
    if (t->k == TY_STRUCT)
    {
        gen(r, true);
        if (ev(l, RCX, false))
        {
            ev(l, RCX, true);
            copy(t->size, RCX, RAX);
            return;                             /* the address of the value is in rax still */
        }
        s = keep(l);
        gen(l, true);
        s = back(s);
        out("\txchg\trax, %s\n", rn(s, 8));
        copy(t->size, s, RAX);
        return;
    }
    if (l->k == N_VAR && l->s->reg)
    {
        int v = vars[l->s->reg];
        if (t->size >= 4 && !gen_mentions(r, l->s) && ev(r, v, false))
        {
            ev(r, v, true);
            if (need)
            {
                out("\tmov\t%s, %s\n", rn(RAX, t->size), rn(v, t->size));
            }
            return;
        }
        gen(r, true);
        clean(t, RAX);
        out("\tmov\t%s, %s\n", rn(v, t->size == 8 ? 8 : 4), rn(RAX, t->size == 8 ? 8 : 4));
        return;
    }
    lv_apart(l, &d);
    if (isfl(t))
    {
        if (!d.hole || ev(d.hole, RCX, false))
        {
            gen(r, true);
            if (d.hole)
            {
                ev(d.hole, RCX, true);
            }
            spell(&d, RCX, false, b);
            fstore(t, b);
            return;
        }
        if (!calls(r) && temps < NTEMPS)        /* the address first, and then the number */
        {
            gen(d.hole, true);
            s = keep(r);
            gen(r, true);
            s = back(s);
            spell(&d, s, false, b);
            fstore(t, b);
            return;
        }
        gen(r, true);
        out("\tsub\trsp, 8\n\tmovsd\t[rsp], xmm0\n");
        gen(d.hole, true);
        out("\tmovsd\txmm0, [rsp]\n\tadd\trsp, 8\n");
        spell(&d, RAX, false, b);
        fstore(t, b);
        return;
    }
    if (!need && ((k = operand(r, b)) == OP_NUM || (k == OP_LAB && t->size == 4)) && (!d.hole || ev(d.hole, RCX, false)))
    {
        if (d.hole)
        {
            ev(d.hole, RCX, true);
        }
        spell(&d, RCX, false, c);
        if (k == OP_NUM && t->size < 4)
        {
            sprintf(b, "%ld", (long)(t->size == 1 ? r->v & 255 : r->v & 65535));
        }
        out("\tmov\t%s %s, %s\n", sized(t->size), c, b);
        return;
    }
    if (!need && r->k == N_CAST && t->size <= 4 && whole(r->a->t) && r->a->t->size >= t->size)
    {
        r = r->a;                               /* only the low part is stored */
    }
    if (!need && (k = operand(r, b)) == OP_REG && r->t->size >= t->size && (!d.hole || ev(d.hole, RCX, false)))
    {
        if (d.hole)
        {
            ev(d.hole, RCX, true);
        }
        spell(&d, RCX, false, c);
        out("\tmov\t%s, %s\n", c, rn(vars[held(strip(r))->s->reg], t->size));
        return;
    }
    if (!d.hole || ev(d.hole, RCX, false))
    {
        gen(r, true);
        if (d.hole)
        {
            ev(d.hole, RCX, true);
        }
        spell(&d, RCX, false, b);
        out("\tmov\t%s, %s\n", b, rn(RAX, t->size));
        return;
    }
    if (ev(r, RCX, false) && !gen_effects(d.hole))
    {
        gen(d.hole, true);
        ev(r, RCX, true);
        spell(&d, RAX, false, b);
        out("\tmov\t%s, %s\n", b, rn(RCX, t->size));
        if (need)
        {
            out("\tmov\trax, rcx\n");
        }
        return;
    }
    gen(r, true);
    s = keep(d.hole);
    gen(d.hole, true);
    s = back(s);
    spell(&d, RAX, false, b);
    out("\tmov\t%s, %s\n", b, rn(s, t->size));
    if (need)
    {
        out("\tmov\trax, %s\n", rn(s, 8));
    }
}
static void gen_inc(Node *n, bool need)
{
    Node *l = n->a;
    Type *t = l->t;
    char b[OPL], s[OPL + 8];
    int32_t v = n->v;
    int z = wide(t);
    if (l->k == N_VAR && l->s->reg)
    {
        int r = vars[l->s->reg];
        if (need && n->k == N_POSTINC)
        {
            out("\tmov\t%s, %s\n", rn(RAX, z), rn(r, z));
        }
        out(v == 1 ? "\tinc\t%s\n" : v == -1 ? "\tdec\t%s\n" : "\tadd\t%s, %ld\n", rn(r, z), (long)v);
        clean(t, r);
        if (need && n->k == N_PREINC)
        {
            out("\tmov\t%s, %s\n", rn(RAX, z), rn(r, z));
        }
        return;
    }
    place_rcx(l, b);
    if (need && n->k == N_POSTINC)
    {
        load(t, b, RAX);
    }
    sprintf(s, "%s %s", sized(t->size), b);
    out(v == 1 ? "\tinc\t%s\n" : v == -1 ? "\tdec\t%s\n" : "\tadd\t%s, %ld\n", s, (long)v);
    if (need && n->k == N_PREINC)
    {
        load(t, b, RAX);
    }
}
static void gen_opassign(Node *n, bool need)
{
    static Type ll = { TY_LL, 8, 2 }, ull = { TY_LL, 8, 2, true };
    Node *l = n->a, *r = n->b, wider;
    Type *t = l->t;
    int k = n->op, z, kind, s, rz;
    bool uns = n->v != 0, shift = k == N_SHL || k == N_SHR, low = aluop(k) || k == N_MUL || k == N_SHL;
    char b[OPL], m[OPL];
    At d;
    z = t->k == TY_LL || (!shift && r->t->k == TY_LL) ? 8 : 4;
    if (t->size < 8 && z == 8 && low && !shift)         /* a long += a long long: only the low part counts */
    {
        z = 4;
    }
    if (z == 8 && r->t->size < 8 && !shift)
    {
        memset(&wider, 0, sizeof wider);
        wider.k = N_CAST;
        wider.t = uns4(r->t) ? &ull : &ll;
        wider.a = r;
        r = &wider;
        if (r->a->k == N_NUM && (r->a->v >= 0 || !uns4(r->a->t)))       /* the same as a number of 64 bits */
        {
            wider = *n->b;
            wider.t = &ll;
            wider.hi = wider.v < 0 ? -1 : 0;
        }
    }
    rz = wide(r->t);
    kind = operand(r, b);
    if (kind >= OP_REG && z == 4 && rz == 8)    /* the low part of it */
    {
        kind = OP_NO;
    }
    if (l->k == N_VAR && l->s->reg)
    {
        int v = vars[l->s->reg];
        if (aluop(k) && t->size >= 4)
        {
            if (kind != OP_NO)
            {
                out("\t%s\t%s, %s\n", aluop(k), rn(v, z), b);
            }
            else if (!gen_mentions(r, l->s) && ev(r, RCX, false))
            {
                ev(r, RCX, true);
                out("\t%s\t%s, %s\n", aluop(k), rn(v, z), rn(RCX, z));
            }
            else
            {
                gen(r, true);
                out("\t%s\t%s, %s\n", aluop(k), rn(v, z), rn(RAX, z));
            }
        }
        else if (shift && t->size >= 4 && r->k == N_NUM)
        {
            out("\t%s\t%s, %d\n", k == N_SHL ? "shl" : uns ? "shr" : "sar", rn(v, z), (int)(r->v & (z * 8 - 1)));
        }
        else
        {
            if (kind != OP_NO)
            {
                if (kind == OP_REG && held(strip(r))->s == l->s)
                {
                    out("\tmov\trcx, %s\n", rn(v, 8));
                    strcpy(b, rn(RCX, shift ? rz : z));
                }
                out("\tmov\t%s, %s\n", rn(RAX, t->size == 8 ? 8 : 4), rn(v, t->size == 8 ? 8 : 4));
            }
            else
            {
                gen(r, true);
                out("\tmov\trcx, rax\n\tmov\t%s, %s\n", rn(RAX, t->size == 8 ? 8 : 4), rn(v, t->size == 8 ? 8 : 4));
                kind = OP_REG;
                strcpy(b, rn(RCX, shift ? rz : z));
            }
            if (z == 8 && t->size < 8 && !uns4(t))
            {
                out("\tcdqe\n");
            }
            arith(k, uns, z, kind, b);
            clean(t, RAX);
            out("\tmov\t%s, %s\n", rn(v, t->size == 8 ? 8 : 4), rn(RAX, t->size == 8 ? 8 : 4));
            if (need && z == 8 && t->size == 4)
            {
                out("\tmov\teax, eax\n");
            }
            return;
        }
        if (need)
        {
            out("\tmov\t%s, %s\n", rn(RAX, t->size == 8 ? 8 : 4), rn(v, t->size == 8 ? 8 : 4));
        }
        return;
    }
    lv_apart(l, &d);
    if (z <= t->size || low)                    /* right in memory, if it can be */
    {
        if (kind == OP_NUM && (aluop(k) || (shift && (k == N_SHL || uns == t->uns || t->size >= 4))))
        {
            place_rcx(l, m);
            if (shift)
            {
                out("\t%s\t%s %s, %d\n", k == N_SHL ? "shl" : uns ? "shr" : "sar", sized(t->size), m, (int)(r->v & (z * 8 - 1)));
            }
            else
            {
                int32_t v = t->size == 1 ? (signed char)r->v : t->size == 2 ? (short)r->v : r->v;
                if ((v == 1 || v == -1) && (k == N_ADD || k == N_SUB))
                {
                    out("\t%s\t%s %s\n", (v == 1) == (k == N_ADD) ? "inc" : "dec", sized(t->size), m);
                }
                else
                {
                    out("\t%s\t%s %s, %ld\n", aluop(k), sized(t->size), m, (long)v);
                }
            }
            if (need)
            {
                load(t, m, RAX);
            }
            return;
        }
        if (aluop(k) && (!d.hole || ev(d.hole, RCX, false)))
        {
            gen(r, true);
            if (d.hole)
            {
                ev(d.hole, RCX, true);
            }
            spell(&d, RCX, false, m);
            out("\t%s\t%s, %s\n", aluop(k), m, rn(RAX, t->size));
            if (need)
            {
                load(t, m, RAX);
            }
            return;
        }
    }
    gen(r, true);                               /* the long way: number, address, old value */
    s = keep(d.hole);
    if (!d.hole || ev(d.hole, RCX, false))
    {
        if (s < 0)
        {
            if (d.hole)
            {
                ev(d.hole, RCX, true);
            }
            spell(&d, RCX, false, m);
            load(t, m, RAX);
            s = back(s);
        }
        else
        {
            if (d.hole)
            {
                ev(d.hole, RCX, true);
            }
            spell(&d, RCX, false, m);
            load(t, m, RAX);
        }
        if (z == 8 && t->size < 8 && !uns4(t))
        {
            out("\tcdqe\n");
        }
        arith(k, uns, z, OP_REG, rn(s, shift ? rz : z));
        if (s >= R8)
        {
            back(s);
        }
        if (d.hole)                             /* (a shift or a division has used rcx) */
        {
            ev(d.hole, RCX, true);
        }
        out("\tmov\t%s, %s\n", m, rn(RAX, t->size));
    }
    else
    {
        gen(d.hole, true);
        s = back(s);                            /* the number, and the address in rax */
        spell(&d, RDX, false, m);
        out("\tpush\trax\n\tmov\trdx, rax\n");
        load(t, m, RAX);
        if (z == 8 && t->size < 8 && !uns4(t))
        {
            out("\tcdqe\n");
        }
        arith(k, uns, z, OP_REG, rn(s, shift ? rz : z));
        out("\tpop\trdx\n\tmov\t%s, %s\n", m, rn(RAX, t->size));
    }
    if (need)
    {
        clean(t, RAX);
        if (z == 8 && t->size == 4)
        {
            out("\tmov\teax, eax\n");
        }
    }
}

/* ---- calls ---- */
static void call(Node *n)
{
    char b[OPL];
    int32_t bytes = 0;
    Node *a, *f = n->a;
    int k;
    for (a = n->b; a; a = a->next)
    {
        Node *v = strip(a->a);
        if (v->t->k == TY_STRUCT)
        {
            int32_t z = (v->t->size + 7) & ~7;
            gen(v, true);
            out("\tsub\trsp, %ld\n\tmov\tecx, esp\n", (long)z);
            copy(v->t->size, RCX, RAX);
            bytes += z;
            continue;
        }
        bytes += 8;
        if (isfl(v->t))
        {
            g_usesfp = true;                    /* printf has to know */
            if (v->k == N_NUM && v->t->k == TY_DOUBLE)
            {
                if (!v->v && !v->hi)
                {
                    out("\tpush\t0\n");
                }
                else
                {
                    out("\tmov\trax, %ld:%ld\n\tpush\trax\n", (long)v->hi, (long)v->v);
                }
            }
            else if (v->t->k == TY_DOUBLE && memop(v, b))
            {
                out("\tpush\tqword %s\n", b);
            }
            else
            {
                gen(v, true);
                out("\tsub\trsp, 8\n\tmovs%c\t[rsp], xmm0\n", v->t->k == TY_FLOAT ? 's' : 'd');
            }
            continue;
        }
        k = operand(v, b);
        if (k == OP_NUM || k == OP_LAB || (k == OP_MEM && v->t->size == 8))
        {
            out("\tpush\t%s\n", b);
        }
        else if (k == OP_REG)
        {
            out("\tpush\t%s\n", rn(vars[held(strip(v))->s->reg], 8));
        }
        else
        {
            gen(v, true);
            out("\tpush\trax\n");
        }
    }
    if (n->s)
    {
        out("\tlea\teax, [rbp%+ld]\n\tpush\trax\n", (long)n->s->v);
        bytes += 8;
    }
    if (f->k == N_ADDR)
    {
        f = f->a;
    }
    if (f->k == N_VAR && f->s->k == S_FUNC)
    {
        out("\tcall\t%s\n", f->s->lab);
    }
    else if (operand(n->a, b) == OP_REG)
    {
        out("\tcall\t%s\n", rn(vars[held(strip(n->a))->s->reg], 8));
    }
    else
    {
        gen(n->a, true);
        out("\tcall\trax\n");
    }
    if (bytes)
    {
        out("\tadd\trsp, %ld\n", (long)bytes);
    }
    if (n->s)
    {
        out("\tlea\teax, [rbp%+ld]\n", (long)n->s->v);
    }
}

/* ---- fractions: in XMM0 ---- */
static const char *fconst(int32_t lo, int32_t hi, int n)        /* a label for 4 or 8 bytes that are always the same */
{
    static char b[24];
    char v[8];
    int i;
    for (i = 0; i < 4; i++)
    {
        v[i] = (char)((uint32_t)lo >> (i * 8));
        v[i + 4] = (char)((uint32_t)hi >> (i * 8));
    }
    sprintf(b, "S%d_%d", g_fileno, str_const(v, n));
    return b;
}
static int fkeep(Node *next)
{
    if (ftemps < NFTEMPS && !calls(next))
    {
        out("\tmovaps\txmm%d, xmm0\n", 2 + ftemps);
        return 2 + ftemps++;
    }
    out("\tsub\trsp, 8\n\tmovsd\t[rsp], xmm0\n");
    return -1;
}
static int fback(int t)                         /* xmm1, if it has been on the stack */
{
    if (t < 0)
    {
        out("\tmovsd\txmm1, [rsp]\n\tadd\trsp, 8\n");
        return 1;
    }
    ftemps--;
    return t;
}
static void fmem(Node *n, char *b)              /* the address of a fraction in memory; rax may be a part of it */
{
    At d;
    lv_apart(n, &d);
    if (d.hole)
    {
        gen(d.hole, true);
    }
    spell(&d, RAX, false, b);
}
static void fcast(Type *t, Node *from)          /* to a fraction */
{
    Type *f = from->t;
    char c = t->k == TY_FLOAT ? 's' : 'd', b[OPL];
    if (isfl(f))
    {
        if (f->k != t->k && in_memory(from))
        {
            fmem(from, b);
            out("\tcvts%c2s%c\txmm0, %s\n", c == 's' ? 'd' : 's', c, b);
            return;
        }
        gen(from, true);
        if (f->k != t->k)
        {
            out("\tcvts%c2s%c\txmm0, xmm0\n", c == 's' ? 'd' : 's', c);
        }
        return;
    }
    gen(from, true);
    if (f->k == TY_LL && f->uns)                /* above the middle: half of it, rounded as the whole would be, twice */
    {
        int l = new_label(), e = new_label();
        out("\ttest\trax, rax\n\tjs\t.l%d\n\tcvtsi2s%c\txmm0, rax\n\tjmp\t.l%d\n.l%d:\n\tmov\trcx, rax\n\tshr\trax, 1\n\tand\tecx, 1\n\tor\trax, rcx\n\tcvtsi2s%c\txmm0, rax\n\tadds%c\txmm0, xmm0\n.l%d:\n", l, c, e, l, c, c, e);
        return;
    }
    out("\tcvtsi2s%c\txmm0, %s\n", c, f->k == TY_LL || (uns4(f) && f->size == 4) ? "rax" : "eax");
}
static void f2int(Node *n)                      /* to a whole number in rax */
{
    Type *t = n->t, *f = n->a->t;
    char c = f->k == TY_FLOAT ? 's' : 'd';
    gen(n->a, true);
    if (t->k == TY_LL && t->uns)
    {
        int e = new_label(), l = new_label();
        if (c == 's')
        {
            out("\tcvtss2sd\txmm0, xmm0\n");
        }
        out("\tmovsd\txmm1, [%s]\n\tcomisd\txmm0, xmm1\n\tjae\t.l%d\n\tcvttsd2si\trax, xmm0\n\tjmp\t.l%d\n.l%d:\n\tsubsd\txmm0, xmm1\n\tcvttsd2si\trax, xmm0\n\tbtc\trax, 63\n.l%d:\n", fconst(0, 0x43e00000, 8), l, e, l, e);
        return;
    }
    if (t->k == TY_LL || (t->uns && t->size == 4))
    {
        out("\tcvtts%c2si\trax, xmm0\n", c);
        if (t->size == 4)
        {
            out("\tmov\teax, eax\n");
        }
        return;
    }
    out("\tcvtts%c2si\teax, xmm0\n", c);
    clean(t, RAX);
}
static void fgen(Node *n)                       /* what has a type with fractions, and is calculated here */
{
    static const char *const nm[] = { "add", "sub", "mul", "div" };
    Node *l = n->a, *r = n->b;
    char c = n->t->k == TY_FLOAT ? 's' : 'd', b[OPL];
    int t;
    g_usesfp = true;
    switch (n->k)
    {
    case N_NUM:
        if (!n->v && (!n->hi || c == 's'))
        {
            out("\txorps\txmm0, xmm0\n");
        }
        else
        {
            out("\tmovs%c\txmm0, [%s]\n", c, fconst(n->v, n->hi, c == 's' ? 4 : 8));
        }
        return;
    case N_VAR:
    case N_DEREF:
        fmem(n, b);
        out("\tmovs%c\txmm0, %s\n", c, b);
        return;
    case N_NEG:
        gen(l, true);
        out("\tmovs%c\txmm1, [%s]\n\txorps\txmm0, xmm1\n", c, c == 's' ? fconst((int32_t)0x80000000, 0, 4) : fconst(0, (int32_t)0x80000000, 8));
        return;
    case N_CAST:
        fcast(n->t, l);
        return;
    }
    if (in_memory(r) && r->t->k == n->t->k)
    {
        At d;
        lv_apart(r, &d);
        if (!d.hole || ev(d.hole, RCX, false))
        {
            gen(l, true);
            if (d.hole)
            {
                ev(d.hole, RCX, true);
            }
            spell(&d, RCX, false, b);
            out("\t%ss%c\txmm0, %s\n", nm[n->k - N_ADD], c, b);
            return;
        }
    }
    gen(r, true);
    t = fkeep(l);
    gen(l, true);
    t = fback(t);
    out("\t%ss%c\txmm0, xmm%d\n", nm[n->k - N_ADD], c, t);
}

/* ---- comparing ---- */
static const char *const cs[] = { "e", "ne", "l", "le", "g", "ge" }, *const cu[] = { "e", "ne", "b", "be", "a", "ae" };
static const int inv[] = { 1, 0, 5, 4, 3, 2 }, turned[] = { 0, 1, 4, 5, 2, 3 };
static void fcompare(Node *n, int lab, bool sense)
{
    int k = n->k, e, t;
    bool turn = k == N_LT || k == N_LE;         /* a < b is b > a: "above" is false if one of them is not a number */
    Node *x = turn ? n->b : n->a, *y = turn ? n->a : n->b;
    char c = x->t->k == TY_FLOAT ? 's' : 'd';
    g_usesfp = true;
    gen(y, true);
    t = fkeep(x);
    gen(x, true);
    t = fback(t);
    out("\tucomis%c\txmm0, xmm%d\n", c, t);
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
static void compare(Node *n, int lab, bool sense)
{
    int k = n->k - N_EQ, z = wide(n->a->t), ka, kr, t;
    bool uns = n->op != 0;
    Node *a = strip(n->a), *r = strip(n->b);
    char b[OPL], c[OPL];
    if (isfl(n->a->t))
    {
        fcompare(n, lab, sense);
        return;
    }
    if (!sense)
    {
        k = inv[k];
    }
    if (r->k == N_NUM && z == 4 && a->k == N_CAST && a->t->size == 4 && whole(a->a->t) && a->a->t->size < 4 && in_memory(a->a))
    {                                           /* a small variable against a number: as it is */
        Node *m = a->a;
        Type *u = m->t;
        int32_t v = r->v;
        bool fits = u->size == 1 ? (u->uns ? v >= 0 && v < 256 : v >= -128 && v < 128) : u->uns ? v >= 0 && v < 65536 : v >= -32768 && v < 32768;
        if (fits)
        {
            At d;
            lv_apart(m, &d);
            if (d.hole)
            {
                gen(d.hole, true);
            }
            spell(&d, RAX, false, b);
            out("\tcmp\t%s %s, %ld\n\tj%s\t.l%d\n", sized(u->size), b, (long)v, (u->uns ? cu : cs)[k], lab);
            return;
        }
    }
    ka = operand(a, c);
    kr = operand(r, b);
    if (ka >= OP_REG && kr != OP_NO && !(ka == OP_MEM && kr == OP_MEM))
    {
        if (ka == OP_REG && kr == OP_NUM && !strcmp(b, "0"))
        {
            out("\ttest\t%s, %s\n", c, c);
        }
        else
        {
            out("\tcmp\t%s, %s\n", c, b);
        }
    }
    else if (kr != OP_NO)
    {
        gen(a, true);
        if (kr == OP_NUM && !strcmp(b, "0"))
        {
            out("\ttest\t%s, %s\n", rn(RAX, z), rn(RAX, z));
        }
        else
        {
            out("\tcmp\t%s, %s\n", rn(RAX, z), b);
        }
    }
    else if (ka >= OP_REG)
    {
        gen(r, true);
        out("\tcmp\t%s, %s\n", rn(RAX, z), c);
        k = turned[k];
    }
    else if (ev(r, RCX, false))
    {
        gen(a, true);
        ev(r, RCX, true);
        out("\tcmp\t%s, %s\n", rn(RAX, z), rn(RCX, z));
    }
    else
    {
        gen(r, true);
        t = keep(a);
        gen(a, true);
        t = back(t);
        out("\tcmp\t%s, %s\n", rn(RAX, z), rn(t, z));
    }
    out("\tj%s\t.l%d\n", (uns ? cu : cs)[k], lab);
}
static void jump(Node *n, int lab, bool sense)
{
    Node *m;
    int l, z;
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
    m = strip(n);
    while (m->k == N_CAST && whole(m->t) && whole(m->a->t) && m->t->size >= m->a->t->size)
    {
        m = strip(m->a);
    }
    z = wide(m->t);
    if (m->k == N_VAR && m->s->reg)
    {
        out("\ttest\t%s, %s\n", rn(vars[m->s->reg], z), rn(vars[m->s->reg], z));
    }
    else if (in_memory(m) && whole(m->t))
    {
        char b[OPL];
        At d;
        lv_apart(m, &d);
        if (d.hole)
        {
            gen(d.hole, true);
        }
        spell(&d, RAX, false, b);
        out("\tcmp\t%s %s, 0\n", sized(m->t->size), b);
    }
    else if (m->k == N_AND && m->b->k == N_NUM && (z == 4 || m->b->hi == (m->b->v < 0 ? -1 : 0)))
    {
        gen(m->a, true);
        out(m->b->v > 0 && m->b->v < 256 ? "\ttest\tal, %ld\n" : z == 8 ? "\ttest\trax, %ld\n" : "\ttest\teax, %ld\n", (long)m->b->v);
    }
    else
    {
        gen(m, true);
        out("\ttest\t%s, %s\n", rn(RAX, z), rn(RAX, z));
    }
    out("\tj%s\t.l%d\n", sense ? "nz" : "z", lab);
}

/* ---- any expression ---- */
static void gen(Node *n, bool need)
{
    int l1, l2, t;
    At d;
    char b[OPL];
    if (isfl(n->t) && need && (n->k <= N_NEG && n->k != N_ADDR))
    {
        fgen(n);
        return;
    }
    if (isfl(n->t))
    {
        g_usesfp = true;
        if (n->k == N_CAST && need)
        {
            fgen(n);
            return;
        }
    }
    if (need && ev(n, RAX, false))
    {
        ev(n, RAX, true);
        return;
    }
    switch (n->k)
    {
    case N_NUM:
    case N_STR:
        return;
    case N_ADDR:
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
        lea(&d, RAX, RAX);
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
        if (isst(n->t) || n->t->k == TY_FUNC)
        {
            lea(&d, RAX, RAX);
        }
        else if (need)
        {
            spell(&d, RAX, false, b);
            load(n->t, b, RAX);
        }
        return;
    case N_CAST:
        if (need && whole(n->t) && isfl(n->a->t))
        {
            f2int(n);
            return;
        }
        if (need && from_low(n))
        {
            Node low = *n->a;
            low.t = n->t;
            gen(&low, true);
            return;
        }
        gen(n->a, need && n->t->k != TY_VOID);
        if (need)
        {
            cast(n->t, n->a->t, RAX);
        }
        return;
    case N_NEG:
    case N_NOT:
        gen(n->a, need);
        if (need)
        {
            out("\t%s\t%s\n", n->k == N_NEG ? "neg" : "not", rn(RAX, wide(n->t)));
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
        if (need)
        {
            clean(n->t, RAX);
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
        if (n->k == N_ADD && wide(n->t) == 4)   /* part of it may fit into one LEA */
        {
            take_apart(n, &d);
            if (d.hole && strip(d.hole) != strip(n))
            {
                gen(d.hole, true);
                lea(&d, RAX, RAX);
                return;
            }
        }
        binop(n);
    }
    (void)t;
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
        out("\tcmp\teax, %ld\n\tja\t.l%d\n\tmov\teax, [eax*4+.l%d]\n\tjmp\trax\n.l%d:\n", (long)(hi - lo), def, t, t);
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
        out("\tmov\tecx, [rbp+16]\n");
        copy(n->t->size, RCX, RAX);
        out("\tmov\teax, [rbp+16]\n");
    }
}
static void clear(Sym *s)
{
    int32_t z = (s->t->size + 1) & ~1, i;
    if (z <= 40)
    {
        for (i = 0; i + 8 <= z; i += 8)
        {
            out("\tmov\tqword [rbp%+ld], 0\n", (long)(s->v + i));
        }
        if (z & 4)
        {
            out("\tmov\tdword [rbp%+ld], 0\n", (long)(s->v + i));
            i += 4;
        }
        if (z & 2)
        {
            out("\tmov\tword [rbp%+ld], 0\n", (long)(s->v + i));
        }
        return;
    }
    out("\tpush\trdi\n\tlea\tedi, [rbp%+ld]\n\txor\teax, eax\n\tmov\tecx, %ld\n\trep\tstosq\n", (long)s->v, (long)(z >> 3));
    if (z & 4)
    {
        out("\tstosd\n");
    }
    if (z & 2)
    {
        out("\tstosw\n");
    }
    out("\tpop\trdi\n");
}
static const Target target = { gen, jump, gswitch, ret, clear };
void gen_func64(Sym *f, Node *body, Sym *locals, int32_t frame, Node *at, Node *end)
{
    Sym *s, *m;
    int used = 0, i, k;
    int32_t room = 16 + (f->t->base->k == TY_STRUCT ? 8 : 0);
    char e[40];
    (void)at;
    (void)end;
    g_fn = f;
    g_ret = new_label();
    temps = ftemps = 0;
    for (s = locals; s; s = s->link)            /* the parameters are first in this list, the last one first */
    {
        room += s->k != S_PARAM ? 0 : s->t->k == TY_STRUCT ? (s->t->size + 7) & ~7 : 8;
    }
    for (s = locals; s; s = s->link)
    {
        if (s->k == S_PARAM)
        {
            room -= s->t->k == TY_STRUCT ? (s->t->size + 7) & ~7 : 8;
            s->v = room;
        }
    }
    gen_count(body, 1);
    while (used < NVARS)
    {
        m = NULL;
        for (s = locals; s; s = s->link)
        {
            if (!s->reg && !s->addr && whole(s->t) && s->use > 2 && (!m || s->use > m->use))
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
    out("%s:\n\tpush\trbp\n\tmov\trbp, rsp\n", f->lab);
    if (frame)
    {
        out("\tsub\trsp, %ld\n", (long)((frame + 7) & ~7));
    }
    for (i = 1; i <= used; i++)
    {
        out("\tpush\t%s\n", rn(vars[i], 8));
    }
    for (s = locals; s; s = s->link)
    {
        if (s->k == S_PARAM && s->reg)
        {
            char b[32];
            sprintf(b, "[rbp+%ld]", (long)s->v);
            load(s->t, b, vars[s->reg]);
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
        out("\tpop\t%s\n", rn(vars[i], 8));
    }
    out("\tleave\n\tret\n");
}
