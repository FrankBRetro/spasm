/* spasm86 - an assembler and linker for PC programs: DOS and PC GEM, with 16 and 32 bits.
 * Copyright (c) 2026-2027 Francis C Bullen. MIT licence, see LICENSE.
 *
 * Intel's order of operands; directives and labels as in spasm, so that data made for the Atari can be used as it is.
 * A source is read once. Every section becomes a list of pieces; a piece ends with a jump, an alignment or some room.
 * Jumps start short and grow until all of them reach. Then places are known, and the numbers that depend on them are filled in. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>

/* ---- messages and memory ---- */
typedef struct Src
{
    const char *name, *dir;
    char *text, *p;
    int line;
    struct Src *up;
} Src;
static Src *src;
static int errors;
static void err(const char *m, const char *what)
{
    fprintf(stderr, "error in line %d of \"%s\": %s%s%s%s\n", src ? src->line : 0, src ? src->name : "?", m, what ? " <" : "", what ? what : "", what ? ">" : "");
    if (++errors > 20)
    {
        exit(1);
    }
}
static void fatal(const char *m, const char *what)
{
    fprintf(stderr, "fatal error: %s%s%s\n", m, what ? " " : "", what ? what : "");
    exit(1);
}
static void *room(void *p, size_t n)
{
    p = realloc(p, n);
    if (!p)
    {
        fatal("out of memory", NULL);
    }
    return p;
}
static void *keep(size_t n)                     /* never given back */
{
    static char *b;
    static size_t left;
    void *r;
    n = (n + 7) & ~(size_t)7;
    if (n > left)
    {
        left = n > 16000 ? n : 16000;
        b = room(NULL, left);
    }
    r = b;
    b += n;
    left -= n;
    memset(r, 0, n);
    return r;
}

/* ---- sections, pieces, labels ---- */
enum { TEXT, DATA, BSS, NEAR, NEARBSS, STUB, SECTIONS };        /* NEAR: with 16 bits, what DS always reaches */
enum { E_NONE, E_JMP, E_JCC, E_CALL, E_ALIGN, E_ROOM, E_NEW, E_SHORT };
typedef struct Sym
{
    const char *name;
    struct Sym *next;
    int32_t v;                  /* a constant, or the place in its piece */
    struct Piece *piece;
    short kind;                 /* 0 not seen yet, 1 constant, 2 label */
    short used;
    const char *file;
    int line;
    int32_t at;                 /* in the end: the place in its segment */
    long seg;                   /* 16 bits: its segment, in paragraphs from the program's start */
} Sym;
typedef struct Piece
{
    struct Piece *next;
    int32_t from, len;          /* in the section's bytes */
    int32_t at;
    long seg;
    Sym *to;                    /* the jump's target */
    int32_t add, n;             /* how much room, which alignment */
    unsigned char end, cc, big, bits;
} Piece;
enum { F_8, F_16, F_32, F_REL8, F_REL16, F_REL32, F_SEG, F_FAR, F_S8 };
typedef struct Fix
{
    Sym *a, *b;
    Piece *piece;
    int32_t pos, add;           /* pos: in the section's bytes */
    int kind, line;
    const char *file;
} Fix;
typedef struct
{
    unsigned char *b;
    int32_t n, max;
    Piece *first, *last;
    Fix *fix;
    int nfix, maxfix;
    int32_t size;
} Section;
static Section sec[SECTIONS];
static int cur, bits = 32, g_target, g_wide = 32, cpu = 386;    /* target: 0 as it is, 16, 32; wide: 64 when 32 bits are to be 64 */
static int32_t org;

static void end_piece(int end)
{
    Section *s = &sec[cur];
    Piece *p = s->last;
    p->len = s->n - p->from;
    p->end = (unsigned char)end;
    p->bits = (unsigned char)bits;
    p = keep(sizeof *p);
    p->from = s->n;
    s->last->next = p;
    s->last = p;
}
static void byte(int v)
{
    Section *s = &sec[cur];
    if (cur == BSS || cur == NEARBSS)
    {
        err("only ds and even in section bss", NULL);
        return;
    }
    if (s->n == s->max)
    {
        s->max = s->max * 2 + 4096;
        s->b = room(s->b, (size_t)s->max);
    }
    s->b[s->n++] = (unsigned char)v;
}
static void word(int32_t v)
{
    byte(v);
    byte(v >> 8);
}
static void dword(int32_t v)
{
    word(v);
    word(v >> 16);
}

/* ---- names ---- */
#define HASH 4096
static Sym *hash[HASH];
static char scope[200];                         /* the last label that is not local: .names belong to it */
static Sym *symbol(const char *s, int n)
{
    char b[460];
    unsigned h = 0;
    Sym *y;
    int i, k = 0;
    if (*s == '.')
    {
        k = (int)strlen(scope);
        memcpy(b, scope, (size_t)k);
    }
    if (n > 250)
    {
        n = 250;
    }
    memcpy(b + k, s, (size_t)n);
    k += n;
    b[k] = 0;
    for (i = 0; i < k; i++)
    {
        h = h * 33 + (unsigned char)b[i];
    }
    h = (h ^ h >> 12) & (HASH - 1);
    for (y = hash[h]; y; y = y->next)
    {
        if (!strcmp(y->name, b))
        {
            return y;
        }
    }
    y = keep(sizeof *y);
    y->name = strcpy(keep((size_t)k + 1), b);
    y->file = src ? src->name : "";
    y->line = src ? src->line : 0;
    y->next = hash[h];
    hash[h] = y;
    return y;
}
static Sym *constant(const char *n, int32_t v)
{
    Sym *y = symbol(n, (int)strlen(n));
    y->kind = 1;
    y->v = v;
    return y;
}
static void label(const char *s, int n)
{
    Sym *y;
    if (*s != '.')
    {
        int k = n > 199 ? 199 : n;
        memcpy(scope, s, (size_t)k);
        scope[k] = 0;
    }
    y = symbol(s, n);
    if (y->kind)
    {
        err("this name is there twice:", y->name);
        return;
    }
    y->kind = 2;
    y->piece = sec[cur].last;
    y->v = sec[cur].n - y->piece->from;
}

/* ---- the line that is being read ---- */
static char *p;
static void blank(void)
{
    while (*p == ' ' || *p == '\t')
    {
        p++;
    }
}
static bool take(int c)
{
    blank();
    if (*p != c)
    {
        return false;
    }
    p++;
    return true;
}
static bool isname(int c)
{
    return c == '_' || c == '$' || c == '.' || c == '@' || isalnum(c);
}
static int name_len(const char *s)
{
    int n = 0;
    if (*s != '_' && *s != '.' && *s != '@' && !isalpha((unsigned char)*s))
    {
        return 0;
    }
    while (isname((unsigned char)s[n]))
    {
        n++;
    }
    return n;
}
static bool word_is(const char *w)              /* this word, in any case; it is taken */
{
    int n = (int)strlen(w), i;
    blank();
    for (i = 0; i < n; i++)
    {
        if (tolower((unsigned char)p[i]) != w[i])
        {
            return false;
        }
    }
    if (isname((unsigned char)p[n]))
    {
        return false;
    }
    p += n;
    return true;
}

/* ---- expressions: a number, a label and a number, or the distance of two labels ---- */
typedef struct
{
    int32_t v;
    Sym *a, *b;
    bool seg, known;            /* seg: the segment of a */
} Val;
static Val expr(int level);
static int32_t escape(void)
{
    int c = (unsigned char)*p++;
    return c;
}
static Val primary(void)
{
    Val v = { 0, NULL, NULL, false, true };
    int n;
    blank();
    if (take('('))
    {
        v = expr(0);
        if (!take(')'))
        {
            err(") expected", NULL);
        }
        return v;
    }
    if (take('-'))
    {
        v = primary();
        v.v = -v.v;
        if (v.a)
        {
            err("a label cannot be negative", v.a->name);
        }
        return v;
    }
    if (take('+'))
    {
        return primary();
    }
    if (take('~'))
    {
        v = primary();
        v.v = ~v.v;
        return v;
    }
    if (*p == '$' && isxdigit((unsigned char)p[1]))
    {
        uint32_t u = 0;
        for (p++; isxdigit((unsigned char)*p); p++)
        {
            u = u << 4 | (uint32_t)(isdigit((unsigned char)*p) ? *p - '0' : (*p & 15) + 9);
        }
        v.v = (int32_t)u;
        return v;
    }
    if (*p == '%' && (p[1] == '0' || p[1] == '1'))
    {
        uint32_t u = 0;
        for (p++; *p == '0' || *p == '1'; p++)
        {
            u = u << 1 | (uint32_t)(*p - '0');
        }
        v.v = (int32_t)u;
        return v;
    }
    if (isdigit((unsigned char)*p))
    {
        uint32_t u = 0;
        if (*p == '0' && (p[1] | 32) == 'x')
        {
            for (p += 2; isxdigit((unsigned char)*p); p++)
            {
                u = u << 4 | (uint32_t)(isdigit((unsigned char)*p) ? *p - '0' : (*p & 15) + 9);
            }
        }
        else
        {
            char *q = p;
            while (isxdigit((unsigned char)*q))
            {
                q++;
            }
            if ((*q | 32) == 'h')
            {
                for (; p < q; p++)
                {
                    u = u << 4 | (uint32_t)(isdigit((unsigned char)*p) ? *p - '0' : (*p & 15) + 9);
                }
                p++;
            }
            else
            {
                for (; isdigit((unsigned char)*p); p++)
                {
                    u = u * 10 + (uint32_t)(*p - '0');
                }
            }
        }
        v.v = (int32_t)u;
        return v;
    }
    if (*p == '\'' || *p == '"')
    {
        int q = *p++;
        uint32_t u = 0;
        while (*p && *p != q)
        {
            u = u << 8 | (uint32_t)escape();
        }
        if (*p)
        {
            p++;
        }
        v.v = (int32_t)u;
        return v;
    }
    if (*p == '*' || (*p == '$' && !isname((unsigned char)p[1])))       /* here */
    {
        static long here;
        char b[40];
        p++;
        n = sprintf(b, "@here%ld", ++here);
        v.a = symbol(b, n);
        v.a->kind = 2;
        v.a->piece = sec[cur].last;
        v.a->v = sec[cur].n - v.a->piece->from;
        v.known = false;
        return v;
    }
    if (word_is("seg"))
    {
        v = primary();
        v.seg = true;
        if (!v.a)
        {
            err("a label is needed after seg", NULL);
        }
        return v;
    }
    n = name_len(p);
    if (!n)
    {
        err("a number or a name is expected", p);
        p += strlen(p);
        return v;
    }
    v.a = symbol(p, n);
    p += n;
    if (v.a->kind == 1)
    {
        v.v = v.a->v;
        v.a = NULL;
    }
    else
    {
        v.known = false;
        v.a->used = 1;
    }
    return v;
}
static Val expr(int level)
{
    Val a = primary();
    for (;;)
    {
        int op, l;
        Val b;
        blank();
        op = (unsigned char)*p;
        if ((op == '<' || op == '>') && p[1] == op)
        {
            l = 5;
        }
        else
        {
            l = op == '*' || op == '/' || (op == '%' && p[1] != '0' && p[1] != '1') ? 7 : op == '+' || op == '-' ? 6 : op == '&' ? 4 : op == '^' ? 3 : op == '|' || op == '!' ? 2 : op == '=' ? 1 : 0;
        }
        if (l <= level || !l)
        {
            return a;
        }
        p += l == 5 ? 2 : 1;
        b = expr(l);
        if (op == '+' && (!a.a || !b.a))
        {
            a.v += b.v;
            if (b.a)
            {
                a.a = b.a;
                a.b = b.b;
                a.seg = b.seg;
            }
        }
        else if (op == '-')
        {
            a.v -= b.v;
            if (b.a)
            {
                if (!a.a || a.b || b.b)
                {
                    err("only the distance of two labels can be worked out", NULL);
                }
                a.b = b.a;
            }
        }
        else if (a.a || b.a)
        {
            err("this cannot be done with a label", (a.a ? a.a : b.a)->name);
        }
        else
        {
            uint32_t x = (uint32_t)a.v, y = (uint32_t)b.v;
            switch (op)
            {
            case '*':
                x *= y;
                break;
            case '/':
            case '%':
                if (!y)
                {
                    err("division by zero", NULL);
                    y = 1;
                }
                x = op == '/' ? (uint32_t)(a.v / (int32_t)y) : (uint32_t)(a.v % (int32_t)y);
                break;
            case '&':
                x &= y;
                break;
            case '|':
            case '!':
                x |= y;
                break;
            case '^':
                x ^= y;
                break;
            case '<':
                x = y > 31 ? 0 : x << y;
                break;
            case '>':
                x = y > 31 ? 0 : x >> y;
                break;
            case '=':
                x = x == y ? 0xffffffff : 0;
                break;
            }
            a.v = (int32_t)x;
        }
        a.known = !a.a;
    }
}
static int32_t number(void)                     /* it has to be known already */
{
    Val v = expr(0);
    if (v.a)
    {
        err("a number is needed here, not", v.a->name);
    }
    return v.v;
}
static void fix(Val v, int kind)                /* puts it here, now or later */
{
    Section *s = &sec[cur];
    Fix *f;
    if (v.a)
    {
        if (s->nfix == s->maxfix)
        {
            s->maxfix = s->maxfix * 2 + 256;
            s->fix = room(s->fix, (size_t)s->maxfix * sizeof *s->fix);
        }
        f = &s->fix[s->nfix++];
        f->a = v.a;
        f->b = v.b;
        f->piece = s->last;
        f->pos = s->n;
        f->add = v.v;
        f->kind = v.seg ? F_SEG : kind;
        f->line = src->line;
        f->file = src->name;
    }
    switch (kind)
    {
    case F_8:
    case F_S8:
    case F_REL8:
        byte(v.v);
        break;
    case F_16:
    case F_REL16:
    case F_SEG:
        word(v.v);
        break;
    default:
        dword(v.v);
        break;
    }
}

