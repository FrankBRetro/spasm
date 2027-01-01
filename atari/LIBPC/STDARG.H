/* Every argument is a long on the stack, or more of them; a small one is at the beginning of its long, as a PC has the low part first. */
#ifndef STDARG_H
#define STDARG_H
typedef char *va_list;
#define va_start(ap, last) ((ap) = (char *)&(last) + ((sizeof(last) + 3) & ~3))
#define va_arg(ap, t) (*(t *)(((ap) += (sizeof(t) + 3) & ~3) - ((sizeof(t) + 3) & ~3)))
#define va_copy(a, b) ((a) = (b))
#define va_end(ap) ((void)0)
#endif
