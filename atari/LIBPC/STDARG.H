/* Every argument is a long on the stack, or more of them; a small one is at the beginning of its long, as a PC has the low part first.
 * With 64 bits every argument has 8 bytes. */
#ifndef STDARG_H
#define STDARG_H
typedef char *va_list;
#ifdef __X64__
#define _ARG(t) ((sizeof(t) + 7) & ~7)
#else
#define _ARG(t) ((sizeof(t) + 3) & ~3)
#endif
#define va_start(ap, last) ((ap) = (char *)&(last) + _ARG(last))
#define va_arg(ap, t) (*(t *)(((ap) += _ARG(t)) - _ARG(t)))
#define va_copy(a, b) ((a) = (b))
#define va_end(ap) ((void)0)
#endif
