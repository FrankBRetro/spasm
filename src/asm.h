#ifndef ASM_H
#define ASM_H
#include <stdio.h>
void asm_init(void);
void add_incdir(const char *d);
void add_define(const char *s);
bool assemble(const char *name);
void write_listing(FILE *f);
void forget_sources(void);
void write_dbg(FILE *f);
void write_deps(FILE *f);
void flush_messages(void);
int warn_count(void);
void clear_stmt(void);
const char *g_file(void);
int g_line(void);
#endif
