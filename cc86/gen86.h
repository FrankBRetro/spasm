/* spcc86: what the code generators for 16 and 32 bits share. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE. */
#ifndef GEN86_H
#define GEN86_H
#include "../cc/cc.h"
#define OPL 220                                 /* the longest operand */
extern int g_bits, g_x87;                       /* 16, 32 or 64; 1: a 387 calculates */
extern Sym *g_fn; extern int g_ret;             /* the function, and the label at its end */
/* an address: registers, a label, a number, and at most one part that has to be worked out first */
typedef struct
{
    const char *base, *idx;
    const char *lab;
    char labb[24];
    int scale, hscale;
    int32_t off;
    Node *hole;                                 /* this times hscale goes into a register */
    Sym *local;                                 /* 16 bits: in the stack segment */
} Ad;
typedef struct                                  /* what differs between the two */
{
    void (*gen)(Node *n, bool need);
    void (*jump)(Node *n, int lab, bool sense);
    void (*gswitch)(Node *n);
    void (*ret)(Node *n);                       /* the value of a return statement to where the caller wants it */
    void (*clear)(Sym *s);                      /* a local array or structure to zeros */
} Target;
void gen_stmt(const Target *t, Node *n);
void gen_count(Node *n, long w);
bool gen_mentions(Node *n, const Sym *s);
bool gen_effects(Node *n);                      /* does it change anything, or call? */
int log2of(int32_t v);
bool isst(Type *t);
void gen_func16(Sym *f, Node *body, Sym *locals, int32_t frame, Node *at, Node *end);
void gen_func64(Sym *f, Node *body, Sym *locals, int32_t frame, Node *at, Node *end);
#endif
