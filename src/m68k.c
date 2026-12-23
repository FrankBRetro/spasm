/* 68000 family instruction encoder: 68000-68060, 68881/2, 68851 and the 030/040 MMU.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "spasm.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* ---- operands ---- */
enum { M_DN, M_AN, M_IND, M_INC, M_DEC, M_DISP, M_IDX, M_ABSW, M_ABSL, M_PCD, M_PCX, M_IMM,   /* bit numbers in EA masks */
       M_ABS, M_LIST, M_FP, M_CTRL, M_PAIR, M_IPAIR };
#define B(m) (1u << (m))
#define EA_ALL  0xfffu
#define EA_DATA (EA_ALL & ~B(M_AN))
#define EA_ALT  (EA_ALL & ~(B(M_PCD)|B(M_PCX)|B(M_IMM)))
#define EA_DALT (EA_ALT & ~B(M_AN))
#define EA_MALT (EA_DALT & ~B(M_DN))
#define EA_CTRL (B(M_IND)|B(M_DISP)|B(M_IDX)|B(M_ABSW)|B(M_ABSL)|B(M_PCD)|B(M_PCX))
#define EA_CALT (EA_CTRL & ~(B(M_PCD)|B(M_PCX)))

typedef struct {
    int m, reg;
    Val v; int vsz;             /* displacement or address; 0 auto, 1 word, 2 long, 3 byte */
    bool hasv;
    int xr, xl, scale;          /* index: register -1 none, long?, 0-3 */
    int memind;                 /* 0, 1 preindexed, 2 postindexed */
    Val od; int odsz; bool hasod;
    bool bs;                    /* base suppressed */
    long list;                  /* bits 0-15 d0-a7, 16-23 fp0-7, 24-26 fpiar fpsr fpcr */
    int r2;                     /* pairs: second register */
    int bfo, bfw; bool bf;      /* bit field, already encoded */
    bool kd; int k;             /* k-factor */
    uint8_t fb[12]; int fn;     /* floating immediate */
} Op;
enum { R_USP = 0x800, R_SR = 0x1000, R_CCR, R_FPCR = 0x2000, R_FPSR, R_FPIAR, R_MMU = 0x4000, R_CACHE = 0x5000 };

static const struct { const char *n; int code; unsigned cpu; } ctrl[] = {
    {"sr",R_SR,CALL},{"ccr",R_CCR,CALL},{"usp",R_USP,CALL},{"sfc",0,C010UP},{"dfc",1,C010UP},{"vbr",0x801,C010UP},
    {"cacr",2,C020UP},{"caar",0x802,C020|C030},{"msp",0x803,C020|C030|C040},{"isp",0x804,C020|C030|C040},
    {"tc",3,C040UP},{"itt0",4,C040UP},{"itt1",5,C040UP},{"dtt0",6,C040UP},{"dtt1",7,C040UP},
    {"mmusr",0x805,C040},{"urp",0x806,C040UP},{"srp",0x807,C040UP},{"buscr",8,C060},{"pcr",0x808,C060},
    {"fpcr",R_FPCR,CALL},{"fpsr",R_FPSR,CALL},{"fpiar",R_FPIAR,CALL},{"fpcontrol",R_FPCR,CALL},{"fpstatus",R_FPSR,CALL},{"fpiaddr",R_FPIAR,CALL},
    {"tt0",R_MMU|2,C030},{"tt1",R_MMU|3,C030},{"crp",R_MMU|0x13,CALL},{"psr",R_MMU|0x18,CALL},
    {"nc",R_CACHE,C040UP},{"dc",R_CACHE|1,C040UP},{"ic",R_CACHE|2,C040UP},{"bc",R_CACHE|3,C040UP} };

/* a register name at p; not if it is only the start of a longer name */
static int reg_at(char *p, char **end) {
    int a = tolower((unsigned char)p[0]), b = a ? tolower((unsigned char)p[1]) : 0;
    int r = -1, n = 2;
    if (a == 'd' && b >= '0' && b <= '7') r = b - '0';
    else if (a == 'a' && b >= '0' && b <= '7') r = 8 + b - '0';
    else if (a == 's' && b == 'p') r = 15;
    else if (a == 'f' && b == 'p' && p[2] >= '0' && p[2] <= '7') { r = 16 + p[2] - '0'; n = 3; }
    if (r >= 0 && !is_ident((unsigned char)p[n])) { *end = p + n; return r; }
    if (g_regsyms && is_ident1((unsigned char)*p)) {
        char *q = p, *id = read_ident(&q);
        Sym *s = id ? sym_find(id, false) : NULL;
        if (s && s->kind == K_EQUR && s->pass >= g_pass - 1) { *end = q; return s->reg; }
    }
    return -1;
}
int parse_reg(char **pp) { char *e; skipws(pp); int r = reg_at(*pp, &e); if (r >= 0) *pp = e; return r; }

static int word_at(const char *p, char *out, int max) {
    int n = 0;
    while (is_ident((unsigned char)p[n]) && n < max - 1) { out[n] = (char)tolower((unsigned char)p[n]); n++; }
    out[n] = 0;
    return n;
}
static long fpctl_at(char *p, char **e) {       /* bits 24 fpiar, 25 fpsr, 26 fpcr */
    if ((*p | 32) != 'f') { *e = p; while (is_ident((unsigned char)**e)) (*e)++; return 0; }
    char w[16]; int n = word_at(p, w, sizeof w);
    *e = p + n;
    if (!strcmp(w, "fpcr") || !strcmp(w, "fpcontrol")) return 1L << 26;
    if (!strcmp(w, "fpsr") || !strcmp(w, "fpstatus")) return 1L << 25;
    if (!strcmp(w, "fpiar") || !strcmp(w, "fpiaddr")) return 1L << 24;
    return 0;
}
bool parse_reglist(char **pp, long *mask) {
    char *p = *pp, *e; long m = 0, c;
    for (;;) {
        int r = reg_at(p, &e);
        if (r < 0) {
            if ((c = fpctl_at(p, &e))) { m |= c; p = e; }
            else {
                char *q = p, *id = is_ident1((unsigned char)*p) ? read_ident(&q) : NULL;
                Sym *s = id ? sym_find(id, false) : NULL;
                if (!s || s->kind != K_REG || s->pass < g_pass - 1) return false;
                m |= s->reg; p = q;
            }
        } else {
            p = e;
            if (*p == '-') {
                int r2 = reg_at(p + 1, &e);
                if (r2 < 0 && p[1] >= '0' && p[1] <= '7' && !is_ident((unsigned char)p[2])) { r2 = (r & ~7) + p[1] - '0'; e = p + 2; }  /* d0-7 */
                if (r2 < r) return false;
                for (; r <= r2; r++) m |= 1L << r;
                p = e;
            } else m |= 1L << r;
        }
        if (*p != '/') break;
        p++;
    }
    *pp = p; *mask = m;
    return true;
}

/* does this parenthesis hold a register, that is, is it an addressing mode? */
static bool is_mode_paren(char *p) {
    int d = 0; bool start = true;
    for (; *p; p++) {
        if (*p == '\'' || *p == '"') { char q = *p++; while (*p && *p != q) p++; if (!*p) return false; start = false; continue; }
        if (*p == '[') return true;
        if (*p == '(') { d++; start = d == 1; continue; }
        if (*p == ')') { if (!--d) return false; start = false; continue; }
        if (*p == ',') { start = d == 1; continue; }
        if (*p == ' ' || *p == '\t') continue;
        if (start) {
            char *e, w[8]; int r = reg_at(p, &e);
            if (r < 0) {
                int n = word_at(p, w, sizeof w);
                if (!strcmp(w, "pc") || !strcmp(w, "zpc") || (w[0] == 'z' && (w[1] == 'a' || w[1] == 'd') && w[2] >= '0' && w[2] <= '7' && !w[3])) { r = 0; e = p + n; }
            }
            if (r >= 0 && *e && strchr("),.* ]", *e)) return true;
        }
        start = false;
    }
    return false;
}
static int size_suffix(char **pp) {
    char *p = *pp;
    if (*p == '.' && p[1] && !is_ident((unsigned char)p[2])) {
        int c = tolower((unsigned char)p[1]), r = c == 'w' ? 1 : c == 'l' ? 2 : c == 'b' || c == 's' ? 3 : 0;
        if (r) { *pp = p + 2; return r; }
    }
    return 0;
}
static void parse_index(Op *o, int r, char **pp) {
    o->xr = r & 15; o->xl = size_suffix(pp) == 2;
    if (**pp == '*') {
        (*pp)++;
        switch (**pp) { case '1': o->scale = 0; break; case '2': o->scale = 1; break; case '4': o->scale = 2; break; case '8': o->scale = 3; break;
        default: error("the scale must be 1, 2, 4 or 8"); return; }
        (*pp)++;
    }
}
/* one comma-separated part of an addressing mode; in = inside [ ], after = behind it */
static bool parse_part(Op *o, char **pp, int *base, bool in, bool after) {
    char *e, w[8]; int r;
    skipws(pp);
    r = reg_at(*pp, &e);
    if (r >= 16) { error("illegal register in an address"); return false; }
    if (r >= 0) {
        *pp = e;
        if (r >= 8 && *base < 0 && !after && **pp != '.' && **pp != '*') { *base = r - 8; return true; }
        if (o->xr >= 0) { error("too many registers in an address"); return false; }
        parse_index(o, r, pp);
        if (in) o->memind = 1; else if (after) o->memind = 2;
        return true;
    }
    int n = word_at(*pp, w, sizeof w);
    if (!strcmp(w, "pc") || !strcmp(w, "zpc")) {
        if (*base >= 0) { error("too many registers in an address"); return false; }
        *base = 8; if (*w == 'z') o->bs = true;
        *pp += n; return true;
    }
    if (w[0] == 'z' && w[1] == 'a' && w[2] >= '0' && w[2] <= '7' && !w[3]) { *pp += n; *base = w[2] - '0'; o->bs = true; return true; }
    Val v = expr(pp); int sz = size_suffix(pp);
    if (after) { o->od = v; o->odsz = sz; o->hasod = true; }
    else {
        if (o->hasv) { error("two displacements in an address"); return false; }
        o->v = v; o->vsz = sz; o->hasv = true;
    }
    return true;
}
static void parse_paren(Op *o, char **pp) {
    int base = -1; bool mem = false;
    (*pp)++;
    for (;;) {
        skipws(pp);
        if (**pp == '[' && !mem) {
            (*pp)++; mem = true;
            for (;;) { if (!parse_part(o, pp, &base, true, false)) return; skipws(pp); if (**pp != ',') break; (*pp)++; }
            if (**pp != ']') { error("missing ]"); return; }
            (*pp)++;
        } else if (!parse_part(o, pp, &base, false, mem)) return;
        skipws(pp);
        if (**pp != ',') break;
        (*pp)++;
    }
    if (**pp != ')') { error("missing )"); return; }
    (*pp)++;
    if (mem && !o->memind) o->memind = 1;
    if (base < 0) { o->bs = true; base = 0; }
    if (base == 8) { o->reg = 0; o->m = o->xr >= 0 || mem || o->bs ? M_PCX : M_PCD; }
    else { o->reg = base; o->m = o->xr >= 0 || mem || o->bs ? M_IDX : o->hasv ? M_DISP : M_IND; }
}

