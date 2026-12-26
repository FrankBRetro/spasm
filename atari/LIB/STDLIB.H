#ifndef STDLIB_H
#define STDLIB_H
#include <stddef.h>
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX 32767
void *malloc(size_t n); void free(void *p); void *calloc(size_t n, size_t size); void *realloc(void *p, size_t n); void exit(int code);
int atoi(const char *s); long atol(const char *s); long strtol(const char *s, char **end, int base); unsigned long strtoul(const char *s, char **end, int base); unsigned long long strtoull(const char *s, char **end, int base); int abs(int n); double atof(const char *s); double strtod(const char *s, char **end); long labs(long n); int rand(void); void srand(unsigned seed);
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *)); char *getenv(const char *name);          /* a variable of the environment, or NULL */
void *bsearch(const void *key, const void *base, size_t n, size_t size, int (*cmp)(const void *, const void *));
/* for threads (work.c): called with 1 before and 0 after what they share, if it is set. _debugged: the program has the debugger in it */
extern void (*_lib_lock)(int on); extern short _debugged;
#endif
