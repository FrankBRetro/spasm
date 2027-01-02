/* Addresses that other programs see: in messages, and in memory that we share with them. Copyright (c) 2027 Francis C Bullen. MIT licence.
 * They always have 32 bits. In a native program (see ../docs/NATIVE.md) our own pointers have 64, and what is in the machine's memory has
 * its highest byte first, so there the functions of SpriNTtoMac's sprint64.h turn them round. Everywhere else these here are nothing at all.
 * Such an address is only good for memory from Malloc and Mxalloc. */
#ifndef ADDR_H
#define ADDR_H
#include <stdint.h>
#ifdef __SPRINT64__
uint32_t nv_addr(const void *p);
void *nv_ptr(uint32_t address);
int nv_word(const void *p);
int32_t nv_long(const void *p);
void nv_set_word(void *p, int v);
void nv_set_long(void *p, int32_t v);
#define ADDR_OF(p) nv_addr(p)
#define PTR_AT(a) nv_ptr(a)
#define GET_W(x) nv_word(&(x))                  /* a short, and a long with 32 bits, in shared memory */
#define GET_L(x) nv_long(&(x))
#define SET_W(x, v) nv_set_word(&(x), (int)(v))
#define SET_L(x, v) nv_set_long(&(x), (int32_t)(v))
/* a name in the words of a message, n letters, an even number */
static inline void _words_of(short *w, const char *s, int n)
{
    int i, end = 0;
    for (i = 0; i < n; i++)
    {
        int c = end ? 0 : s[i] & 255;
        end = !c;
        w[i / 2] = (short)(i & 1 ? w[i / 2] | c : c << 8);
    }
}
static inline int _words_differ(const short *w, const char *s, int n)
{
    int i;
    for (i = 0; i < n; i++)
    {
        int c = w[i / 2] >> (i & 1 ? 0 : 8) & 255;
        if (c != (s[i] & 255))
        {
            return 1;
        }
        if (!c)
        {
            break;
        }
    }
    return 0;
}
#else
#define ADDR_OF(p) ((uint32_t)(uintptr_t)(p))
#define PTR_AT(a) ((void *)(uintptr_t)(uint32_t)(a))
#define GET_W(x) (x)
#define GET_L(x) (x)
#define SET_W(x, v) ((x) = (v))
#define SET_L(x, v) ((x) = (v))
#define _words_of(w, s, n) strncpy((char *)(w), s, n)
#define _words_differ(w, s, n) strncmp((const char *)(w), s, n)
#endif
#define ADDR_HIGH(p) ((short)(ADDR_OF(p) >> 16))
#define ADDR_LOW(p) ((short)ADDR_OF(p))
#define PTR_IN(high, low) PTR_AT((uint32_t)(unsigned short)(high) << 16 | (unsigned short)(low))
#endif