/* { } after an operand: a k-factor (packed FMOVE) or a bit field */
static bool parse_brace(Op *o, char **pp, char fsize) {
    char *q = *pp + 1, *e; int r;
    skipws(&q);
    if (fsize) {
        if (*q == '#') { q++; o->k = (int)const_expr(&q); }
        else if ((r = reg_at(q, &e)) >= 0 && r < 8) { o->kd = true; o->k = r; q = e; }
        else { error("k-factor expected"); return false; }
        if (*q != '}') { error("missing }"); return false; }
        *pp = q + 1;
        return true;
    }
    for (int i = 0; i < 2; i++) {
        int x;
        skipws(&q); r = reg_at(q, &e);
        if (r >= 0 && r < 8) { x = 32 | r; q = e; }
        else {
            if (*q == '#') q++;
            int64_t n = const_expr(&q);
            if (i ? n < 1 || n > 32 : n < 0 || n > 31) error("bit field %s out of range", i ? "width" : "offset");
            x = (int)n & 31;
        }
        if (i) o->bfw = x; else o->bfo = x;
        skipws(&q);
        if (*q != (i ? '}' : ':')) { error("illegal bit field"); return false; }
        q++;
    }
    o->bf = true; *pp = q;
    return true;
}

static bool parse_op1(Op *o, char **pp, char fsize) {
    char *p, *e, w[16]; int r;
    memset(o, 0, sizeof *o); o->xr = -1; o->r2 = -1;
    skipws(pp); p = *pp;
    if (!*p || *p == ';') { error("missing operand"); return false; }
    if (*p == '#') {
        p++; o->m = M_IMM;
        if (fsize == 's' || fsize == 'd' || fsize == 'x') o->fn = fexpr_bytes(&p, fsize == 's' ? F_S : fsize == 'd' ? F_D : F_X, o->fb);
        else o->v = expr(&p);
        *pp = p; return true;
    }
    if (*p == '-' && p[1] == '(') {
        char *q = p + 2; skipws(&q); r = reg_at(q, &e); if (r >= 0) skipws(&e);
        if (r >= 8 && r < 16 && *e == ')') { o->m = M_DEC; o->reg = r - 8; *pp = e + 1; return true; }
    }
    r = reg_at(p, &e);
    if (r >= 0 || fpctl_at(p, &e)) {
        if (r >= 0 && *e == ':') {
            char *f; int r2 = reg_at(e + 1, &f);
            if (r2 >= 0) { o->m = M_PAIR; o->reg = r; o->r2 = r2; *pp = f; return true; }
        }
        if (*e == '-' || *e == '/') {
            if (parse_reglist(&p, &o->list)) { o->m = M_LIST; *pp = p; return true; }
            error("illegal register list"); return false;
        }
        if (r >= 0) { o->m = r < 8 ? M_DN : r < 16 ? M_AN : M_FP; o->reg = r & 7; *pp = e; return true; }
    }
    int n = isalpha((unsigned char)*p) ? word_at(p, w, sizeof w) : 0;
    if (n > 1 && n < 11 && !is_ident((unsigned char)p[n])) for (size_t i = 0; i < sizeof ctrl / sizeof *ctrl; i++) if (*w == *ctrl[i].n && w[1] == ctrl[i].n[1] && !strcmp(w, ctrl[i].n)) {
        Sym *s = sym_find(astrndup(p, (size_t)n), false);           /* a program's own symbol wins over the rarer names */
        if (s && s->kind != K_NONE && s->pass >= g_pass - 1 && ctrl[i].code != R_SR && ctrl[i].code != R_CCR && ctrl[i].code != R_USP) break;
        o->m = M_CTRL; o->reg = ctrl[i].code; o->list = (long)ctrl[i].cpu; *pp = p + n;
        return true;
    }
    if (g_regsyms && is_ident1((unsigned char)*p)) {
        char *q = p, *id = read_ident(&q); Sym *s = id ? sym_find(id, false) : NULL;
        if (s && s->kind == K_REG && s->pass >= g_pass - 1 && parse_reglist(&p, &o->list)) { o->m = M_LIST; *pp = p; return true; }
    }
    if (*p == '(' && is_mode_paren(p)) {
        char *q = p + 1; skipws(&q); r = reg_at(q, &e);
        if (r >= 0 && r < 16) {
            char *f = e; skipws(&f);
            if (*f == ')' && f[1] == ':' && f[2] == '(') {              /* (r1):(r2) */
                int r2 = reg_at(f + 3, &e);
                if (r2 >= 0 && *e == ')') { o->m = M_IPAIR; o->reg = r; o->r2 = r2; *pp = e + 1; return true; }
            }
            if (r >= 8 && *f == ')') { o->reg = r - 8; o->m = f[1] == '+' ? M_INC : M_IND; *pp = f + (f[1] == '+' ? 2 : 1); return true; }
        }
        parse_paren(o, &p); *pp = p;
        return true;
    }
    o->v = expr(&p); o->hasv = true;
    if (*p == '(') {
        if (!is_mode_paren(p)) { error("illegal addressing mode"); return false; }
        parse_paren(o, &p); *pp = p;
        return true;
    }
    r = size_suffix(&p);
    if (r == 3) error("illegal address size");
    o->m = r == 1 ? M_ABSW : r == 2 ? M_ABSL : M_ABS;
    *pp = p;
    return true;
}
/* fsize: 0, or the size letter of a floating point instruction */
static bool parse_op(Op *o, char **pp, char fsize) {
    if (!parse_op1(o, pp, fsize)) return false;
    return **pp == '{' ? parse_brace(o, pp, fsize) : true;
}

/* ---- effective address output ---- */
static bool fits16(Val v) {
    int64_t n = v.v;
    if (n > 0x7fffffffLL && n <= 0xffffffffLL) n -= 0x100000000LL;
    return n >= -32768 && n <= 32767;
}
static bool only020(void) { return O.cpu & C020UP && !(O.cpu & (C000|C010)); }
static bool need(unsigned c, const char *what) {
    if (O.cpu & c) return true;
    error("%s needs another processor (see -m68020 and so on)", what);
    return false;
}
/* displacement: 0 none, 1 word, 2 long */
static int dispsize(Val v, int sz, bool has, int slot) {
    if (!has) return 0;
    if (sz == 1 || sz == 3) return 1;
    if (sz == 2) return 2;
    if (O.opt && is_const(v) && !v.v) return 0;
    return decide(slot, v.undef || (is_const(v) && fits16(v))) ? 1 : 2;
}
static void put_disp(Val v, int sz) { if (sz) emit_val(v, sz * 2); }
static bool full_ext(Op *o, bool pc, int slot) {
    if (!need(C020UP, "this addressing mode")) return false;
    int64_t at = 0; int bd;
    bool pcr = pc && o->hasv && (o->v.undef || o->v.ext || o->v.base);
    if (pcr) bd = o->vsz == 1 ? 1 : o->vsz == 2 ? 2 : o->v.undef ? 1 : pc_dist(o->v, 0, &at) ? (decide(slot, at >= -32768 && at <= 32767) ? 1 : 2) : 2;
    else bd = dispsize(o->v, o->vsz, o->hasv, slot);
    int od = o->memind ? dispsize(o->od, o->odsz, o->hasod, 3) : 0;
    unsigned x = 0x100 | (unsigned)(bd + 1) << 4;
    if (o->xr >= 0) x |= (unsigned)o->xr << 12 | (unsigned)o->xl << 11 | (unsigned)o->scale << 9; else x |= 0x40;
    if (o->bs) x |= 0x80;
    if (o->memind) x |= (unsigned)(od + 1) | (o->memind == 2 ? 4u : 0u);
    emit16(x);
    if (pcr) emit_pcrel(o->v, bd * 2, -2); else put_disp(o->v, bd);   /* the PC used is the extension word's address */
    put_disp(o->od, od);
    return true;
}
static unsigned brief_word(Op *o) { return (unsigned)o->xr << 12 | (unsigned)o->xl << 11 | (unsigned)o->scale << 9; }

