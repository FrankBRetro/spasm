/* Numbers that belong to the system or to a file of an Atari: 32 bits, the highest byte first. On an Atari that is what a long is, and nothing of this
 * does anything. A program in the Mac's own code (SpriNTtoMac) has longs with 64 bits and its lowest byte first, and its addresses are not the system's.
 * Copyright (c) 2027 Francis C Bullen. MIT licence.
 *
 *     NUM32 *n = Mxalloc(...);                 what another program or the system reads
 *     n[0] = BIG32(v);   v = BIG32(n[0]);      BIG16 is the same for a short
 *     n[1] = BIG32(SYSTEM_ADDRESS(p));         p is from Malloc or Mxalloc */
#ifndef BIG_H
#define BIG_H
#ifdef __LP64__
typedef int NUM32;
unsigned int nv_addr(const void *p);
#define BIG32(v) ((NUM32)__builtin_bswap32((unsigned int)(v)))
#define BIG16(v) ((short)__builtin_bswap16((unsigned short)(v)))
#define SYSTEM_ADDRESS(p) nv_addr(p)
#else
typedef long NUM32;
#define BIG32(v) (v)
#define BIG16(v) (v)
#define SYSTEM_ADDRESS(p) ((long)(p))
#endif
#endif
