/* spcc - a small, portable C compiler for the 68000 that writes spasm assembly.
 * Copyright (c) 2026 Francis C Bullen. MIT licence, see LICENSE. */
#ifndef CC_H
#define CC_H
#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- tokens ---- */
enum { T_EOF, T_ID, T_NUM, T_STR, T_CHR, T_PUNCT, T_END /* end of a macro's expansion */ };
typedef struct Macro Macro;
typedef struct Tok {
    int k; int p;               /* p: punctuator code or keyword code */
    const char *s; int len;     /* text (names are unique strings) */
    int32_t v, hi; bool uns, ll;        /* number: hi is the upper half of a long long or double */
    int fl;                     /* 1 double, 2 float */
    bool ws, bol, noexp;        /* space before it, first on its line, not to be expanded */
    int line; const char *file;
    Macro *mac;                 /* T_END: the macro that may be used again */
    struct Tok *next;
} Tok;
enum { K_AUTO = 256, K_BREAK, K_CASE, K_CHAR, K_CONST, K_CONTINUE, K_DEFAULT, K_DO, K_DOUBLE, K_ELSE, K_ENUM, K_EXTERN, K_FLOAT, K_FOR, K_GOTO,
       K_IF, K_INT, K_LONG, K_REGISTER, K_RETURN, K_SHORT, K_SIGNED, K_SIZEOF, K_STATIC, K_STRUCT, K_SWITCH, K_TYPEDEF, K_UNION, K_UNSIGNED,
       K_VOID, K_VOLATILE, K_WHILE, K_ASM, K_INLINE, K_BOOL,
       P_INC = 300, P_DEC, P_ARROW, P_SHL, P_SHR, P_LE, P_GE, P_EQ, P_NE, P_ANDAND, P_OROR, P_ELL, P_HASH2,
       P_ADDA, P_SUBA, P_MULA, P_DIVA, P_MODA, P_ANDA, P_ORA, P_XORA, P_SHLA, P_SHRA };

extern Tok tk;                  /* the current token */
void next(void);
extern int prev_line; extern const char *prev_file; extern bool parsing;
bool peek_is(int p);            /* the token after the current one */
void pp_open(const char *file, bool lib);
extern const char *before;
void pp_reset(void); FILE *open_file(const char *name);
void pp_define(const char *def);
char *bas_to_c(const char *src, const char *file, int *above);     /* bas.c */
bool has_ext(const char *name, const char *ext);
void add_inc(const char *dir);
void inc_library(void);
extern int inc_only_library;
const char *intern(const char *s, int n);

void die(const char *fmt, ...);         /* message at the current token, then stop */
void cwarn(const char *fmt, ...);
void *cmalloc(size_t n);                /* arena, freed for each file */
void *pmalloc(size_t n);                /* permanent */
void *fmalloc(size_t n);                /* trees: freed after each function */
void ffree(void);
void cfree_all(void);

/* ---- types ---- */
enum { TY_VOID, TY_CHAR, TY_SHORT, TY_INT, TY_LL, TY_PTR, TY_ARRAY, TY_FUNC, TY_STRUCT, TY_FLOAT, TY_DOUBLE };
typedef struct Member { const char *name; struct Type *t; int off; struct Member *next; int bits, shift; struct Type *unit; } Member;    /* bits: a bit field, in a whole number of the type unit */
typedef struct Param { const char *name; struct Type *t; struct Param *next; } Param;
typedef struct Type { int k; int32_t size; int align; bool uns; struct Type *base; Member *mem; bool isunion, open, isbool, holdsptr /* intptr_t, uintptr_t */; Param *par; bool vararg, old; const char *tag; } Type;

static inline bool isfl(Type *t) { return t->k == TY_FLOAT || t->k == TY_DOUBLE; }
static inline bool is8(Type *t) { return t->k == TY_LL || t->k == TY_DOUBLE; }
/* ---- the target ---- */
extern int g_cpu;                       /* 0 any 68000, 30 (68020 code), 40 */
extern bool g_fpu, g_usesfp;            /* a 68881/2 or the 68040's own; does the program calculate with fractions? */
/* lib/fp.c and lib/fpconv.c: doubles as bit patterns */
typedef unsigned long long Bits;
Bits _fp_add(Bits a, Bits b); Bits _fp_sub(Bits a, Bits b); Bits _fp_mul(Bits a, Bits b); Bits _fp_div(Bits a, Bits b); int _fp_cmpl(Bits a, Bits b); int _fp_cmpg(Bits a, Bits b);
Bits _fp_ull2d(Bits v); Bits _fp_ll2d(Bits v); Bits _fp_d2ll(Bits a); Bits _fp_s2d(unsigned int s); unsigned int _fp_d2s(Bits a); Bits _fp_atod(const char *s, const char **end);

/* ---- symbols ---- */
enum { S_GLOBAL, S_LOCAL, S_PARAM, S_ENUMC, S_TYPEDEF, S_FUNC };
typedef struct Sym {
    const char *name; const char *lab;  /* assembler name */
    int k; Type *t; int32_t v;          /* offset from a6, or an enum value */
    bool isstatic, defined, addr;       /* addr: its address is taken */
    long use; int reg;                  /* how often used; register number 3-7 d, 10-13 a, 14-19 fp2-fp7, 0 none */
    struct Sym *next, *link;
} Sym;

/* ---- the tree ---- */
enum { N_NUM, N_VAR, N_ADDR, N_DEREF, N_ADD, N_SUB, N_MUL, N_DIV, N_MOD, N_AND, N_OR, N_XOR, N_SHL, N_SHR, N_NEG, N_NOT, N_LNOT,
       N_EQ, N_NE, N_LT, N_LE, N_GT, N_GE, N_LAND, N_LOR, N_COND, N_COMMA, N_ASSIGN, N_OPASSIGN, N_PREINC, N_POSTINC, N_CALL, N_CAST, N_STR,
       /* statements */
       N_EXPR, N_BLOCK, N_IF, N_LOOP, N_DO, N_SWITCH, N_CASE, N_BREAK, N_CONT, N_GOTO, N_LABEL, N_RETURN, N_ASM, N_NOP,
       N_BITS /* a: the number that has them, v: how far up, hi: how many. Never in a finished tree */ };
typedef struct Node {
    int k; Type *t; struct Node *a, *b, *c, *d; int32_t v, hi; Sym *s; int op; int lab; int line; const char *file; const char *str; struct Node *next;
} Node;

/* ---- the parser gives these to the code generator ---- */
extern bool O_debug, O_showc, O_w64; extern int O_forms;       /* O_forms 2: the BASIC file is the only one */
void gen_func(Sym *f, Node *body, Sym *locals, int32_t frame, Node *at, Node *end);
int new_label(void);
int str_label(const char *s, int n);
int str_const(const char *s, int n);       /* 4 or 8 bytes as they are, on an even address */
void compile_file(const char *name, bool lib);

/* ---- output, one chunk per function or variable, so that unused ones can be left out ---- */
typedef struct Chunk { const char *lab; int sect; char *text; size_t n, cap; bool root, live, lib; int file, no; struct Chunk *next, *hnext; } Chunk;
extern Chunk *chunks, *ch;
Chunk *new_chunk(const char *lab, int sect, bool root);
void out(const char *fmt, ...);
extern int g_fileno;
#endif