/* writes the extension words, returns the 6-bit field; mask says what is legal */
static unsigned put_ea(Op *o, unsigned mask, int isize, int slot) {
    unsigned r = (unsigned)o->reg;
    int m = o->m; int64_t d = 0;
    if (o->bf) { error("a bit field is not allowed here"); return 0; }
    if (m == M_ABS) {
        m = M_ABSL;
        if (O.opt) {
            if (is_const(o->v) && (mask & B(M_ABSW)) && fits16(o->v)) { if (decide(slot, true)) m = M_ABSW; }
            else if (mask & B(M_PCD) && (o->v.undef || (o->v.base && pc_dist(o->v, 0, &d)))) {
                if (decide(slot, o->v.undef || (d >= -32768 && d <= 32767))) m = M_PCD;
            } else if (o->v.undef) { if (decide(slot, true)) m = M_ABSW; }
        }
        if (o->v.undef && m != M_ABSL) { emit16(0); return m == M_PCD ? 072 : 070; }
    }
    if (m > M_IMM) { error("illegal operand"); return 0; }
    if (!(mask & B(m))) {
        error(m == M_IMM ? "an immediate value is not allowed here" : m == M_PCD || m == M_PCX ? "PC-relative addressing is not allowed here" :
              m == M_AN ? "an address register is not allowed here" : m == M_DN ? "a data register is not allowed here" : "illegal addressing mode for this operand");
        return 0;
    }
    switch (m) {
    case M_DN: return r;
    case M_AN: return 010 | r;
    case M_IND: return 020 | r;
    case M_INC: return 030 | r;
    case M_DEC: return 040 | r;
    case M_DISP:
        if (O.opt && !o->vsz && mask & B(M_IND) && decide(slot, o->v.undef || (is_const(o->v) && !o->v.v))) return 020 | r;
        if (mask & B(M_IDX) && (o->vsz == 2 || (only020() && is_const(o->v) && !fits16(o->v)))) { full_ext(o, false, slot); return 060 | r; }
        if (is_const(o->v) && !fits16(o->v)) { error("displacement %lld does not fit in 16 bits", (long long)o->v.v); emit16(0); }
        else emit_val(o->v, 2);
        return 050 | r;
    case M_IDX: case M_PCX: {
        bool pc = m == M_PCX, rel = pc && (o->v.ext || o->v.base), known = true;
        bool brief = !o->memind && !o->bs && o->vsz != 1 && o->vsz != 2 && o->xr >= 0;
        if (rel) known = pc_dist(o->v, 0, &d);
        else if (o->hasv && !o->v.undef) { d = o->v.v; if (!is_const(o->v)) { error("illegal relocatable displacement"); return 0; } }
        bool small = o->v.undef || (known && d >= -128 && d <= 127);
        if (brief && O.cpu & C020UP) brief = o->vsz == 3 || decide(slot, small);
        else if (brief && o->scale) need(C020UP, "a scaled index");
        if (!brief) full_ext(o, pc, 2);
        else if (!known) { emit8(brief_word(o) >> 8); emit_pcrel(o->v, 1, -1); }
        else {
            if (!small) { error("%s %lld does not fit in 8 bits", rel ? "PC-relative distance" : "index displacement", (long long)d); d = 0; }
            emit16(brief_word(o) | ((unsigned)d & 255));
        }
        return pc ? 073 : 060 | r; }
    case M_ABSW:
        if (is_const(o->v) && !fits16(o->v)) {
            if (o->v.v >= 0x8000 && o->v.v <= 0xffff) warn("$%llX.w is sign-extended to $FFFF%04llX", (long long)o->v.v, (long long)o->v.v);
            else { error("address does not fit in 16 bits"); emit16(0); return 070; }
        }
        emit_val(o->v, 2);
        return 070;
    case M_ABSL: emit_val(o->v, 4); return 071;
    case M_PCD:
        if (o->vsz == 2) { full_ext(o, true, slot); return 073; }
        if (o->v.undef) emit16(0);
        else if (!o->v.base && !o->v.ext) emit_val(o->v, 2);
        else emit_pcrel(o->v, 2, 0);
        return 072;
    case M_IMM:
        if (o->fn) { emit_bytes(o->fb, (size_t)o->fn); return 074; }
        if (isize == 1) {
            emit8(0);
            if (!o->v.undef && !is_const(o->v)) { error("illegal relocatable byte"); emit8(0); } else emit_val(o->v, 1);
        } else emit_val(o->v, isize == 2 ? 2 : 4);
        return 074;
    }
    return 0;
}

/* ---- instruction table ---- */
typedef struct { const char *name; int h; unsigned op, arg; unsigned cpu; unsigned sizes; char def; } Insn;
enum { Zb=1, Zw=2, Zl=4, Zs=8, Zd=16, Zx=32, Zp=64, Z0=128, Zbwl=7, Zwl=6, Zf=127 };     /* Z0: takes no size */
enum { H_NONE, H_ADD, H_ADDI, H_ADDQ, H_ADDA, H_CMPA, H_ADDX, H_LOGIC, H_LOGICI, H_CMP, H_CMPI, H_CMPM, H_CMP2, H_ONE, H_TST, H_SHIFT, H_BRA, H_DBCC, H_SCC, H_TRAPCC,
       H_BIT, H_BF, H_MOVE, H_MOVEQ, H_MOVEM, H_MOVEP, H_MOVEC, H_MOVES, H_MOVE16, H_MUL, H_DIV, H_EXG, H_EXT, H_SWAP, H_JMP, H_LEA, H_PEA, H_LINK, H_UNLK,
       H_IMM16, H_TRAP, H_BKPT, H_CHK, H_TAS, H_CAS, H_CAS2, H_PACK, H_CALLM, H_RTM, H_LPSTOP, H_CACHE, H_CACHEA,
       H_FGEN, H_FMOVE, H_FMOVEM, H_FMOVECR, H_FTST, H_FSINCOS, H_FBCC, H_FDBCC, H_FSCC, H_FTRAPCC, H_FSAVE, H_FNOP,
       H_PFLUSH, H_PFLUSHA, H_PTEST, H_PLOAD, H_PMOVE, H_PLPA };
