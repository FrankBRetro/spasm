/* TOS calls */
#ifndef TOS_H
#define TOS_H
#include <stdint.h>
long Pterm0(void);
long Cconin(void);
long Cconout(int a);
long Crawio(int a);
long Crawcin(void);
long Cnecin(void);
long Cconws(const char *s);
long Cconis(void);
long Dsetdrv(int a);
long Dgetdrv(void);
long Fsetdta(void *dta);
long Super(void *sp);
long Tgetdate(void);
long Tgettime(void);
void *Fgetdta(void);
long Sversion(void);
long Dfree(int32_t *buf, int drive);                                  /* four of them */
long Dcreate(const char *path);
long Ddelete(const char *path);
long Dsetpath(const char *path);
long Fcreate(const char *name, int attr);
long Fopen(const char *name, int mode);
long Fclose(int h);
long Fread(int h, long n, void *buf);
long Fwrite(int h, long n, const void *buf);
long Fdelete(const char *name);
long Fseek(long pos, int h, int how);
long Fattrib(const char *name, int set, int attr);
void *Mxalloc(long n, int mode);
long Dgetpath(char *buf, int drive);
void *Malloc(long n);
long Mfree(void *p);
long Pexec(int mode, const char *name, const char *tail, const char *env);
long Fsfirst(const char *spec, int attr);
long Fsnext(void);
long Frename(int zero, const char *from, const char *to);
long Bconstat(int a);
long Bconin(int a);
long Bconout(int a, int b);
long Setexc(int number, void *vector);
long Kbshift(int a);
void *Physbase(void);
void *Logbase(void);
long Getrez(void);
long Keytbl(void);                              /* where the three tables are that tell which letter a key has: plain, with Shift, with Caps Lock */
long Setscreen(void *log, void *phys, int rez);
long Setpalette(const short *pal);
long Setcolor(int a, int b);
long Random(void);
long Giaccess(int a, int b);
long Dosound(const void *p);
long Vsync(void);
long Supexec(long (*f)(void));
long Blitmode(int a);
long Fdup(int h);
long Fforce(int std, int h);
long Pwaitpid(int pid, int nohang, void *usage);
long Pgetpid(void);
long Fdatime(void *t, int h, int set);
long Ssystem(int mode, long a, long b);
long Cconrs(char *buf);
/* only MiNT and the like have these; elsewhere they return -32 */
long Finstat(int h); long Pkill(int pid, int signal); long Prenice(int pid, int by); long Psetpgrp(int pid, int group); long Psignal(int signal, void (*handler)(long signal)); long Syield(void);          /* background programs: see task.h */
long Dopendir(const char *path, int mode); long Dreaddir(int size, long handle, char *buf); long Dclosedir(long handle);          /* long names: folder_read is easier */
long Fxattr(int link, const char *path, void *attributes); long Dpathconf(const char *path, int what);
/* the clock with 200 a second, for a routine that Supexec calls */
#if defined(__MSDOS__) || defined(__SPRINT64__)
long _ticks200(void);
#define TICKS200 _ticks200()
#define COOKIE_JAR ((int32_t *)0)               /* a PC has none, and a native program cannot see it */
#else
#define TICKS200 (*(volatile int32_t *)0x4ba)
#define COOKIE_JAR (*(int32_t *const *)0x5a0)       /* 0: there is none. Pairs of a name and a value; the name 0 is the end */
#endif
#ifdef __GNUC__                                 /* a long at an address that 4 does not divide */
#pragma pack(push, 2)
#endif
typedef struct { char reserved[21]; char d_attrib; unsigned short d_time, d_date; int32_t d_length; char d_fname[14]; } DTA;
#ifdef __GNUC__
#pragma pack(pop)
#endif
#endif
