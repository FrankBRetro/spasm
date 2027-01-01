/* STREX ports: the PC has no REXX master of ours, so strex_open says that there is none, and the rest does nothing.
 * Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE. */
#include <strex.h>
int strex_open(const char *base, STREX_HANDLER own) { (void)base; (void)own; return 0; }
const char *strex_name(void) { return ""; }
void strex_result(const char *s) { (void)s; }
long strex_fail(const char *why) { (void)why; return STREX_FAILED; }
void strex_later(void (*f)(char *arg), const char *arg) { (void)f; (void)arg; }
void *strex_hold(void) { return NULL; }
void strex_answer(void *held, long rc, const char *result) { (void)held; (void)rc; (void)result; }
int strex_ask(const char *program, const char *command, char **result) { (void)program; (void)command; if (result) *result = NULL; return -1; }
/* and what only MultiTOS or a GEM desktop of our own needs */
long Finstat(int h) { (void)h; return -32; }
long Pkill(int pid, int signal) { (void)pid; (void)signal; return -32; }
long Prenice(int pid, int by) { (void)pid; (void)by; return -32; }
long Psetpgrp(int pid, int group) { (void)pid; (void)group; return -32; }
long Psignal(int signal, void (*handler)(long signal)) { (void)signal; (void)handler; return -32; }
long Syield(void) { return -32; }
long Dopendir(const char *path, int mode) { (void)path; (void)mode; return -32; }
long Dreaddir(int size, long handle, char *buf) { (void)size; (void)handle; (void)buf; return -32; }
long Dclosedir(long handle) { (void)handle; return -32; }
long Fxattr(int link, const char *path, void *attributes) { (void)link; (void)path; (void)attributes; return -32; }
long Dpathconf(const char *path, int what) { (void)path; (void)what; return -32; }
long Pgetpid(void) { return -32; }
long Pwaitpid(int pid, int nohang, void *usage) { (void)pid; (void)nohang; (void)usage; return -32; }
void _desk_glue(void) { }
int _fine_part(const void *l, int part, int x, int y, int w, int h, int state) { (void)l; (void)part; (void)x; (void)y; (void)w; (void)h; (void)state; return 0; }     /* looks.c: shapes, which only SpriNTtoMac has */
long Keytbl(void) { return 0; }                 /* keys.c knows a keyboard by itself */
long Getrez(void) { return 2; }