static const Insn base_tab[] = {
    {"add",H_ADD,0xd000,0,CALL,Zbwl,'w'},{"sub",H_ADD,0x9000,1,CALL,Zbwl,'w'},
    {"addi",H_ADDI,0x0600,0,CALL,Zbwl,'w'},{"subi",H_ADDI,0x0400,1,CALL,Zbwl,'w'},
    {"addq",H_ADDQ,0x5000,0,CALL,Zbwl,'w'},{"subq",H_ADDQ,0x5100,0,CALL,Zbwl,'w'},
    {"adda",H_ADDA,0xd0c0,0,CALL,Zwl,'w'},{"suba",H_ADDA,0x90c0,1,CALL,Zwl,'w'},{"cmpa",H_CMPA,0xb0c0,0,CALL,Zwl,'w'},
    {"addx",H_ADDX,0xd100,0,CALL,Zbwl,'w'},{"subx",H_ADDX,0x9100,0,CALL,Zbwl,'w'},{"abcd",H_ADDX,0xc100,1,CALL,Zb,'b'},{"sbcd",H_ADDX,0x8100,1,CALL,Zb,'b'},
    {"and",H_LOGIC,0xc000,0x0200,CALL,Zbwl,'w'},{"or",H_LOGIC,0x8000,0x0000,CALL,Zbwl,'w'},{"eor",H_LOGIC,0xb100,0x0a00,CALL,Zbwl,'w'},
    {"andi",H_LOGICI,0x0200,0,CALL,Zbwl,'w'},{"ori",H_LOGICI,0x0000,0,CALL,Zbwl,'w'},{"eori",H_LOGICI,0x0a00,0,CALL,Zbwl,'w'},
    {"cmp",H_CMP,0xb000,0,CALL,Zbwl,'w'},{"cmpi",H_CMPI,0x0c00,0,CALL,Zbwl,'w'},{"cmpm",H_CMPM,0xb108,0,CALL,Zbwl,'w'},
    {"cmp2",H_CMP2,0x00c0,0,C020UP,Zbwl,'w'},{"chk2",H_CMP2,0x00c0,0x800,C020UP,Zbwl,'w'},
    {"clr",H_ONE,0x4200,1,CALL,Zbwl,'w'},{"neg",H_ONE,0x4400,0,CALL,Zbwl,'w'},{"negx",H_ONE,0x4000,0,CALL,Zbwl,'w'},{"not",H_ONE,0x4600,0,CALL,Zbwl,'w'},{"nbcd",H_ONE,0x4800,0,CALL,Zb,'b'},
    {"tst",H_TST,0x4a00,0,CALL,Zbwl,'w'},{"tas",H_TAS,0x4ac0,0,CALL,Zb,'b'},
    {"asl",H_SHIFT,0xe100,0,CALL,Zbwl,'w'},{"asr",H_SHIFT,0xe000,0,CALL,Zbwl,'w'},{"lsl",H_SHIFT,0xe100,1,CALL,Zbwl,'w'},{"lsr",H_SHIFT,0xe000,1,CALL,Zbwl,'w'},
    {"roxl",H_SHIFT,0xe100,2,CALL,Zbwl,'w'},{"roxr",H_SHIFT,0xe000,2,CALL,Zbwl,'w'},{"rol",H_SHIFT,0xe100,3,CALL,Zbwl,'w'},{"ror",H_SHIFT,0xe000,3,CALL,Zbwl,'w'},
    {"bchg",H_BIT,0x40,0,CALL,Zb|Zl,0},{"bclr",H_BIT,0x80,0,CALL,Zb|Zl,0},{"bset",H_BIT,0xc0,0,CALL,Zb|Zl,0},{"btst",H_BIT,0,1,CALL,Zb|Zl,0},
    {"bftst",H_BF,0xe8c0,0,C020UP,Z0,0},{"bfextu",H_BF,0xe9c0,1,C020UP,Z0,0},{"bfchg",H_BF,0xeac0,2,C020UP,Z0,0},{"bfexts",H_BF,0xebc0,1,C020UP,Z0,0},
    {"bfclr",H_BF,0xecc0,2,C020UP,Z0,0},{"bfffo",H_BF,0xedc0,1,C020UP,Z0,0},{"bfset",H_BF,0xeec0,2,C020UP,Z0,0},{"bfins",H_BF,0xefc0,3,C020UP,Z0,0},
    {"move",H_MOVE,0,0,CALL,Zbwl,'w'},{"movea",H_MOVE,0,1,CALL,Zwl,'w'},{"moveq",H_MOVEQ,0x7000,0,CALL,Zl,'l'},{"movem",H_MOVEM,0x4880,0,CALL,Zwl,'w'},{"movep",H_MOVEP,0x0108,0,CALL,Zwl,'w'},
    {"movec",H_MOVEC,0x4e7a,0,C010UP,Zl,'l'},{"moves",H_MOVES,0x0e00,0,C010UP,Zbwl,'w'},{"move16",H_MOVE16,0xf600,0,C040UP,Z0,0},
    {"mulu",H_MUL,0xc0c0,0,CALL,Zwl,'w'},{"muls",H_MUL,0xc1c0,0x800,CALL,Zwl,'w'},
    {"divu",H_DIV,0x80c0,0,CALL,Zwl,'w'},{"divs",H_DIV,0x81c0,0x800,CALL,Zwl,'w'},{"divul",H_DIV,0,1,C020UP,Zl,'l'},{"divsl",H_DIV,0,0x801,C020UP,Zl,'l'},
    {"exg",H_EXG,0xc100,0,CALL,Zl,'l'},{"ext",H_EXT,0x4880,0,CALL,Zwl,'w'},{"extb",H_EXT,0x49c0,1,C020UP,Zl,'l'},{"swap",H_SWAP,0x4840,0,CALL,Zw,'w'},
    {"jmp",H_JMP,0x4ec0,0,CALL,Z0,0},{"jsr",H_JMP,0x4e80,1,CALL,Z0,0},{"lea",H_LEA,0x41c0,0,CALL,Zl,'l'},{"pea",H_PEA,0x4840,0,CALL,Zl,'l'},
    {"link",H_LINK,0x4e50,0,CALL,Zwl,0},{"unlk",H_UNLK,0x4e58,0,CALL,Z0,0},
    {"nop",H_NONE,0x4e71,0,CALL,Z0,0},{"rts",H_NONE,0x4e75,0,CALL,Z0,0},{"rte",H_NONE,0x4e73,0,CALL,Z0,0},{"rtr",H_NONE,0x4e77,0,CALL,Z0,0},{"reset",H_NONE,0x4e70,0,CALL,Z0,0},
    {"trapv",H_NONE,0x4e76,0,CALL,Z0,0},{"illegal",H_NONE,0x4afc,0,CALL,Z0,0},{"rtd",H_IMM16,0x4e74,0,C010UP,Z0,0},{"stop",H_IMM16,0x4e72,0,CALL,Z0,0},
    {"trap",H_TRAP,0x4e40,0,CALL,Z0,0},{"bkpt",H_BKPT,0x4848,0,C010UP,Z0,0},{"chk",H_CHK,0x4100,0,CALL,Zwl,'w'},
    {"cas",H_CAS,0x08c0,0,C020UP,Zbwl,'w'},{"cas2",H_CAS2,0x08fc,0,C020UP,Zwl,'w'},{"pack",H_PACK,0x8140,0,C020UP,Z0,0},{"unpk",H_PACK,0x8180,0,C020UP,Z0,0},
    {"callm",H_CALLM,0x06c0,0,C020,Z0,0},{"rtm",H_RTM,0x06c0,0,C020,Z0,0},{"lpstop",H_LPSTOP,0xf800,0,C060,Zw,'w'},
    {"cinvl",H_CACHE,0xf408,0,C040UP,Z0,0},{"cinvp",H_CACHE,0xf410,0,C040UP,Z0,0},{"cinva",H_CACHEA,0xf418,0,C040UP,Z0,0},
    {"cpushl",H_CACHE,0xf428,0,C040UP,Z0,0},{"cpushp",H_CACHE,0xf430,0,C040UP,Z0,0},{"cpusha",H_CACHEA,0xf438,0,C040UP,Z0,0},
    {"pflusha",H_PFLUSHA,0,0,C030|C040UP|CMMU,Z0,0},{"pflushan",H_NONE,0xf510,0,C040UP,Z0,0},{"pflushn",H_PFLUSH,0xf500,1,C040UP,Z0,0},{"pflush",H_PFLUSH,0xf508,0,C030|C040UP|CMMU,Z0,0},
    {"ptestr",H_PTEST,0xf568,0x200,C030|C040|CMMU,Z0,0},{"ptestw",H_PTEST,0xf548,0,C030|C040|CMMU,Z0,0},{"ploadr",H_PLOAD,0,0x200,C030|CMMU,Z0,0},{"ploadw",H_PLOAD,0,0,C030|CMMU,Z0,0},
    {"pmove",H_PMOVE,0,0,C030|CMMU,Zbwl|Zd,0},{"pmovefd",H_PMOVE,0,0x100,C030,Zbwl|Zd,0},{"plpar",H_PLPA,0xf5c8,0,C060,Z0,0},{"plpaw",H_PLPA,0xf588,0,C060,Z0,0},
    {"fmove",H_FMOVE,0,0,CFPU,Zf,'x'},{"fsmove",H_FGEN,0x40,1,C040UP,Zf,'x'},{"fdmove",H_FGEN,0x44,1,C040UP,Zf,'x'},
    {"fmovem",H_FMOVEM,0,0,CFPU,Zl|Zx,0},{"fmovecr",H_FMOVECR,0,0,CFPU,Zx,'x'},{"ftst",H_FTST,0x3a,0,CFPU,Zf,'x'},{"fsincos",H_FSINCOS,0x30,0,CFPU,Zf,'x'},
    {"fsave",H_FSAVE,0xf300,0,CFPU,Z0,0},{"frestore",H_FSAVE,0xf340,1,CFPU,Z0,0},{"fnop",H_FNOP,0,0,CFPU,Z0,0},
};
static const struct { const char *n; int op; int mon; unsigned cpu; } fops[] = {
    {"fint",1,1,CFPU},{"fsinh",2,1,CFPU},{"fintrz",3,1,CFPU},{"fsqrt",4,1,CFPU},{"flognp1",6,1,CFPU},{"fetoxm1",8,1,CFPU},{"ftanh",9,1,CFPU},{"fatan",0xa,1,CFPU},{"fasin",0xc,1,CFPU},{"fatanh",0xd,1,CFPU},
    {"fsin",0xe,1,CFPU},{"ftan",0xf,1,CFPU},{"fetox",0x10,1,CFPU},{"ftwotox",0x11,1,CFPU},{"ftentox",0x12,1,CFPU},{"flogn",0x14,1,CFPU},{"flog10",0x15,1,CFPU},{"flog2",0x16,1,CFPU},{"fabs",0x18,1,CFPU},{"fcosh",0x19,1,CFPU},
    {"fneg",0x1a,1,CFPU},{"facos",0x1c,1,CFPU},{"fcos",0x1d,1,CFPU},{"fgetexp",0x1e,1,CFPU},{"fgetman",0x1f,1,CFPU},{"fdiv",0x20,0,CFPU},{"fmod",0x21,0,CFPU},{"fadd",0x22,0,CFPU},{"fmul",0x23,0,CFPU},{"fsgldiv",0x24,0,CFPU},
    {"frem",0x25,0,CFPU},{"fscale",0x26,0,CFPU},{"fsglmul",0x27,0,CFPU},{"fsub",0x28,0,CFPU},{"fcmp",0x38,0,CFPU},
    {"fssqrt",0x41,1,C040UP},{"fdsqrt",0x45,1,C040UP},{"fsabs",0x58,1,C040UP},{"fsneg",0x5a,1,C040UP},{"fdabs",0x5c,1,C040UP},{"fdneg",0x5e,1,C040UP},
    {"fsdiv",0x60,0,C040UP},{"fsadd",0x62,0,C040UP},{"fsmul",0x63,0,C040UP},{"fddiv",0x64,0,C040UP},{"fdadd",0x66,0,C040UP},{"fdmul",0x67,0,C040UP},{"fssub",0x68,0,C040UP},{"fdsub",0x6c,0,C040UP} };
static const char *const ccs[] = { "t","f","hi","ls","cc","cs","ne","eq","vc","vs","pl","mi","ge","lt","gt","le" };
static const char *const fccs[] = { "f","eq","ogt","oge","olt","ole","ogl","or","un","ueq","ugt","uge","ult","ule","ne","t","sf","seq","gt","ge","lt","le","gl","gle","ngle","ngl","nle","nlt","nge","ngt","sne","st" };

