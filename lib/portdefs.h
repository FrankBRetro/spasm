/* For C sources that were written for gcc with gemlib and MiNTLib: what their headers have and GEM.H and TOS.H here do not. gemx.h, osbind.h
 * and the like bring this in, so that such a header can also be used beside FORM.H. See port.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#ifndef PORTDEFS_H
#define PORTDEFS_H
#include <stddef.h>
#include <gem.h>
#include <tos.h>

/* the same members with the names that gemlib has */
#define g_x x
#define g_y y
#define g_w w
#define g_h h
#define dta_name d_fname
#define dta_attribute d_attrib
#define dta_attrib d_attrib
#define dta_time d_time
#define dta_date d_date
#define dta_size d_length
#define _DTA DTA
#define Blitter(mode) Blitmode(mode)

typedef struct { short *bi_pdata; short bi_wb, bi_hl, bi_x, bi_y, bi_color; } BITBLK;
typedef struct { short *ib_pmask, *ib_pdata; char *ib_ptext; short ib_char, ib_xchar, ib_ychar, ib_xicon, ib_yicon, ib_wicon, ib_hicon, ib_xtext, ib_ytext, ib_wtext, ib_htext; } ICONBLK;

typedef struct { char *p_lowtpa, *p_hitpa, *p_tbase; long p_tlen; char *p_dbase; long p_dlen; char *p_bbase; long p_blen; char *p_dta, *p_parent; long p_resrvd0; char *p_env; } BASEPAGE;
extern BASEPAGE *_basepage;
#define _base _basepage
typedef struct { void (*midivec)(void *), (*vkbderr)(void *), (*vmiderr)(void *), (*statvec)(void *), (*mousevec)(void *), (*clockvec)(void *), (*joyvec)(void *); } _KBDVECS;
#define Kbdvbase() ((_KBDVECS *)xbios_call(34))
long xbios_call(int number);                    /* one without arguments */

#define _AESversion aes_info(0)
#define _AESnumapps aes_info(1)
short *_aes_array(void);
#define aes_global _aes_array()
#define BUSY_BEE 2
#define HOURGLASS 2
#define OF_FL3DMASK 0x600
#define SELECTED 1
#define CROSSED 2
#define CHECKED 4
#define DISABLED 8
#define OUTLINED 16
#define SHADOWED 32
#define SELECTABLE 1
#define DEFAULT 2
#define EXIT 4
#define EDITABLE 8
#define RBUTTON 16
#define LASTOB 32
#define TOUCHEXIT 64
#define HIDETREE 128
enum { SCRATCH_BOTH, SCRATCH_BITMAP, SCRATCH_NONE };

enum { MD_REPLACE = 1, MD_TRANS, MD_XOR, MD_ERASE };
enum { ALL_WHITE, S_AND_D, S_AND_NOTD, S_ONLY, NOTS_AND_D, D_ONLY, S_XOR_D, S_OR_D, NOT_SORD, NOT_SXORD, D_INVERT, S_OR_NOTD, NOT_S, NOTS_OR_D, NOT_SANDD, ALL_BLACK };
enum { FIS_HOLLOW, FIS_SOLID, FIS_PATTERN, FIS_HATCH, FIS_USER };
enum { TXT_NORMAL = 0, TXT_THICKENED = 1, TXT_LIGHT = 2, TXT_SKEWED = 4, TXT_UNDERLINED = 8, TXT_OUTLINED = 16, TXT_SHADOWED = 32 };
enum { G_WHITE, G_BLACK, G_RED, G_GREEN, G_BLUE, G_CYAN, G_YELLOW, G_MAGENTA, G_LWHITE, G_LBLACK, G_LRED, G_LGREEN, G_LBLUE, G_LCYAN, G_LYELLOW, G_LMAGENTA };
enum { TE_LEFT, TE_RIGHT, TE_CNTR };
enum { IBM = 3, SMALL = 5 };
#define G_PROGDEF 24
#define G_CICON 33
#define NIL (-1)
#define ROOT 0
#define MAX_DEPTH 8
#define GDOS_NONE (-2L)
#define GDOS_FSM 0x5F46534DL
#define GDOS_FNT 0x5F464E54L
enum { AES_LARGEFONT, AES_SMALLFONT, AES_SYSTEM, AES_LANGUAGE, AES_PROCESS, AES_PCGEM, AES_INQUIRE, AES_MOUSE = 8, AES_MENU, AES_SHELL, AES_WINDOW, AES_MESSAGE, AES_OBJECT, AES_FORM };
enum { MU_KEYBOARD = 1 };
#define WF_NEWDESKTOP 14
#define WF_OWNER 20
#define WF_TOOLBAR 30
#define WF_FTOOLBAR 31
#define WF_NTOOLBAR 32
#define WM_TOOLBAR 37
#define WM_SHADED 0x5758
#define AP_TFAIL 51
#define AP_RESCHG 57
#define CH_EXIT 90
#define SH_WDRAW 72
#define VA_START 0x4711
#define AP_DRAGDROP 63
#define FUNCTION_NOT_USED 0

