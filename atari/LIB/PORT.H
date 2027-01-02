/* For C sources that were written for gcc with gemlib and MiNTLib: the same calls with the parameters they have there. Copyright (c) 2026
 * Francis C Bullen. MIT licence.
 *
 * Nothing in the old source has to be changed. Put a file like this into the project, and not the old one:
 *
 *     #include <port.h>
 *     #include "../tests.c"
 *
 * In that file GEM means gemlib: wind_create(kind, x, y, w, h), vr_recfl(handle, four numbers), object specs that are a union... In all other files of
 * the project it is what GEM.H here says, and both can share the program's windows and its workstation. What is not here gives an error at link time. */
#ifndef PORT_H
#define PORT_H
#include <portdefs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef union { long index; void *userblk; BITBLK *bitblk; TEDINFO *tedinfo; ICONBLK *iconblk; char *free_string; } OBSPEC;
typedef struct { short ob_next, ob_head, ob_tail; unsigned short ob_type, ob_flags, ob_state; OBSPEC ob_spec; short ob_x, ob_y, ob_width, ob_height; } PORT_OBJECT;
#define OBJECT PORT_OBJECT

typedef struct { PORT_OBJECT *pb_tree; short pb_obj, pb_prevstate, pb_currstate, pb_x, pb_y, pb_w, pb_h, pb_xc, pb_yc, pb_wc, pb_hc; long pb_parm; } PARMBLK;
typedef struct { short (*ub_code)(PARMBLK *); long ub_parm; } USERBLK;
#define __CDECL
#define cdecl

#if !defined(__LP64__) || !defined(DRAW_H)
enum { SOLID = 1 };
#endif
enum { LDASHED = 2, DOTTED, DASHDOT, DASHED, DASHDOTDOT, USERLINE };

/* AES */
#define appl_write port_appl_write
short port_appl_write(int id, int len, void *msg);
#define appl_getinfo port_appl_getinfo
short port_appl_getinfo(int what, short *a, short *b, short *c, short *d);
#define evnt_timer port_evnt_timer
short port_evnt_timer(unsigned long ms);
#define evnt_multi port_evnt_multi
short port_evnt_multi(int flags, int clicks, int mask, int state, int m1, int x1, int y1, int w1, int h1, int m2, int x2, int y2, int w2, int h2, short *msg, unsigned long ms, short *mx, short *my, short *mb, short *ks, short *key, short *br);
#define menu_bar(t, on) port_menu_bar((void *)(t), on)
short port_menu_bar(void *t, int on);
#define objc_draw(t, s, d, x, y, w, h) port_objc_draw((void *)(t), s, d, x, y, w, h)
short port_objc_draw(void *t, int s, int d, int x, int y, int w, int h);
#define objc_draw_grect(t, s, d, r) port_objc_draw_grect((void *)(t), s, d, r)
short port_objc_draw_grect(void *t, int s, int d, const GRECT *r);
#define objc_find(t, s, d, x, y) port_objc_find((void *)(t), s, d, x, y)
short port_objc_find(void *t, int s, int d, int x, int y);
#define objc_offset(t, o, x, y) port_objc_offset((void *)(t), o, x, y)
short port_objc_offset(void *t, int o, short *x, short *y);
#define form_dial port_form_dial
short port_form_dial(int what, int x0, int y0, int w0, int h0, int x, int y, int w, int h);
#define form_dial_grect(what, a, b) port_form_dial(what, (a)->x, (a)->y, (a)->w, (a)->h, (b)->x, (b)->y, (b)->w, (b)->h)
#define form_center_grect(t, r) port_form_center((void *)(t), &(r)->x, &(r)->y, &(r)->w, &(r)->h)
#define form_center(t, x, y, w, h) port_form_center((void *)(t), x, y, w, h)
short port_form_center(void *t, short *x, short *y, short *w, short *h);
#define form_do(t, e) port_form_do((void *)(t), e)
short port_form_do(void *t, int edit);
#define menu_icheck(t, i, on) port_menu_icheck((void *)(t), i, on)
short port_menu_icheck(void *t, int item, int on);
#define menu_ienable(t, i, on) port_menu_ienable((void *)(t), i, on)
short port_menu_ienable(void *t, int item, int on);
#define rsrc_obfix(t, i) port_rsrc_obfix((void *)(t), i)
short port_rsrc_obfix(void *t, int ob);
#define menu_tnormal(t, i, n) port_menu_tnormal((void *)(t), i, n)
short port_menu_tnormal(void *t, int title, int normal);
#define graf_mouse(f, p) port_graf_mouse(f, (const void *)(p))
short port_graf_mouse(int form, const void *def);
#define wind_create port_wind_create
short port_wind_create(int kind, int x, int y, int w, int h);
#define wind_create_grect(k, r_) port_wind_create(k, (r_)->x, (r_)->y, (r_)->w, (r_)->h)
#define wind_open port_wind_open
short port_wind_open(int win, int x, int y, int w, int h);
#define wind_open_grect(n, r_) port_wind_open(n, (r_)->x, (r_)->y, (r_)->w, (r_)->h)
#define wind_get_grect(w, f, r) wind_rect(w, f, r)
#define wind_set_grect(n, f, r_) wind_set(n, f, (r_)->x, (r_)->y, (r_)->w, (r_)->h)
#define wind_set_str wind_str
#define wind_get_int(w, f, v) port_wind_get_int(w, f, v)
short port_wind_get_int(int w, int f, short *v);
#define wind_set_int(w, f, v) wind_set(w, f, v, 0, 0, 0)
#define wind_calc port_wind_calc
short port_wind_calc(int type, int kind, int x, int y, int w, int h, short *ox, short *oy, short *ow, short *oh);
#define wind_calc_grect(t, k, a, b) port_wind_calc(t, k, (a)->x, (a)->y, (a)->w, (a)->h, &(b)->x, &(b)->y, &(b)->w, &(b)->h)
#define shel_read port_shel_read
short port_shel_read(char *cmd, char *tail);
#define fsel_input port_fsel_input
short port_fsel_input(char *path, char *name, short *button);
typedef struct { short *control, *global; const short *intin; short *intout; long *addrin, *addrout; } AESPB;
#define aes(pb) gemtrap(pb, 200)
#define _appl_yield() aes_call(17, NULL, 0, NULL, 0, NULL, 1)
#define SWM_NEWMSG 9
#define NM_APTERM 1
#define wind_new() port_wind_new()
short port_wind_new(void);
#define grect_to_array(r, p) ((p)[0] = (r)->x, (p)[1] = (r)->y, (p)[2] = (r)->x + (r)->w - 1, (p)[3] = (r)->y + (r)->h - 1)
#define rc_copy(a, b) (*(b) = *(a))
#define rc_equal(a, b) ((a)->x == (b)->x && (a)->y == (b)->y && (a)->w == (b)->w && (a)->h == (b)->h)

