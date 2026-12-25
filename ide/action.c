/* "Insert action": what a routine can do, in plain words, from LIB\ACTIONS.TXT; written into the program for the form or object that
 * one chooses. At the top it says when the routine is called and what it finds. */
#include "ide.h"
#include <easy.h>
typedef struct { char name[2 * NAMELEN]; short type, kind; } Target;            /* type: -1 a form, of that kind */
typedef struct { char *title, *kinds, *only, *why, *code; } Action;             /* code: the first of its # C: B: A: lines */
#define MAXACT 120
#define MAXTAR 400
static char *text, *names, *end; static Action *act; static int nact, nshown, sel, lang, ntar, non; static Target *tar; static short shown[MAXACT], on_[MAXTAR]; static char own[NAMELEN], here[500], event[12]; static int in_routine;
static const char mark[] = "CAB";               /* the letter of each language */
static char *next(char *p) { p += strlen(p) + 1; while (p < end && !*p) p++; return p; }

static int load(void) {
    char p[140], *q; sprintf(p, "%sLIB\\ACTIONS.TXT", tool_dir); text = file_read(p, NULL); act = malloc(MAXACT * sizeof(Action)); tar = malloc(MAXTAR * sizeof(Target)); names = malloc(MAXTAR * 2 * NAMELEN);
    if (!text) { cannot("there are no actions to choose from", "LIB\\ACTIONS.TXT is missing."); return 0; } if (!act || !tar || !names) return 0; end = text + strlen(text); for (q = text; *q; q++) if (*q == '\r' || *q == '\n') *q = 0;
    nact = 0; for (q = text; q < end && !*q; q++) ; for (; q < end; q = next(q)) {
        Action *a = nact ? &act[nact-1] : NULL; if (*q == ';') continue; if (*q == '*') { if (nact == MAXACT) break; a = &act[nact++]; memset(a, 0, sizeof *a); a->title = q + 1; a->kinds = a->only = a->why = ""; continue; } if (!a) continue;
        if (*q == '@') a->kinds = q + 1; else if (*q == '!') a->only = q + 1; else if (*q == '?') a->why = q + 1; else if (!a->code) a->code = q;
    } return 1;
}
static void unload(void) { free(text); free(act); free(tar); free(names); text = names = NULL; act = NULL; tar = NULL; }
/* the lines of an action's code in the language of the file */
static char *code_line(const Action *a, char *q, int what) { for (q = q ? next(q) : a->code; q && q < end && *q != '*' && *q != ';'; q = next(q)) if (what == '#' ? *q == '#' : q[0] == what && q[1] == ':') return q; return NULL; }
static int has(const char *list, const char *w) { int n = strlen(w); for (; *list; list += *list == ',') { if (!strncmp(list, w, n) && (!list[n] || list[n] == ',')) return 1; list += strcspn(list, ","); } return 0; }
static int suits(const Action *a, const Target *t) { if (t->type < 0) return has(a->kinds, "form") || (has(a->kinds, "dialog") && t->kind == FM_DIALOG) || (has(a->kinds, "window") && t->kind == FM_WINDOW); return has(a->kinds, "any") || has(a->kinds, ct_name[t->type]); }

/* all forms and objects of the project, those of the routine's own form first; and which event the routine at the cursor belongs to */
static void targets(const char *routine) {
    int i, k, pass; char p[140]; Form *f = malloc(sizeof(Form)); ntar = 0; if (!f) return; if (!in_routine) *own = 0;
    for (pass = 0; pass < 3; pass++) for (i = 0; i < prj.nfile; i++) if (has_ext(prj.file[i], ".FRM")) {
        const Form *g = f; Design *d; path_of(p, prj.file[i]); d = design_of(p); if (d) g = &d->f; else if (frm_load(f, p)) continue;
        if (!pass) { if (*routine && !*own && design_event(g, routine, lang == 2, here, event)) strcpy(own, g->name); continue; }
        if ((strcmp(g->name, own) == 0) != (pass == 1)) continue; if (ntar < MAXTAR) { strcpy(tar[ntar].name, g->name); tar[ntar].type = -1; tar[ntar++].kind = g->kind; }
        for (k = 0; k < g->n && ntar < MAXTAR; k++) { sprintf(tar[ntar].name, "%s_%s", g->name, g->c[k].name); tar[ntar++].type = g->c[k].type; }
    }
    free(f);
    if (*routine && !*own) for (i = 0; i < prj.nmenu; i++) if (!strcmp(prj.menu[i].click, routine)) { char t[42]; strcpy(t, prj.menu[i].text); t[strcspn(t, "\t")] = 0; sprintf(here, "%s: when \"%s\" is chosen in the menu.", routine, t); if (*prj.menu[i].opens) { strcpy(own, prj.menu[i].opens); sprintf(here + strlen(here), " %s", lang == 2 ? "" : "f is the form that the entry has opened; f->result is the button that closed it, 0 for Cancel."); } }
}
/* the routine that the cursor is in */
static void routine_at(const Doc *d, char *b) {
    long y; for (*b = 0, y = d->cy; y >= 0; y--) {
        const char *l = d->l[y]; int n; if (lang == 2) { if (!strncmp(l, "PROCEDURE ", 10)) l += 10; else if (!strncmp(l, "RETURN", 6) && y < d->cy) return; else continue; } else if (lang == 1) { if (*l != '_') continue; l++; } else if (!strncmp(l, "void ", 5) && strchr(l, '(') && !strchr(l, ';')) l += 5; else if (*l == '}' && y < d->cy) return; else continue;
        for (n = 0; isalnum(l[n]) || l[n] == '_'; n++) ; if (n >= NAMELEN) n = NAMELEN - 1; memcpy(b, l, n); b[n] = 0; return;
    }
}