#ifdef __LP64__                                 /* a program in the Mac's own code has the Mac's C library */
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#define SHMGETBLK 0x4d00
#define SHMSETBLK 0x4d01
#else
/* files: the time is in seconds since 1970, as in MiNT */
#ifndef _TIME_T
#define _TIME_T
typedef long time_t; time_t time(time_t *t);
typedef long clock_t;
#endif
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; };
#define CLOCKS_PER_SEC 200
struct stat { unsigned short st_mode; long st_size; time_t st_mtime, st_atime, st_ctime; unsigned short st_dev, st_ino, st_nlink, st_uid, st_gid; };
#define S_IFMT 0170000
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define F_SETFD 2
#define SHMGETBLK 0x4d00
#define SHMSETBLK 0x4d01
typedef long ssize_t;
typedef long off_t;
typedef int pid_t;
typedef int mode_t;
enum { SIGHUP = 1, SIGINT = 2, SIGQUIT = 3, SIGKILL = 9, SIGPIPE = 13, SIGALRM = 14, SIGTERM = 15, SIGSTOP = 17, SIGTSTP = 18, SIGCONT = 19, SIGCHLD = 20, SIGUSR1 = 29, SIGUSR2 = 30 };
#define SIG_DFL ((void (*)(long))0)
#define SIG_IGN ((void (*)(long))1)
#endif

#define C_FOUND 0
#define C_NOTFOUND (-1)
#define C_MiNT 0x4D694E54L
#define C__MCH 0x5F4D4348L
#define C__CPU 0x5F435055L
#define C__FPU 0x5F465055L
#define C__VDO 0x5F56444FL
#define C__SND 0x5F534E44L
#define C_EdDI 0x45644449L
#define C_MagX 0x4D616758L
#define C_NVDI 0x4E564449L
#define C_FSMC 0x46534D43L

/* calls of GEMDOS that tos.h has not got: any of them, by its number */
long gemdos_call(int number, const char *kinds, ...);          /* kinds: a letter for each argument, w or l: gemdos_call(260, "wlw", h, cmd, arg) */
#define Fcntl(h, arg, cmd) gemdos_call(260, "wlw", h, (long)(arg), cmd)
#define Fpipe(p) gemdos_call(256, "l", (long)(p))
#define Fselect(ms, r, w, x) gemdos_call(285, "wlll", ms, (long)(r), (long)(w), (long)(x))
#ifndef __LP64__
#define Syield() gemdos_call(255, "")
#endif
#define Pnice(n) gemdos_call(266, "w", n)
#define Pusrval(n) gemdos_call(280, "l", (long)(n))
#define Pdomain(n) gemdos_call(281, "w", n)
#define Dgetcwd(path, drive, size) gemdos_call(315, "lww", (long)(path), drive, size)
#define Drvmap() bios_drives()
#define Drvbits() bios_drives()
long bios_drives(void);
long Getcookie(long id, long *value);           /* C_FOUND or C_NOTFOUND */
#endif
