/* the library of BASIC programs. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <basic.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <tos.h>

int b_line, b_next; void *b_mark;               /* the newest temporary text */
static FILE *b_files[100]; static int b_col[2];

void b_end(void) { int i; for (i = 1; i < 100; i++) if (b_files[i]) { fclose(b_files[i]); b_files[i] = NULL; } fflush(stdout); }
void b_error(const char *text) { char t[300]; if (b_say) { snprintf(t, sizeof t, "Error in line %d of %s: %s", b_line, b_file, text ? text : "?"); b_say(t); b_end(); exit(1); } fflush(stdout); printf("\nError in line %d of %s: %s\n", b_line, b_file, text ? text : "?"); b_end(); exit(1); }

/* ---- text ---- */
static char *b_make(int n) {                    /* a new temporary one */
    b_block *b = malloc(sizeof *b + (size_t)n + 1); if (!b) b_error("there is no memory left");
    b->cap = n + 1; b->len = n; b->next = b_mark; b_mark = b; ((char *)(b + 1))[n] = 0; return (char *)(b + 1);
}
int b_length(const char *s) { return s ? b_blk(s)->len : 0; }
void b_free(void *mark) { while (b_mark && b_mark != mark) { b_block *b = b_mark; b_mark = b->next; free(b); } }
int b_cond(void *mark, int c) { b_free(mark); return c; }
char *b_new(const char *c) { int n = (int)strlen(c); char *s = b_make(n); memcpy(s, c, (size_t)n); return s; }
void b_drop(char **v) { if (*v) free(b_blk(*v)); *v = NULL; }
void b_copy(char **v, const char *s) {
    int n = b_length(s); b_block *b;
    if (!*v || b_blk(*v)->cap <= n) {
        if (!n) return;
        b = malloc(sizeof *b + (size_t)n + 1); if (!b) b_error("there is no memory left");
        b->next = NULL; b->cap = n + 1; memcpy(b + 1, s, (size_t)n); b_drop(v); *v = (char *)(b + 1);
    } else if (n) memmove(*v, s, (size_t)n);
    b_blk(*v)->len = n; (*v)[n] = 0;
}
void b_set(char **v, char *s) {                 /* a temporary one is taken over instead of copied */
    if (s && b_mark == b_blk(s)) { b_mark = b_blk(s)->next; b_drop(v); *v = s; } else b_copy(v, s);
}
char *b_ret(void *mark, char *s) { b_free(mark); if (s) { b_blk(s)->next = b_mark; b_mark = b_blk(s); } return s; }
char *b_cat(const char *a, const char *b) { int n = b_length(a), m = b_length(b); char *s = b_make(n + m); memcpy(s, a, (size_t)n); memcpy(s + n, b, (size_t)m); return s; }
int b_cmp(const char *a, const char *b) { int n = b_length(a), m = b_length(b), r = n && m ? memcmp(a, b, (size_t)(n < m ? n : m)) : 0; return r ? r : n - m; }
/* for = and <>: 0 if they are the same */
int b_differ(const char *a, const char *b) { int n = b_length(a); if (n != b_length(b)) return 1; return n ? memcmp(a, b, (size_t)n) : 0; }
/* the same for MID$(s,from,n) and t */
int b_midcmp(const char *s, int from, int n, const char *t)
{
    int l = b_length(s), m = b_length(t);
    if (--from < 0) from = 0;
    l -= from; if (l < 0) l = 0;
    if (n < -1) n = 0;
    if (n >= 0 && l > n) l = n;
    if (l != m) return 1;
    return l == 1 ? s[from] != *t : l ? memcmp(s + from, t, (size_t)l) : 0;
}
/* bas.s: the first c from p on, or end; n letters with those from first to last changed between capital and small */
extern const char *b_scan(const char *p, const char *end, int c); extern void b_case(char *to, const char *from, int n, int first, int last);
static char *b_part(const char *s, int from, int n) { int l = b_length(s); char *r; if (from < 0) from = 0; if (from > l) from = l; if (n < 0) n = 0; if (n > l - from) n = l - from; r = b_make(n); memcpy(r, s + from, (size_t)n); return r; }
char *b_left(const char *s, int n) { return b_part(s, 0, n == -1 ? 1 : n); }
char *b_right(const char *s, int n) { int l = b_length(s); if (n == -1) n = 1; if (n < 0) n = 0; if (n > l) n = l; return b_part(s, l - n, n); }
char *b_mid(const char *s, int from, int n) { return b_part(s, from - 1, n == -1 ? 0x7fffffff : n); }
char *b_chr(int c) { char *s = b_make(1); *s = (char)c; return s; }
int b_asc(const char *s) { return b_length(s) ? (unsigned char)*s : 0; }
char *b_upper(const char *s) { int n = b_length(s); char *r = b_make(n); if (n) b_case(r, s, n, 'a', 'z'); return r; }
char *b_lower(const char *s) { int n = b_length(s); char *r = b_make(n); if (n) b_case(r, s, n, 'A', 'Z'); return r; }
char *b_trim(const char *s) { int a = 0, n = b_length(s); while (a < n && s[a] == ' ') a++; while (n > a && s[n-1] == ' ') n--; return b_part(s, a, n - a); }
char *b_space(int n) { char *r = b_make(n < 0 ? 0 : n); if (n > 0) memset(r, ' ', (size_t)n); return r; }
char *b_string(int n, const char *s) { int i, l = b_length(s); char *r; if (n < 0) n = 0; r = b_make(n * l); for (i = 0; i < n; i++) memcpy(r + i * l, s, (size_t)l); return r; }
char *b_mirror(const char *s) { int i, n = b_length(s); char *r = b_make(n); for (i = 0; i < n; i++) r[i] = s[n-1-i]; return r; }
int b_instr(const char *s, const char *t, int from)
{
    int n = b_length(s), m = b_length(t); const char *p, *end;
    if (from < 1) from = 1;
    if (!m || from > n - m + 1) return 0;
    end = s + n - m + 1;                        /* it can begin before here */
    for (p = s + from - 1; (p = b_scan(p, end, *t)) < end; p++) if (m == 1 || !memcmp(p + 1, t + 1, (size_t)(m - 1))) return (int)(p - s) + 1;
    return 0;
}
int b_rinstr(const char *s, const char *t) { int n = b_length(s), m = b_length(t), i; if (!m) return 0; for (i = n - m; i >= 0; i--) if (s[i] == *t && !memcmp(s + i, t, (size_t)m)) return i + 1; return 0; }
static char *b_bits(int v, int w, int shift) { char t[34]; int k = 33; unsigned u = (unsigned)v; t[33] = 0; if (w > 32) w = 32; do { t[--k] = "0123456789ABCDEF"[u & ((1u << shift) - 1)]; u >>= shift; } while (u || 33 - k < w); return b_new(w > 0 && 33 - k > w ? t + 33 - w : t + k); }
char *b_hex(int v, int w) { return b_bits(v, w, 4); }
char *b_bin(int v, int w) { return b_bits(v, w, 1); }
char *b_oct(int v, int w) { return b_bits(v, w, 3); }
static char *b_wide(char *s, int w) { int n = (int)strlen(s); char *r; if (w <= n) return b_new(s); r = b_make(w); memset(r, ' ', (size_t)(w - n)); memcpy(r + w - n, s, (size_t)n); return r; }
char *b_str(int v, int w) { char t[16]; sprintf(t, "%d", v); return b_wide(t, w); }
static void b_num(char *t, double v) { char *e; sprintf(t, "%.13G", v); if ((e = strchr(t, 'E')) != NULL) { char *q = e + 2; while (*q == '0' && q[1]) memmove(q, q + 1, strlen(q)); } }
char *b_strd(double v, int w, int d) { char t[400]; if (d < 0) b_num(t, v); else snprintf(t, sizeof t, "%.*f", d > 30 ? 30 : d, v); return b_wide(t, w > 300 ? 300 : w); }
int b_vali(const char *s) {
    if (!s) return 0; while (*s == ' ') s++;
    if (*s == '%') return (int)strtoul(s + 1, NULL, 2); if (*s == '$') return (int)strtoul(s + 1, NULL, 16);
    if (*s == '&') { int c = tolower((unsigned char)s[1]); return c == 'x' ? (int)strtoul(s + 2, NULL, 2) : c == 'o' ? (int)strtoul(s + 2, NULL, 8) : (int)strtoul(s + (c == 'h' ? 2 : 1), NULL, 16); }
    return atoi(s);
}

