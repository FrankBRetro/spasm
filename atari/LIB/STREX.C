/* STREX port, see strex.h. The messages are those of STREX's SDK (rexxst.h): AES messages, commands and results in global memory.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <strex.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>
#include <addr.h>
enum { HELLO = 0x5258, REGISTER, REGISTERED, UNREGISTER, LOOKUP, PORT, COMMAND, REPLY, FREE };
typedef struct { int32_t magic; short version, flags, client, pad; int32_t rc; uint32_t result /* an address */; int32_t reslen, cmdlen; char cmd[2]; } Msg;
static char base[10], name[12], why[100]; static STREX_HANDLER own; static Msg *now, *held; static char *answer; static char *given[16]; static void (*todo)(char *arg); static char *todo_arg;

static int rexxd(void) { return appl_find("REXXD   "); }
static void post(int to, int type, const void *p, const char *s) { short m[8]; memset(m, 0, sizeof m); m[0] = type; m[1] = aes_info(2); if (p) { m[3] = ADDR_HIGH(p); m[4] = ADDR_LOW(p); } else _words_of(m + 3, s, 10); appl_write(to, 16, m); }
static void enrol(void) { int r = rexxd(); name[0] = 0; if (r >= 0) post(r, REGISTER, NULL, base); }
static char *global(const char *s) { long n = strlen(s) + 1; char *p = Mxalloc(n, 0x23); if ((intptr_t)p == -32) p = Malloc(n); if ((intptr_t)p <= 0) return NULL; return strcpy(p, s); }
static void reply(Msg *m, long rc, const char *s) {
    int i; SET_L(m->rc, rc); m->result = 0; m->reslen = 0;
    if (!rc && s && GET_W(m->flags) & 1) { for (i = 0; i < 16 && given[i]; i++) ; if (i < 16 && (given[i] = global(s)) != NULL) { SET_L(m->result, ADDR_OF(given[i])); SET_L(m->reslen, strlen(s)); } }
    post(GET_W(m->client), REPLY, m, NULL);
}
const char *strex_name(void) { return name; }
void strex_result(const char *s) { free(answer); answer = strdup(s); }
long strex_fail(const char *s) { strncpy(why, s, 99); return STREX_FAILED; }
void strex_later(void (*f)(char *arg), const char *arg) { free(todo_arg); todo = f; todo_arg = strdup(arg); }
void *strex_hold(void) { if (held) return NULL; return held = now; }
void strex_answer(void *h, long rc, const char *s) { if (!h || h != held) return; held = NULL; reply(h, rc, s); }