static Insn tab[420]; static int ntab; static int16_t hash[1024];
static unsigned hs(const char *s) { uint32_t h = 5381; while (*s) h = ((h << 5) + h) ^ (unsigned char)*s++; return (unsigned)(h ^ h >> 11) & 1023; }
int cpu_find(const char *n) {
    for (unsigned h = hs(n); hash[h]; h = (h + 1) & 1023) if (!strcmp(tab[hash[h]-1].name, n)) return hash[h] - 1;
    return -1;
}
static void addins(const char *name, int h, unsigned op, unsigned arg, unsigned cpu, unsigned sizes, char def) {
    if (cpu_find(name) >= 0) return;
    if (ntab == (int)(sizeof tab / sizeof *tab)) fatal("instruction table full");
    Insn *i = &tab[ntab++]; i->name = name; i->h = h; i->op = op; i->arg = arg; i->cpu = cpu; i->sizes = sizes; i->def = def;
    unsigned k = hs(name); while (hash[k]) k = (k + 1) & 1023;
    hash[k] = (int16_t)ntab;
}
static const char *cat(const char *a, const char *b) { char *s = xmalloc(strlen(a) + strlen(b) + 1); strcpy(s, a); return strcat(s, b); }
void cpu_init(void) {
    for (size_t i = 0; i < sizeof base_tab / sizeof *base_tab; i++) { const Insn *t = &base_tab[i]; addins(t->name, t->h, t->op, t->arg, t->cpu, t->sizes, t->def); }
    addins("bra", H_BRA, 0x6000, 0, CALL, Zbwl|Zs, 0); addins("bsr", H_BRA, 0x6100, 1, CALL, Zbwl|Zs, 0);
    addins("dbra", H_DBCC, 0x51c8, 0, CALL, Zw, 'w');
    for (int i = 0; i < 18; i++) {
        const char *c = i == 16 ? "hs" : i == 17 ? "lo" : ccs[i]; unsigned n = i == 16 ? 4 : i == 17 ? 5 : (unsigned)i;
        if (i > 1) addins(cat("b", c), H_BRA, 0x6000 | n << 8, n, CALL, Zbwl|Zs, 0);
        addins(cat("db", c), H_DBCC, 0x50c8 | n << 8, 0, CALL, Zw, 'w');
        addins(cat("s", c), H_SCC, 0x50c0 | n << 8, 0, CALL, Zb, 'b');
        addins(cat("trap", c), H_TRAPCC, 0x50f8 | n << 8, 0, C020UP, Zwl, 0);
    }
    for (size_t i = 0; i < sizeof fops / sizeof *fops; i++) addins(fops[i].n, H_FGEN, (unsigned)fops[i].op, (unsigned)fops[i].mon, fops[i].cpu, Zf, 'x');
    for (unsigned i = 0; i < 32; i++) {
        addins(cat("fb", fccs[i]), H_FBCC, 0xf280 | i, 0, CFPU, Zwl, 0);
        addins(cat("fs", fccs[i]), H_FSCC, i, 0, CFPU, Zb, 'b');
        addins(cat("fdb", fccs[i]), H_FDBCC, i, 0, CFPU, Zw, 'w');
        addins(cat("ftrap", fccs[i]), H_FTRAPCC, i, 0, CFPU, Zwl, 0);
    }
    addins("fbra", H_FBCC, 0xf28f, 0, CFPU, Zwl, 0); addins("fdbra", H_FDBCC, 0, 0, CFPU, Zw, 'w');
}
bool cpu_option(const char *s) {
    static const struct { const char *n; unsigned c; } t[] = { {"68000",C000},{"68008",C000},{"68010",C010},{"68012",C010},{"68020",C020},{"68030",C030},{"68040",C040|CFPU},{"68060",C060|CFPU},{"68020up",C020UP},{"68k",CALL} };
    while (tolower((unsigned char)*s) == 'm' || tolower((unsigned char)*s) == 'c') s++;
    if (!strcmp(s, "68881") || !strcmp(s, "68882")) { O.cpu |= CFPU; return true; }
    if (!strcmp(s, "68851")) { O.cpu |= CMMU; return true; }
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (!strcmp(s, t[i].n)) { O.cpu = t[i].c | (O.cpu & (CFPU|CMMU)); return true; }
    return false;
}

/* ---- encoding ---- */
static size_t at0; static Sect *sec0;
static void setop(unsigned v) { patch16(sec0, at0, v); }        /* the opcode word is filled in once the operands are known */
static bool next_op(char **p, Op *a) { skipws(p); if (**p != ',') { error("missing operand"); return false; } (*p)++; return parse_op(a, p, 0); }
static bool two(char **p, Op *a, Op *b) { return parse_op(a, p, 0) && next_op(p, b); }
static bool more(char *p) { skipws(&p); return *p == ','; }
static bool immk(Op *o, int64_t *n) {           /* a known immediate, as a signed 32-bit number */
    *n = o->v.v;
    if (o->m != M_IMM || !is_const(o->v) || o->fn) return false;
    if (*n > 0x7fffffffLL && *n <= 0xffffffffLL) *n -= 0x100000000LL;
    return true;
}
static unsigned immrange(Op *o, int lo, int hi) {
    if (o->m != M_IMM) { error("immediate value expected"); return (unsigned)lo; }
    if (o->v.undef) return (unsigned)lo;
    if (!is_const(o->v)) { error("constant value expected"); return (unsigned)lo; }
    if (o->v.v < lo || o->v.v > hi) { error("value %lld is out of range (%d to %d)", (long long)o->v.v, lo, hi); return (unsigned)lo; }
    return (unsigned)o->v.v;
}
static bool want(Op *o, int m) {
    if (o->m == m) return true;
    error(m == M_DN ? "data register expected" : m == M_AN ? "address register expected" : m == M_IMM ? "immediate value expected" : "illegal operand");
    return false;
}
static bool is_target(Op *o) { if (o->m == M_ABS || o->m == M_ABSL || o->m == M_ABSW) return true; error("branch target expected"); return false; }
static bool is_reg(Op *o) { if (o->m == M_DN || o->m == M_AN) return true; error("register expected"); return false; }
static unsigned rnum(Op *o) { return (unsigned)(o->m == M_AN ? 8 + o->reg : o->reg); }

/* the usual shape: opcode, then one operand's extension words */
static void one_ea(unsigned op, Op *e, unsigned mask, int size, int slot) { emit16(0); unsigned ea = put_ea(e, mask, size, slot); setop(op | ea); }
static void imm_ea(unsigned op, Op *i, Op *e, unsigned mask, int size) { emit16(0); put_ea(i, B(M_IMM), size, 0); unsigned ea = put_ea(e, mask, size, 1); setop(op | ea); }
static void ext_ea(unsigned op, unsigned x, Op *e, unsigned mask, int size) { emit16(0); emit16(x); unsigned ea = put_ea(e, mask, size, 1); setop(op | ea); }

static void branch(const Insn *in, char sz, char **p) {
    Op a; int64_t d = 0;
    if (!parse_op(&a, p, 0) || !is_target(&a)) return;
    bool k = pc_dist(a.v, 2, &d), u = a.v.undef, l32 = (O.cpu & C020UP) != 0;
    int s = sz == 'b' || sz == 's' ? 1 : sz == 'w' ? 2 : sz == 'l' ? 4 : 0;
    if (s == 4 && !l32) { if (!O.devpac) { need(C020UP, "a long branch"); return; } s = 2; }
    if (!s || (O.opt && O.opt_allbra && s != 1)) {
        if (O.opt && decide(0, u || (k && d >= -128 && d <= 127 && d != 0))) s = 1;
        else if (decide(1, u || !k || (d >= -32768 && d <= 32767))) s = 2;
        else if (l32) s = 4;
        else if (O.opt) {                       /* too far for a 68000: jump instead */
            if (in->arg >= 2) { emit16((in->op ^ 0x100) | 6); emit16(0x4ef9); }
            else emit16(in->arg ? 0x4eb9 : 0x4ef9);
            emit_val(a.v, 4); return;
        } else s = 2;
    }
    if (u) { emit16(in->op); if (s > 1) emit_space(s, 0); return; }
    if (s == 1) {
        if (k && d == 0) {                      /* distance 0 means a word branch: only a NOP does this job */
            if (in->arg == 1) { error("a short BSR can't go to the next instruction"); return; }
            warn("short branch to the next instruction turned into NOP"); emit16(0x4e71); return;
        }
        if (k && d == -1 && l32) { error("a short branch can't have distance -1"); return; }
        emit8(in->op >> 8); emit_pcrel(a.v, 1, 1);
    } else { emit16(in->op | (s == 4 ? 255u : 0)); emit_pcrel(a.v, s, 0); }
}

/* ---- floating point ---- */
static unsigned fmt_code(char s) { switch (s) { case 'l': return 0; case 's': return 1; case 'p': return 3; case 'w': return 4; case 'd': return 5; case 'b': return 6; } return 2; }
static int fsz(char s) { return s == 'b' ? 1 : s == 'w' ? 2 : 4; }
static unsigned fea_mask(char s) { return strchr("bwls", s) ? EA_DATA : EA_DATA & ~B(M_DN); }
static unsigned rev8(unsigned m) { unsigned r = 0; for (int i = 0; i < 8; i++) if (m & 1u << i) r |= 0x80u >> i; return r; }

static void fgen(unsigned opm, bool mon, char s, char **p, bool nodst) {
    Op a, b; unsigned dst = 0;
    if (!parse_op(&a, p, s)) return;
    if (!nodst) {
        if (mon && !more(*p) && a.m == M_FP) dst = (unsigned)a.reg;
        else { if (!next_op(p, &b)) return; if (b.m != M_FP) { error("floating point register expected"); return; } dst = (unsigned)b.reg; }
    }
    if (a.m == M_FP) { emit16(0xf200); emit16((unsigned)a.reg << 10 | dst << 7 | opm); return; }
    if (a.m == M_IMM && s == 'p') { error("packed decimal immediates are not supported"); return; }
    ext_ea(0xf200, 0x4000 | fmt_code(s) << 10 | dst << 7 | opm, &a, fea_mask(s), fsz(s));
}
static bool is_fctl(Op *o) { return (o->m == M_CTRL && o->reg >= R_FPCR && o->reg <= R_FPIAR) || (o->m == M_LIST && o->list >> 24 && !(o->list & 0xffffff)); }
static void fctl(Op *l, Op *ea, bool toea) {
    unsigned m = l->m == M_LIST ? (unsigned)(l->list >> 24) & 7 : l->reg == R_FPCR ? 4 : l->reg == R_FPSR ? 2 : 1;
    unsigned mask = toea ? EA_ALT : EA_ALL;
    if (m & (m - 1)) mask &= ~(B(M_DN) | B(M_IMM));
    if (m != 1) mask &= ~B(M_AN);
    ext_ea(0xf200, (toea ? 0xa000u : 0x8000u) | m << 10, ea, mask, 4);
}
static void do_fmove(char sz, char **p) {
    char *q = *p, *e; Op a, b; int r;
    skipws(&q); r = reg_at(q, &e);
    if (r >= 16 || (r < 0 && fpctl_at(q, &e))) {
        if (!parse_op(&a, p, 0)) return;
        skipws(p); if (**p != ',') { error("missing operand"); return; }
        (*p)++;
        if (!parse_op(&b, p, sz)) return;
        if (is_fctl(&a)) { fctl(&a, &b, true); return; }
        if (b.m == M_FP) { emit16(0xf200); emit16((unsigned)a.reg << 10 | (unsigned)b.reg << 7); return; }
        unsigned x = 0x6000 | (b.kd ? 7u : fmt_code(sz)) << 10 | (unsigned)a.reg << 7;
        if (sz == 'p') x |= b.kd ? (unsigned)b.k << 4 : (unsigned)b.k & 0x7f;
        ext_ea(0xf200, x, &b, strchr("xdp", sz) ? EA_MALT : EA_DALT, fsz(sz)); return;
    }
    int par = 0;                                /* is the destination a control register? */
    for (q = *p; *q && *q != ';' && (*q != ',' || par); q++) par += (*q == '(') - (*q == ')');
    if (*q == ',') { q++; skipws(&q); if (fpctl_at(q, &e)) { if (two(p, &a, &b)) fctl(&b, &a, false); return; } }
    fgen(0, false, sz, p, false);
}
static bool is_flist(Op *o) { return (o->m == M_LIST && o->list & 0xff0000 && !(o->list & 0xffff)) || o->m == M_FP || o->m == M_DN; }
static void do_fmovem(char sz, char **p) {
    Op a, b;
    if (!two(p, &a, &b)) return;
    if (is_fctl(&a)) { fctl(&a, &b, true); return; }
    if (is_fctl(&b)) { fctl(&b, &a, false); return; }
    bool toea = is_flist(&a) || (a.m == M_IMM && !is_flist(&b)); Op *l = toea ? &a : &b, *e = toea ? &b : &a; unsigned x;
    if (sz == 'l') { error("FMOVEM of floating point registers is extended size"); return; }
    bool dec = toea && e->m == M_DEC;
    if (l->m == M_DN) x = 0x800 | (unsigned)l->reg << 4;
    else if (l->m == M_IMM) x = immrange(l, 0, 255);
    else if (is_flist(l)) { x = l->m == M_FP ? 1u << l->reg : (unsigned)(l->list >> 16) & 255; if (!dec) x = rev8(x); }
    else { error("register list expected"); return; }
    ext_ea(0xf200, (toea ? 0xe000u : 0xc000u) | (dec ? 0 : 0x1000u) | x, e, toea ? EA_CALT | B(M_DEC) : EA_CTRL | B(M_INC), 4);
}