/* ---- operands ---- */
enum { O_NONE, O_REG, O_SREG, O_IMM, O_MEM, O_ST, O_CR };
typedef struct
{
    int k, size, r;             /* size in bytes, 0: not said */
    int base, idx, scale;       /* -1: none */
    int seg, asize;             /* an override, -1: none; 2, 4 or 8: how wide the address is */
    bool far, near, shrt, two;
    Val v;
    int32_t hi;                 /* two: a number of 64 bits, written as hi:lo */
} Opd;
enum { NEW8 = 16, OLD8 = 32 };  /* in r: spl to dil, which need a REX prefix, and ah to bh, which cannot have one */
static const char *const r8[] = { "al", "cl", "dl", "bl", "ah", "ch", "dh", "bh" }, *const r16[] = { "ax", "cx", "dx", "bx", "sp", "bp", "si", "di" },
    *const r32[] = { "eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi" }, *const rs[] = { "es", "cs", "ss", "ds", "fs", "gs" };
static int reg64(int *size)                     /* those that are there with 64 bits only */
{
    static const char *const nw[] = { "spl", "bpl", "sil", "dil" };
    char b[7];
    int n = 0, i;
    char *q;
    for (q = p; isname((unsigned char)*q) && n < 6; q++)
    {
        b[n++] = (char)tolower((unsigned char)*q);
    }
    b[n] = 0;
    if (n < 2 || isname((unsigned char)*q))
    {
        return -1;
    }
    if (*b == 'r' && !isdigit((unsigned char)b[1]))
    {
        for (i = 0; i < 8; i++)
        {
            if (!strcmp(b + 1, r16[i]))
            {
                p = q;
                *size = 8;
                return i;
            }
        }
        return -1;
    }
    if ((*b == 'r' && isdigit((unsigned char)b[1])) || (n > 3 && !strncmp(b, "xmm", 3)))
    {
        char *e;
        i = (int)strtol(b + (*b == 'r' ? 1 : 3), &e, 10);
        if (i > 15 || (*b == 'r' && i < 8) || (*e && (e[1] || *b == 'x' || !strchr("bwd", *e))))
        {
            return -1;
        }
        p = q;
        *size = *b == 'x' ? 16 : !*e ? 8 : *e == 'd' ? 4 : *e == 'w' ? 2 : 1;
        return i;
    }
    for (i = 0; i < 4; i++)
    {
        if (!strcmp(b, nw[i]))
        {
            p = q;
            *size = 1;
            return NEW8 | (4 + i);
        }
    }
    return -1;
}
static int reg_of(int *size)                    /* the register here, taken; -1: none. size 1, 2, 4, 8, 16 xmm, 10 a segment, 20 cr0 and so on */
{
    char b[6];
    int n = 0, i;
    char *q;
    blank();
    if (bits == 64 && (i = reg64(size)) >= 0)
    {
        return i;
    }
    if (bits == 32 && (p[0] | 32) == 'x' && (p[1] | 32) == 'm' && (p[2] | 32) == 'm' && p[3] >= '0' && p[3] < '8' && !isname((unsigned char)p[4]))
    {
        i = p[3] - '0';
        p += 4;
        *size = 16;
        return i;
    }
    for (q = p; isname((unsigned char)*q) && n < 5; q++)
    {
        b[n++] = (char)tolower((unsigned char)*q);
    }
    b[n] = 0;
    if (n < 2 || n > 3 || isname((unsigned char)*q))
    {
        return -1;
    }
    if (n == 3)
    {
        if (b[0] == 'c' && b[1] == 'r' && b[2] >= '0' && (b[2] < '5' || b[2] == '8'))
        {
            p = q;
            *size = 20;
            return b[2] - '0';
        }
        if (b[0] != 'e')
        {
            return -1;
        }
        for (i = 0; i < 8; i++)
        {
            if (!strcmp(b, r32[i]))
            {
                p = q;
                *size = 4;
                return i;
            }
        }
        return -1;
    }
    for (i = 0; i < 8; i++)
    {
        if (!strcmp(b, r16[i]) || !strcmp(b, r8[i]))
        {
            p = q;
            *size = b[1] == 'l' || b[1] == 'h' ? 1 : 2;
            return bits == 64 && b[1] == 'h' ? i | OLD8 : i;
        }
    }
    for (i = 0; i < 6; i++)
    {
        if (!strcmp(b, rs[i]))
        {
            p = q;
            *size = 10;
            return i;
        }
    }
    return -1;
}
static void memory(Opd *o)                      /* after the [ */
{
    bool minus = false;
    o->k = O_MEM;
    o->v.known = true;
    for (;;)
    {
        int size, r = reg_of(&size);
        if (r >= 0 && size == 10)
        {
            o->seg = r;
            if (!take(':'))
            {
                err(": expected behind the segment", NULL);
            }
            continue;
        }
        if (r >= 0)
        {
            int f = 1;
            if (minus || size == 1 || size >= 16 || (o->asize && o->asize != size))
            {
                err("this register cannot be in an address", NULL);
            }
            o->asize = size;
            if (take('*'))
            {
                f = (int)primary().v;
            }
            if (f == 1 && o->base < 0)
            {
                o->base = r;
            }
            else if (o->idx < 0)
            {
                o->idx = r;
                o->scale = f;
            }
            else
            {
                err("too many registers in an address", NULL);
            }
        }
        else
        {
            Val v = expr(6);
            if (minus && v.a)
            {
                o->v.b = v.a;
                v.a = NULL;
                v.v = -v.v;
                minus = false;
            }
            if (v.a && o->v.a)
            {
                err("too many labels in an address", NULL);
            }
            if (v.a)
            {
                o->v.a = v.a;
                o->v.seg = v.seg;
                o->v.known = false;
            }
            o->v.v += minus ? -v.v : v.v;
        }
        blank();
        if (*p == '+' || *p == '-')
        {
            minus = *p++ == '-';
            continue;
        }
        break;
    }
    if (!take(']'))
    {
        err("] expected", p);
    }
    if (!o->asize)
    {
        o->asize = bits == 64 && !o->v.a && o->v.v < 0 ? 4 : bits / 8;  /* above 2 GB: a wide address would be continued with ones */
    }
    if (o->idx == 4 && o->scale == 1)           /* ESP is never an index */
    {
        o->idx = o->base;
        o->base = 4;
    }
}
static void operand(Opd *o)
{
    int size, r;
    memset(o, 0, sizeof *o);
    o->base = o->idx = o->seg = -1;
    for (;;)
    {
        if (word_is("byte"))
        {
            o->size = 1;
        }
        else if (word_is("word"))
        {
            o->size = 2;
        }
        else if (word_is("dword"))
        {
            o->size = 4;
        }
        else if (word_is("qword"))
        {
            o->size = 8;
        }
        else if (word_is("tword"))
        {
            o->size = 10;
        }
        else if (word_is("far"))
        {
            o->far = true;
        }
        else if (word_is("near"))
        {
            o->near = true;
        }
        else if (word_is("short"))
        {
            o->shrt = true;
        }
        else
        {
            break;
        }
    }
    if (take('['))
    {
        memory(o);
        return;
    }
    if ((*p | 32) == 's' && (p[1] | 32) == 't' && isdigit((unsigned char)p[2]) && !isname((unsigned char)p[3]))
    {
        o->k = O_ST;
        o->r = p[2] - '0';
        p += 3;
        return;
    }
    r = reg_of(&size);
    if (r >= 0)
    {
        o->k = size == 10 ? O_SREG : size == 20 ? O_CR : O_REG;
        o->r = r;
        o->size = size == 10 ? 2 : size == 20 ? 4 : size;
        if (size == 10 && *p == ':')            /* es:[bx] */
        {
            p++;
            blank();
            if (take('['))
            {
                o->size = 0;
                memory(o);
                o->seg = r;
            }
            else
            {
                err("[ expected", NULL);
            }
        }
        return;
    }
    o->k = O_IMM;
    o->v = expr(0);
    if (bits == 64 && o->v.known && take(':'))
    {
        o->two = true;
        o->hi = o->v.v;
        o->v = expr(0);
    }
}

/* ---- instructions ---- */
/* 64 bits: the REX prefix has the fourth bit of each register, and says that a calculation has 64 bits. Its place is right before the
 * code, and what has to be in it is known at the end of the instruction only: there it is put in */