/* VDI: rectangles are two corners, sizes come back in points and in pixels */
#define v_opnvwk port_v_opnvwk
void port_v_opnvwk(short *in, short *handle, short *out);
#define v_opnwk port_v_opnwk
void port_v_opnwk(short *in, short *handle, short *out);
void v_clswk(int h);
void v_updwk(int h);
void v_clrwk(int h);
#define v_opnbm port_v_opnbm
void port_v_opnbm(short *in, MFDB *bitmap, short *handle, short *out);
void v_clsbm(int h);
#define vq_extnd port_vq_extnd
void port_vq_extnd(int h, int what, short *out);
void vq_scrninfo(int h, short *out);
#define vs_clip port_vs_clip
void port_vs_clip(int h, int on, const short *corners);
#define vs_clip_off(h) port_vs_clip(h, 0, NULL)
#define vs_clip_grect(h, r) port_vs_clip_grect(h, r)
void port_vs_clip_grect(int h, const GRECT *r);
#define vr_recfl port_vr_recfl
void port_vr_recfl(int h, const short *corners);
#define v_bar port_v_bar
void port_v_bar(int h, const short *corners);
void v_rbox(int h, const short *corners);
void v_rfbox(int h, const short *corners);
#define v_pline port_v_pline
void port_v_pline(int h, int n, const short *points);
#define v_fillarea port_v_fillarea
void port_v_fillarea(int h, int n, const short *points);
void v_pmarker(int h, int n, const short *points);
void v_circle(int h, int x, int y, int r);
void v_arc(int h, int x, int y, int r, int from, int to);
void v_pieslice(int h, int x, int y, int r, int from, int to);
void v_ellpie(int h, int x, int y, int rx, int ry, int from, int to);
void v_contourfill(int h, int x, int y, int color);
#define v_gtext port_v_gtext
void port_v_gtext(int h, int x, int y, const char *s);
#define v_ftext port_v_gtext
void v_justified(int h, int x, int y, const char *s, int length, int words, int letters);
short v_get_pixel(int h, int x, int y, short *value, short *pen);
void v_show_c(int h, int force);
void v_hide_c(int h);
#define v_bit_image port_v_bit_image
void port_v_bit_image(int h, const char *name, int aspect, int xs, int ys, int ha, int va, const short *corners);
void vsf_udpat(int h, const short *pattern, int planes);
void vsl_udsty(int h, int pattern);
void vsl_ends(int h, int first, int last);
void vsm_type(int h, int type);
void vsm_color(int h, int c);
void vsm_height(int h, int px);
void vst_rotation(int h, int angle);
#define vst_height port_vst_height
void port_vst_height(int h, int px, short *cw, short *ch, short *bw, short *bh);
short vst_point(int h, int pt, short *cw, short *ch, short *bw, short *bh);
short vst_arbpt(int h, int pt, short *cw, short *ch, short *bw, short *bh);
#define vst_alignment port_vst_alignment
void port_vst_alignment(int h, int across, int down, short *a, short *d);
#define vst_load_fonts(h, w) port_vst_load_fonts(h, w)
short port_vst_load_fonts(int h, int which);
#define vst_unload_fonts(h, w) port_vst_unload_fonts(h, w)
void port_vst_unload_fonts(int h, int which);
void vst_scratch(int h, int mode);
void vst_kern(int h, int track, int pair, short *a, short *b);
#define vst_error port_vst_error
void port_vst_error(int h, int mode, short *where);
void vst_charmap(int h, int mode);
void vqt_extent(int h, const char *s, short *corners);
void vqt_advance(int h, int c, short *x, short *y, short *xr, short *yr);
void vqt_advance32(int h, int c, long *x, long *y);
#define vqt_width port_vqt_width
short port_vqt_width(int h, int c, short *cell, short *left, short *right);
short vqt_name(int h, int number, char *name);
short vqt_ext_name(int h, int number, char *name, unsigned short *kind, unsigned short *flags);
void vqt_fontinfo(int h, short *first, short *last, short *distances, short *width, short *effects);
void vqt_attributes(int h, short *out);
#define vq_color(h, i, real, rgb) port_vq_color(h, i, real, rgb)
short port_vq_color(int h, int i, int real, short *rgb);
long vq_vgdos(void);
int vq_gdos(void);
typedef struct { short *control; const short *intin, *ptsin; short *intout, *ptsout; } VDIPB;
int gemtrap(void *pb, int which);
#define vdi(pb) gemtrap(pb, 0x73)
#define vr_trnfm(h, a, b) vr_trnfm_(h, a, b)
#define vr_trnfm_ port_vr_trnfm
void port_vr_trnfm(int h, MFDB *a, MFDB *b);
void vq_mouse(int h, short *b, short *x, short *y);