/* function code operand of the 030/68851 MMU instructions */
static unsigned fc_code(Op *o) {
    if (o->m == M_IMM) return 0x10 | immrange(o, 0, 15);
    if (o->m == M_DN) return 8 | (unsigned)o->reg;
    if (o->m == M_CTRL && (o->reg == 0 || o->reg == 1)) return (unsigned)o->reg;
    error("illegal function code");
    return 0;
}
static void do_mmu(const Insn *in, char **p) {
    Op a, b, c, d; unsigned op = in->op, x, fc;
    if (!parse_op(&a, p, 0)) return;
    if (in->h == H_PLPA) { if (a.m != M_IND) error("(An) expected"); else emit16(op | (unsigned)a.reg); return; }
    if (in->h == H_PMOVE) {
        if (!next_op(p, &b)) return;
        static const struct { int r; unsigned x; } t[] = { {3,0x4000},{R_MMU|2,0x0800},{R_MMU|3,0x0c00},{0x807,0x4800},{R_MMU|0x13,0x4c00},{0x805,0x6000},{R_MMU|0x18,0x6000} };
        Op *r = a.m == M_CTRL ? &a : &b, *e = r == &a ? &b : &a; x = 0;
        if (r->m == M_CTRL) for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (t[i].r == r->reg) x = t[i].x;
        if (!x) { error("MMU register expected"); return; }
        if (in->arg && (r == &a || x == 0x6000)) { error("PMOVEFD only loads a register"); return; }
        ext_ea(0xf000, x | (r == &a ? 0x200u : 0) | in->arg, e, EA_CALT, 4); return;
    }
    if (a.m == M_IND && !more(*p)) { if (need(C040UP, "this form")) emit16(op | (unsigned)a.reg); return; }
    if (!need(C030|CMMU, "this form")) return;
    fc = fc_code(&a);
    if (!next_op(p, &b)) return;
    if (in->h == H_PLOAD) { ext_ea(0xf000, 0x2000 | in->arg | fc, &b, EA_CALT, 4); return; }
    if (in->h == H_PFLUSH) {
        x = 0x3000 | immrange(&b, 0, 15) << 5 | fc;
        if (!more(*p)) { emit16(0xf000); emit16(x); return; }
        if (next_op(p, &c)) ext_ea(0xf000, x | 0x800, &c, EA_CALT, 4);
        return;
    }
    if (!next_op(p, &c)) return;                /* PTEST fc,ea,#level[,An] */
    x = 0x8000 | in->arg | immrange(&c, 0, 7) << 10 | fc;
    if (more(*p)) { if (!next_op(p, &d) || !want(&d, M_AN)) return; x |= 0x100 | (unsigned)d.reg << 5; }
    ext_ea(0xf000, x, &b, EA_CALT, 4);
}

static void quick(unsigned op, unsigned n, Op *d, int size, unsigned szf) { one_ea(op | (n & 7) << 9 | szf, d, size == 1 ? EA_DALT : EA_ALT, size, 1); }