static int rex, high8;
static int32_t rex_at;
static int rip_fix;                             /* the distance of a label from the end of this instruction, or -1 */
static void low_reg(int op, int r)              /* a code that has the register in its last three bits */
{
    rex |= r >> 3 & 1 | (r & NEW8 ? 0x40 : 0);
    high8 |= r & OLD8;
    byte(op | (r & 7));
}
static void finish(void)
{
    Section *s = &sec[cur];
    int i;
    if (rex)
    {
        if (high8)
        {
            err("ah, bh, ch and dh are not possible together with the registers of 64 bits", NULL);
        }
        byte(0);
        memmove(s->b + rex_at + 1, s->b + rex_at, (size_t)(s->n - 1 - rex_at));
        s->b[rex_at] = (unsigned char)(0x40 | rex);
        for (i = s->nfix - 1; i >= 0 && s->fix[i].pos >= rex_at; i--)
        {
            s->fix[i].pos++;
        }
    }
    if (rip_fix >= 0)
    {
        s->fix[rip_fix].add -= s->n - s->fix[rip_fix].pos;
    }
}
static int must;                                /* a prefix that belongs to the code of an SSE instruction */
static void prefixes(int size, const Opd *m)
{
    static const unsigned char sp[] = { 0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65 };
    if (m && m->k != O_MEM)
    {
        m = NULL;
    }
    if (m && m->seg >= 0)
    {
        byte(sp[m->seg]);
    }
    if ((size == 2 && bits >= 32) || (size == 4 && bits == 16))
    {
        byte(0x66);
    }
    if (m && m->asize != bits / 8)
    {
        byte(0x67);
    }
    if (must)
    {
        byte(must);
        must = 0;
    }
    if (size == 8 && bits == 64)
    {
        rex |= 8;
    }
    rex_at = sec[cur].n;
}
static void modrm(int reg, const Opd *m)
{
    Val v = m->v;
    bool small;
    rex |= (reg & 8) >> 1 | (reg & NEW8 ? 0x40 : 0);
    high8 |= reg & OLD8;
    reg = (reg & 7) << 3;
    if (m->k == O_REG || m->k == O_ST || m->k == O_SREG)
    {
        low_reg(0xc0 | reg, m->r);
        return;
    }
    if (m->k != O_MEM)
    {
        err("a register or memory is needed here", NULL);
        return;
    }
    small = !v.a && v.v >= -128 && v.v <= 127;
    if (m->asize == 2)
    {
        int b = m->base, i = m->idx, rm;
        if (i >= 0 && m->scale != 1)
        {
            err("no factor is possible with 16 bits", NULL);
        }
        if (b == 6 || b == 7)                   /* si or di first: the same */
        {
            if (i >= 0)
            {
                int t = b;
                b = i;
                i = t;
            }
            else
            {
                i = b;
                b = -1;
            }
        }
        if (b < 0 && i < 0)
        {
            byte(reg | 6);
            fix(v, F_16);
            return;
        }
        rm = b == 3 && i == 6 ? 0 : b == 3 && i == 7 ? 1 : b == 5 && i == 6 ? 2 : b == 5 && i == 7 ? 3 : b < 0 && i == 6 ? 4 : b < 0 && i == 7 ? 5 : b == 5 && i < 0 ? 6 : b == 3 && i < 0 ? 7 : -1;
        if (rm < 0)
        {
            err("these registers do not make an address", NULL);
            rm = 0;
        }
        if (!v.a && !v.v && rm != 6)
        {
            byte(reg | rm);
        }
        else if (small)
        {
            byte(0x40 | reg | rm);
            byte(v.v);
        }
        else
        {
            byte(0x80 | reg | rm);
            fix(v, F_16);
        }
        return;
    }
    if (m->base < 0 && m->idx < 0)
    {
        if (bits != 64)
        {
            byte(reg | 5);
            fix(v, F_32);
            return;
        }
        if (v.a && !v.b && !v.seg)              /* how far it is from here */
        {
            byte(reg | 5);
            fix(v, F_REL32);
            rip_fix = sec[cur].nfix - 1;
            return;
        }
        byte(reg | 4);
        byte(0x25);
        fix(v, F_32);
        return;
    }
    {
        int b = m->base, i = m->idx, s = m->scale, mod, sib = -1;
        if (b < 0 && s == 2)                    /* [eax*2]: shorter as [eax+eax] */
        {
            b = i;
            s = 1;
        }
        mod = b < 0 ? 0 : !v.a && !v.v && (b & 7) != 5 ? 0 : small ? 1 : 2;
        rex |= (i >= 0 ? i >> 2 & 2 : 0) | (b >= 0 ? b >> 3 & 1 : 0);
        if (i >= 0 || (b & 7) == 4 || b < 0)
        {
            int l = s == 8 ? 3 : s == 4 ? 2 : s == 2 ? 1 : 0;
            if (i == 4 || (i >= 0 && s != 1 && !l))
            {
                err("this cannot be an index", NULL);
            }
            sib = l << 6 | (i < 0 ? 4 : i & 7) << 3 | (b < 0 ? 5 : b & 7);
        }
        byte(mod << 6 | reg | (sib >= 0 ? 4 : b & 7));
        if (sib >= 0)
        {
            byte(sib);
        }
        if (mod == 1)
        {
            byte(v.v);
        }
        else if (mod == 2 || b < 0)
        {
            fix(v, F_32);
        }
    }
}
static void imm(Val v, int size)
{
    fix(v, size == 1 ? F_8 : size == 2 ? F_16 : F_32);
}
static int size_of(Opd *o, int n)
{
    int i, s = 0;
    for (i = 0; i < n; i++)
    {
        if (o[i].k == O_REG || o[i].k == O_MEM)
        {
            if (o[i].size && s && o[i].size != s)
            {
                err("the sizes differ", NULL);
            }
            if (o[i].size)
            {
                s = o[i].size;
            }
        }
    }
    for (i = 0; i < n && !s; i++)
    {
        s = o[i].k == O_IMM ? o[i].size : 0;
    }
    if (!s)
    {
        err("byte, word or dword is needed here", NULL);
        s = bits / 8;
    }
    return s;
}
static const char *const conds[] = { "o", "no", "b", "ae", "e", "ne", "be", "a", "s", "ns", "p", "np", "l", "ge", "le", "g", "c", "nc", "z", "nz", "na", "nbe", "nae", "nb", "pe", "po", "nge", "nl", "ng", "nle" };
static const unsigned char condv[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 2, 3, 4, 5, 6, 7, 2, 3, 10, 11, 12, 13, 14, 15 };
static int cond(const char *s)
{
    size_t i;
    for (i = 0; i < sizeof conds / sizeof *conds; i++)
    {
        if (!strcmp(conds[i], s))
        {
            return condv[i];
        }
    }
    return -1;
}
static void jump(int end, int cc, Opd *o)       /* to a label: how long it is is found out later */
{
    Piece *q = sec[cur].last;
    if (o->k != O_IMM || !o->v.a || o->v.b)
    {
        err("a label is needed here", NULL);
        return;
    }
    q->to = o->v.a;
    q->add = o->v.v;
    q->cc = (unsigned char)cc;
    q->n = src->line;
    end_piece(end);
}
typedef struct { const char *n; short op, size; } Plain;        /* size 0: one code; 2 or 4: with a prefix if the mode is the other one */
static const Plain plain[] = {
    { "movsb", 0xa4, 0 }, { "movsw", 0xa5, 2 }, { "movsd", 0xa5, 4 }, { "cmpsb", 0xa6, 0 }, { "cmpsw", 0xa7, 2 }, { "cmpsd", 0xa7, 4 }, { "stosb", 0xaa, 0 }, { "stosw", 0xab, 2 }, { "stosd", 0xab, 4 },
    { "lodsb", 0xac, 0 }, { "lodsw", 0xad, 2 }, { "lodsd", 0xad, 4 }, { "scasb", 0xae, 0 }, { "scasw", 0xaf, 2 }, { "scasd", 0xaf, 4 }, { "insb", 0x6c, 0 }, { "outsb", 0x6e, 0 }, { "insw", 0x6d, 2 }, { "outsw", 0x6f, 2 },
    { "cbw", 0x98, 2 }, { "cwde", 0x98, 4 }, { "cwd", 0x99, 2 }, { "cdq", 0x99, 4 }, { "pushf", 0x9c, 0 }, { "popf", 0x9d, 0 }, { "pushfd", 0x9c, 4 }, { "popfd", 0x9d, 4 }, { "pusha", 0x60, 0 }, { "popa", 0x61, 0 }, { "pushad", 0x60, 4 }, { "popad", 0x61, 4 },
    { "iret", 0xcf, 0 }, { "iretd", 0xcf, 4 }, { "nop", 0x90, 0 }, { "hlt", 0xf4, 0 }, { "clts", 0x0f06, 0 }, { "cli", 0xfa, 0 }, { "sti", 0xfb, 0 }, { "cld", 0xfc, 0 }, { "std", 0xfd, 0 }, { "clc", 0xf8, 0 }, { "stc", 0xf9, 0 }, { "cmc", 0xf5, 0 },
    { "sahf", 0x9e, 0 }, { "lahf", 0x9f, 0 }, { "xlatb", 0xd7, 0 }, { "leave", 0xc9, 0 }, { "int3", 0xcc, 0 }, { "into", 0xce, 0 }, { "wait", 0x9b, 0 }, { "fwait", 0x9b, 0 }, { "aaa", 0x37, 0 }, { "aas", 0x3f, 0 }, { "daa", 0x27, 0 }, { "das", 0x2f, 0 },
    { "rep", 0xf3, 0 }, { "repe", 0xf3, 0 }, { "repz", 0xf3, 0 }, { "repne", 0xf2, 0 }, { "repnz", 0xf2, 0 }, { "lock", 0xf0, 0 },
    { "movsq", 0xa5, 8 }, { "cmpsq", 0xa7, 8 }, { "stosq", 0xab, 8 }, { "lodsq", 0xad, 8 }, { "scasq", 0xaf, 8 }, { "cdqe", 0x98, 8 }, { "cqo", 0x99, 8 }, { "iretq", 0xcf, 8 }, { "pushfq", 0x9c, 0 }, { "popfq", 0x9d, 0 },
    { "syscall", 0x0f05, 0 }, { "sysretq", 0x0f07, 8 }, { "cpuid", 0x0fa2, 0 }, { "rdtsc", 0x0f31, 0 }, { "rdmsr", 0x0f32, 0 }, { "wrmsr", 0x0f30, 0 }, { "ud2", 0x0f0b, 0 }, { "wbinvd", 0x0f09, 0 } };
