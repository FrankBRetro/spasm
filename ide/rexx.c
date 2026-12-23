/* SpIDE's STREX port, SPIDE.1: its own commands, beside those of every program with a port (LIB\STREX.H). For scripts that
 * build, and for testing SpIDE itself on a real machine. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *   OPEN file           a project or a file          PROJECT             the open project's path
 *   BUILD [DEBUG] [NOWAIT]   answers when it is done: RC 10 if there were errors; NOWAIT: at once
 *   STATUS              IDLE, COMPILING, ASSEMBLING, and after a build DONE or FAILED
 *   RUN                 starts what was built        OUTPUT              the output window's lines
 *   SAVE                everything                   WINDOWS             the open windows, * for unsaved changes
 *   TEXT                of the editor in front       LINE [n]            one line of it, the cursor's without n
 *   GOTO n              brings it to the front, there  CURSOR              line and column
 *   BREAK [n]           a breakpoint on or off       QUIT                asks about unsaved changes, as the menu does
 *   HOME [folder]       where SPCC.TTP, SPASM.TTP and LIB are: the current folder at the start, which is not SpIDE's own
 *                       under every system when a script starts it */
#include "ide.h"
#include <strex.h>
static void *waiting; static int built;         /* built: 0 not yet, 1 done, 2 failed */
static Win *editor(void) { Win *w = win_top(); if (w && w->kind == W_EDIT) return w; for (w = wins; w; w = w->next) if (w->kind == W_EDIT) return w; return NULL; }
static void to_front(void) { if (!win_top() && !form_top() && wins) win_front(wins); }         /* the script's own window may be in front */
static void do_open(char *a) { ide_open(a); }
static void do_save(char *a) { void *h = waiting; int ok = ide_save(); (void)a; if (h) { waiting = NULL; strex_answer(h, ok ? 0 : STREX_FAILED, NULL); } }
static void do_build(char *a) { built = 0; if (!ide_build(*a == 'D')) rexx_built(0); }
static void do_run(char *a) { (void)a; ide_run(); }
static void do_quit(char *a) { (void)a; file_quit(); }
void rexx_built(int ok) { built = ok ? 1 : 2; if (waiting) { void *h = waiting; waiting = NULL; if (!ok) strex_fail("The build failed; see OUTPUT."); strex_answer(h, ok ? 0 : STREX_FAILED, NULL); } }
/* an alert nobody would see while a script waits for its answer: it is the answer */
int rexx_cannot(const char *what, const char *why) { char b[100]; void *h = waiting; if (!h) return 0; sprintf(b, "%.40s: %.50s", what, why); strex_fail(b); waiting = NULL; strex_answer(h, STREX_FAILED, NULL); return 1; }
static long text_of(Doc *d) { long i, n = 1; char *b, *p; for (i = 0; i < d->n; i++) n += strlen(d->l[i]) + 1; b = malloc(n); if (!b) return strex_fail("There is not enough memory."); for (p = b, *p = 0, i = 0; i < d->n; i++) { if (i) *p++ = '\n'; strcpy(p, d->l[i]); p += strlen(p); } strex_result(b); free(b); return 0; }
static int is(char *a, const char *w) { char *p; for (p = a; *p; p++) *p = toupper(*p); return strstr(a, w) != NULL; }
static long command(char *c, char *a) {
    Win *w; Doc *d; long n; char b[160];
    if (!strcmp(c, "OPEN")) { if (form_waiting()) return strex_fail("A dialog is waiting for an answer."); if (!ide_exists(a)) return strex_fail("There is no such file."); strex_later(do_open, a); return 0; }
    if (!strcmp(c, "HOME")) { if (*a) { if (strlen(a) > 110) return strex_fail("The name is too long."); sprintf(b, "%s%sSPCC.TTP", a, a[strlen(a)-1] == '\\' ? "" : "\\"); if (!ide_exists(b)) return strex_fail("SPCC.TTP is not there."); b[strlen(b)-8] = 0; strcpy(tool_dir, b); } strex_result(tool_dir); return 0; }
    if (!strcmp(c, "PROJECT")) { strex_result(have_prj ? prj_path : ""); return 0; }
    if (!strcmp(c, "STATUS")) { n = ide_busy(); strex_result(n == 1 ? "COMPILING" : n == 2 ? "ASSEMBLING" : built == 1 ? "DONE" : built ? "FAILED" : "IDLE"); return 0; }
    if (!strcmp(c, "BUILD")) {
        int nowait = is(a, "NOWAIT"); if (!have_prj) return strex_fail("No project is open."); if (ide_busy()) return strex_fail("A build is running."); if (form_waiting()) return strex_fail("A dialog is waiting for an answer.");
        if (!nowait && !(waiting = strex_hold())) return strex_fail("Another script is waiting."); strex_later(do_build, is(a, "DEBUG") ? "D" : ""); return nowait ? 0 : STREX_HELD; }
    if (!strcmp(c, "SAVE")) { if (form_waiting()) return strex_fail("A dialog is waiting for an answer."); if (!(waiting = strex_hold())) return strex_fail("Another script is waiting."); strex_later(do_save, ""); return STREX_HELD; }
    if (!strcmp(c, "RUN")) { if (!ide_can_run()) return strex_fail("Nothing has been built yet."); strex_later(do_run, ""); return 0; }
    if (!strcmp(c, "OUTPUT")) { for (w = wins; w; w = w->next) if (w->kind == W_OUT) return text_of(w->d); strex_result(""); return 0; }
    if (!strcmp(c, "WINDOWS")) { char t[600]; t[0] = 0; for (w = wins; w; w = w->next) if (strlen(t) < 500) { if (t[0]) strcat(t, "\n"); strcat(t, w->name + (w->name[0] == ' ')); n = strlen(t); while (n && t[n-1] == ' ') t[--n] = 0; } strex_result(t); return 0; }
    if (!strcmp(c, "QUIT")) { if (form_waiting()) return strex_fail("A dialog is waiting for an answer."); strex_later(do_quit, ""); return 0; }
    if (!strcmp(c, "TEXT") || !strcmp(c, "LINE") || !strcmp(c, "GOTO") || !strcmp(c, "CURSOR") || !strcmp(c, "BREAK")) {
        if (!(w = editor())) return strex_fail("No text is open."); d = w->d; n = *a ? atol(a) : d->cy + 1; if (n < 1 || n > d->n) return strex_fail("There is no such line.");
        if (*c == 'T') return text_of(d); if (*c == 'L') { strex_result(d->l[n-1]); return 0; } if (*c == 'C') { sprintf(b, "%ld %d", d->cy + 1, d->cx + 1); strex_result(b); return 0; }
        if (*c == 'G') { if (w != win_top()) win_front(w); edit_goto(w, n); return 0; } n = bp_toggle(d->path, n); win_redraw(w); strex_result(n ? "1" : "0"); return 0; }
    if (!strcmp(c, "KEY") || !strcmp(c, "TYPE") || !strcmp(c, "MENU")) to_front();
    return STREX_UNKNOWN;
}
void rexx_open(void) { strex_open("SPIDE", command); }
