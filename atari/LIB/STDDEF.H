#ifndef STDDEF_H
#define STDDEF_H
#define NULL ((void *)0)
typedef unsigned long size_t;
typedef long ptrdiff_t;
#define offsetof(t, m) ((size_t)&((t *)0)->m)
#endif