/* ---- arrays: DIM a(10) has the elements 0 to 10 ---- */
void b_erase(b_array *a) { int i; if (a->text) for (i = 0; i < a->n; i++) b_drop((char **)a->p + i); free(a->p); a->p = NULL; a->n = a->one = a->dims = 0; }
void b_dim(b_array *a, int size, int text, int dims, int x, int y, int z, int w) {
    int i, n = 1; if (a->p) b_error("DIM: this array is there already (ERASE it first)");
    a->d[0] = x + 1; a->d[1] = y + 1; a->d[2] = z + 1; a->d[3] = w + 1;
    for (i = 0; i < 4; i++) { if (a->d[i] < 1) b_error("DIM: the size is below zero"); if (n > 0x7ffffff / a->d[i]) b_error("DIM: there is no memory for this"); n *= a->d[i]; }
    a->p = calloc((size_t)n, (size_t)size); if (!a->p) b_error("DIM: there is no memory for this"); a->n = n; a->text = text; a->dims = dims; a->one = dims == 1 ? n : 0;
}
static void b_range(b_array *a, int k, int i) { char t[100]; if (!a->p) b_error("the array has no size yet: DIM must come first"); sprintf(t, "the index %d is outside the array (0 to %d)", i, a->d[k] - 1); b_error(t); }
int b_at1(b_array *a, int i) { if ((unsigned)i >= (unsigned)a->n || a->dims != 1) { if (a->dims > 1) b_error("this array has more than one index"); b_range(a, 0, i); } return i; }
int b_at(b_array *a, int dims, int x, int y, int z, int w) {
    if (!a->p) b_range(a, 0, x); if (dims != a->dims) b_error("the array has another number of indexes");
    if ((unsigned)x >= (unsigned)a->d[0]) b_range(a, 0, x); if ((unsigned)y >= (unsigned)a->d[1]) b_range(a, 1, y); if ((unsigned)z >= (unsigned)a->d[2]) b_range(a, 2, z); if ((unsigned)w >= (unsigned)a->d[3]) b_range(a, 3, w);
    return ((x * a->d[1] + y) * a->d[2] + z) * a->d[3] + w;
}