#ifdef __LP64__                                 /* a program in the Mac's own code has the Mac's C library; SpriNTtoMac turns the names of files round */
#include <dirent.h>
#include <strings.h>
#include <sys/time.h>
#include <utime.h>
#undef R_OK                                     /* names of their own in some programs */
#undef W_OK
#undef X_OK
#define nice(n) Prenice(Pgetpid(), n)
#else
/* MiNTLib */
#define strcasecmp stricmp
#define strncasecmp strnicmp
int port_sscanf(const char *s, const char *fmt, ...);
#define sscanf port_sscanf
int vsprintf(char *s, const char *fmt, va_list ap);
int stat(const char *path, struct stat *st);
#define lstat stat
#define fopen port_fopen
FILE *port_fopen(const char *path, const char *how);        /* these allow / in a path, too */
#define remove port_remove
int port_remove(const char *path);
#define rename port_rename
int port_rename(const char *from, const char *to);
int unlink(const char *path);
int mkdir(const char *path, int mode);
int rmdir(const char *path);
int access(const char *path, int mode);
char *getcwd(char *buf, int size);
int getpid(void);
struct dirent { short d_ino; char d_name[130]; };
typedef struct { long handle; DTA dta; short first; struct dirent entry; } DIR;
DIR *opendir(const char *path);
struct dirent *readdir(DIR *d);
int closedir(DIR *d);
struct utimbuf { time_t actime, modtime; };
int utime(const char *path, const struct utimbuf *t);
time_t time(time_t *t);
time_t mktime(struct tm *t);
struct tm *localtime(const time_t *t);
clock_t clock(void);
unsigned int sleep(unsigned int seconds);
void _exit(int code);
#define abort() exit(3)
void (*signal(int number, void (*handler)(long)))(long);
#define fileno(f) ((f)->h)
#define ftruncate(h, n) port_ftruncate(h, n)
int port_ftruncate(int h, long size);
#define nice(n) Prenice(Pgetpid(), n)
#define __attribute__(x)
#define __inline inline
#define __extension__
#define gmtime localtime
#endif
#endif