/* ---- the commands every program has ---- */
static const char *const kinds[] = { "button", "check", "radio", "label", "edit", "box", "list", "canvas", "combo", "spin", "slider", "progress", "tabs", "image", "icon", "table", "files", "toolbar", "date", "grid", "pages" };
static FORM *front(void) { FORM *f = form_top(), *g; if (f) return f; for (g = form_next(NULL); g; g = form_next(g)) if (g->win) return g; return NULL; }
static FORM *form_of(const char *s) { FORM *f; for (f = form_next(NULL); f; f = form_next(f)) if (f->win && !stricmp(f->name, s)) return f; return NULL; }
static CONTROL *in_form(FORM *f, const char *s) {
    int i, pass; if (!f || !*s) return NULL; for (i = 0; i < f->n; i++) if (!stricmp(f->ctl[i].name, s)) return &f->ctl[i];
    for (pass = 0; pass < 2; pass++) for (i = 0; i < f->n; i++) { CONTROL *c = &f->ctl[i]; if ((c->type <= CT_RADIO) == !pass && c->type != CT_EDIT && !stricmp(c->text, s)) return c; } return NULL;
}
static CONTROL *find(char *s) { CONTROL *c = in_form(front(), s); char *p; if (c || (p = strchr(s, '.')) == NULL) return c; *p = 0; c = in_form(form_of(s), p + 1); *p = '.'; return c; }
static int usable(CONTROL *c) {                 /* could the user do it now? */
    FORM *m = form_waiting(); if (!c) strex_fail("There is no such control in an open form."); else if (m && m != c->form) strex_fail("Another dialog is waiting for an answer."); else if (!ctl_usable(c)) strex_fail("The control is disabled, hidden or on another page."); else return 1; return 0;
}
static CONTROL *target; static long number;
static void do_click(char *a) { (void)a; ctl_press(target); }
static void do_set(char *a) {
    CONTROL *c = target; long old = c->value;
    switch (c->type) {
    case CT_EDIT: ctl_set_text(c, a); if (c->change) c->change(c->form, c); return;
    case CT_CHECK: case CT_RADIO: if (number != old) { ctl_set(c, number); if (c->click) c->click(c->form, c); } return;
    case CT_COMBO: if (number < 0) { ctl_set_edit(c, a); c->value = -1; if (c->change) c->change(c->form, c); return; } /* fall through */
    default: ctl_set(c, number); if ((c->value != old || c->type == CT_LIST) && c->change) c->change(c->form, c);
    }
}
static int is_number(const char *s) { if (*s == '-') s++; if (!*s) return 0; while (isdigit(*s)) s++; return !*s; }
static int line_of(CONTROL *c, const char *s) { const char *t = c->text; int i, n, k = strlen(s); for (i = 0; t && *t; i++) { const char *u = t; n = strcspn(t, "\n"); if (n && (*u == 7 || *u == ' ')) { u++; n--; } if (n == k && !strncmp(u, s, k)) return i; t = strchr(t, '\n'); if (t) t++; } return -1; }
static long set(char *a) {
    char *v = a + strcspn(a, " "); CONTROL *c; if (*v) *v++ = 0; c = find(a); if (!usable(c)) return STREX_FAILED; target = c; number = atol(v);
    if (c->type == CT_COMBO || c->type == CT_LIST || c->type == CT_TABS) { number = line_of(c, v); if (number < 0 && !(c->type == CT_COMBO && c->max)) return strex_fail("There is no such line."); }
    else if (c->type == CT_BUTTON || c->type == CT_LABEL || c->type == CT_BOX || c->type == CT_CANVAS || c->type == CT_PROGRESS || c->type == CT_IMAGE) return strex_fail("That control has nothing to set.");
    else if (c->type != CT_EDIT) { if (!is_number(v)) return strex_fail("A number is expected."); if (c->type <= CT_RADIO) number = number != 0; if (c->type == CT_RADIO && !number) return strex_fail("Set another one of the group instead."); }
    strex_later(do_set, v); return 0;
}
static void state(CONTROL *c, char *b, int n) {
    char *s; switch (c->type) { case CT_CHECK: case CT_RADIO: case CT_SPIN: case CT_SLIDER: case CT_PROGRESS: sprintf(b, "%ld", c->value); return; case CT_LIST: case CT_TABS: case CT_COMBO: ctl_line(c, b, n); if (*b == 7 || *b == ' ') memmove(b, b + 1, strlen(b)); return; }
    s = c->type == CT_CANVAS ? "" : c->flags & CF_SECRET ? c->text : ctl_text(c); strncpy(b, s, n - 1); b[n-1] = 0;
}
static int keys(const char *s, int *ks) {       /* "^S", "Shift-Up", "Return": the key's code, 0 unknown */
    static const struct { const char *n; int k; } t[] = { {"Return",0x1c0d},{"Esc",0x011b},{"Tab",0x0f09},{"Undo",0x6100},{"Help",0x6200},{"Backspace",0x0e08},{"Delete",0x537f},{"Up",0x4800},{"Down",0x5000},{"Left",0x4b00},{"Right",0x4d00},{"Home",0x4700},{"Space",0x3920} };
    static const char rows[] = "1234567890-= qwertyuiop[]  asdfghjkl;'  \\zxcvbnm,./"; int i, k = 0; const char *p; *ks = 0;
    if (!strncmp(s, "Shift-", 6)) { *ks |= K_LSHIFT; s += 6; } if (*s == '^' && s[1]) { *ks |= K_CTRL; s++; } for (i = 0; i < 13; i++) if (!stricmp(s, t[i].n)) return t[i].k;
    if (!*s || s[1]) return 0; p = strchr(rows, tolower(*s)); if (p) k = p - rows + (p - rows < 13 ? 2 : 3); return k << 8 | (*ks & K_CTRL ? *s & 31 : *s);
}
static void ready(void) { FORM *f = front(); if (f && f != form_top()) form_front(f); }         /* another program's window may be in front */
static void do_key(char *a) { int ks, k = keys(a, &ks); ready(); app_key(k, ks); }
static void do_type(char *a) { ready(); for (; *a; a++) app_key((unsigned char)*a, 0); }
static MENUITEM *entry(const char *s) { MENUITEM *m; int n = strlen(s), k; for (m = app_menu; m->kind != MK_END; m++) if (m->kind == MK_ITEM) { char b[44]; k = strcspn(m->text, "\t"); if (k > 43) k = 43; memcpy(b, m->text, k); b[k] = 0; if (!stricmp(b, s)) return m; if (k > 3 && !strcmp(b + k - 3, "...")) { b[k-3] = 0; if (!stricmp(b, s)) return m; } } (void)n; return NULL; }
static MENUITEM *chosen;
static void do_menu(char *a) { (void)a; menu_run(chosen, 1); }
static void do_quit(char *a) { (void)a; app_quit(); }
static long common(char *c, char *a) {
    CONTROL *q; FORM *f, *g; char *b, *p; int i;
    if (!strcmp(c, "VERSION")) { strex_result(app_name); return 0; }
    if (!strcmp(c, "ERROR")) { strex_result(why); return 0; }
    if (theme_hook && !strcmp(c, "THEME")) { if (!*a) { strex_result((char *)theme_hook(TH_NAME, NULL, NULL)); return 0; } return theme_hook(TH_SET, a, NULL) ? 0 : strex_fail("There is no such theme."); }
    if (!strcmp(c, "QUIT")) { strex_later(do_quit, ""); return 0; }
    if (!strcmp(c, "FORMS")) { char t[400]; t[0] = 0; f = front(); if (f) strcpy(t, f->name); for (g = form_next(NULL); g; g = form_next(g)) if (g->win && g != f && strlen(t) < 360) { strcat(t, "\n"); strcat(t, g->name); } strex_result(t); return 0; }
    if (!strcmp(c, "CONTROLS")) {
        f = *a ? form_of(a) : front(); if (!f) return strex_fail("That form is not open."); b = malloc(f->n * 130 + 1); if (!b) return strex_fail("There is not enough memory."); p = b; *p = 0;
        for (i = 0; i < f->n; i++) { q = &f->ctl[i]; p += sprintf(p, "%s%.31s %s%s ", i ? "\n" : "", *q->name ? q->name : "-", kinds[q->type], ctl_usable(q) ? "" : " off"); state(q, p, 80); for (; *p; p++) if (*p == '\n') *p = ' '; } strex_result(b); free(b); return 0; }
    if (!strcmp(c, "GET")) { char t[200]; q = find(a); if (!q) return strex_fail("There is no such control in an open form."); state(q, t, sizeof t); strex_result(t); return 0; }
    if (!strcmp(c, "SET")) return set(a);
    if (!strcmp(c, "CLICK")) { q = find(a); if (!usable(q)) return STREX_FAILED; target = q; strex_later(do_click, ""); return 0; }
    if (!strcmp(c, "KEY")) { if (!keys(a, &i)) return strex_fail("There is no such key."); strex_later(do_key, a); return 0; }
    if (!strcmp(c, "TYPE")) { strex_later(do_type, a); return 0; }
    if (!strcmp(c, "MENU")) { chosen = entry(a); if (!chosen) return strex_fail("There is no such menu entry."); if (!menu_run(chosen, 0)) return strex_fail("The menu entry cannot be chosen now."); strex_later(do_menu, ""); return 0; }
    return STREX_UNKNOWN;
}