static void do_add(const Insn *in, int size, unsigned szf, char **p) {
    Op a, b; int64_t n; bool sub = in->arg == 1;
    if (!two(p, &a, &b)) return;
    if (O.opt && immk(&a, &n)) {
        if (b.m == M_AN && size > 1) {
            if (size == 2) n = (int16_t)n;
            if (sub) n = -n;
            if (!n) return;
            if (n >= -8 && n <= 8) { quick(n < 0 ? 0x5100 : 0x5000, (unsigned)(n < 0 ? -n : n), &b, 4, szf); return; }
            if (n >= -32768 && n <= 32767) { emit16(0x41e8 | (unsigned)b.reg << 9 | (unsigned)b.reg); emit16((unsigned)n & 0xffff); return; }
        } else if (n >= 1 && n <= 8) { quick(sub ? 0x5100 : 0x5000, (unsigned)n, &b, size, szf); return; }
    }
    if (b.m == M_AN) {
        if (size == 1) { error("byte size is not allowed with an address register"); return; }
        one_ea((sub ? 0x90c0u : 0xd0c0u) | (unsigned)b.reg << 9 | (size == 4 ? 0x100u : 0), &a, EA_ALL, size, 0); return;
    }
    if (in->h == H_ADDA) { error("address register expected"); return; }
    if (in->h == H_ADDI || (a.m == M_IMM && b.m != M_DN)) { if (want(&a, M_IMM)) imm_ea((sub ? 0x0400u : 0x0600u) | szf, &a, &b, EA_DALT, size); return; }
    if (b.m == M_DN) { one_ea(in->op | (unsigned)b.reg << 9 | szf, &a, size == 1 ? EA_DATA : EA_ALL, size, 0); return; }
    if (want(&a, M_DN)) one_ea(in->op | 0x100 | (unsigned)a.reg << 9 | szf, &b, EA_MALT, size, 1);
}
static void do_logic(const Insn *in, int size, unsigned szf, char **p) {
    Op a, b; unsigned iop = in->h == H_LOGICI ? in->op : in->arg; bool eor = iop == 0x0a00;
    if (!two(p, &a, &b)) return;
    if (b.m == M_CTRL && (b.reg == R_SR || b.reg == R_CCR)) {
        if (!want(&a, M_IMM)) return;
        emit16(iop | 0x3c | (b.reg == R_SR ? 0x40u : 0)); put_ea(&a, B(M_IMM), b.reg == R_SR ? 2 : 1, 0); return;
    }
    if (in->h == H_LOGICI || (a.m == M_IMM && (eor || b.m != M_DN))) { if (want(&a, M_IMM)) imm_ea(iop | szf, &a, &b, EA_DALT, size); return; }
    if (b.m == M_DN && !eor) { one_ea(in->op | (unsigned)b.reg << 9 | szf, &a, EA_DATA, size, 0); return; }
    if (want(&a, M_DN)) one_ea(in->op | 0x100 | (unsigned)a.reg << 9 | szf, &b, eor ? EA_DALT : EA_MALT, size, 1);
}
static void do_cmp(const Insn *in, int size, unsigned szf, char **p) {
    Op a, b; int64_t n; unsigned dmask = EA_DALT | (O.cpu & C020UP ? B(M_PCD) | B(M_PCX) : 0);
    if (!two(p, &a, &b)) return;
    if (b.m == M_AN || in->h == H_CMPA) {
        if (size == 1) { error("byte size is not allowed with an address register"); return; }
        if (!want(&b, M_AN)) return;
        if (O.opt && size == 4 && immk(&a, &n) && n >= -32768 && n <= 32767) size = 2;
        one_ea(0xb0c0 | (unsigned)b.reg << 9 | (size == 4 ? 0x100u : 0), &a, EA_ALL, size, 0); return;
    }
    if (O.opt && immk(&a, &n) && !n) { one_ea(0x4a00 | szf, &b, dmask, size, 1); return; }
    if (a.m == M_INC && b.m == M_INC) { emit16(0xb108 | (unsigned)b.reg << 9 | szf | (unsigned)a.reg); return; }
    if (in->h == H_CMPI || (a.m == M_IMM && b.m != M_DN)) { if (want(&a, M_IMM)) imm_ea(0x0c00 | szf, &a, &b, dmask, size); return; }
    if (want(&b, M_DN)) one_ea(0xb000 | (unsigned)b.reg << 9 | szf, &a, size == 1 ? EA_DATA : EA_ALL, size, 0);
}
static void do_shift(const Insn *in, int size, unsigned szf, char **p) {
    Op a, b; int64_t n; unsigned dir = in->op & 0x100, t = in->arg;
    if (!parse_op(&a, p, 0)) return;
    if (more(*p)) {
        if (!next_op(p, &b)) return;
        if (b.m == M_DN) {
            if (a.m == M_DN) { emit16(0xe020 | (unsigned)a.reg << 9 | dir | szf | t << 3 | (unsigned)b.reg); return; }
            unsigned c = immrange(&a, 1, 8);
            if (O.opt && O.opt_lsl && c == 1 && t == 1 && dir) { emit16(0xd000 | (unsigned)b.reg << 9 | szf | (unsigned)b.reg); return; }
            emit16(0xe000 | (c & 7) << 9 | dir | szf | t << 3 | (unsigned)b.reg); return;
        }
        if (!immk(&a, &n) || n != 1) { error("memory is shifted by 1 only"); return; }
        a = b;
    } else if (a.m == M_DN) { emit16(0xe200 | dir | szf | t << 3 | (unsigned)a.reg); return; }
    if (size != 2) { error("a memory shift is word size"); return; }
    one_ea(0xe0c0 | t << 9 | dir, &a, EA_MALT, 2, 1);
}
static void do_move(const Insn *in, int size, char **p) {
    Op a, b; int64_t n;
    if (!two(p, &a, &b)) return;
    if (b.m == M_CTRL || a.m == M_CTRL) {
        Op *c = b.m == M_CTRL ? &b : &a, *e = c == &b ? &a : &b; bool to = c == &b;
        if (c->reg == R_USP) { if (want(e, M_AN)) emit16((to ? 0x4e60u : 0x4e68u) | (unsigned)e->reg); return; }
        if (c->reg != R_SR && c->reg != R_CCR) { error("this register needs MOVEC, PMOVE or FMOVE"); return; }
        if (!to && c->reg == R_CCR && !need(C010UP, "MOVE from CCR")) return;
        one_ea(to ? (c->reg == R_SR ? 0x46c0u : 0x44c0u) : c->reg == R_SR ? 0x40c0u : 0x42c0u, e, to ? EA_DATA : EA_DALT, 2, 1); return;
    }
    if (in->arg && !want(&b, M_AN)) return;
    if (b.m == M_AN && size == 1) { error("byte size is not allowed with an address register"); return; }
    if (O.opt && a.m == M_IMM && size == 4 && b.m == M_DN && decide(2, a.v.undef || (immk(&a, &n) && n >= -128 && n <= 127))) {
        emit16(0x7000 | (unsigned)b.reg << 9 | ((unsigned)a.v.v & 255)); return;
    }
    if (O.opt && b.m == M_AN && size == 4 && immk(&a, &n)) {
        if (!n) { emit16(0x91c8 | (unsigned)b.reg << 9 | (unsigned)b.reg); return; }    /* suba.l An,An */
        if (n >= -32768 && n <= 32767) size = 2;
    }
    if (O.opt && O.opt_clr && b.m != M_AN && immk(&a, &n) && !n) { one_ea(0x4200 | (size == 1 ? 0 : size == 2 ? 0x40u : 0x80u), &b, EA_DALT, size, 1); return; }
    emit16(0);
    unsigned s = put_ea(&a, size == 1 ? EA_DATA : EA_ALL, size, 0), d = put_ea(&b, EA_ALT, size, 1);
    setop((size == 1 ? 0x1000u : size == 2 ? 0x3000u : 0x2000u) | (d & 7) << 9 | (d >> 3) << 6 | s);
}
static bool is_ilist(Op *o) { return o->m == M_LIST || o->m == M_DN || o->m == M_AN; }
static void do_movem(const Insn *in, int size, char **p) {
    Op a, b; unsigned m;
    if (!two(p, &a, &b)) return;
    bool tomem = is_ilist(&a) || (a.m == M_IMM && !is_ilist(&b)); Op *l = tomem ? &a : &b, *e = tomem ? &b : &a;
    if (l->m == M_IMM) m = immrange(l, 0, 0xffff);
    else if (is_ilist(l)) {
        if (l->m == M_LIST && l->list > 0xffff) { error("floating point registers need FMOVEM"); return; }
        m = l->m == M_LIST ? (unsigned)l->list : 1u << rnum(l);
        if (tomem && e->m == M_DEC) { unsigned r = 0; for (int i = 0; i < 16; i++) if (m & 1u << i) r |= 0x8000u >> i; m = r; }
    } else { error("register list expected"); return; }
    ext_ea(in->op | (tomem ? 0 : 0x400u) | (size == 4 ? 0x40u : 0), m, e, tomem ? EA_CALT | B(M_DEC) : EA_CTRL | B(M_INC), size);
}
static void do_muldiv(const Insn *in, char sz, char **p) {
    Op a, b;
    if (!two(p, &a, &b)) return;
    if (sz != 'l') { if (want(&b, M_DN)) one_ea(in->op | (unsigned)b.reg << 9, &a, EA_DATA, 2, 0); return; }
    if (!need(C020UP, "long multiplication and division")) return;
    bool pair = b.m == M_PAIR;
    if (!pair && !want(&b, M_DN)) return;
    unsigned hi = (unsigned)b.reg, lo = pair ? (unsigned)b.r2 : hi, x;
    if (hi > 7 || lo > 7) { error("data register expected"); return; }
    x = lo << 12 | (in->arg & 0x800);
    if (in->h == H_MUL) x |= pair ? 0x400 | hi : 0; else x |= hi | (pair && !(in->arg & 1) ? 0x400u : 0);
    ext_ea(in->h == H_MUL ? 0x4c00 : 0x4c40, x, &a, EA_DATA, 4);
}
static void do_jmp(const Insn *in, char **p) {
    Op a; int64_t d = 0;
    if (!parse_op(&a, p, 0)) return;
    if (O.opt && a.m == M_ABS && !a.v.ext && (a.v.undef || (a.v.base && pc_dist(a.v, 2, &d)))) {
        unsigned br = in->arg ? 0x6100 : 0x6000;
        if (decide(0, a.v.undef || (d >= -128 && d <= 127 && d))) { emit16(br | ((unsigned)d & 255)); return; }
        if (decide(1, a.v.undef || (d >= -32768 && d <= 32767))) { emit16(br); emit16((unsigned)d & 0xffff); return; }
        emit16(in->op | 071); emit_val(a.v, 4); return;
    }
    one_ea(in->op, &a, EA_CTRL, 4, 2);
}
static void do_lea(const Insn *in, char **p) {
    Op a, b;
    if (!two(p, &a, &b) || !want(&b, M_AN)) return;
    if (O.opt && (a.m == M_IND || (a.m == M_DISP && !a.vsz && is_const(a.v)))) {
        int64_t n = a.m == M_IND ? 0 : a.v.v; unsigned rb = (unsigned)b.reg;
        if (!n && a.reg == b.reg) return;
        if (!n) { emit16(0x2048 | rb << 9 | (unsigned)a.reg); return; }
        if (a.reg == b.reg && n >= -8 && n <= 8) { emit16((n < 0 ? 0x5148u : 0x5048u) | (unsigned)((n < 0 ? -n : n) & 7) << 9 | rb); return; }
    }
    one_ea(in->op | (unsigned)b.reg << 9, &a, EA_CTRL, 4, 0);
}

