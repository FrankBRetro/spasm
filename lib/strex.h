/* A STREX port: REXX scripts can drive and test a program made with SpIDE. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * Scripts talk to it with  ADDRESS 'NAME.1'  under MultiTOS and other multitasking systems, when STREX's REXXD runs.
 * Elsewhere strex_open returns 0 and nothing else happens. Call it from the first form's Open or the project's init routine.
 *
 * Every program with a port knows these commands. A control is FORM.NAME, or its name or text in the form in front.
 *   VERSION             the program's name          FORMS               the open forms, a line each, the one in front first
 *   CONTROLS [form]     name, type and state of each GET control        its text, number or chosen line; 0 or 1 for a check
 *   SET control value   as if the user did it       CLICK control       a button, a check, or a double click in a list
 *   KEY name            Return, Esc, ^S, Shift-Up   TYPE text           letter by letter
 *   MENU entry          by its text                 ERROR               why the last command failed
 *   QUIT
 * RC is 0, 10 if it failed, 20 for an unknown command. What a command sets off happens after its answer, since a dialog may
 * open that only the script can close. The next command is answered when that is done, when a dialog waits, or when the
 * program calls app_poll. */
#ifndef STREX_H
#define STREX_H
#include <form.h>
/* the program's own commands: cmd is in capitals, arg what follows it (both may be changed). Returns RC, STREX_UNKNOWN for
 * a command that is not its own. It must not open dialogs or alerts: leave those to strex_later. */
typedef long (*STREX_HANDLER)(char *cmd, char *arg);
enum { STREX_OK = 0, STREX_FAILED = 10, STREX_UNKNOWN = 20, STREX_HELD = -32767 };
int strex_open(const char *base, STREX_HANDLER own);    /* base: up to 8 capitals. 0: not possible here */
const char *strex_name(void);                           /* "NAME.1", or "" while there is no REXXD */
void strex_result(const char *s);                       /* RESULT, if RC is 0 */
long strex_fail(const char *why);                       /* for ERROR; returns STREX_FAILED */
void strex_later(void (*f)(char *arg), const char *arg);        /* f(arg) once the script has its answer */
void *strex_hold(void);                                 /* for long work: return STREX_HELD, then call strex_answer */
void strex_answer(void *held, long rc, const char *result);
#endif