/* ---- messages ---- */
static void command(Msg *m) {
    char *b, *a, *p; long rc; if (GET_L(m->magic) != 0x5258534D || GET_W(m->version) < 1) return; b = malloc(GET_L(m->cmdlen) + 1); if (!b) { reply(m, STREX_FAILED, NULL); return; }
    memcpy(b, m->cmd, GET_L(m->cmdlen)); b[GET_L(m->cmdlen)] = 0; for (p = b; *p && *p != ' '; p++) *p = toupper(*p); a = p; if (*a) *a++ = 0; if (strcmp(b, "TYPE")) while (*a == ' ') a++;
    now = m; rc = own ? own(b, a) : STREX_UNKNOWN; if (rc == STREX_UNKNOWN) rc = common(b, a); if (rc == STREX_UNKNOWN) strex_fail("The command is not known."); now = NULL; free(b);
    if (rc != STREX_HELD) reply(m, rc, answer); free(answer); answer = NULL;
    if (todo) { void (*f)(char *) = todo; char *t = todo_arg; todo = NULL; todo_arg = NULL; f(t ? t : ""); free(t); }
}
static int (*before)(short *m); static void (*after)(void);             /* the program's own hooks */
static int message(short *m) {
    char *p = PTR_IN(m[3], m[4]); int i;
    switch (m[0]) {
    case HELLO: enrol(); return 1;
    case REGISTERED: if (m[3] > 0 && m[3] < 100 && !_words_differ(m + 4, base, 8)) sprintf(name, "%s.%d", base, m[3]); return 1;
    case COMMAND: command((Msg *)p); return 1;
    case FREE: for (i = 0; i < 16; i++) if (given[i] == p) { Mfree(p); given[i] = NULL; break; } return 1;
    case REPLY: case PORT: return 1;
    }
    return before ? before(m) : 0;
}
static void finish(void) {
    if (after) after();
    int r, i, n; short m[8], d; if (held) strex_answer(held, STREX_UNKNOWN, NULL); if (name[0] && (r = rexxd()) >= 0) post(r, UNREGISTER, NULL, name);
    for (n = 0; n < 10; n++) { for (i = 0; i < 16 && !given[i]; i++) ; if (i == 16) return; if (evnt_multi(MU_MESAG | MU_TIMER, 0, 0, 0, 0, NULL, 0, NULL, m, 100, &d, &d, &d, &d, &d, &d) & MU_MESAG && m[0] == FREE) message(m); }      /* the script may still be reading a result */
}
int strex_open(const char *b, STREX_HANDLER f) {
    char *e = NULL; if (aes_count == 1 || hook_first == message) return 0; shel_envrn(&e, "STREX="); if (e && !stricmp(e, "OFF")) return 0;
    strncpy(base, b, 8); own = f; before = hook_first; after = hook_end; hook_first = message; hook_end = finish; enrol(); return 1;
}