static void encode(const Insn *in, char sz, char **p) {
    Op a, b, c; unsigned n, op = in->op;
    int size = sz == 'b' ? 1 : sz == 'l' ? 4 : 2;
    unsigned szf = sz == 'b' ? 0 : sz == 'l' ? 0x80 : 0x40;
    switch (in->h) {
    case H_NONE: emit16(op); return;
    case H_ADD: case H_ADDA: case H_ADDI: do_add(in, size, szf, p); return;
    case H_LOGIC: case H_LOGICI: do_logic(in, size, szf, p); return;
    case H_CMP: case H_CMPI: case H_CMPA: do_cmp(in, size, szf, p); return;
    case H_SHIFT: do_shift(in, size, szf, p); return;
    case H_MOVE: do_move(in, size, p); return;
    case H_MOVEM: do_movem(in, size, p); return;
    case H_MUL: case H_DIV: do_muldiv(in, sz, p); return;
    case H_JMP: do_jmp(in, p); return;
    case H_LEA: do_lea(in, p); return;
    case H_FMOVE: do_fmove(sz, p); return;
    case H_FMOVEM: do_fmovem(sz, p); return;
    case H_FGEN: fgen(op, in->arg != 0, sz, p, false); return;
    case H_FTST: fgen(op, true, sz, p, true); return;
    case H_FNOP: emit16(0xf280); emit16(0); return;
    case H_PFLUSH: case H_PTEST: case H_PLOAD: case H_PMOVE: case H_PLPA: do_mmu(in, p); return;
    case H_PFLUSHA: if (O.cpu & C040UP) emit16(0xf518); else { emit16(0xf000); emit16(0x2400); } return;
    case H_TRAPCC: case H_FTRAPCC: {
        unsigned o2 = in->h == H_TRAPCC ? op : 0xf278;
        if (sz && (!parse_op(&a, p, 0) || !want(&a, M_IMM))) return;
        emit16(o2 | (!sz ? 4u : size == 2 ? 2u : 3u)); if (in->h == H_FTRAPCC) emit16(op);
        if (sz) emit_val(a.v, size);
        return; }
    }
    if (!parse_op(&a, p, in->h == H_FSINCOS ? sz : 0)) return;
    unsigned ra = (unsigned)a.reg;
    switch (in->h) {                            /* one operand */
    case H_ONE:
        if (O.opt && in->arg && a.m == M_DN && size == 4) { emit16(0x7000 | ra << 9); return; }
        one_ea(op | szf, &a, EA_DALT, size, 0); return;
    case H_TAS: case H_SCC: one_ea(op, &a, EA_DALT, 1, 0); return;
    case H_TST: one_ea(op | szf, &a, O.cpu & C020UP ? (size == 1 ? EA_DATA : EA_ALL) : EA_DALT, size, 0); return;
    case H_EXT: if (want(&a, M_DN)) emit16(op | (!in->arg && size == 4 ? 0x40u : 0) | ra); return;
    case H_SWAP: if (want(&a, M_DN)) emit16(op | ra); return;
    case H_UNLK: if (want(&a, M_AN)) emit16(op | ra); return;
    case H_PEA: one_ea(op, &a, EA_CTRL, 4, 0); return;
    case H_IMM16: if (want(&a, M_IMM)) { emit16(op); emit_val(a.v, 2); } return;
    case H_TRAP: emit16(op | immrange(&a, 0, 15)); return;
    case H_BKPT: emit16(op | immrange(&a, 0, 7)); return;
    case H_RTM: if (is_reg(&a)) emit16(op | rnum(&a)); return;
    case H_LPSTOP: if (want(&a, M_IMM)) { emit16(op); emit16(0x01c0); emit_val(a.v, 2); } return;
    case H_CACHE: case H_CACHEA:
        if (a.m != M_CTRL || a.reg < R_CACHE) { error("cache name expected (DC, IC or BC)"); return; }
        if (in->h == H_CACHE) { if (!next_op(p, &b)) return; if (b.m != M_IND) { error("(An) expected"); return; } op |= (unsigned)b.reg; }
        emit16(op | (ra & 3) << 6); return;
    case H_FBCC: {
        int64_t d = 0;
        if (!is_target(&a)) return;
        bool k = pc_dist(a.v, 2, &d), l = sz == 'l' || (!sz && !decide(0, !k || (d >= -32768 && d <= 32767)));
        emit16(op | (l ? 0x40u : 0)); emit_pcrel(a.v, l ? 4 : 2, 0); return; }
    case H_FSCC: ext_ea(0xf240, op, &a, EA_DALT, 1); return;
    case H_FSAVE: one_ea(op, &a, in->arg ? EA_CTRL | B(M_INC) : EA_CALT | B(M_DEC), 4, 0); return;
    case H_BF: {
        unsigned dn = 0; Op *e = &a;
        if (in->arg & 1) {
            if (!next_op(p, &b)) return;
            Op *r = in->arg == 1 ? &b : &a; if (in->arg == 3) e = &b;
            if (!want(r, M_DN)) return;
            dn = (unsigned)r->reg;
        }
        if (!e->bf) { error("bit field {offset:width} expected"); return; }
        e->bf = false;
        ext_ea(op, dn << 12 | (unsigned)e->bfo << 6 | (unsigned)e->bfw, e, (in->arg >= 2 ? EA_CALT : EA_CTRL) | B(M_DN), 4); return; }
    }
    if (!next_op(p, &b)) return;
    unsigned rb = (unsigned)b.reg;
    switch (in->h) {                            /* two and more */
    case H_ADDQ: quick(op, immrange(&a, 1, 8), &b, size, szf); return;
    case H_ADDX: case H_PACK:
        if (a.m != b.m || (a.m != M_DN && a.m != M_DEC)) { error("Dx,Dy or -(Ax),-(Ay) expected"); return; }
        emit16(op | (in->h == H_PACK || in->arg ? 0 : szf) | rb << 9 | (a.m == M_DEC ? 8u : 0) | ra);
        if (in->h == H_PACK && next_op(p, &c) && want(&c, M_IMM)) emit_val(c.v, 2);
        return;
    case H_CMPM: if (a.m != M_INC || b.m != M_INC) error("(Ax)+,(Ay)+ expected"); else emit16(op | rb << 9 | szf | ra); return;
    case H_CMP2: if (is_reg(&b)) ext_ea(op | (size == 1 ? 0 : size == 2 ? 0x200u : 0x400u), rnum(&b) << 12 | in->arg, &a, EA_CTRL, size); return;
    case H_DBCC: if (want(&a, M_DN) && is_target(&b)) { emit16(op | ra); emit_pcrel(b.v, 2, 0); } return;
    case H_FDBCC: if (want(&a, M_DN) && is_target(&b)) { emit16(0xf248 | ra); emit16(op); emit_pcrel(b.v, 2, 0); } return;
    case H_BIT: {
        unsigned mask = in->arg ? (a.m == M_IMM ? EA_DATA & ~B(M_IMM) : EA_DATA) : EA_DALT;
        if (sz == 'b' && b.m == M_DN) { error("bit operations on a data register are long"); return; }
        if (sz == 'l' && b.m != M_DN) { error("bit operations on memory are bytes"); return; }
        if (a.m == M_IMM) ext_ea(0x0800 | op, immrange(&a, 0, b.m == M_DN ? 31 : 255), &b, mask, 1);
        else if (want(&a, M_DN)) one_ea(0x0100 | op | ra << 9, &b, mask, 1, 1);
        return; }
    case H_MOVEQ: {
        int64_t k = 0;
        if (!want(&a, M_IMM) || !want(&b, M_DN)) return;
        if (!a.v.undef && !immk(&a, &k)) error("constant value expected");
        if (k < -128 || k > 255) error("value %lld is out of range (-128 to 127)", (long long)k);
        else if (k > 127) warn("MOVEQ #%lld is sign-extended to %lld", (long long)k, (long long)k - 256);
        emit16(op | rb << 9 | ((unsigned)k & 255)); return; }
    case H_MOVEP: {
        Op *d = a.m == M_DN ? &a : &b, *e = a.m == M_DN ? &b : &a;
        if (!want(d, M_DN)) return;
        if (e->m != M_IND && e->m != M_DISP) { error("d16(An) expected"); return; }
        emit16(op | (unsigned)d->reg << 9 | (d == &a ? 0x80u : 0) | (size == 4 ? 0x40u : 0) | (unsigned)e->reg);
        if (e->m == M_IND) emit16(0); else emit_val(e->v, 2);
        return; }
    case H_MOVEC: {
        Op *k = a.m == M_CTRL ? &a : &b, *r = a.m == M_CTRL ? &b : &a;
        if (k->m != M_CTRL || k->reg >= 0x1000) { error("control register expected"); return; }
        if (!is_reg(r)) return;
        if (!(O.cpu & (unsigned)k->list)) { error("this processor does not have that control register"); return; }
        emit16(op | (k == &b)); emit16(rnum(r) << 12 | (unsigned)k->reg); return; }
    case H_MOVES: {
        bool toea = a.m == M_DN || a.m == M_AN; Op *r = toea ? &a : &b, *e = toea ? &b : &a;
        if (is_reg(r)) ext_ea(op | szf, rnum(r) << 12 | (toea ? 0x800u : 0), e, EA_MALT, size);
        return; }
    case H_MOVE16: {
        if (a.m == M_INC && b.m == M_INC) { emit16(0xf620 | ra); emit16(0x8000 | rb << 12); return; }
        Op *r = a.m == M_INC || a.m == M_IND ? &a : &b, *e = r == &a ? &b : &a;
        if ((r->m != M_INC && r->m != M_IND) || (e->m != M_ABS && e->m != M_ABSL)) { error("illegal operands"); return; }
        emit16(op | (r->m == M_IND ? 0x10u : 0) | (r == &b ? 8u : 0) | (unsigned)r->reg); emit_val(e->v, 4); return; }
    case H_EXG:
        if (!is_reg(&a) || !is_reg(&b)) return;
        if (a.m == M_AN && b.m == M_DN) { unsigned t = ra; ra = rb; rb = t; }
        emit16(op | ra << 9 | (a.m != b.m ? 0x88u : a.m == M_DN ? 0x40u : 0x48u) | rb); return;
    case H_LINK:
        if (!want(&a, M_AN) || !want(&b, M_IMM)) return;
        if (sz == 'l' || (!sz && only020() && is_const(b.v) && !fits16(b.v))) { if (need(C020UP, "LINK.L")) { emit16(0x4808 | ra); emit_val(b.v, 4); } }
        else if (is_const(b.v) && !fits16(b.v)) error("value does not fit in 16 bits");
        else { emit16(op | ra); emit_val(b.v, 2); }
        return;
    case H_CHK: if (want(&b, M_DN) && (size == 2 || need(C020UP, "CHK.L"))) one_ea(op | rb << 9 | (size == 4 ? 0 : 0x80u), &a, EA_DATA, size, 0); return;
    case H_CALLM: ext_ea(op, immrange(&a, 0, 255), &b, EA_CTRL, 4); return;
    case H_FMOVECR: if (b.m != M_FP) error("floating point register expected"); else { n = immrange(&a, 0, 127); emit16(0xf200); emit16(0x5c00 | rb << 7 | n); } return;
    case H_FSINCOS:
        if (b.m != M_PAIR || b.reg < 16 || b.r2 < 16) { error("FPc:FPs expected"); return; }
        n = op | (rb & 7) | ((unsigned)b.r2 & 7) << 7;
        if (a.m == M_FP) { emit16(0xf200); emit16(n | ra << 10); } else ext_ea(0xf200, n | 0x4000 | fmt_code(sz) << 10, &a, fea_mask(sz), fsz(sz));
        return;
    case H_CAS: case H_CAS2:
        if (!next_op(p, &c)) return;
        if (in->h == H_CAS) { if (want(&a, M_DN) && want(&b, M_DN)) ext_ea(op | (size == 1 ? 0x200u : size == 2 ? 0x400u : 0x600u), rb << 6 | ra, &c, EA_MALT, size); return; }
        if (a.m != M_PAIR || b.m != M_PAIR || c.m != M_IPAIR || a.reg > 7 || a.r2 > 7 || b.reg > 7 || b.r2 > 7) { error("Dc1:Dc2,Du1:Du2,(Rn1):(Rn2) expected"); return; }
        emit16(op | (size == 2 ? 0x400u : 0x600u)); emit16((unsigned)c.reg << 12 | rb << 6 | ra); emit16((unsigned)c.r2 << 12 | (unsigned)b.r2 << 6 | (unsigned)a.r2); return;
    }
    error("instruction not supported");
}

void cpu_insn(int id, int s, char *p) {
    const Insn *in = &tab[id]; char sz = (char)s;
    if (!need(in->cpu, in->name)) return;
    if (sz) {
        static const char letters[] = "bwlsdxp"; const char *k = strchr(letters, sz);
        if (in->sizes & Z0) {
            static const int none[] = { H_NONE, H_JMP, H_UNLK, H_TRAP, H_BKPT };
            for (size_t i = 0; i < sizeof none / sizeof *none; i++) if (in->h == none[i]) { error("%s has no size", in->name); return; }
        } else if (!k || !(in->sizes & 1u << (k - letters))) { error("illegal size .%c for %s", sz, in->name); return; }
    } else sz = in->def;
    at0 = cur->size; sec0 = cur;
    if (in->h == H_BRA) branch(in, sz, &p); else encode(in, sz, &p);
    if (in->h == H_NONE || in->h == H_FNOP || in->h == H_PFLUSHA || ((in->h == H_TRAPCC || in->h == H_FTRAPCC) && !sz)) return;    /* the rest is a comment */
    if (O.spaces) skipws(&p);
    if (*p && *p != ' ' && *p != '\t' && *p != ';') error("unexpected text after the operands: %.20s", p);
}
