#ifndef SETJMP_H
#define SETJMP_H
typedef long jmp_buf[32];
int setjmp(jmp_buf b); void longjmp(jmp_buf b, int value);
#endif