/* INSERT and DELETE: the elements from i on move one up, and the last is lost; or one down, and the last is empty */
void b_insert(b_array *a, int size, int i)
{
    char *p; b_at1(a, i); p = (char *)a->p + i * size;
    if (a->text) b_drop((char **)a->p + a->n - 1);
    memmove(p + size, p, (size_t)(a->n - 1 - i) * size); memset(p, 0, (size_t)size);
}
void b_delete(b_array *a, int size, int i)
{
    char *p; b_at1(a, i); p = (char *)a->p + i * size;
    if (a->text) b_drop((char **)p);
    memmove(p, p + size, (size_t)(a->n - 1 - i) * size); memset((char *)a->p + (a->n - 1) * size, 0, (size_t)size);
}

/* ---- numbers ---- */
int b_nz(int v) { if (!v) b_error("division by zero"); return v; }
int b_sgn(int v) { return (v > 0) - (v < 0); }
int b_sgnd(double v) { return (v > 0) - (v < 0); }
int b_max(int a, int b) { return a > b ? a : b; }
int b_min(int a, int b) { return a < b ? a : b; }
int b_even(int v) { return v & 1 ? 0 : -1; }
int b_odd(int v) { return -(v & 1); }
static unsigned b_seed;                         /* 0: not chosen yet */
unsigned b_step(void) { if (!b_seed) b_randomize(0); b_seed ^= b_seed << 13; b_seed ^= b_seed >> 17; b_seed ^= b_seed << 5; return b_seed; }
void b_randomize(int seed) { b_seed = seed ? (unsigned)seed * 2654435761u : (unsigned)Random() * 256u + 1; if (!b_seed) b_seed = 1; }
int b_random(int n) { return n < 1 ? 0 : (int)(b_step() % (unsigned)n); }
static long b_ticks(void) { return *(volatile long *)0x4ba; }
int b_timer(void) { return (int)Supexec(b_ticks); }
int b_fre(void) { return (int)(long)Malloc(-1); }
char *b_time(void) { int t = (int)Tgettime(); char s[12]; sprintf(s, "%02d:%02d:%02d", t >> 11 & 31, t >> 5 & 63, (t & 31) * 2); return b_new(s); }
char *b_date(void) { int d = (int)Tgetdate(); char s[16]; sprintf(s, "%02d.%02d.%04d", d & 31, d >> 5 & 15, (d >> 9 & 127) + 1980); return b_new(s); }