/* ---- the dialog ---- */
void act_here(FORM *f, CONTROL *c) { (void)f; api_wrap(c, here, 1, 0); }
/* one line of code with the names in it; returns where ~ was, or -1 */
static int fill_in(char *o, const char *s, int max) {
    const char *t = non > 0 && ctl_value(&actions_on) >= 0 ? tar[on_[ctl_value(&actions_on)]].name : "NAME"; int n = 0, at = -1;
    for (; *s && n < max - 1; s++) if (*s == '%' && (s[1] == 's' || s[1] == 'w')) { const char *w = s[1] == 's' ? t : *own ? own : "FORM"; while (*w && n < max - 1) o[n++] = *w++; s++; } else if (*s == '~') at = n; else o[n++] = *s; o[n] = 0; return at;
}
void act_draw(FORM *f, CONTROL *c) {
    const Action *a = sel < 0 ? NULL : &act[sel]; char b[200], *q; int y; (void)f; if (!a) { api_wrap(c, "Nothing here has that name.", 0, 0); return; }
    y = api_wrap(c, a->why, 0, 0); if (*a->kinds && !non) { api_wrap(c, has(a->kinds, "form") || has(a->kinds, "window") || has(a->kinds, "dialog") ? "The project has no other form for this yet. Make one with Project, New form." : "No form has an object for this yet.", 0, y + 8); return; }
    y += 8; draw_color(BLUE); draw_font(FIXED_FONT); if (!lang) for (q = code_line(a, NULL, '#'); q; q = code_line(a, q, '#')) { sprintf(b, "#include <%.40s>", q + 1); draw_text(4, y, b); y += app_th; } for (q = code_line(a, NULL, mark[lang]); q; q = code_line(a, q, mark[lang])) { char *z = b; fill_in(b, q + 2, sizeof b); if (*z == '\t') { memmove(z + 2, z + 1, strlen(z)); z[0] = z[1] = ' '; } for (; *z; z++) if (*z == '\t') *z = ' '; draw_text(4, y, b); y += app_th; }
}
/* what the chosen action can be for */
static void choices(void) {
    const Action *a = sel < 0 ? NULL : &act[sel]; int i, best = 0; char *q = names; non = 0; *q = 0; if (a && *a->kinds) for (i = 0; i < ntar; i++) if (suits(a, &tar[i])) { if (tar[i].type < 0 && !strcmp(tar[i].name, own)) best = -1; else if (best < 0) best = non; if (q > names) *q++ = '\n'; strcpy(q, tar[i].name); q += strlen(q); on_[non++] = i; }
    if (best < 0) best = 0; ctl_set_text(&actions_on, names); if (non) ctl_set(&actions_on, best); ctl_enable(&actions_on, non > 0); ctl_enable(&actions_insert, a && (non || !*a->kinds)); ctl_redraw(&actions_view);
}
static int inside(const char *s, const char *w) { int n = strlen(w), i; for (; ; s++) { for (i = 0; i < n && toupper(s[i]) == toupper(w[i]); i++) ; if (i == n) return 1; if (!*s) return 0; } }
void act_find(FORM *f, CONTROL *c) {            /* those for this event come first; then titles, then explanations with that word in them */
    const char *w = ctl_text(&actions_text); int pass, i; char *b = malloc(MAXACT * 44), *q = b; (void)f; (void)c; if (!b) return; nshown = 0;
    for (pass = 0; pass < 3; pass++) for (i = 0; i < nact; i++) {
        const Action *a = &act[i]; int mine = *a->only != 0, t = inside(a->title, w); if (!code_line(a, NULL, mark[lang]) || (mine && strcmp(a->only, event) && *event)) continue;
        if (pass == 0 ? !t || !mine || !*event : pass == 1 ? !t || (mine && *event) : t || !inside(a->why, w)) continue; if (q > b) *q++ = '\n'; q += sprintf(q, "%.40s", a->title); shown[nshown++] = i;
    }
    *q = 0; ctl_set_text(&actions_names, b); free(b); sel = nshown ? shown[0] : -1; if (nshown) ctl_set(&actions_names, 0); choices();
}
void act_pick(FORM *f, CONTROL *c) { int i = ctl_value(&actions_names); (void)f; (void)c; if (i < 0 || i >= nshown) return; sel = shown[i]; choices(); }
void act_on(FORM *f, CONTROL *c) { (void)f; (void)c; ctl_redraw(&actions_view); }
void act_key(FORM *f, CONTROL *c) { int k = f->keycode >> 8 & 255, i = ctl_value(&actions_names); (void)c; if (k == 0x50 && i < nshown - 1) i++; else if (k == 0x48 && i > 0) i--; else return; f->keycode = 0; ctl_set(&actions_names, i); act_pick(f, NULL); }

