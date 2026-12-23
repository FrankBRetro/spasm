#ifndef STDIO_H
#define STDIO_H
#include <stddef.h>
#include <stdarg.h>
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define BUFSIZ 1024
typedef struct FILE { short h, n, pos; char open, mode, eof, err; int back; char buf[BUFSIZ]; } FILE;     /* mode: 0 idle, 1 reading, 2 writing */
extern FILE _stdin, _stdout, _stderr;
#define stdin (&_stdin)
#define stdout (&_stdout)
#define stderr (&_stderr)
FILE *fopen(const char *name, const char *mode); int fclose(FILE *f); size_t fread(void *p, size_t size, size_t n, FILE *f); size_t fwrite(const void *p, size_t size, size_t n, FILE *f);
int fgetc(FILE *f); int fputc(int c, FILE *f); int getc(FILE *f); int putc(int c, FILE *f); int ungetc(int c, FILE *f); char *fgets(char *s, int n, FILE *f); int fputs(const char *s, FILE *f); int puts(const char *s); int putchar(int c); int getchar(void);
int printf(const char *fmt, ...); int fprintf(FILE *f, const char *fmt, ...); int sprintf(char *s, const char *fmt, ...); int snprintf(char *s, size_t n, const char *fmt, ...);
int vsnprintf(char *s, size_t n, const char *fmt, va_list ap); int vprintf(const char *fmt, va_list ap); int vfprintf(FILE *f, const char *fmt, va_list ap);
int fseek(FILE *f, long off, int how); long ftell(FILE *f); void rewind(FILE *f); int feof(FILE *f); int ferror(FILE *f); int fflush(FILE *f); int remove(const char *name); int rename(const char *from, const char *to); void perror(const char *s);
#endif
