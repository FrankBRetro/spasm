/* spasm - a Motorola-syntax 68000 family assembler.
 * Copyright (c) 2026 Francis C Bullen. MIT licence, see LICENSE. */
#ifndef SPASM_H
#define SPASM_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define SPASM_VERSION "1.0"

/* an extended number: mantissa with its top bit set, exponent of that bit */
typedef struct { bool sign, zero; int exp; uint64_t mant; } Ext;

/* ---- sections, symbols, values ---- */
enum { S_CODE, S_DATA, S_BSS, S_OFFSET };

typedef struct Sym Sym;
typedef struct Sect Sect;

typedef struct {
    uint32_t off;
    uint8_t size;               /* 1, 2 or 4 bytes */
    bool pcrel;                 /* value - address of the PC the CPU uses */
    int8_t pcadj;               /* PC used = off + pcadj */
    Sect *sect;                 /* target section, or */
    Sym *ext;                   /* external symbol */
    int64_t add;                /* offset in the target section / addend */
    int line; const char *file;
} Reloc;

struct Sect {
    char *name;
    int type;
    uint32_t memf;              /* Amiga: 0, 0x40000000 chip, 0x80000000 fast */
    bool abs;                   /* fixed address (org) */
    int64_t org;
    uint8_t *buf; size_t size, cap, prevsize;
    Reloc *rel; size_t nrel, crel;
    int align;
    int pass;                   /* last pass that used it */
    bool rorg; int64_t rorg_delta;
    int64_t drift;              /* how far labels have moved since the last pass */
    int64_t addr;               /* set by the output writer */
    int idx;
    Sect *next;
};

/* A value: v, relative to base (a section), or to an external symbol.
 * A label in an org section has base set and v = its absolute address. */
typedef struct {
    int64_t v;
    Sect *base, *minus;
    Sym *ext;
    bool undef, fwd;
} Val;

enum { K_NONE, K_LABEL, K_EQU, K_SET, K_EQUR, K_REG, K_FEQU };
struct Sym {
    char *name;
    int kind;
    Val val;
    Ext *f;                     /* only K_FEQU */
    long reg;                   /* K_EQUR: 0-15, 16-23 fp; K_REG: mask (bit 16 up: fp) */
    int pass;                   /* last pass that defined it */
    bool xdef, xref, weak, internal, used;
    int line; const char *file;
    uint32_t hash;
    Sym *hnext, *next;
};

/* ---- options ---- */
enum { C000=1, C010=2, C020=4, C030=8, C040=16, C060=32, CFPU=64, CMMU=128,
       C010UP=C010|C020|C030|C040|C060, C020UP=C020|C030|C040|C060,
       C040UP=C040|C060, CALL=63 };
typedef struct {
    unsigned cpu;
    bool opt;                   /* optimise at all */
    bool opt_clr, opt_lsl, opt_movem, opt_st, opt_allbra, opt_pea, opt_mul;
    bool align;                 /* auto-align dc.w etc. */
    bool esc, spaces, nocase, nowarn, quiet, nosym, monst, wfail, devpac;
    int maxerr;
    uint32_t tosflags;
    const char *fmt, *out, *list, *depfile, *dbgfile;
    bool dbgsrc;                /* lines of assembly files too */
    int depend;                 /* 0 none, 1 list, 2 make */
    int srecaddr;
} Opts;
extern Opts O, O0;
extern int g_pass;
extern bool g_changed;

/* ---- util ---- */
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *aalloc(size_t n);         /* arena, freed at the start of each pass */
char *astrndup(const char *s, size_t n);
void arena_reset(void);
int ci_cmp(const char *a, const char *b);
void error(const char *fmt, ...);
void warn(const char *fmt, ...);
void message(const char *fmt, ...);
void fatal(const char *fmt, ...);

/* ---- symbols ---- */
extern bool g_symbols, g_regsyms;    /* g_regsyms: does the program give registers names of its own? */
Sym *sym_find(const char *name, bool create);
extern Sym *g_syms;
extern Sect *g_sects;
Sect *sect_get(const char *name, int type, uint32_t memf);
extern Sect *cur;
Val pc_val(void);
Val star_val(void);

/* ---- expressions: parse from *pp ---- */
extern unsigned char ident_tab[256]; void init_tables(void);
#define is_ident1(c) (ident_tab[(unsigned char)(c)] & 1)
#define is_ident(c) (ident_tab[(unsigned char)(c)] & 2)
char *read_ident(char **pp);    /* returns arena string or NULL; resolves locals */
Sym *lookup(const char *id);    /* finds, marks used */
Val expr(char **pp);
int64_t const_expr(char **pp);  /* must be absolute and known now */
void skipws(char **pp);
int escape_char(char **pp);     /* reads one (possibly escaped) character */
char *read_string(char **pp, size_t *len);  /* quoted string */

/* ---- floating point ---- */
enum { F_S, F_D, F_X };
int fexpr_bytes(char **pp, int fmt, uint8_t *out);    /* parse + encode; returns size */
Ext fexpr(char **pp);
Ext ext_int(int64_t v);
int64_t ext_to_int(Ext a);

/* ---- emission ---- */
void emit8(unsigned v);
void emit_bytes(const uint8_t *b, size_t n);
void emit16(unsigned v);
void emit32(uint32_t v);
void patch16(Sect *s, size_t off, unsigned v);
void emit_space(int64_t n, int fill);
void emit_val(Val v, int size); /* data or immediate, with range check + reloc */
void emit_pcrel(Val v, int size, int pcadj);
bool is_const(Val v);           /* plain number (or in an org section) */
bool pc_dist(Val v, int64_t pcoff, int64_t *d); /* known distance from cur+pcoff */
bool decide(int slot, bool small); /* relaxation: true = may use the small form */

/* ---- cpu ---- */
void cpu_init(void);
int cpu_find(const char *name); /* -1 if not an instruction */
void cpu_insn(int id, int size, char *p);
int parse_reg(char **pp);       /* 0-15 d/a, 16-23 fp, -1 none */
bool parse_reglist(char **pp, long *mask);
bool cpu_option(const char *s); /* "68030" etc. */

/* ---- output ---- */
void write_output(void);
bool fmt_known(const char *f);
bool fmt_object(const char *f);
int g_errcount(void);
#endif