/* ---- into the program ---- */
static void include(Win *w, const char *name) {
    Doc *d = w->d; long y, last = -1, was; char l[60]; int n = sprintf(l, "#include <%.40s>", name), i; for (y = 0; y < d->n; y++) { for (i = 0; i < n && toupper(d->l[y][i]) == toupper(l[i]); i++) ; if (i == n) return; if (!strncmp(d->l[y], "#include", 8)) last = y; }
    was = d->cy; if (last + 1 >= d->n) return; d->cy = last + 1; d->cx = 0; { int gap = !*d->l[d->cy]; strcat(l, gap ? "\n\n" : "\n"); } edit_put(w, l, 0); d->cy = was + 1;
}
static void write_action(Win *w) {
    const Action *a = &act[sel]; Doc *d = w->d; char *q, *t = malloc(4000), *o = t, b[300], in[72]; long y = -1, line = 0; int x = 0, at; if (!t) return;
    if (!lang) for (q = code_line(a, NULL, '#'); q; q = code_line(a, q, '#')) include(w, q + 1); strcpy(in, lang == 1 ? "" : edit_indent(w)); if (lang == 2 && !*in && in_routine) strcpy(in, "  ");
    for (q = code_line(a, NULL, mark[lang]); q; q = code_line(a, q, mark[lang])) { at = fill_in(b, q + 2, sizeof b); if (at >= 0) { y = line; x = strlen(in) + at; } o += sprintf(o, "%s%s\n", in, b); line++; }
    if (!lang && kr_braces && y < 0) { char *k = braces(t, 1, 0); if (k) { free(t); t = k; } } line = d->cy; edit_put(w, t, 1); if (y >= 0) { d->cy = line + y; d->cx = x; edit_view(w); } free(t);
}
void act_insert(void) {
    Win *w = win_top_edit(); char r[NAMELEN]; int b; if (!w && win_top() && win_top()->kind == W_FORM) { form_mcode(); w = win_top_edit(); if (!w) return; }          /* from the designer: into the routine of the object's main event */
    if (!w || !have_prj || !is_source(((Doc *)w->d)->path) || ((Doc *)w->d)->readonly) { app_alert(1, "[1][Actions go into a routine: put|the cursor into one, or choose|an object of a form.][ OK ]"); return; }
    b = is_source(((Doc *)w->d)->path); lang = b == 3 ? 2 : b == 2 ? 1 : 0; graf_mouse(BUSYBEE, NULL); b = load(); graf_mouse(ARROW, NULL); if (!b) { unload(); return; }
    routine_at(w->d, r); in_routine = *r != 0; *own = *event = 0; strcpy(here, in_routine ? "" : "The cursor is not in a routine. Choose an action to see how it is written."); if (in_routine) sprintf(here, "In %s.", r); targets(r); if (!in_routine) *own = 0;
    ctl_set_text(&actions_text, ""); act_find(NULL, NULL); b = form_modal(&frm_actions); if (b == &actions_insert - frm_actions.ctl + 1 && sel >= 0) write_action(w); unload(); if (b == &actions_look - frm_actions.ctl + 1) api_look();
}
