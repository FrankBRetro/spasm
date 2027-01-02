/* AES and VDI for spcc. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef GEM_H
#define GEM_H
#include <stddef.h>
#include <stdint.h>
typedef struct { short x, y, w, h; } GRECT;
typedef struct { short ob_next, ob_head, ob_tail; unsigned short ob_type, ob_flags, ob_state; intptr_t ob_spec; short ob_x, ob_y, ob_width, ob_height; } OBJECT;
typedef struct { void *fd_addr; short fd_w, fd_h, fd_wdwidth, fd_stand, fd_nplanes, fd_r1, fd_r2, fd_r3; } MFDB;
typedef struct { char *te_ptext, *te_ptmplt, *te_pvalid; short te_font, te_fontid, te_just, te_color, te_fontsize, te_thickness, te_txtlen, te_tmplen; } TEDINFO;
enum { G_BOX = 20, G_TEXT, G_BOXTEXT, G_IMAGE, G_USERDEF, G_IBOX, G_BUTTON, G_BOXCHAR, G_STRING, G_FTEXT, G_FBOXTEXT, G_ICON, G_TITLE };
enum { OF_NONE = 0, OF_SELECTABLE = 1, OF_DEFAULT = 2, OF_EXIT = 4, OF_EDITABLE = 8, OF_RBUTTON = 16, OF_LASTOB = 32, OF_TOUCHEXIT = 64, OF_HIDETREE = 128, OF_FL3DIND = 0x200, OF_FL3DBAK = 0x400, OF_FL3DACT = 0x600 };
enum { OS_NORMAL = 0, OS_SELECTED = 1, OS_CROSSED = 2, OS_CHECKED = 4, OS_DISABLED = 8, OS_OUTLINED = 16, OS_SHADOWED = 32, OS_WHITEBAK = 64 };
enum { NAME = 1, CLOSER = 2, FULLER = 4, MOVER = 8, INFO = 16, SIZER = 32, UPARROW = 64, DNARROW = 128, VSLIDE = 256, LFARROW = 512, RTARROW = 1024, HSLIDE = 2048, SMALLER = 0x4000 };
enum { WF_KIND = 1, WF_NAME, WF_INFO, WF_WORKXYWH, WF_CURRXYWH, WF_PREVXYWH, WF_FULLXYWH, WF_HSLIDE, WF_VSLIDE, WF_TOP, WF_FIRSTXYWH, WF_NEXTXYWH, WF_NEWDESK = 14, WF_HSLSIZE, WF_VSLSIZE, WF_BEVENT = 24, WF_BOTTOM, WF_ICONIFY, WF_UNICONIFY, WF_UNICONIFYXYWH };
enum { WC_BORDER, WC_WORK };
enum { END_UPDATE, BEG_UPDATE, END_MCTRL, BEG_MCTRL };
enum { MU_KEYBD = 1, MU_BUTTON = 2, MU_M1 = 4, MU_M2 = 8, MU_MESAG = 16, MU_TIMER = 32 };
enum { MN_SELECTED = 10, WM_REDRAW = 20, WM_TOPPED, WM_CLOSED, WM_FULLED, WM_ARROWED, WM_HSLID, WM_VSLID, WM_SIZED, WM_MOVED, WM_NEWTOP, WM_UNTOPPED, WM_ONTOP, WM_BOTTOMED = 33, WM_ICONIFY = 34, WM_UNICONIFY, WM_ALLICONIFY, AC_OPEN = 40, AC_CLOSE, AP_TERM = 50 };
enum { WA_UPPAGE, WA_DNPAGE, WA_UPLINE, WA_DNLINE, WA_LFPAGE, WA_RTPAGE, WA_LFLINE, WA_RTLINE };
enum { ARROW, TEXT_CRSR, BUSYBEE, POINT_HAND, FLAT_HAND, THIN_CROSS, THICK_CROSS, OUTLN_CROSS, M_OFF = 256, M_ON };
enum { FMD_START, FMD_GROW, FMD_SHRINK, FMD_FINISH };
enum { ED_START, ED_INIT, ED_CHAR, ED_END };
enum { K_RSHIFT = 1, K_LSHIFT = 2, K_CTRL = 4, K_ALT = 8 };
int aes_info(int n);            /* the AES's global array: 0 version, 1 applications, 2 our number */
#define aes_version aes_info(0)
#define aes_count aes_info(1)       /* how many applications can run: 1 under plain TOS, -1 without limit */
int appl_init(void); int appl_exit(void); int appl_write(int id, int len, const void *msg); int appl_find(const char *name); int appl_getinfo(int what, short *a, short *b, short *c, short *d);
int evnt_multi(int flags, int clicks, int mask, int state, int m1, GRECT *r1, int m2, GRECT *r2, short *msg, long ms, short *mx, short *my, short *mb, short *ks, short *key, short *br);
int evnt_timer(long ms); int evnt_button(int clicks, int mask, int state, short *mx, short *my, short *mb, short *ks);
int menu_bar(OBJECT *t, int show); int menu_icheck(OBJECT *t, int item, int on); int menu_ienable(OBJECT *t, int item, int on); int menu_tnormal(OBJECT *t, int title, int normal); int menu_text(OBJECT *t, int item, const char *s); int menu_register(int id, const char *name);
int objc_draw(OBJECT *t, int start, int depth, const GRECT *clip); int objc_find(OBJECT *t, int start, int depth, int x, int y); int objc_offset(OBJECT *t, int ob, short *x, short *y); int objc_edit(OBJECT *t, int ob, int ch, short *idx, int kind); int objc_change(OBJECT *t, int ob, const GRECT *clip, int state, int redraw);
int form_do(OBJECT *t, int edit); int form_dial(int what, const GRECT *r); int form_alert(int def, const char *s); int form_center(OBJECT *t, GRECT *r); int form_keybd(OBJECT *t, int ob, int nxt, int key, short *newob, short *newkey); int form_button(OBJECT *t, int ob, int clicks, short *newob);
int graf_handle(short *cw, short *ch, short *bw, short *bh); int graf_mouse(int form, const void *def); int graf_mkstate(short *x, short *y, short *b, short *k); int graf_rubberbox(int x, int y, int minw, int minh, short *w, short *h); int graf_dragbox(int w, int h, int x, int y, const GRECT *bound, short *ex, short *ey);
int scrp_read(char *path); int scrp_write(const char *path); int fsel_exinput(char *path, char *name, short *button, const char *title);          /* path and name: 256 letters each. file_pick is easier */
int wind_create(int kind, const GRECT *r); int wind_open(int w, const GRECT *r); int wind_close(int w); int wind_delete(int w); int wind_get(int w, int what, short *a, short *b, short *c, short *d); int wind_rect(int w, int what, GRECT *r); int wind_set(int w, int what, int a, int b, int c, int d); int wind_str(int w, int what, const char *s); int wind_find(int x, int y); int wind_update(int what); int wind_calc(int type, int kind, const GRECT *in, GRECT *out);
int rsrc_obfix(OBJECT *t, int ob); int shel_write(int doex, int gr, int cr, const char *cmd, const char *tail); int shel_envrn(char **value, const char *name); int shel_find(char *path);
#ifdef __LITTLE_ENDIAN__
void resource_turn(void *rsc);                  /* a resource file of an Atari in memory, read by the program itself: the bytes of its numbers the other way round */
#else
#define resource_turn(rsc) ((void)0)
#endif
int v_opnvwk(short *workin, short *workout); void v_clsvwk(int h); void vs_clip(int h, int on, const GRECT *r); void v_gtext(int h, int x, int y, const char *s); void v_gtextn(int h, int x, int y, const char *s, int n); void vr_recfl(int h, const GRECT *r); void v_pline(int h, int n, const short *pts); void v_fillarea(int h, int n, const short *pts); void vro_scroll(int h, const GRECT *r, int dx, int dy); void v_ellipse(int h, int x, int y, int rx, int ry);
void v_ellarc(int h, int x, int y, int rx, int ry, int from, int to); void vsf_color(int h, int c); void vsf_interior(int h, int i); void vsf_style(int h, int s); void vsf_perimeter(int h, int on); void vsl_color(int h, int c); void vsl_type(int h, int t); void vsl_width(int h, int w); void vst_color(int h, int c); void vst_height(int h, int px, short *cw, short *ch, short *bw, short *bh); int vst_font(int h, int id); int vst_load_fonts(int h); void vst_unload_fonts(int h); int vqt_width(int h, const char *s, int n); void vqt_cell(int h, short *w, short *ch); int vq_gdos(void); void vst_alignment(int h, int hor, int ver); void vst_effects(int h, int e); void vswr_mode(int h, int m);
void vro_cpyfm(int h, int mode, const short *pts, const MFDB *from, const MFDB *to); void vrt_cpyfm(int h, int mode, const short *pts, const MFDB *from, const MFDB *to, const short *colors); void vr_trnfm(int h, const MFDB *from, const MFDB *to);
void vs_color(int h, int c, const short *rgb); int vq_color(int h, int c, int real, short *rgb);
/* any other call, by its number. NULL where there is nothing to give or get; the counts are of words, addresses and points */
int aes_call(int op, const short *in, int nin, void *const *addr, int naddr, short *out, int nout);          /* returns the first result */
int vdi_call(int h, int op, int sub, const short *pts, int npts, const short *in, int nin, short *ptsout, int nptsout, short *out, int nout);        /* returns the handle */
int rc_intersect(const GRECT *a, GRECT *b);
#endif
