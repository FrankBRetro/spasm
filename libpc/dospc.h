/* What the library for PCs uses below DOS and GEM. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE. */
#ifndef DOSPC_H
#define DOSPC_H
#include <stdint.h>
typedef struct                                  /* registers for an interrupt in real mode, as DPMI has them */
{
    uint32_t di, si, bp, zero, bx, dx, cx, ax;
    unsigned short flags, es, ds, fs, gs, ip, cs, sp, ss, pad;
} DOSREGS;
void _dos_int(int number, DOSREGS *r);
void _dos_put(long linear, const void *from, long n);
void _dos_get(long linear, void *to, long n);
extern long _dos_seg, _dos_at, _dos_len, _psp;  /* the memory below 1 MB that DOS and GEM can see: segment, linear address, bytes */
#define DOS_BUF 16384                           /* of it: what is passed in one call. The rest is for what stays */
long _dos_call(int ax, int bx, int cx, int dx, int ds);         /* INT 21. What is in AX, or a negative number as GEMDOS has them */
extern DOSREGS _dos_r;                          /* its registers afterwards */
int _own_path(char *p);                         /* the program's own folder, with a \ at the end; room for 130. 0: DOS does not say */
long _dpmi_get(long n);
void _dpmi_free(long at);
long _dpmi_most(void);
long _dos_keep(const void *from, long n);       /* a copy below 1 MB, which stays: its linear address, or 0 */
void _dos_drop(long at);
#endif
