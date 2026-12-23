/* Every argument is a long on the stack; small ones sit at its end, so &last + sizeof last is the next one. */
#ifndef STDARG_H
#define STDARG_H
typedef char *va_list;
#define va_start(ap, last) ((ap) = (char *)&(last) + sizeof(last))
#define va_arg(ap, t) (*(t *)(((ap) += (sizeof(t) + 3) & ~3) - sizeof(t)))
#define va_copy(a, b) ((a) = (b))
#define va_end(ap) ((void)0)
#endif