/* ---- screen, keyboard and files ---- */
static FILE *b_chan(int n) { if (!n) return stdout; if (n < 1 || n > 99) b_error("files have the numbers 1 to 99"); if (!b_files[n]) b_error("this file is not open"); return b_files[n]; }
void b_ps(int f, const char *s) { int i, n = b_length(s), *c = &b_col[f != 0]; if (!n) return; if (fwrite(s, 1, (size_t)n, b_chan(f)) != (size_t)n && f) b_error("the disk is full"); if (f && !b_filetab) return; for (i = 0; i < n; i++) *c = s[i] == '\n' || s[i] == '\r' ? 0 : *c + 1; }
static void b_pc(int f, const char *t) { b_col[f != 0] += (int)strlen(t); fputs(t, b_chan(f)); }
void b_pi(int f, int v) { char t[16]; sprintf(t, "%d", v); b_pc(f, t); }
void b_pd(int f, double v) { char t[40]; b_num(t, v); b_pc(f, t); }
void b_nl(int f) { fputs(f ? "\r\n" : "\n", b_chan(f)); b_col[f != 0] = 0; if (!f) fflush(stdout); }
void b_tab(int f, int col) { int c = b_col[f != 0]; if (f && !col) { b_pc(f, ","); return; } col = col ? col - 1 : (c / 16 + 1) * 16; while (c < col) { fputc(' ', b_chan(f)); c++; } b_col[f != 0] = c; }
void b_at_xy(int x, int y) { if (x < 1) x = 1; if (y < 1) y = 1; printf("\033Y%c%c", 31 + y, 31 + x); b_col[0] = x - 1; }
/* PRINT USING "###.##": digits before and after the point; what stands around them is printed as it is */
void b_using(int f, const char *pat, double v) {
    int a = 0, w = 0, d = 0, e, n = b_length(pat); char t[400], *s; while (a < n && pat[a] != '#') a++;
    for (e = a; e < n && pat[e] == '#'; e++) w++; if (e < n && pat[e] == '.') { e++; w++; while (e < n && pat[e] == '#') { e++; w++; d++; } }
    b_ps(f, b_part(pat, 0, a)); if (w) { snprintf(t, sizeof t, "%*.*f", w, d, v); s = t; if ((int)strlen(s) > w) { memset(t, '*', (size_t)w); t[w] = 0; } b_pc(f, s); } b_ps(f, b_part(pat, e, n));
}
static char b_buf[256]; static int b_pos, b_have, b_from;        /* the line that INPUT takes apart */
char *b_line_in(int f) {
    char t[256]; int n; char *r = NULL; FILE *h = f ? b_chan(f) : stdin; if (!f) fflush(stdout);
    for (;;) {
        if (!fgets(t, sizeof t, h)) { if (f && !r) b_error("the file ends here"); break; }
        n = (int)strlen(t); if (n && t[n-1] == '\n') { t[--n] = 0; if (n && t[n-1] == '\r') t[--n] = 0; r = r ? b_cat(r, b_new(t)) : b_new(t); break; }
        r = r ? b_cat(r, b_new(t)) : b_new(t);
    }
    if (!f) b_col[0] = 0; return r ? r : b_new("");
}
void b_ask(int f) { (void)f; b_have = 0; }
char *b_field(int f) {                          /* up to the next comma, or a "text with commas" */
    int a, e; char *r;
    if (!b_have || b_from != f) { char *l; if (b_have && !f) b_ps(0, b_new("? ")); l = b_line_in(f); a = b_length(l); if (a > 255) a = 255; memcpy(b_buf, l, (size_t)a); b_buf[a] = 0; b_pos = 0; b_have = 1; b_from = f; }
    while (b_buf[b_pos] == ' ') b_pos++;
    if (b_buf[b_pos] == '"') { a = ++b_pos; while (b_buf[b_pos] && b_buf[b_pos] != '"') b_pos++; e = b_pos; if (b_buf[b_pos]) b_pos++; while (b_buf[b_pos] && b_buf[b_pos] != ',') b_pos++; }
    else { a = b_pos; while (b_buf[b_pos] && b_buf[b_pos] != ',') b_pos++; e = b_pos; }
    r = b_make(e - a); memcpy(r, b_buf + a, (size_t)(e - a)); if (b_buf[b_pos]) b_pos++; else b_have = 0; return r;
}
char *b_inkey(void) { long k; fflush(stdout); if (!Bconstat(2)) return b_new(""); k = Bconin(2); if (k & 255) return b_chr((int)k); { char *s = b_make(2); s[0] = 0; s[1] = (char)(k >> 16); return s; } }
int b_inp(int dev) { fflush(stdout); return (int)(Bconin(dev) & 255); }
char *b_keys(int n) { char *s; int i; fflush(stdout); if (n < 0) n = 0; s = b_make(n); for (i = 0; i < n; i++) s[i] = (char)Crawcin(); return s; }
void b_pause(int n) { long t = b_timer() + n * 4L; fflush(stdout); while (b_timer() - t < 0) ; }
void b_open(const char *mode, int n, const char *name) {
    int m = toupper(b_asc(mode)); char t[200]; if (n < 1 || n > 99) b_error("files have the numbers 1 to 99"); if (b_files[n]) b_error("a file with this number is open already");
    if (m != 'I' && m != 'O' && m != 'A' && m != 'U') b_error("OPEN: the access is \"I\" (read), \"O\" (write), \"A\" (add) or \"U\" (both)");
    b_files[n] = fopen(name ? name : "", m == 'I' ? "rb" : m == 'O' ? "wb" : m == 'A' ? "ab" : "r+b");
    if (!b_files[n]) { snprintf(t, sizeof t, m == 'O' || m == 'A' ? "can't write the file %s" : "there is no file %s", name ? name : "(no name)"); b_error(t); }
}
void b_close(int n) { if (n < 0) { for (n = 1; n < 100; n++) if (b_files[n]) b_close(n); return; } if (fclose(b_chan(n))) { b_files[n] = NULL; b_error("the disk is full"); } b_files[n] = NULL; }
int b_eof(int n) { FILE *f = b_chan(n); int c; if (b_have && b_from == n) return 0; c = fgetc(f); if (c == EOF) return -1; ungetc(c, f); return 0; }
int b_lof(int n) { FILE *f = b_chan(n); long at = ftell(f), l; fseek(f, 0, SEEK_END); l = ftell(f); fseek(f, at, SEEK_SET); return (int)l; }
int b_exist(const char *name) { FILE *f = fopen(name ? name : "", "rb"); if (!f) return 0; fclose(f); return -1; }
void b_kill(const char *name) { if (!name || remove(name)) b_error("KILL: this file can't be deleted"); }
const char *b_read(const char *const *data) { if (b_next < 0 || !data[b_next]) b_error("READ: there is no DATA left"); return data[b_next++]; }