/* ---- SSE and SSE2: what calculates with 64 bits, and with four numbers at once. With 32 bits, too, where a program has to ask the processor and the system ---- */
static bool sse(const char *n, Opd *o, int k)
{
    typedef struct { const char *n; unsigned char pre, op, kind; } Sse;
    static const Sse t[] = { { "addsd", 0xf2, 0x58, 0 }, { "mulsd", 0xf2, 0x59, 0 }, { "subsd", 0xf2, 0x5c, 0 }, { "divsd", 0xf2, 0x5e, 0 }, { "sqrtsd", 0xf2, 0x51, 0 }, { "minsd", 0xf2, 0x5d, 0 }, { "maxsd", 0xf2, 0x5f, 0 },
        { "addss", 0xf3, 0x58, 0 }, { "mulss", 0xf3, 0x59, 0 }, { "subss", 0xf3, 0x5c, 0 }, { "divss", 0xf3, 0x5e, 0 }, { "sqrtss", 0xf3, 0x51, 0 }, { "cvtss2sd", 0xf3, 0x5a, 0 }, { "cvtsd2ss", 0xf2, 0x5a, 0 },
        { "ucomisd", 0x66, 0x2e, 0 }, { "comisd", 0x66, 0x2f, 0 }, { "ucomiss", 0, 0x2e, 0 }, { "comiss", 0, 0x2f, 0 }, { "xorps", 0, 0x57, 0 }, { "xorpd", 0x66, 0x57, 0 }, { "andpd", 0x66, 0x54, 0 }, { "andnpd", 0x66, 0x55, 0 }, { "orpd", 0x66, 0x56, 0 }, { "pxor", 0x66, 0xef, 0 },
        { "addps", 0, 0x58, 0 }, { "mulps", 0, 0x59, 0 }, { "subps", 0, 0x5c, 0 }, { "divps", 0, 0x5e, 0 }, { "sqrtps", 0, 0x51, 0 }, { "minps", 0, 0x5d, 0 }, { "maxps", 0, 0x5f, 0 }, { "minss", 0xf3, 0x5d, 0 }, { "maxss", 0xf3, 0x5f, 0 },
        { "addpd", 0x66, 0x58, 0 }, { "mulpd", 0x66, 0x59, 0 }, { "subpd", 0x66, 0x5c, 0 }, { "divpd", 0x66, 0x5e, 0 }, { "sqrtpd", 0x66, 0x51, 0 }, { "minpd", 0x66, 0x5d, 0 }, { "maxpd", 0x66, 0x5f, 0 },
        { "andps", 0, 0x54, 0 }, { "andnps", 0, 0x55, 0 }, { "orps", 0, 0x56, 0 }, { "unpcklps", 0, 0x14, 0 }, { "unpckhps", 0, 0x15, 0 }, { "unpcklpd", 0x66, 0x14, 0 }, { "unpckhpd", 0x66, 0x15, 0 }, { "movhlps", 0, 0x12, 0 }, { "movlhps", 0, 0x16, 0 },
        { "cvtdq2ps", 0, 0x5b, 0 }, { "cvtps2dq", 0x66, 0x5b, 0 }, { "cvttps2dq", 0xf3, 0x5b, 0 }, { "cvtps2pd", 0, 0x5a, 0 }, { "cvtpd2ps", 0x66, 0x5a, 0 }, { "cvtdq2pd", 0xf3, 0xe6, 0 }, { "movmskps", 0, 0x50, 0 }, { "pmovmskb", 0x66, 0xd7, 0 },
        { "punpcklwd", 0x66, 0x61, 0 }, { "punpckldq", 0x66, 0x62, 0 }, { "punpcklqdq", 0x66, 0x6c, 0 }, { "punpckhwd", 0x66, 0x69, 0 }, { "punpckhdq", 0x66, 0x6a, 0 }, { "punpckhqdq", 0x66, 0x6d, 0 }, { "packsswb", 0x66, 0x63, 0 }, { "packssdw", 0x66, 0x6b, 0 },
        { "pcmpgtb", 0x66, 0x64, 0 }, { "pcmpgtw", 0x66, 0x65, 0 }, { "pcmpgtd", 0x66, 0x66, 0 }, { "pcmpeqb", 0x66, 0x74, 0 }, { "pcmpeqw", 0x66, 0x75, 0 }, { "pcmpeqd", 0x66, 0x76, 0 }, { "pandn", 0x66, 0xdf, 0 }, { "paddb", 0x66, 0xfc, 0 }, { "psubb", 0x66, 0xf8, 0 },
        { "psubw", 0x66, 0xf9, 0 }, { "psubd", 0x66, 0xfa, 0 }, { "paddq", 0x66, 0xd4, 0 }, { "psubq", 0x66, 0xfb, 0 }, { "paddsw", 0x66, 0xed, 0 }, { "psubsw", 0x66, 0xe9, 0 }, { "pmaxsw", 0x66, 0xee, 0 }, { "pminsw", 0x66, 0xea, 0 }, { "pmaxub", 0x66, 0xde, 0 }, { "pminub", 0x66, 0xda, 0 },
        { "pmaddwd", 0x66, 0xf5, 0 }, { "pmulhw", 0x66, 0xe5, 0 }, { "pmuludq", 0x66, 0xf4, 0 }, { "psadbw", 0x66, 0xf6, 0 },
        { "psrlw", 0x66, 0xd1, 0x12 }, { "psrld", 0x66, 0xd2, 0x22 }, { "psrlq", 0x66, 0xd3, 0x32 }, { "psraw", 0x66, 0xe1, 0x14 }, { "psrad", 0x66, 0xe2, 0x24 }, { "psllw", 0x66, 0xf1, 0x16 }, { "pslld", 0x66, 0xf2, 0x26 }, { "psllq", 0x66, 0xf3, 0x36 }, { "psrldq", 0x66, 0, 0x33 }, { "pslldq", 0x66, 0, 0x37 },
        { "punpcklbw", 0x66, 0x60, 0 }, { "punpckhbw", 0x66, 0x68, 0 }, { "packuswb", 0x66, 0x67, 0 }, { "paddw", 0x66, 0xfd, 0 }, { "pmullw", 0x66, 0xd5, 0 }, { "paddd", 0x66, 0xfe, 0 }, { "pand", 0x66, 0xdb, 0 }, { "por", 0x66, 0xeb, 0 },
        { "cvtsi2sd", 0xf2, 0x2a, 1 }, { "cvtsi2ss", 0xf3, 0x2a, 1 }, { "cvttsd2si", 0xf2, 0x2c, 2 }, { "cvttss2si", 0xf3, 0x2c, 2 }, { "cvtsd2si", 0xf2, 0x2d, 2 },
        { "movsd", 0xf2, 0x10, 3 }, { "movss", 0xf3, 0x10, 3 }, { "movups", 0, 0x10, 3 }, { "movaps", 0, 0x28, 3 }, { "movupd", 0x66, 0x10, 3 }, { "movapd", 0x66, 0x28, 3 }, { "movlps", 0, 0x12, 3 }, { "movhps", 0, 0x16, 3 }, { "movlpd", 0x66, 0x12, 3 }, { "movhpd", 0x66, 0x16, 3 }, { "movdqa", 0x66, 0x6f, 4 }, { "movdqu", 0xf3, 0x6f, 4 }, { "movntdq", 0x66, 0xe7, 5 }, { "movnti", 0, 0xc3, 5 } };
    static const Sse three[] = { { "shufps", 0, 0xc6, 0 }, { "shufpd", 0x66, 0xc6, 0 }, { "cmpps", 0, 0xc2, 0 }, { "cmppd", 0x66, 0xc2, 0 }, { "cmpss", 0xf3, 0xc2, 0 }, { "cmpsd", 0xf2, 0xc2, 0 }, { "pshufd", 0x66, 0x70, 0 }, { "pshuflw", 0xf2, 0x70, 0 }, { "pshufhw", 0xf3, 0x70, 0 },
        { "pinsrw", 0x66, 0xc4, 0 }, { "pextrw", 0x66, 0xc5, 0 } };
    size_t i;
    if (bits == 16)
    {
        return false;
    }
    if (k == 3 && o[2].k == O_IMM)
    {
        for (i = 0; i < sizeof three / sizeof *three; i++)
        {
            if (!strcmp(n, three[i].n))
            {
                must = three[i].pre;
                prefixes(0, &o[1]);
                byte(0x0f);
                byte(three[i].op);
                modrm(o[0].r, &o[1]);
                byte((int)o[2].v.v);
                return true;
            }
        }
        return false;
    }
    if (!k)                                     /* some more without operands */
    {
        static const Plain b3[] = { { "mfence", (short)0xaef0, 0 }, { "lfence", (short)0xaee8, 0 }, { "sfence", (short)0xaef8, 0 }, { "swapgs", 0x01f8, 0 } };
        for (i = 0; i < 4; i++)
        {
            if (!strcmp(n, b3[i].n))
            {
                byte(0x0f);
                byte((unsigned short)b3[i].op >> 8);
                byte(b3[i].op);
                return true;
            }
        }
        if (!strcmp(n, "pause"))
        {
            byte(0xf3);
            byte(0x90);
            return true;
        }
        return false;
    }
    if (k == 1 && (!strcmp(n, "fxsave") || !strcmp(n, "fxrstor") || !strcmp(n, "ldmxcsr") || !strcmp(n, "stmxcsr")))
    {
        prefixes(0, o);
        byte(0x0f);
        byte(0xae);
        modrm(n[1] == 'd' ? 2 : n[1] == 't' ? 3 : n[2] == 'r', o);
        return true;
    }
    if (k == 1 && !strcmp(n, "bswap"))
    {
        prefixes(o[0].size, NULL);
        byte(0x0f);
        low_reg(0xc8, o[0].r);
        return true;
    }
    if (k != 2)
    {
        return false;
    }
    if (!strncmp(n, "cmov", 4) && cond(n + 4) >= 0)
    {
        prefixes(o[0].size, &o[1]);
        byte(0x0f);
        byte(0x40 | cond(n + 4));
        modrm(o[0].r, &o[1]);
        return true;
    }
    if ((!strcmp(n, "cmpxchg") || !strcmp(n, "xadd")) && o[1].k == O_REG)
    {
        prefixes(o[1].size, o);
        byte(0x0f);
        byte((*n == 'c' ? 0xb0 : 0xc0) | (o[1].size > 1));
        modrm(o[1].r, o);
        return true;
    }
    if (!strcmp(n, "movq") || !strcmp(n, "movd"))       /* between the two kinds of registers, or memory */
    {
        int x = o[0].k == O_REG && o[0].size == 16 ? 0 : 1, y = !x;
        bool q = n[3] == 'q';
        if (q && (o[y].k == O_MEM || o[y].size == 16))
        {
            must = x ? 0x66 : 0xf3;
            prefixes(0, &o[y]);
            byte(0x0f);
            byte(x ? 0xd6 : 0x7e);
        }
        else
        {
            must = 0x66;
            prefixes(q ? 8 : 0, &o[y]);
            byte(0x0f);
            byte(x ? 0x7e : 0x6e);
        }
        modrm(o[x].r, &o[y]);
        return true;
    }
    for (i = 0; i < sizeof t / sizeof *t; i++)
    {
        if (!strcmp(n, t[i].n))
        {
            int from = 1, op = t[i].op;
            if (t[i].kind >= 0x10 && o[1].k == O_IMM)           /* by a number: another instruction */
            {
                must = 0x66;
                prefixes(0, &o[0]);
                byte(0x0f);
                byte(0x70 | t[i].kind >> 4);
                modrm(t[i].kind & 7, &o[0]);
                byte((int)o[1].v.v);
                return true;
            }
            if (!op)
            {
                return false;
            }
            if (t[i].kind >= 3 && t[i].kind < 0x10 && (o[0].k == O_MEM || t[i].kind == 5))          /* to memory */
            {
                from = 0;
                op += t[i].kind == 3 ? 1 : t[i].kind == 4 ? 0x10 : 0;
            }
            must = t[i].pre;
            prefixes(((t[i].kind == 1 || t[i].kind == 2) && o[t[i].kind - 1 ? 0 : 1].size == 8) || (op == 0xc3 && o[1].size == 8) ? 8 : 0, &o[from]);
            byte(0x0f);
            byte(op);
            modrm(o[!from].r, &o[from]);
            return true;
        }
    }
    return false;
}
static const Plain fplain[] = { { "fchs", 0xd9e0, 0 }, { "fabs", 0xd9e1, 0 }, { "ftst", 0xd9e4, 0 }, { "fxam", 0xd9e5, 0 }, { "fld1", 0xd9e8, 0 }, { "fldl2t", 0xd9e9, 0 }, { "fldl2e", 0xd9ea, 0 }, { "fldpi", 0xd9eb, 0 }, { "fldlg2", 0xd9ec, 0 }, { "fldln2", 0xd9ed, 0 },
    { "fldz", 0xd9ee, 0 }, { "f2xm1", 0xd9f0, 0 }, { "fyl2x", 0xd9f1, 0 }, { "fptan", 0xd9f2, 0 }, { "fpatan", 0xd9f3, 0 }, { "fprem1", 0xd9f5, 0 }, { "fprem", 0xd9f8, 0 }, { "fsqrt", 0xd9fa, 0 }, { "fsincos", 0xd9fb, 0 }, { "frndint", 0xd9fc, 0 }, { "fscale", 0xd9fd, 0 },
    { "fsin", 0xd9fe, 0 }, { "fcos", 0xd9ff, 0 }, { "fcompp", 0xded9, 0 }, { "fucompp", 0xdae9, 0 }, { "fninit", 0xdbe3, 0 }, { "fnclex", 0xdbe2, 0 } };
