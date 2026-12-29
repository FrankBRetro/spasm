/* A whole screen of your own for a GEM program, and back to the desktop: for games. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 *     int steps; short *page;
 *     if (!full_open(FULL_LOW)) return;        nothing has changed then: say so in a window
 *     full_colours(palette);
 *     while ((steps = full_wait()) != 0)       0: somebody wants the program to end, or has pressed Esc
 *     {
 *         while (steps--) move();              always 50 a second, on every machine
 *         page = full_page();                  nobody sees this page yet
 *         draw(page);
 *         full_show();
 *     }
 *     full_close();
 *
 * Under SpriNT the program gets a workspace of its own: other programs go on, and Control-Alternate-1 shows them. Elsewhere they wait, and
 * the desktop is drawn again at the end. The program stays in user mode, waits asleep and takes only the keyboard; even if it crashes, the
 * keyboard is given back.
 *
 * Three keys are there for the user in every such program, and full_wait looks after them:
 *     Esc     ends it: full_wait says 0
 *     F9      back to the desktop, and the program sleeps: full_wait returns when the user has come back
 *     F10     back to the desktop, and the program goes on in the background: it draws into its pages, and nobody sees them
 * On the desktop there is a small window then, with a button to come back and one to end the program. full_keys chooses other keys.
 * Between full_open and full_close: no windows, alerts or VDI. Files and memory are fine. */
#ifndef FULL_H
#define FULL_H
enum { FULL_LOW, FULL_MEDIUM, FULL_HIGH };      /* 320 x 200 with 16 colours, 640 x 200 with 4, 640 x 400 with 2 */
int full_open(int mode);                     /* 0: this monitor cannot show it, or not enough memory */
void full_close(void);
/* the picture: three pages, so nobody sees it being drawn and nobody waits for the monitor. Each still has what was drawn there three pictures ago */
short *full_page(void);                         /* where to draw: 32000 bytes, in the ST's form */
int full_page_number(void);                  /* 0 to 2: which of the three it is */
void full_show(void);                         /* shows it. full_page is another one then */
void full_colours(const short *rgb);          /* 16 of them: 0x000 to 0x777, or 0xfff as the STE has them */
/* one of the 16 colours is another one from line to line, without any work for the program: a sky, a copper bar. It is rgb[0] down to the line first, then
 * rgb[1] for step lines, rgb[2]... and so on, n colours in all (up to 100). Timer B does that while the screen is shown. The table is copied; n = 0 ends it.
 * 0: not possible. Low resolution, and lines from 1 to 199 */
int full_raster(int colour, const short *rgb, int n, int first, int step);
/* a routine of yours in each vertical blank while the screen is shown, for what has to be smooth however busy the program is: a mouse pointer. It runs in supervisor
 * mode in the middle of whatever the program does: short, no calls of the system, no blitter, and a flag of yours that says when it may not draw. NULL ends it. 0: not possible */
int full_blank(void (*what)(void));
/* the time */
int full_wait(void);                         /* until the next fiftieth of a second. How many have gone by: 1 to 5; 0: end the program, please */
int full_was_away(void);                     /* 1, once: something else was shown meanwhile, or the machine stood still. Make a pause */
/* back to the desktop */
enum { FULL_SHOWN, FULL_BEHIND, FULL_ASLEEP };
void full_keys(int end, int sleep, int behind);       /* instead of Esc, F9 and F10; 0: no key does that. Before or after full_open */
void full_leave(int how);                    /* as if the key had been pressed: FULL_BEHIND or FULL_ASLEEP. It happens in the next full_wait */
extern volatile int full_where;              /* one of them */
/* Threads. With SpriNT those that are made between full_open and full_close belong to the screen, as the program does: they share its time by their
 * nice values, and stand still while something else is shown. So they must not be there when the screen changes hands for F9 and F10. full_threads(0)
 * is called just before that: end them all; and full_threads(1) when they may be made again. Not for full_open and full_close themselves.
 * Threads made before full_open go on whatever is shown, on other processors, too (THREAD_PARALLEL): those look at full_where, and rest while it is FULL_ASLEEP */
extern void (*full_threads)(int on);
extern int full_lazy;                       /* 1: with F10 full_wait does not go on in the background, but waits for the user as with F9: threads do what there is to do */
int full_next(void);                         /* SpriNT: shows the next workspace. The program stands still, and full_wait goes on when the user is back. 0: there is no other one */
extern const char *full_name;                /* the program's name, for the small window */
/* keys, by their place on the keyboard, and joysticks */
enum { KEY_ESC = 1, KEY_RETURN = 28, KEY_CONTROL = 29, KEY_LSHIFT = 42, KEY_RSHIFT = 54, KEY_ALTERNATE = 56, KEY_SPACE = 57, KEY_F1 = 59, KEY_F9 = 67, KEY_F10 = 68, KEY_UP = 72, KEY_LEFT = 75, KEY_RIGHT = 77, KEY_DOWN = 80, KEY_UNDO = 97, KEY_HELP = 98 };
int full_down(int key);                      /* is it held now? */
int full_hit(int key);                       /* was it pressed since the last time you asked? However short */
extern int full_key_with;                    /* what was held when it went down: WITH_SHIFT... It may be up again when the program comes to look */
enum { WITH_SHIFT = 1, WITH_CONTROL = 2, WITH_ALTERNATE = 4 };
int full_key(void);                          /* any key that was pressed since then, for programs with many: ask until it is 0. A key counts once, here or in full_hit */
int full_any(void);                          /* was any key or a fire button pressed? */
void full_forget(void);                       /* what was pressed until now does not count */
enum { STICK_UP = 1, STICK_DOWN = 2, STICK_LEFT = 4, STICK_RIGHT = 8, STICK_FIRE = 128 };
int full_stick(void);                        /* the joystick in port 1, or the arrow keys with Space or Control */
int full_stick0(void);                       /* the one in the mouse's port */
/* the mouse, when the program wants it: then there is no joystick in its port. The program draws the pointer itself */
void full_mouse(int on);                    /* after full_open; it stays until full_close */
extern volatile short full_mouse_x, full_mouse_y;       /* where it is now */
enum { MOUSE_RIGHT = 1, MOUSE_LEFT = 2 };
int full_button(int which);                  /* is it held now? */
int full_press(int which, short *x, short *y);          /* was it pressed since the last time you asked, and where? */
/* 320 x 200 only: capital letters, digits and % + - : . as 40 columns of 8 dots, 8 lines high. front, back: colours */
void full_text(short *page, int column, int y, const char *s, int front, int back);
#endif
