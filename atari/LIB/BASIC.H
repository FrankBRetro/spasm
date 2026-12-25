/* what BASIC programs are made of: cc/bas.c turns them into C that uses this */
#ifndef BASIC_H
#define BASIC_H
#include <stdlib.h>
#include <math.h>
/* text: a pointer to the characters, with their number in front; NULL is empty. There is always a 0 behind them for C */
typedef struct b_block { struct b_block *next; int cap, len; } b_block;
#define b_blk(s) ((b_block *)(s) - 1)
#define b_len(s) b_length(s)
typedef struct { int n, dims, text; int d[4]; void *p; int one; } b_array;        /* one: n, or 0 if it has more than one index */
extern void *b_mark; extern int b_line; extern const char *const b_file; extern const int b_filetab; extern void (*const b_say)(const char *text);        /* b_say: how a program with forms shows an error */
void b_error(const char *text); void b_end(void); void b_free(void *mark); int b_cond(void *mark, int c);
void b_set(char **v, char *s); void b_copy(char **v, const char *s); void b_drop(char **v); char *b_ret(void *mark, char *s); char *b_new(const char *c); int b_length(const char *s);
char *b_cat(const char *a, const char *b); int b_cmp(const char *a, const char *b); int b_differ(const char *a, const char *b); int b_midcmp(const char *s, int from, int n, const char *t); char *b_left(const char *s, int n); char *b_right(const char *s, int n); char *b_mid(const char *s, int from, int n); char *b_chr(int c); int b_asc(const char *s);
char *b_upper(const char *s); char *b_lower(const char *s); char *b_trim(const char *s); char *b_space(int n); char *b_string(int n, const char *s); char *b_mirror(const char *s); int b_instr(const char *s, const char *t, int from); int b_rinstr(const char *s, const char *t);
char *b_hex(int v, int w); char *b_bin(int v, int w); char *b_oct(int v, int w); char *b_str(int v, int w); char *b_strd(double v, int w, int d); double b_val(const char *s); int b_vali(const char *s);
void b_dim(b_array *a, int size, int text, int dims, int x, int y, int z, int w); void b_erase(b_array *a); void b_insert(b_array *a, int size, int i); void b_delete(b_array *a, int size, int i); int b_at1(b_array *a, int i); int b_at(b_array *a, int dims, int x, int y, int z, int w);
int b_nz(int v); double b_nzd(double v); double b_pow(double a, double b); double b_sqr(double x); double b_log(double x); double b_log10(double x); double b_frac(double x); double b_deg(double x); double b_rad(double x); double b_round(double x, int d); int b_cint(double x);
int b_sgn(int v); int b_sgnd(double v); int b_max(int a, int b); int b_min(int a, int b); double b_maxd(double a, double b); double b_mind(double a, double b); int b_even(int v); int b_odd(int v);
unsigned b_step(void); int b_random(int n); double b_rnd(void); void b_randomize(int seed); int b_timer(void); int b_fre(void); char *b_time(void); char *b_date(void);
void b_ps(int f, const char *s); void b_pi(int f, int v); void b_pd(int f, double v); void b_nl(int f); void b_tab(int f, int col); void b_at_xy(int x, int y); void b_using(int f, const char *pat, double v);
void b_ask(int f); char *b_field(int f); char *b_line_in(int f); char *b_inkey(void); int b_inp(int dev); char *b_keys(int n); void b_pause(int n);
char *b_readfile(const char *path); void b_writefile(const char *path, const char *s); char *b_setting(const char *name, const char *otherwise); void b_setset(const char *name, const char *v);
void b_open(const char *mode, int n, const char *name); void b_close(int n); int b_eof(int n); int b_lof(int n); int b_exist(const char *name); void b_kill(const char *name);
extern int b_next; const char *b_read(const char *const *data);
#endif