static bool fpu(const char *n, Opd *o, int k)
{
    static const char *const ar[] = { "fadd", "fmul", "fcom", "fcomp", "fsub", "fsubr", "fdiv", "fdivr" };
    size_t i;
    int z = o[0].size;
    for (i = 0; i < sizeof fplain / sizeof *fplain; i++)
    {
        if (!strcmp(n, fplain[i].n) && !k)
        {
            byte((unsigned short)fplain[i].op >> 8);
            byte(fplain[i].op);
            return true;
        }
    }
    for (i = 0; i < 8; i++)
    {
        size_t l = strlen(ar[i]);
        if (!strncmp(n, ar[i], l))
        {
            if (n[l] == 'p' && !n[l + 1] && i != 2 && i != 3)    /* fsubp st1,st0: st1 = st1 - st0 */
            {
                byte(0xde);
                byte(0xc0 | (int)(i >= 4 ? i ^ 1 : i) << 3 | (k ? o[0].r : 1));
                return true;
            }
            if (n[l])
            {
                continue;
            }
            if (k == 1 && o[0].k == O_MEM && (z == 4 || z == 8))
            {
                prefixes(0, o);
                byte(z == 4 ? 0xd8 : 0xdc);
                modrm((int)i, o);
                return true;
            }
            if (k == 2 && o[0].k == O_ST && o[1].k == O_ST)
            {
                bool to0 = !o[0].r;
                byte(to0 ? 0xd8 : 0xdc);
                byte(0xc0 | (int)(!to0 && i >= 4 ? i ^ 1 : i) << 3 | (to0 ? o[1].r : o[0].r));
                return true;
            }
            return false;
        }
    }
    if (n[1] == 'i' && k == 1 && o[0].k == O_MEM && (z == 2 || z == 4))
    {
        static const char *const ia[] = { "fiadd", "fimul", "ficom", "ficomp", "fisub", "fisubr", "fidiv", "fidivr" };
        for (i = 0; i < 8; i++)
        {
            if (!strcmp(n, ia[i]))
            {
                prefixes(0, o);
                byte(z == 2 ? 0xde : 0xda);
                modrm((int)i, o);
                return true;
            }
        }
    }
    if (k == 1 && o[0].k == O_MEM)
    {
        int a = 0, r = -1;
        if (!strcmp(n, "fld"))
        {
            a = z == 4 ? 0xd9 : z == 8 ? 0xdd : 0xdb;
            r = z == 10 ? 5 : 0;
        }
        else if (!strcmp(n, "fst") || !strcmp(n, "fstp"))
        {
            a = z == 4 ? 0xd9 : z == 8 ? 0xdd : 0xdb;
            r = z == 10 ? 7 : n[3] ? 3 : 2;
        }
        else if (!strcmp(n, "fild"))
        {
            a = z == 2 || z == 8 ? 0xdf : 0xdb;
            r = z == 8 ? 5 : 0;
        }
        else if (!strcmp(n, "fist") || !strcmp(n, "fistp"))
        {
            a = z == 2 || z == 8 ? 0xdf : 0xdb;
            r = z == 8 ? 7 : n[4] ? 3 : 2;
        }
        else if (!strcmp(n, "fldcw"))
        {
            a = 0xd9;
            r = 5;
        }
        else if (!strcmp(n, "fnstcw"))
        {
            a = 0xd9;
            r = 7;
        }
        else if (!strcmp(n, "fnstsw"))
        {
            a = 0xdd;
            r = 7;
        }
        else if (!strcmp(n, "fnsave"))
        {
            a = 0xdd;
            r = 6;
        }
        else if (!strcmp(n, "frstor"))
        {
            a = 0xdd;
            r = 4;
        }
        if (r >= 0)
        {
            prefixes(0, o);
            byte(a);
            modrm(r, o);
            return true;
        }
    }
    if (!strcmp(n, "fnstsw") && k == 1 && o[0].k == O_REG)
    {
        word(0xe0df);
        return true;
    }
    if (k <= 1 && (!k || o[0].k == O_ST))
    {
        static const Plain st[] = { { "fld", 0xd9c0, 0 }, { "fxch", 0xd9c8, 1 }, { "fst", 0xddd0, 0 }, { "fstp", 0xddd8, 0 }, { "ffree", 0xddc0, 0 }, { "fcom", 0xd8d0, 1 }, { "fcomp", 0xd8d8, 1 }, { "fucom", 0xdde0, 1 }, { "fucomp", 0xdde8, 1 } };
        for (i = 0; i < sizeof st / sizeof *st; i++)
        {
            if (!strcmp(n, st[i].n) && (k || st[i].size))
            {
                byte((unsigned short)st[i].op >> 8);
                byte(st[i].op | (k ? o[0].r : 1));
                return true;
            }
        }
    }
    return false;
}
static bool behind(void)                        /* are there operands? */
{
    blank();
    return *p && *p != ';';
}
static void instruct(const char *n);
static void instruction(const char *n)
{
    rex = high8 = 0;
    rex_at = sec[cur].n;
    rip_fix = -1;
    instruct(n);
    if (bits == 64)
    {
        finish();
        rex = 0;
        rip_fix = -1;
    }
}
static void instruct(const char *n)
{
    static const char *const alu[] = { "add", "or", "adc", "sbb", "and", "sub", "xor", "cmp" }, *const un[] = { "test", "", "not", "neg", "mul", "imul", "div", "idiv" }, *const sh[] = { "rol", "ror", "rcl", "rcr", "shl", "shr", "sal", "sar" };
    Opd o[3];
    int k = 0, i, z, c;
    size_t j;
    for (j = 0; j < sizeof plain / sizeof *plain; j++)
    {
        if (!strcmp(n, plain[j].n) && ((plain[j].op | 2) != 0xa7 || plain[j].size != 4 || !behind()))         /* movsd and cmpsd are two instructions each */
        {
            prefixes(plain[j].size, NULL);
            if (bits == 64 && strchr("\x60\x61\x27\x2f\x37\x3f\xce", plain[j].op & 255) && plain[j].op < 256)
            {
                err("there is no such instruction with 64 bits:", n);
            }
            if (plain[j].op > 255)
            {
                byte(plain[j].op >> 8);
            }
            byte(plain[j].op & 255);
            if (plain[j].op == 0xf2 || plain[j].op == 0xf3 || plain[j].op == 0xf0)      /* the instruction follows */
            {
                char b[16];
                int l;
                blank();
                l = name_len(p);
                if (l && l < 16)
                {
                    for (i = 0; i < l; i++)
                    {
                        b[i] = (char)tolower((unsigned char)p[i]);
                    }
                    b[l] = 0;
                    p += l;
                    instruction(b);
                }
            }
            return;
        }
    }
    blank();
    if (*p && *p != ';')
    {
        do
        {
            operand(&o[k]);
            k++;
        } while (k < 3 && take(','));
    }
    if ((*n == 'f' && fpu(n, o, k)) || sse(n, o, k))
    {
        return;
    }
    for (i = 0; i < 8; i++)
    {
        if (!strcmp(n, alu[i]) && k == 2)
        {
            z = size_of(o, 2);
            if (o[1].k == O_IMM)
            {
                bool sm = z > 1 && !o[1].v.a && o[1].v.v >= -128 && o[1].v.v <= 127;
                if (z == 2 && !o[1].v.a && (int16_t)o[1].v.v >= -128 && (int16_t)o[1].v.v <= 127 && o[1].v.v < 65536)
                {
                    sm = true;
                }
                prefixes(z, &o[0]);
                if (o[0].k == O_REG && !o[0].r && !sm)
                {
                    byte(i << 3 | 4 | (z > 1));
                }
                else
                {
                    byte(z == 1 ? 0x80 : sm ? 0x83 : 0x81);
                    modrm(i, &o[0]);
                }
                imm(o[1].v, sm ? 1 : z);
            }
            else if (o[1].k == O_REG)
            {
                prefixes(z, &o[0]);
                byte(i << 3 | (z > 1));
                modrm(o[1].r, &o[0]);
            }
            else if (o[0].k == O_REG)
            {
                prefixes(z, &o[1]);
                byte(i << 3 | 2 | (z > 1));
                modrm(o[0].r, &o[1]);
            }
            else
            {
                err("one side has to be a register", NULL);
            }
            return;
        }
        if (!strcmp(n, sh[i]) && k == 2)
        {
            z = size_of(o, 1);
            prefixes(z, &o[0]);
            c = i == 6 ? 4 : i;
            if (o[1].k == O_REG && o[1].size == 1 && (o[1].r & 15) == 1)
            {
                byte(0xd2 | (z > 1));
                modrm(c, &o[0]);
            }
            else if (o[1].k == O_IMM && !o[1].v.a && o[1].v.v == 1)
            {
                byte(0xd0 | (z > 1));
                modrm(c, &o[0]);
            }
            else if (o[1].k == O_IMM)
            {
                if (cpu < 186)
                {
                    err("the 8086 shifts by 1 or cl only", NULL);
                }
                byte(0xc0 | (z > 1));
                modrm(c, &o[0]);
                imm(o[1].v, 1);
            }
            else
            {
                err("shifts go by a number or cl", NULL);
            }
            return;
        }
    }
    if (!strcmp(n, "mov") && k == 2)
    {
        if (o[0].k == O_CR || o[1].k == O_CR)
        {
            byte(0x0f);
            byte(o[0].k == O_CR ? 0x22 : 0x20);
            modrm(o[o[0].k != O_CR].r, &o[o[0].k == O_CR]);
            return;
        }
        if (o[0].k == O_SREG || o[1].k == O_SREG)
        {
            Opd *s = o[0].k == O_SREG ? &o[0] : &o[1], *m = o[0].k == O_SREG ? &o[1] : &o[0];
            prefixes(0, m);
            byte(s == &o[0] ? 0x8e : 0x8c);
            modrm(s->r, m);
            return;
        }
        z = size_of(o, 2);
        if (o[1].k == O_IMM)
        {
            if (z == 8 && o[1].two && o[0].k == O_REG)
            {
                prefixes(8, &o[0]);
                low_reg(0xb8, o[0].r);
                imm(o[1].v, 4);
                dword(o[1].hi);
                return;
            }
            if (z == 8 && o[0].k == O_REG && (o[1].v.a || o[1].v.v >= 0))       /* the upper half becomes zero anyway */
            {
                z = 4;
            }
            prefixes(z, &o[0]);
            if (o[0].k == O_REG && z != 8)
            {
                low_reg(z == 1 ? 0xb0 : 0xb8, o[0].r);
            }
            else
            {
                byte(0xc6 | (z > 1));
                modrm(0, &o[0]);
            }
            imm(o[1].v, z);
        }
        else if (o[1].k == O_REG)
        {
            prefixes(z, &o[0]);
            if (bits != 64 && !o[1].r && o[0].k == O_MEM && o[0].base < 0 && o[0].idx < 0)
            {
                byte(0xa2 | (z > 1));
                fix(o[0].v, o[0].asize == 2 ? F_16 : F_32);
                return;
            }
            byte(0x88 | (z > 1));
            modrm(o[1].r, &o[0]);
        }
        else if (o[0].k == O_REG)
        {
            prefixes(z, &o[1]);
            if (bits != 64 && !o[0].r && o[1].k == O_MEM && o[1].base < 0 && o[1].idx < 0)
            {
                byte(0xa0 | (z > 1));
                fix(o[1].v, o[1].asize == 2 ? F_16 : F_32);
                return;
            }
            byte(0x8a | (z > 1));
            modrm(o[0].r, &o[1]);
        }
        else
        {
            err("one side has to be a register", NULL);
        }
        return;
    }
    if (!strcmp(n, "test") && k == 2)
    {
        z = size_of(o, 2);
        if (o[1].k == O_IMM)
        {
            prefixes(z, &o[0]);
            if (o[0].k == O_REG && !o[0].r)
            {
                byte(0xa8 | (z > 1));
            }
            else
            {
                byte(0xf6 | (z > 1));
                modrm(0, &o[0]);
            }
            imm(o[1].v, z);
        }
        else
        {
            i = o[1].k == O_REG ? 1 : 0;
            prefixes(z, &o[!i]);
            byte(0x84 | (z > 1));
            modrm(o[i].r, &o[!i]);
        }
        return;
    }
    for (i = 2; i < 8; i++)
    {
        if (k == 1 && !strcmp(n, un[i]))
        {
            z = size_of(o, 1);
            prefixes(z, o);
            byte(0xf6 | (z > 1));
            modrm(i, o);
            return;
        }
    }
    if (!strcmp(n, "imul") && k >= 2 && o[0].k == O_REG)
    {
        z = o[0].size;
        if (k == 2 && o[1].k == O_IMM)
        {
            o[2] = o[1];
            o[1] = o[0];
            k = 3;
        }
        prefixes(z, &o[1]);
        if (k == 2)
        {
            byte(0x0f);
            byte(0xaf);
            modrm(o[0].r, &o[1]);
            return;
        }
        c = !o[2].v.a && o[2].v.v >= -128 && o[2].v.v <= 127;
        byte(c ? 0x6b : 0x69);
        modrm(o[0].r, &o[1]);
        imm(o[2].v, c ? 1 : z);
        return;
    }
    if ((!strcmp(n, "inc") || !strcmp(n, "dec")) && k == 1)
    {
        c = *n == 'd';
        z = size_of(o, 1);
        prefixes(z, o);
        if (o[0].k == O_REG && z > 1 && bits != 64)
        {
            byte(0x40 | c << 3 | o[0].r);
            return;
        }
        byte(0xfe | (z > 1));
        modrm(c, o);
        return;
    }
    if ((!strcmp(n, "push") || !strcmp(n, "pop")) && k == 1)
    {
        static const unsigned char sg[] = { 0x06, 0x0e, 0x16, 0x1e, 0xa0, 0xa8 };
        c = n[1] == 'o';
        if (o[0].k == O_SREG)
        {
            if (o[0].r > 3)
            {
                byte(0x0f);
            }
            byte(sg[o[0].r] | c);
            return;
        }
        if (o[0].k == O_IMM)
        {
            z = bits == 64 ? 4 : o[0].size ? o[0].size : bits / 8;
            if (cpu < 186)
            {
                err("the 8086 cannot push a number", NULL);
            }
            prefixes(z, NULL);
            i = !o[0].v.a && o[0].v.v >= -128 && o[0].v.v <= 127;
            byte(i ? 0x6a : 0x68);
            imm(o[0].v, i ? 1 : z);
            return;
        }
        z = o[0].size ? o[0].size : bits / 8;
        if (bits == 64 && z == 4)
        {
            err("the stack takes 8 bytes with 64 bits", NULL);
        }
        prefixes(z == 8 ? 0 : z, o);
        if (o[0].k == O_REG)
        {
            low_reg(c ? 0x58 : 0x50, o[0].r);
            return;
        }
        byte(c ? 0x8f : 0xff);
        modrm(c ? 0 : 6, o);
        return;
    }
    if (!strcmp(n, "lea") || !strcmp(n, "les") || !strcmp(n, "lds") || !strcmp(n, "lss") || !strcmp(n, "lfs") || !strcmp(n, "lgs"))
    {
        if (k != 2 || o[0].k != O_REG || o[1].k != O_MEM)
        {
            err("a register and memory are needed here", NULL);
            return;
        }
        prefixes(o[0].size, &o[1]);
        if (n[1] == 'e')
        {
            byte(n[2] == 'a' ? 0x8d : 0xc4);
        }
        else if (n[1] == 'd')
        {
            byte(0xc5);
        }
        else
        {
            byte(0x0f);
            byte(n[1] == 's' ? 0xb2 : n[1] == 'f' ? 0xb4 : 0xb5);
        }
        modrm(o[0].r, &o[1]);
        return;
    }
    if ((!strcmp(n, "movzx") || !strcmp(n, "movsx") || (bits == 64 && !strcmp(n, "movsxd"))) && k == 2)
    {
        if (!o[1].size)
        {
            err("byte or word is needed here", NULL);
        }
        if (o[1].size == 4)                     /* movsxd */
        {
            prefixes(o[0].size, &o[1]);
            if (bits != 64 || n[3] != 's')
            {
                err("mov does that:", n);
            }
            byte(0x63);
            modrm(o[0].r, &o[1]);
            return;
        }
        prefixes(o[0].size, &o[1]);
        byte(0x0f);
        byte((n[3] == 'z' ? 0xb6 : 0xbe) | (o[1].size == 2));
        modrm(o[0].r, &o[1]);
        return;
    }
    if (!strcmp(n, "xchg") && k == 2)
    {
        z = size_of(o, 2);
        i = o[0].k != O_REG;
        prefixes(z, &o[!i]);
        if (z > 1 && o[0].k == O_REG && o[1].k == O_REG && (!o[0].r || !o[1].r) && (bits != 64 || o[0].r || o[1].r))
        {
            low_reg(0x90, o[0].r | o[1].r);
            return;
        }
        byte(0x86 | (z > 1));
        modrm(o[i].r, &o[!i]);
        return;
    }
    if (*n == 'j' && (c = cond(n + 1)) >= 0 && k == 1)
    {
        jump(E_JCC, c, o);
        return;
    }
    if (!strcmp(n, "jcxz") || !strcmp(n, "jecxz") || (bits == 64 && !strcmp(n, "jrcxz")) || !strcmp(n, "loop") || !strcmp(n, "loope") || !strcmp(n, "loopne"))
    {
        if (*n == 'j' && (n[1] == 'e') != (bits == 32))
        {
            byte(0x67);
        }
        jump(E_SHORT, *n == 'j' ? 0xe3 : n[4] == 'e' ? 0xe1 : n[4] == 'n' ? 0xe0 : 0xe2, o);
        return;
    }
    if ((!strcmp(n, "jmp") || !strcmp(n, "call")) && k == 1)
    {
        c = *n == 'j';
        if (o[0].k == O_IMM && !o[0].far)
        {
            jump(c ? E_JMP : E_CALL, 0, o);
            return;
        }
        if (o[0].k == O_IMM)
        {
            byte(c ? 0xea : 0x9a);
            fix(o[0].v, F_FAR);
            return;
        }
        if (o[0].size && o[0].size != bits / 8 && !o[0].far && bits != 64)
        {
            prefixes(o[0].size, o);
        }
        else
        {
            prefixes(0, o);
        }
        byte(0xff);
        modrm((c ? 4 : 2) + o[0].far, o);
        return;
    }
    if (!strcmp(n, "ret") || !strcmp(n, "retf"))
    {
        c = n[3] ? 0xca : 0xc2;
        if (!k || !o[0].v.v)
        {
            byte(c | 1);
        }
        else
        {
            byte(c);
            imm(o[0].v, 2);
        }
        return;
    }
    if (!strcmp(n, "int") && k == 1)
    {
        byte(0xcd);
        imm(o[0].v, 1);
        return;
    }
    if (!strcmp(n, "enter") && k == 2)
    {
        byte(0xc8);
        imm(o[0].v, 2);
        imm(o[1].v, 1);
        return;
    }
    if ((!strcmp(n, "in") || !strcmp(n, "out")) && k == 2)
    {
        Opd *a = &o[*n == 'o'], *q = &o[*n == 'i'];
        c = (*n == 'o') << 1 | (a->size > 1);
        prefixes(a->size == 1 ? 0 : a->size, NULL);
        if (q->k == O_REG)
        {
            byte(0xec | c);
        }
        else
        {
            byte(0xe4 | c);
            imm(q->v, 1);
        }
        return;
    }
    if (!strncmp(n, "set", 3) && (c = cond(n + 3)) >= 0 && k == 1)
    {
        prefixes(0, o);
        byte(0x0f);
        byte(0x90 | c);
        modrm(0, o);
        return;
    }
    if ((!strcmp(n, "shld") || !strcmp(n, "shrd")) && k == 3)
    {
        prefixes(o[1].size, o);
        byte(0x0f);
        byte((n[2] == 'l' ? 0xa4 : 0xac) | (o[2].k == O_REG));
        modrm(o[1].r, o);
        if (o[2].k != O_REG)
        {
            imm(o[2].v, 1);
        }
        return;
    }
    if (k == 1 && (o[0].k == O_MEM || (o[0].k == O_REG && o[0].size == 2)))             /* for an operating system */
    {
        static const char *const s0[] = { "sldt", "str", "lldt", "ltr" }, *const s1[] = { "sgdt", "sidt", "lgdt", "lidt", "smsw", "", "lmsw", "invlpg" };
        for (i = 0; i < 12; i++)
        {
            if (!strcmp(n, i < 4 ? s0[i] : s1[i - 4]))
            {
                prefixes(0, o);
                byte(0x0f);
                byte(i < 4 ? 0 : 1);
                modrm(i < 4 ? i : i - 4, o);
                return;
            }
        }
    }
    if (!strncmp(n, "bt", 2) && k == 2)
    {
        i = !n[2] ? 4 : n[2] == 's' ? 5 : n[2] == 'r' ? 6 : 7;
        z = o[1].k == O_REG ? o[1].size : size_of(o, 1);
        prefixes(z, o);
        byte(0x0f);
        if (o[1].k == O_REG)
        {
            byte(0x83 | i << 3);
            modrm(o[1].r, o);
        }
        else
        {
            byte(0xba);
            modrm(i, o);
            imm(o[1].v, 1);
        }
        return;
    }
    if ((!strcmp(n, "bsf") || !strcmp(n, "bsr")) && k == 2)
    {
        prefixes(o[0].size, &o[1]);
        byte(0x0f);
        byte(n[2] == 'f' ? 0xbc : 0xbd);
        modrm(o[0].r, &o[1]);
        return;
    }
    err(name_len(n) ? "unknown instruction, or not with these operands:" : "instruction expected", n);
}

