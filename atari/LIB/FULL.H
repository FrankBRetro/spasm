/* A whole screen of your own for a GEM program, and back to the desktop: for games. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 *     int steps; short *page;
 *     if (!full_open(FULL_LOW)) return;        nothing has changed then: say so in a window
 *     full_colours(palette);
 *     while ((steps = full_wait()) != 0)       0: somebody wants the program to end
 *     {
 *         while (steps--) move();              always 50 a second, on every machine
 *         page = full_page();                  nobody sees this page yet
 *         draw(page);
 *         full_show();
 *         if (full_hit(KEY_ESC)) break;
 *     }
 *     full_close();
 *
 * Under SpriNT the program gets a workspace of its own: other programs go on, and Control-Alternate-1 shows them. Elsewhere they wait, and
 * the desktop is drawn again at the end. The program stays in user mode, waits asleep and takes only the keyboard; even if it crashes, the
 * keyboard is given back.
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
/* the time */
int full_wait(void);                         /* until the next fiftieth of a second. How many have gone by: 1 to 5; 0: end the program, please */
int full_was_away(void);                     /* 1, once: something else was shown meanwhile, or the machine stood still. Make a pause */
/* keys, by their place on the keyboard, and joysticks */
enum { KEY_ESC = 1, KEY_RETURN = 28, KEY_CONTROL = 29, KEY_LSHIFT = 42, KEY_RSHIFT = 54, KEY_ALTERNATE = 56, KEY_SPACE = 57, KEY_F1 = 59, KEY_F10 = 68, KEY_UP = 72, KEY_LEFT = 75, KEY_RIGHT = 77, KEY_DOWN = 80, KEY_UNDO = 97, KEY_HELP = 98 };
int full_down(int key);                      /* is it held now? */
int full_hit(int key);                       /* was it pressed since the last time you asked? However short */
int full_any(void);                          /* was any key or a fire button pressed? */
void full_forget(void);                       /* what was pressed until now does not count */
enum { STICK_UP = 1, STICK_DOWN = 2, STICK_LEFT = 4, STICK_RIGHT = 8, STICK_FIRE = 128 };
int full_stick(void);                        /* the joystick in port 1, or the arrow keys with Space or Control */
int full_stick0(void);                       /* the one in the mouse's port */
#endif