/* ---- directives ---- */
static char *slurp(const char *n, long *len)
{
    FILE *f = fopen(n, "rb");
    char *b;
    long k;
    if (!f)
    {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    k = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = room(NULL, (size_t)k + 2);
    k = (long)fread(b, 1, (size_t)k, f);
    b[k] = 0;
    fclose(f);
    *len = k;
    return b;
}
static const char *incs[16];
static int nincs;
static char *find_file(const char *n, long *len, const char **dir)
{
    char b[600];
    char *t;
    int i;
    *dir = "";
    t = slurp(n, len);
    for (i = -1; !t && i < nincs; i++)
    {
        const char *d = i < 0 ? src ? src->dir : "" : incs[i];
        int l = (int)strlen(d);
        if (!l)
        {
            continue;
        }
        sprintf(b, "%.300s%s%.200s", d, strchr("/\\:", d[l - 1]) ? "" : "/", n);
        t = slurp(b, len);
        *dir = d;
    }
    return t;
}
static void open_source(const char *n)
{
    Src *s = keep(sizeof *s);
    long len;
    const char *dir;
    char *d;
    const char *q, *e = n;
    s->text = find_file(n, &len, &dir);
    if (!s->text)
    {
        fatal("can't open", n);
    }
    s->p = s->text;
    s->name = strcpy(keep(strlen(n) + 1), n);
    for (q = n; *q; q++)
    {
        if (strchr("/\\:", *q))
        {
            e = q + 1;
        }
    }
    d = keep((size_t)(e - n) + strlen(dir) + 2);
    memcpy(d, n, (size_t)(e - n));
    s->dir = *d ? d : dir;
    s->up = src;
    src = s;
}
static int quoted(char *b, int max)             /* "text" or 'text' or a word */
{
    int n = 0, q;
    blank();
    q = *p;
    if (q == '"' || q == '\'')
    {
        for (p++; *p && *p != q; p++)
        {
            if (n < max)
            {
                b[n++] = *p;
            }
        }
        if (*p)
        {
            p++;
        }
    }
    else
    {
        for (; *p && *p != ' ' && *p != '\t' && *p != ';' && *p != ','; p++)
        {
            if (n < max)
            {
                b[n++] = *p;
            }
        }
    }
    b[n] = 0;
    return n;
}
static void data(int size)
{
    do
    {
        int q;
        blank();
        q = *p;
        if (size == 1 && (q == '"' || q == '\''))       /* a text, or a letter in an expression */
        {
            char *e = strchr(p + 1, q);
            char *z = e ? e + 1 : p;
            while (*z == ' ' || *z == '\t')
            {
                z++;
            }
            if (e && (!*z || *z == ',' || *z == ';'))
            {
                for (p++; p < e; p++)
                {
                    byte(*p);
                }
                p = e + 1;
                continue;
            }
        }
        {
            Val v = expr(0);
            if (size == 4 && v.a && !v.b && g_target == 16)     /* an address is offset and segment */
            {
                fix(v, F_FAR);
            }
            else
            {
                imm(v, size);
            }
        }
    } while (take(','));
}
static int skipping, depth_if;                  /* how deep in an IF that is not wanted */
static bool is_defined(void)
{
    int n;
    blank();
    n = name_len(p);
    return n && symbol(p, n)->kind;
}
static int size_in(const char *d, int l)        /* dc.b: 1 */
{
    return d[l] == 'b' ? 1 : d[l] == 'w' ? 2 : d[l] == 'l' || d[l] == 'd' ? 4 : 0;
}
static bool directive(const char *d)
{
    int z;
    if (!strncmp(d, "dc.", 3) && (z = size_in(d, 3)) != 0)
    {
        data(z);
        return true;
    }
    if (d[0] == 'd' && !d[2] && (z = size_in(d, 1)) != 0)
    {
        data(z);
        return true;
    }
    if (!strncmp(d, "ds.", 3) && (z = size_in(d, 3)) != 0)
    {
        sec[cur].last->n = number() * z;
        end_piece(E_ROOM);
        return true;
    }
    if (!strncmp(d, "dcb.", 4) && (z = size_in(d, 4)) != 0)
    {
        int32_t n = number(), v = take(',') ? number() : 0;
        if (!v)
        {
            sec[cur].last->n = n * z;
            end_piece(E_ROOM);
            return true;
        }
        for (; n > 0; n--)
        {
            byte(v);
            if (z > 1)
            {
                byte(v >> 8);
            }
            if (z > 2)
            {
                word(v >> 16);
            }
        }
        return true;
    }
    if (!strcmp(d, "even") || !strcmp(d, "align"))
    {
        sec[cur].last->n = *d == 'e' ? 2 : number();
        end_piece(E_ALIGN);
        return true;
    }
    if (!strcmp(d, "section") || !strcmp(d, "text") || !strcmp(d, "data") || !strcmp(d, "bss"))
    {
        static const char *const n[] = { "text", "data", "bss", "near", "nearbss", "stub" };
        char b[40];
        int i;
        if (*d == 's')
        {
            quoted(b, 39);
            d = b;
        }
        for (i = 0; b[i] && *d == *b; i++)
        {
            b[i] = (char)tolower((unsigned char)b[i]);
        }
        for (i = 0; i < SECTIONS && strcmp(d, n[i]); i++)
        {
        }
        if (i == SECTIONS)
        {
            err("unknown section", d);
            i = 0;
        }
        if (g_target != 16 && (i == NEAR || i == NEARBSS))
        {
            i -= NEAR - DATA;
        }
        cur = i;
        bits = i == STUB ? 16 : g_target == 16 ? 16 : g_target ? g_wide : bits;
        return true;
    }
    if (!strcmp(d, "piece"))                    /* with 16 bits: a new segment may begin here */
    {
        if (g_target == 16)
        {
            end_piece(E_NEW);
        }
        return true;
    }
    if (!strcmp(d, "bits"))
    {
        bits = number();
        return true;
    }
    if (!strcmp(d, "cpu"))
    {
        cpu = number();
        return true;
    }
    if (!strcmp(d, "org"))
    {
        org = number();
        return true;
    }
    if (!strcmp(d, "include"))
    {
        char b[300];
        quoted(b, 299);
        p += strlen(p);
        open_source(b);
        return true;
    }
    if (!strcmp(d, "incbin"))
    {
        char b[300];
        long n, i;
        const char *dir;
        char *t;
        quoted(b, 299);
        t = find_file(b, &n, &dir);
        if (!t)
        {
            err("can't open", b);
            return true;
        }
        for (i = 0; i < n; i++)
        {
            byte(t[i]);
        }
        free(t);
        return true;
    }
    if (!strcmp(d, "xdef") || !strcmp(d, "xref") || !strcmp(d, "public") || !strcmp(d, "extern") || !strcmp(d, "global") || !strcmp(d, "opt") || !strcmp(d, "dbgline"))
    {
        p += strlen(p);
        return true;
    }
    return false;
}
static bool condition(const char *d)            /* IF and its family */
{
    bool yes;
    if (!strcmp(d, "endc") || !strcmp(d, "endif"))
    {
        if (skipping)
        {
            skipping--;
        }
        else if (--depth_if < 0)
        {
            err("there is no if for this", NULL);
            depth_if = 0;
        }
        return true;
    }
    if (!strcmp(d, "else") || !strcmp(d, "elseif"))
    {
        if (skipping == 1)
        {
            skipping = 0;
            depth_if++;
        }
        else if (!skipping)
        {
            skipping = 1;
            depth_if--;
        }
        return true;
    }
    if (strcmp(d, "if") && strcmp(d, "ifd") && strcmp(d, "ifnd") && strcmp(d, "ifne") && strcmp(d, "ifeq"))
    {
        return false;
    }
    if (skipping)
    {
        skipping++;
        p += strlen(p);
        return true;
    }
    if (!strcmp(d, "ifd") || !strcmp(d, "ifnd"))
    {
        yes = is_defined() == !d[3];
        p += strlen(p);
    }
    else
    {
        yes = (number() != 0) == (strcmp(d, "ifeq") != 0);
    }
    if (yes)
    {
        depth_if++;
    }
    else
    {
        skipping = 1;
    }
    return true;
}
static void line(char *t)
{
    char w[40];
    int n, i;
    p = t;
    if (*p == '*' || *p == ';' || !*p)
    {
        return;
    }
    n = name_len(p);
    if (n && (p == t || p[n] == ':'))
    {
        char *name = p;
        p += n;
        if (*p == ':')
        {
            p++;
            if (*p == ':')
            {
                p++;
            }
            if (!skipping)
            {
                label(name, n);
            }
        }
        else
        {
            blank();
            if (*p == '=' || word_is("equ"))
            {
                Val v;
                Sym *y;
                if (skipping)
                {
                    return;
                }
                if (*p == '=')
                {
                    p++;
                }
                v = expr(0);
                y = symbol(name, n);
                if (y->kind)
                {
                    err("this name is there twice:", y->name);
                }
                if (v.a)                        /* a place in something that has been there already */
                {
                    if (v.a->kind != 2 || v.b)
                    {
                        err("only numbers, and places that are known already, can be given a name, not", v.a->name);
                        return;
                    }
                    y->kind = 2;
                    y->piece = v.a->piece;
                    y->v = v.a->v + v.v;
                    return;
                }
                y->kind = 1;
                y->v = v.v;
                return;
            }
            if (!skipping)
            {
                label(name, n);
            }
        }
    }
    blank();
    if (name_len(p) > 0 && p[name_len(p)] == ':' && p != t && !skipping)        /* a label that is not in the first column */
    {
        n = name_len(p);
        label(p, n);
        p += n + 1;
        blank();
    }
    if (!*p || *p == ';')
    {
        return;
    }
    n = name_len(p);
    if (!n || n > 39)
    {
        if (!skipping)
        {
            err("instruction expected", p);
        }
        return;
    }
    for (i = 0; i < n; i++)
    {
        w[i] = (char)tolower((unsigned char)p[i]);
    }
    w[n] = 0;
    p += n;
    if (condition(w) || skipping)
    {
        return;
    }
    if (!directive(w))
    {
        instruction(w);
    }
    blank();
    if (*p && *p != ';')
    {
        err("there is something behind the end:", p);
    }
}
static void read_all(void)
{
    while (src)
    {
        char *t = src->p, *e;
        Src *s = src;
        if (!*t)
        {
            src = src->up;
            free(s->text);
            continue;
        }
        e = strchr(t, '\n');
        src->line++;
        if (e)
        {
            *e = 0;
            src->p = e + 1;
            if (e > t && e[-1] == '\r')
            {
                e[-1] = 0;
            }
        }
        else
        {
            src->p = t + strlen(t);
        }
        line(t);
    }
}

/* ---- places ---- */
static int32_t place_of(const Sym *y)
{
    return y->piece->at + y->v;
}
static int end_len(const Piece *q)              /* how many bytes its end takes */
{
    int near = q->bits != 16 ? 5 : 3;
    switch (q->end)
    {
    case E_SHORT:
        return 2;
    case E_JMP:
        return q->big ? near : 2;
    case E_CALL:
        return near;
    case E_JCC:
        return !q->big ? 2 : q->bits != 16 ? 6 : 5;
    case E_ROOM:
        return q->n;
    case E_ALIGN:
        return (int)(-(q->at + q->len) & (q->n - 1));
    }
    return 0;
}
static bool grow(int k)                         /* gives the jumps that do not reach more room */
{
    Piece *q;
    bool any = false;
    for (q = sec[k].first; q; q = q->next)
    {
        if ((q->end == E_JMP || q->end == E_JCC) && !q->big && q->to->kind == 2)
        {
            int32_t d = place_of(q->to) + q->add - (q->at + q->len + 2);
            if (d < -128 || d > 127)
            {
                q->big = 1;
                any = true;
            }
        }
    }
    return any;
}
static int32_t lay(int k, int32_t at)           /* one after another, from at */
{
    Piece *q;
    for (q = sec[k].first; q; q = q->next)
    {
        q->at = at;
        at += q->len + end_len(q);
    }
    return at;
}
/* with 16 bits: a section becomes as many segments as it needs, each as full as it gets */
static long lay16(int k, long para, long *most)
{
    Piece *q = sec[k].first, *from = q, *r;
    int32_t at = 0;
    while (q)
    {
        int32_t start = at;
        Piece *end;
        from = q;
        for (; ; q = q->next)                   /* up to where the next one may begin */
        {
            q->at = at;
            at += q->len + end_len(q);
            if (q->end == E_NEW || !q->next)
            {
                break;
            }
        }
        end = q->next;
        if (at > 65520 && start)                /* too much: it begins a new one */
        {
            para += (start + 15) >> 4;
            at = 0;
            for (r = from; r != end; r = r->next)
            {
                r->at = at;
                at += r->len + end_len(r);
            }
        }
        if (at > 65535)
        {
            fatal("a routine or a variable is larger than 64K", NULL);
        }
        for (r = from; r != end; r = r->next)
        {
            r->seg = para;
        }
        if (q->end == E_NEW)
        {
            at = (at + 1) & ~1;
        }
        q = end;
    }
    if (most)
    {
        *most = at;
    }
    return para + ((at + 15) >> 4);
}

/* ---- what is written ---- */
static FILE *out_f;
static const char *out_name;
static long written;
static void put(const void *b, size_t n)
{
    written += (long)n;
    if (fwrite(b, 1, n, out_f) != n)
    {
        fatal("can't write the program", NULL);
    }
}
static void put_n(int c, long n)
{
    char z[256];
    memset(z, c, sizeof z);
    for (; n > 0; n -= 256)
    {
        put(z, n > 256 ? 256 : (size_t)n);
    }
}
typedef struct { unsigned short off, seg; } Rel;
static Rel *rel;
static int nrel, maxrel;
static void relocate(int32_t off, long seg)
{
    if (nrel == maxrel)
    {
        maxrel = maxrel * 2 + 256;
        rel = room(rel, (size_t)maxrel * sizeof *rel);
    }
    rel[nrel].off = (unsigned short)off;
    rel[nrel++].seg = (unsigned short)seg;
}
static int32_t *abs32;                          /* -Fsprint: where addresses of 32 bits are */
static int nabs, maxabs;
static bool want_abs;
static void note_abs(int32_t at)
{
    if (nabs == maxabs)
    {
        maxabs = maxabs * 2 + 1024;
        abs32 = room(abs32, (size_t)maxabs * sizeof *abs32);
    }
    abs32[nabs++] = at;
}
static void store(unsigned char *b, int32_t v, int n)
{
    for (; n > 0; n--, v >>= 8)
    {
        *b++ = (unsigned char)v;
    }
}
static void fill_in(int k)                      /* the numbers that depend on places */
{
    Section *s = &sec[k];
    int i;
    for (i = 0; i < s->nfix; i++)
    {
        Fix *f = &s->fix[i];
        unsigned char *b = s->b + f->pos;
        int32_t v, here = f->piece->at + f->pos - f->piece->from;
        if (f->a->kind == 1)
        {
            v = f->a->v + f->add;
        }
        else if (f->a->kind != 2)
        {
            continue;                           /* a message has come already */
        }
        else
        {
            v = place_of(f->a) + f->add;
            if (f->b)
            {
                v -= place_of(f->b);
            }
        }
        switch (f->kind)
        {
        case F_8:
            store(b, v, 1);
            break;
        case F_16:
            store(b, v, 2);
            break;
        case F_32:
            store(b, v, 4);
            if (want_abs && f->a->kind == 2 && !f->b)
            {
                note_abs(here);
            }
            break;
        case F_REL32:
            if (f->a->kind != 2)
            {
                fprintf(stderr, "error in line %d of \"%s\": <%s> is a number, and has to be known before this\n", f->line, f->file, f->a->name);
                errors++;
            }
            store(b, v - here, 4);
            break;
        case F_SEG:
            if (f->a->kind == 2)
            {
                store(b, f->a->piece->seg, 2);
                relocate(here, f->piece->seg);
            }
            break;
        case F_FAR:
            store(b, v, 2);
            if (f->a->kind == 2)
            {
                if (k == TEXT && f->pos > f->piece->from && b[-1] == 0x9a && f->a->piece->seg == f->piece->seg)     /* a far call in the same segment: push cs, call near, and it comes back in the same way */
                {
                    b[-1] = 0x0e;
                    b[0] = 0xe8;
                    store(b + 1, v - (here + 3), 2);
                    b[3] = 0x90;
                    break;
                }
                store(b + 2, f->a->piece->seg, 2);
                relocate(here + 2, f->piece->seg);
            }
            break;
        }
    }
}
static void put_section(int k)
{
    Section *s = &sec[k];
    Piece *q;
    long seg = s->first->seg;
    int32_t at = s->first->at;
    for (q = s->first; q; q = q->next)
    {
        unsigned char b[8];
        int n = end_len(q), i = 0;
        if (q->seg != seg)
        {
            put_n(0, (q->seg - seg) * 16 - at);
            seg = q->seg;
            at = 0;
        }
        if (q->at > at)
        {
            put_n(k == TEXT ? 0x90 : 0, q->at - at);
            at = q->at;
        }
        put(s->b + q->from, (size_t)q->len);
        at = q->at + q->len + n;
        if (q->end == E_ROOM || q->end == E_ALIGN)
        {
            put_n(k == TEXT && q->end == E_ALIGN ? 0x90 : 0, n);
            continue;
        }
        if (!n)
        {
            continue;
        }
        {
            int32_t d = q->to->kind == 2 ? place_of(q->to) + q->add - at : 0;
            int w = q->bits != 16 ? 4 : 2;
            switch (q->end)
            {
            case E_SHORT:
                b[i++] = q->cc;
                if (d < -128 || d > 127)
                {
                    fprintf(stderr, "error: a loop or jcxz in line %ld goes too far, to <%s>\n", (long)q->n, q->to->name);
                    errors++;
                }
                b[i++] = (unsigned char)d;
                break;
            case E_CALL:
                b[i++] = 0xe8;
                store(b + i, d, w);
                break;
            case E_JMP:
                b[i++] = q->big ? 0xe9 : 0xeb;
                store(b + i, d, q->big ? w : 1);
                break;
            case E_JCC:
                if (!q->big)
                {
                    b[i++] = (unsigned char)(0x70 | q->cc);
                    b[i++] = (unsigned char)d;
                }
                else if (w == 4)
                {
                    b[i++] = 0x0f;
                    b[i++] = (unsigned char)(0x80 | q->cc);
                    store(b + i, d, 4);
                }
                else                            /* the 8086 has short ones only: the other way round, over a jmp */
                {
                    b[i++] = (unsigned char)(0x70 | (q->cc ^ 1));
                    b[i++] = 3;
                    b[i++] = 0xe9;
                    store(b + i, d, 2);
                }
                break;
            }
            put(b, (size_t)n);
        }
    }
}
static void check_names(void)
{
    int i;
    Sym *y;
    for (i = 0; i < HASH; i++)
    {
        for (y = hash[i]; y; y = y->next)
        {
            if (!y->kind && y->used)
            {
                fprintf(stderr, "error in line %d of \"%s\": <%s> is not there\n", y->line, y->file, y->name);
                errors++;
            }
        }
    }
    if (errors)
    {
        fclose(out_f);
        remove(out_name);
        exit(1);
    }
}
static void put16(int v)
{
    unsigned char b[2];
    b[0] = (unsigned char)v;
    b[1] = (unsigned char)(v >> 8);
    put(b, 2);
}
static void mz_header(long image, long extra, long ss, long sp, long cs, long ip, int relocs)   /* paragraphs for extra, ss and cs */
{
    long head = (28 + relocs * 4L + 15) & ~15L, all = head + image;
    put("MZ", 2);
    put16((int)(all & 511));
    put16((int)((all + 511) >> 9));
    put16(relocs);
    put16((int)(head >> 4));
    put16((int)extra);
    put16(0xffff);
    put16((int)ss);
    put16((int)sp);
    put16(0);
    put16((int)ip);
    put16((int)cs);
    put16(28);
    put16(0);
    while (relocs-- > 0)
    {
        put16(rel->off);
        put16(rel++->seg);
    }
    put_n(0, head - written);
}
static Sym *entry(const char *n)
{
    Sym *y = symbol(n, (int)strlen(n));
    if (y->kind != 2)
    {
        fatal("there is no label", n);
    }
    return y;
}
static void write_bin(void)
{
    int32_t at;
    int i;
    check_names();
    do
    {
        at = org;
        for (i = TEXT; i <= BSS; i++)
        {
            at = lay(i, at);
        }
    } while (grow(TEXT) | grow(DATA));
    fill_in(TEXT);
    fill_in(DATA);
    put_section(TEXT);
    put_section(DATA);
}
static long stack_size;
/* 32 bits: a small program for DOS, which starts the rest with DPMI, and behind it the image as it is in memory */
static void write_32(void)
{
    int32_t at, data_at, bss_at, end;
    int i;
    Sym *image = constant("__image", 0), *size = constant("__image_size", 0), *all = constant("__image_all", 0), *start = constant("__image_start", 0), *top = constant("__image_top", 0), *rest = constant("__image_rest", 0);
    Sym *zeros = constant("__image_bss", 0);
    constant("__stack_size", (int32_t)stack_size);
    check_names();
    do
    {
        at = lay(TEXT, org);
        data_at = lay(DATA, (at + 15) & ~15);
        bss_at = (data_at + 15) & ~15;
        end = lay(BSS, bss_at);
    } while (grow(TEXT) | grow(DATA));
    do
    {
        i = lay(STUB, 0);
    } while (grow(STUB));
    size->v = data_at - org;
    zeros->v = data_at;                         /* the address of what begins with zeros */
    all->v = (end + 15) & ~15;
    top->v = all->v + (int32_t)((stack_size + 15) & ~15L);
    rest->v = top->v - org - size->v;
    start->v = place_of(entry("__start32"));
    image->v = 32 + ((i + 15) & ~15);
    for (i = 0; i < SECTIONS; i++)
    {
        fill_in(i);
    }
    mz_header(image->v - 32, (1024 + 15) >> 4, 0, ((image->v - 32 + 15) & ~15) + 1024, 0, place_of(entry("__stub")), 0);
    put_section(STUB);
    put_n(0, image->v - written);
    put_section(TEXT);
    put_n(0x90, image->v + ((at + 15) & ~15) - org - written);
    put_section(DATA);
}
/* A program for SpriNTtoDOS: as those of the Atari, with the lowest byte first. 28 bytes: $601a, the lengths of text, data and bss, 0,
 * the flags. Then text and data, and a list of the addresses in them, which count from the beginning of the text: the first place as a
 * long, and then how far it is to the next one, in bytes; 1 and 3 say that it is 254 and 251 bytes more, and 0 is the end */
static long prg_flags = 7;
static void put32(int32_t v)
{
    unsigned char b[4];
    store(b, v, 4);
    put(b, 4);
}
static int by_place(const void *a, const void *b)
{
    int32_t x = *(const int32_t *)a, y = *(const int32_t *)b;
    return x < y ? -1 : x > y;
}
static void write_sprint(void)
{
    int32_t at, data_at, data_end, bss_at, end, d;
    int i;
    unsigned char jump[16];
    Sym *bss = constant("__bss_size", 0);
    constant("__stack_size", (int32_t)stack_size);
    want_abs = true;
    check_names();
    do
    {
        at = lay(TEXT, 16);
        data_at = (at + 15) & ~15;
        data_end = lay(DATA, data_at);
        bss_at = (data_end + 15) & ~15;
        end = lay(BSS, bss_at);
    } while (grow(TEXT) | grow(DATA));
    bss->v = (end - bss_at + 15) & ~15;
    for (i = 0; i < SECTIONS; i++)
    {
        fill_in(i);
    }
    put16(0x601a);
    put32(data_at);
    put32(bss_at - data_at);
    put32(bss->v);
    put32(0);
    put32((int32_t)stack_size);                 /* reserved on the Atari: SpriNTtoDOS gives the program no more than that */
    put32((int32_t)(prg_flags | (g_wide == 64 ? 0x800000 : 0)));      /* PRG_X64 in SpriNTtoDOS */
    put16(0);
    memset(jump, 0x90, sizeof jump);
    jump[0] = 0xe9;
    store(jump + 1, place_of(entry("__start32")) - 5, 4);
    put(jump, 16);
    put_section(TEXT);
    put_n(0x90, 28 + data_at - written);
    put_section(DATA);
    put_n(0, 28 + bss_at - written);
    if (nabs)
    {
        qsort(abs32, (size_t)nabs, sizeof *abs32, by_place);
    }
    put32(nabs ? abs32[0] : 0);
    for (i = 1; i < nabs; i++)
    {
        for (d = abs32[i] - abs32[i - 1]; d > 254;)
        {
            int k = d - 254 == 1 || d - 254 == 3 ? 3 : 1;
            put_n(k, 1);
            d -= k == 3 ? 251 : 254;
        }
        put_n(d, 1);
    }
    put_n(0, 1);
}
/* 16 bits: code and data in as many segments as they need; DS has the near ones */
static void write_16(void)
{
    long para, near_seg, far_data, end, ss;
    long n;
    int i;
    Piece *q;
    Sym *y;
    constant("__stack_size", (int32_t)stack_size);
    sec[NEARBSS].first->len = 0;
    y = symbol("__nearbss", 9);                 /* what the start code clears */
    y->kind = 2;
    y->piece = sec[NEARBSS].first;
    y = symbol("__farbss", 8);
    y->kind = 2;
    y->piece = sec[BSS].first;
    y = symbol("__nearend", 9);
    y->kind = 2;
    y->piece = sec[NEARBSS].last;
    y->v = 0;
    check_names();
    for (;;)
    {
        para = lay16(TEXT, 0, NULL);
        far_data = para;
        para = lay16(DATA, para, NULL);
        near_seg = para;
        n = lay(NEAR, 0);
        n = (n + 1) & ~1;
        i = (int)n;
        n = lay(NEARBSS, (int32_t)n);
        if (n > 65520)
        {
            fatal("the small variables take more than 64K", NULL);
        }
        for (q = sec[NEAR].first; q; q = q->next)
        {
            q->seg = near_seg;
        }
        for (q = sec[NEARBSS].first; q; q = q->next)
        {
            q->seg = near_seg;
        }
        end = lay16(BSS, near_seg + ((n + 15) >> 4), NULL);
        if (!(grow(TEXT) | grow(DATA)))
        {
            break;
        }
    }
    (void)far_data;
    ss = end;
    for (i = 0; i < SECTIONS; i++)
    {
        if (i != STUB)
        {
            fill_in(i);
        }
    }
    y = entry("__start16");
    n = sec[NEAR].last->at + sec[NEAR].last->len;
    {
        long image = near_seg * 16 + n;
        mz_header(image, ss + (stack_size >> 4) - (image >> 4) + 1, ss, stack_size, y->piece->seg, place_of(y), nrel);
        {
            long head = written;
            put_section(TEXT);
            for (i = DATA; i <= NEAR; i += NEAR - DATA)
            {
                put_n(0, sec[i].first->seg * 16 - (written - head));
                put_section(i);
            }
        }
    }
}
static char **response(int *argc, char **argv)  /* @file: more arguments, "with spaces" */
{
    static char *av[100];
    int n = 0, i;
    for (i = 0; i < *argc && n < 99; i++)
    {
        char *t, *q;
        long len;
        if (!i || argv[i][0] != '@')
        {
            av[n++] = argv[i];
            continue;
        }
        t = slurp(argv[i] + 1, &len);
        if (!t)
        {
            fatal("can't open", argv[i] + 1);
        }
        while (*t && n < 99)
        {
            bool in = false;
            while (isspace((unsigned char)*t))
            {
                t++;
            }
            if (!*t)
            {
                break;
            }
            av[n++] = q = t;
            for (; *t && (in || !isspace((unsigned char)*t)); t++)
            {
                if (*t == '"')
                {
                    in = !in;
                }
                else
                {
                    *q++ = *t;
                }
            }
            if (*t)
            {
                t++;
            }
            *q = 0;
        }
    }
    *argc = n;
    return av;
}
static void write_map(const char *name)         /* where the names are, in no order: for SORT */
{
    FILE *f = fopen(name, "w");
    Sym *y;
    int i;
    if (!f)
    {
        fatal("can't write", name);
    }
    for (i = 0; i < HASH; i++)
    {
        for (y = hash[i]; y; y = y->next)
        {
            if (y->kind == 2)
            {
                fprintf(f, "%04lx:%08lx %s\n", y->piece->seg, (long)place_of(y), y->name);
            }
        }
    }
    fclose(f);
}
int main(int argc, char **argv)
{
    const char *in = NULL, *o = "a.exe";
    bool quiet = false;
    const char *map = NULL;
    int i;
    for (i = 0; i < SECTIONS; i++)
    {
        sec[i].first = sec[i].last = keep(sizeof(Piece));
    }
    argv = response(&argc, argv);
    constant("__SPASM86", 1);
    for (i = 1; i < argc; i++)
    {
        const char *a = argv[i];
        if (*a != '-')
        {
            in = a;
        }
        else if (!strcmp(a, "-o") && i + 1 < argc)
        {
            o = argv[++i];
        }
        else if (!strcmp(a, "-quiet"))
        {
            quiet = true;
        }
        else if (!strcmp(a, "-Fbin"))
        {
            g_target = 0;
        }
        else if (!strcmp(a, "-Fdos16"))
        {
            g_target = 16;
        }
        else if (!strcmp(a, "-Fdos32"))
        {
            g_target = 32;
        }
        else if (!strcmp(a, "-Fsprint"))        /* a program for SpriNTtoDOS */
        {
            g_target = 33;
        }
        else if (!strcmp(a, "-m64"))            /* long mode, with addresses of 32 bits */
        {
            g_wide = 64;
            constant("__X64", 1);
        }
        else if (!strncmp(a, "-flags=", 7))     /* and the flags in its header */
        {
            prg_flags = strtol(a + 7, NULL, 0);
        }
        else if (!strncmp(a, "-map=", 5))
        {
            map = a + 5;
        }
        else if (!strncmp(a, "-org=", 5))       /* -Fdos32, -Fbin: where the image will be. It must end with four zeros */
        {
            org = (int32_t)strtoul(a + 5, NULL, 0);
        }
        else if (!strncmp(a, "-stack=", 7))
        {
            stack_size = atol(a + 7);
        }
        else if (!strncmp(a, "-I", 2) && nincs < 16)
        {
            incs[nincs++] = a + 2;
        }
        else if (!strncmp(a, "-D", 2))
        {
            char b[80];
            const char *e = strchr(a, '=');
            int n = e ? (int)(e - a) - 2 : (int)strlen(a) - 2;
            sprintf(b, "%.*s", n > 79 ? 79 : n, a + 2);
            constant(b, e ? (int32_t)strtol(e + 1, NULL, 0) : 1);
        }
        else
        {
            fatal("unknown option", a);
        }
    }
    if (!quiet)
    {
        puts("spasm86 1.0 (c) 2026-2027 Francis C Bullen");
    }
    if (!in)
    {
        puts("usage: spasm86 [-Fdos32 | -Fdos16 | -Fsprint | -Fbin] [-m64] [-o program] [-Idir] [-Dname[=number]] [-stack=bytes] [-map=file] [-org=address] file.s");
        return 1;
    }
    bits = g_target == 16 ? 16 : g_wide;
    if (!stack_size)
    {
        stack_size = g_target == 16 ? 16384 : 65536;
    }
    if (g_target == 16)
    {
        cpu = 86;
    }
    open_source(in);
    read_all();
    if (skipping || depth_if)
    {
        fatal("an if has no endc", NULL);
    }
    if (errors)
    {
        return 1;
    }
    for (cur = 0; cur < SECTIONS; cur++)
    {
        end_piece(E_NONE);
    }
    out_name = o;
    out_f = fopen(o, "wb");
    if (!out_f)
    {
        fatal("can't write", o);
    }
    if (g_target == 32)
    {
        write_32();
    }
    else if (g_target == 33)
    {
        write_sprint();
    }
    else if (g_target == 16)
    {
        write_16();
    }
    else
    {
        write_bin();
    }
    if (fclose(out_f))
    {
        fatal("can't write", o);
    }
    if (errors)
    {
        remove(o);
        return 1;
    }
    if (map)
    {
        write_map(map);
    }
    if (!quiet)
    {
        printf("%s: %ld bytes\n", o, written);
    }
    return 0;
}
