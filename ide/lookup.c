/* What a source line is made of: colours for the editor, and where names are declared and used. */
#include "ide.h"
static const char types[] = " auto bool char const enum extern inline int long register restrict short signed static struct typedef union unsigned void volatile _Bool ";
static const char words[] = " break case continue default do else for goto if return sizeof switch while ";
static const char bwords[] = " ALERT AND AS ASK BOX CASCADE CASE CHANGED CIRCLE CLOSE CLS COLOR DATA DEC DECLARE DEFAULT DELETE DIM DIV DO DOCERROR DOCSHOW DOCSIZE DOCSTEP DOCUMENT DOWNTO ELLIPSE ELSE END ENDFUNC ENDIF ENDSELECT ERASE EVERY EXIT EXPORT FILESELECT FONT FOR FUNCTION GLOBAL GOSUB GOTO IF INC INPUT INSERT INVERT KEYUSED KILL LET LINE LINEWIDTH LOCAL LOCATE LOOP MOD MUL NEXT NOT OPEN OPTION OR PATTERN PAUSE PBOX PCIRCLE PELLIPSE PLOT PRINT PROCEDURE QUIT RANDOMIZE READ REDRAW REPEAT RESTORE RETURN SAY SELECT SETTING STEP STYLE SUB ADD SWAP TEXT THEN TILE TO UNTIL USING VAR WEND WHILE WRITEFILE XOR ";
static int upper_list(const char *l, const char *s, int n);
static int in_list(const char *l, const char *s, int n) { char b[36]; if (n > 32 || n < 1) return 0; b[0] = ' '; memcpy(b + 1, s, n); b[n+1] = ' '; b[n+2] = 0; return strstr(l, b) != NULL; }
static int upper_list(const char *l, const char *s, int n) { char b[36]; int i; if (n > 32) return 0; for (i = 0; i < n; i++) b[i] = toupper(s[i]); return in_list(l, b, n); }
static int idch(int c) { return isalnum(c) || c == '_'; }
int is_source(const char *p) { return has_ext(p, ".C") || has_ext(p, ".H") ? 1 : has_ext(p, ".S") || has_ext(p, ".I") || has_ext(p, ".ASM") ? 2 : has_ext(p, ".BAS") ? 3 : 0; }

/* ---- colours: k[i] is the kind of letter i. st: inside a comment at the start? The result: at the end? ---- */
int classify(const char *s, int lang, int st, char *k, int max) {
    int i = 0, j, c, col = 0, op = 0;
#define KIND_(e, v) { int to_ = (e), v_ = (v); for (; i < to_; i++) if (k && i < max) k[i] = v_; }
    if (lang == 2) {
        if (*s == '*') { KIND_(strlen(s), S_COMMENT) return 0; }
        while ((c = s[i]) != 0) {
            if (c == ';') { KIND_(strlen(s), S_COMMENT) return 0; }
            if (c == '"' || c == '\'') { for (j = i + 1; s[j] && s[j] != c; j++) ; if (s[j]) j++; KIND_(j, S_STRING) continue; }
            if (idch(c) || c == '.') { for (j = i + 1; idch(s[j]) || s[j] == '.'; j++) ; if (i && !op && s[j] != ':') { op = 1; KIND_(j, S_WORD) } else if (isdigit(c)) KIND_(j, S_NUMBER) else KIND_(j, S_TEXT) continue; }
            if ((c == '$' || c == '%') && isxdigit(s[i+1])) { for (j = i + 1; isxdigit(s[j]); j++) ; KIND_(j, S_NUMBER) continue; }
            KIND_(i + 1, S_TEXT)
        }
        return 0;
    }
    if (lang == 3) {
        while ((c = s[i]) != 0) {
            if ((c == '\'' && i == strspn(s, " \t")) || (c == '!' && (!i || s[i-1] == ' ' || s[i-1] == '\t'))) { KIND_(strlen(s), S_COMMENT) return 0; }
            if (c == '"') { for (j = i + 1; s[j] && s[j] != c; j++) ; if (s[j]) j++; KIND_(j, S_STRING) continue; }
            if (idch(c)) { for (j = i + 1; idch(s[j]); j++) ; if (j - i == 3 && upper_list(" REM ", s + i, 3)) { KIND_(strlen(s), S_COMMENT) return 0; } { int dot = i && s[i-1] == '.', typed = s[j] && strchr("%&|!$#", s[j]) != NULL; KIND_(j, isdigit(c) ? S_NUMBER : !dot && !typed && upper_list(bwords, s + i, j - i) ? S_WORD : S_TEXT) } continue; }
            KIND_(i + 1, S_TEXT)
        }
        return 0;
    }
    if (!st) { while (s[col] == ' ' || s[col] == '\t') col++; if (s[col] == '#') { for (j = col + 1; s[j] == ' '; j++) ; while (idch(s[j])) j++; KIND_(j, S_DIRECTIVE) } }
    while ((c = s[i]) != 0) {
        if (st || (c == '/' && s[i+1] == '*')) { const char *e = strstr(s + i + (st ? 0 : 2), "*/"); st = !e; KIND_(e ? e + 2 - s : strlen(s), S_COMMENT) continue; }
        if (c == '/' && s[i+1] == '/') { KIND_(strlen(s), S_COMMENT) return 0; }
        if (c == '"' || c == '\'') { for (j = i + 1; s[j] && s[j] != c; j++) if (s[j] == '\\' && s[j+1]) j++; if (s[j]) j++; KIND_(j, S_STRING) continue; }
        if (idch(c)) { for (j = i + 1; idch(s[j]); j++) ; KIND_(j, isdigit(c) ? S_NUMBER : in_list(types, s + i, j - i) || in_list(words, s + i, j - i) ? S_WORD : S_TEXT) continue; }
        KIND_(i + 1, S_TEXT)
    }
    return st;
}

/* ---- lookups: hits are passed to found() ---- */
enum { H_USE, H_DECL, H_DEF, H_MEMBER, H_LOCAL };
static const char *const hname[] = { "used    ", "declared", "defined ", "member  ", "declared" };
static char want[NAMELEN + 2], want_s[NAMELEN + 3];     /* the name in C ("" if it has none) and in assembly */
static const char *cur_path; static long cur_line; static int cur_fn;      /* where the question was asked */
static void (*found)(int what, long line, int fn);
static Doc *D; static long L, TL; static int X, com, pp;
typedef struct { char k, c; char s[NAMELEN]; long line; } Tok;       /* k: 0 end, 1 name, 2 other, 3 punctuation */
static void get(Tok *t) {
    const char *s; int c, n;
    for (;;) {
        if (L >= D->n) { t->k = 0; t->c = 0; t->s[0] = 0; t->line = L; return; }
        s = D->l[L]; c = s[X];
        if (!c) { if (!X || s[X-1] != '\\') pp = 0; L++; X = 0; continue; }
        if (com || (c == '/' && s[X+1] == '*')) { const char *e = strstr(s + X + (com ? 0 : 2), "*/"); com = !e; X = e ? e + 2 - s : strlen(s); continue; }
        if (c == '/' && s[X+1] == '/') { X = strlen(s); continue; }
        if (c == ' ' || c == '\t' || c == '\\') { X++; continue; }
        break;
    }
    t->line = L; t->s[0] = 0; t->c = 0;
    if (idch(c)) { n = X; while (idch(s[X])) X++; n = X - n; if (n > NAMELEN - 1) n = NAMELEN - 1; memcpy(t->s, s + X - n, n); t->s[n] = 0; t->k = isdigit(c) ? 2 : 1; return; }
    if (c == '"' || c == '\'') { for (X++; s[X] && s[X] != c; X++) if (s[X] == '\\' && s[X+1]) X++; if (s[X]) X++; t->k = 2; return; }
    if (c == '#') pp = 1; t->k = 3; t->c = c; X++;
}
static int type_word(Tok *t) { return t->k == 1 && in_list(types, t->s, strlen(t->s)); }
static int plain(Tok *t) { return t->k == 1 && !type_word(t) && !in_list(words, t->s, strlen(t->s)); }
static void scan_c(void) {
    static Tok a, b, p, t, n;                   /* the three before, this one, the next */
    int depth = 0, par = 0, fn = 0, count = 0, decl = 0, ext = 0, en = -1, sdepth = -1, wait = 0, ppl, npp; long wline = 0;
    L = X = com = pp = 0; memset(&a, 0, sizeof a); b = p = a; get(&t); npp = pp;
    while (t.k) {
        ppl = npp; get(&n); npp = pp; if (cur_fn < 0 && !stricmp(D->path, cur_path) && t.line >= cur_line) cur_fn = fn;
        if (ppl) { if (t.k == 1 && !strcmp(t.s, want)) found(p.k == 1 && !strcmp(p.s, "define") && b.c == '#' ? H_DEF : H_USE, t.line, fn); a = b; b = p; p = t; t = n; continue; }
        if (wait == 2) { found(t.c == '{' ? H_DEF : H_DECL, wline, fn); wait = 0; }
        if (!count && !par) { decl = type_word(&t) || (plain(&t) && (n.k == 1 || n.c == '*')); ext = t.k == 1 && !strcmp(t.s, "extern"); }
        if (t.k == 1 && !strcmp(t.s, want)) {
            int what = H_USE, d = 0, end = n.c && strchr(";=,[):", n.c) != NULL;
            if (p.c == '.' || (p.c == '>' && b.c == '-')) ;
            else if (en >= 0 && depth == en + 1 && (p.c == '{' || p.c == ',')) what = en ? H_LOCAL : H_DEF;
            else if (p.k == 1 && (!strcmp(p.s, "struct") || !strcmp(p.s, "union") || !strcmp(p.s, "enum"))) what = n.c == '{' ? H_DEF : H_USE;
            else if (!par && !depth && n.c == '(' && (p.k == 1 || p.c == '*')) { wait = 1; wline = t.line; what = -1; }
            else if (end) {
                if (type_word(&p) || (plain(&p) && !(par && depth))) d = 1;
                else if (p.c == '*') { Tok *q = b.c == '*' ? &a : &b; d = type_word(q) || q->c == '}' || (plain(q) && !(par && depth) && (q == &a || !a.k || type_word(&a) || (a.c && strchr(";{}(,", a.c)))); if (!d && !par && decl && b.c == ',') d = 1; }
                else if (p.c == ',' && decl && !par) d = 1; else if (p.c == '}' && n.c != ')') d = 1;
                if (d) what = sdepth >= 0 && depth > sdepth ? H_MEMBER : depth || par ? H_LOCAL : ext ? H_DECL : H_DEF;
            }
            if (what >= 0) found(what, t.line, fn);
        }
        count++;
        if (t.c == '(') par++; else if (t.c == ')') { if (par) par--; if (wait == 1 && !par) wait = 2; }
        else if (t.c == '{') { Tok *q = plain(&p) ? &b : &p; if (q->k == 1 && !strcmp(q->s, "enum")) en = depth; else if (q->k == 1 && (!strcmp(q->s, "struct") || !strcmp(q->s, "union")) && sdepth < 0) sdepth = depth; depth++; count = 0; }
        else if (t.c == '}') { if (depth) depth--; if (en == depth) en = -1; if (sdepth == depth) sdepth = -1; if (!depth) fn++; count = 0; }
        else if (t.c == ';' && !par) { count = 0; if (!depth) fn++; }
        a = b; b = p; p = t; t = n;
    }
}
static int asm_word(const char *s, char *b) { int n = 0; while (idch(s[n]) || s[n] == '.' || s[n] == '\\') n++; { int m = n > NAMELEN ? NAMELEN : n; memcpy(b, s, m); b[m] = 0; } return n; }
/* a size at the end of an operand (label.w) is not part of the name */
static int same_name(char *b, const char *n) { int l = strlen(b); if (!strcmp(b, n)) return 1; if (l > 2 && b[l-2] == '.' && strchr("wlbsWLBS", b[l-1])) { b[l-2] = 0; return !strcmp(b, n); } return 0; }
static void scan_s(void) {
    long y; int fn = 0, i, n, c; char w[NAMELEN + 2], op[NAMELEN + 2]; const char *s;
    for (y = 0; y < D->n; y++) {
        s = D->l[y]; if (*s == '*' || *s == ';') s = ""; i = 0; op[0] = 0;
        if (idch(*s) || *s == '.') { i = asm_word(s, w); if (*w != '.' && !isdigit(*w)) fn++; if (cur_fn < 0 && y >= cur_line && !stricmp(D->path, cur_path)) cur_fn = fn; if (!strcmp(w, want_s)) found(*w == '.' ? H_LOCAL : H_DEF, y, fn); }
        else if (cur_fn < 0 && y >= cur_line && !stricmp(D->path, cur_path)) cur_fn = fn;
        while ((c = s[i]) != 0 && c != ';') {
            if (c == '"' || c == '\'') { for (i++; s[i] && s[i] != c; i++) ; if (s[i]) i++; continue; }
            if (!idch(c) && c != '.') { i++; continue; } n = asm_word(s + i, w); i += n;
            if (same_name(w, want_s)) { if (!op[0] && s[i] == ':') found(H_DEF, y, fn); else found(!stricmp(op, "macro") ? H_DEF : !stricmp(op, "xdef") || !stricmp(op, "xref") || !stricmp(op, "global") || !stricmp(op, "public") ? H_DECL : H_USE, y, fn); }
            if (!op[0] && s[i] != ':') strcpy(op, w);
        }
    }
}

/* BASIC: names in any case, without the character for the type */
static void scan_b(void) {
    long y; int fn = 0;
    for (y = 0; y < D->n; y++) {
        const char *s = D->l[y]; int i = 0, j, first = 1, what = H_USE; char w[NAMELEN + 2];
        while (s[i]) {
            if (s[i] == '"') { for (i++; s[i] && s[i] != '"'; i++) ; if (s[i]) i++; continue; } if ((s[i] == '\'' && first) || (s[i] == '!' && i && s[i-1] == ' ')) break;
            if (!idch(s[i])) { i++; continue; } for (j = i; idch(s[j]); j++) ; { int n = j - i; if (n > NAMELEN) n = NAMELEN; memcpy(w, s + i, n); w[n] = 0; }
            if (first || what == H_DECL + 100) { if (!stricmp(w, "PROCEDURE") || !stricmp(w, "FUNCTION")) { fn++; if (cur_fn < 0 && y > cur_line && !stricmp(D->path, cur_path)) cur_fn = fn - 1; what = H_DEF; i = j; first = 0; continue; } if (!stricmp(w, "EXPORT")) { i = j; continue; } if (!stricmp(w, "DECLARE")) { what = H_DECL + 100; first = 0; i = j; continue; } if (!stricmp(w, "LOCAL")) what = H_LOCAL; else if (!stricmp(w, "DIM") || !stricmp(w, "GLOBAL") || !stricmp(w, "DOCUMENT")) what = H_DECL; else if (!stricmp(w, "REM")) break; }
            if (!stricmp(w, want) && !(i && s[i-1] == '.')) found(what == H_USE && first && s[j] == ':' ? H_DEF : what, y, fn);
            if (what == H_DEF) what = H_LOCAL;          /* the parameters */
            first = 0; i = j;
        }
    }
    if (cur_fn < 0 && !stricmp(D->path, cur_path)) cur_fn = fn;
}

/* ---- the files: the asked-from one, the project's, and what they include ---- */
#define MAXF 60
static char (*list)[130]; static int nlist; static char base_dir[130];
static int there(const char *p) { long h = Fopen(p, 0); if (h < 0) return 0; Fclose(h); return 1; }
static void add_file(const char *p) { int i; if (nlist == MAXF) return; for (i = 0; i < nlist; i++) if (!stricmp(list[i], p)) return; strcpy(list[nlist++], p); }
static void includes(void) {
    long y; for (y = 0; y < D->n; y++) { const char *s = D->l[y], *q; char f[70], p[210]; int n = 0, e; while (*s == ' ' || *s == '\t' || *s == '#') s++; if (strncmp(s, "include", 7) && strncmp(s, "INCLUDE", 7)) continue; for (q = s + 7; *q == ' ' || *q == '\t'; q++) ; e = *q == '<' ? '>' : *q; if (e != '>' && e != '"') continue; for (q++; *q && *q != e && n < 60; q++) f[n++] = *q == '/' ? '\\' : *q; f[n] = 0; sprintf(p, "%s%s", base_dir, f); if (strlen(p) < 128 && there(p)) { add_file(p); continue; } sprintf(p, "%sLIB\\%s", tool_dir, f); if (strlen(p) < 128 && there(p)) add_file(p); }
}
static int at_file;
static void all_files(void) {
    int i; static char p[140]; Doc *own; list = malloc(MAXF * 130L); if (!list) { cannot("the name cannot be looked up", "There is not enough memory."); return; }
    nlist = 0; strcpy(base_dir, have_prj ? prj_dir : cur_path); if (!have_prj) *(char *)leaf(base_dir) = 0; if (*cur_path) add_file(cur_path);
    if (have_prj) for (i = 0; i < prj.nfile; i++) if (is_source(prj.file[i])) { path_of(p, prj.file[i]); add_file(p); }
    graf_mouse(BUSYBEE, NULL);
    for (at_file = 0; at_file < nlist; at_file++) { D = doc_of(list[at_file]); own = NULL; if (!D) { D = own = doc_new(); if (!D) break; if (doc_load(D, list[at_file])) { doc_free(own); continue; } } includes(); i = is_source(list[at_file]); if (i == 1 && *want) scan_c(); if (i == 2) scan_s(); if (i == 3 && *want) scan_b(); if (own) doc_free(own); }
    graf_mouse(ARROW, NULL);
}
/* the name at the cursor, or the marked one; how it is written in the other language */
static int member;
static int ask(Win *w) {
    Doc *d = w->d; const char *s = d->l[d->cy]; int a = d->sel && d->ay == d->cy && d->ax < d->cx ? d->ax : d->cx, b, lang = is_source(d->path);
    if (!d->sel || d->ay != d->cy) while (a && (idch(s[a-1]))) a--; for (b = a; idch(s[b]); b++) ;
    if (lang == 2 && a && s[a-1] == '.') a--;
    if (b == a || isdigit(s[a]) || b - a > NAMELEN - 1) { app_alert(1, "[1][Please put the cursor on a|name first.][ OK ]"); return 0; }
    member = a && (s[a-1] == '.' || (a > 1 && s[a-1] == '>' && s[a-2] == '-'));
    memcpy(want_s, s + a, b - a); want_s[b-a] = 0; if (lang == 2) strcpy(want, *want_s == '_' ? want_s + 1 : ""); else { strcpy(want, want_s); want_s[0] = '_'; strcpy(want_s + 1, want); }
    cur_path = d->path; cur_line = d->cy; cur_fn = -1; return 1;
}
/* an object of a form (form_object), or a routine that a form or the menu calls: with show 1 opens the place */
static int in_forms(int uses) {
    int i, k, n = 0; char p[140], b[200]; Form *f = malloc(sizeof(Form)); if (!f || !have_prj) { free(f); return 0; }
    for (i = 0; i < prj.nfile; i++) if (has_ext(prj.file[i], ".FRM")) {
        Design *open; path_of(p, prj.file[i]); open = design_of(p); if (open) *f = open->f; else if (frm_load(f, p)) continue;
        for (k = -1; k < f->n; k++) {
            Ctl *c = &f->c[k < 0 ? 0 : k]; if (k < 0) sprintf(b, "frm_%s", f->name); else sprintf(b, "%s_%s", f->name, c->name);
            if (!strcmp(b, want)) { n++; if (!uses) { free(f); open_object(p, k); return 1; } sprintf(b, "defined  in line %d of \"%s\": the %s", k + 2, p, k < 0 ? "form" : ct_name[c->type]); output(b); }
            if (uses && (k < 0 ? !strcmp(f->open, want) || !strcmp(f->close, want) || !strcmp(f->key, want) || !strcmp(f->done, want) || !strcmp(f->draw, want) || !strcmp(f->click, want) || !strcmp(f->load, want) || !strcmp(f->save, want) : !strcmp(c->click, want) || !strcmp(c->change, want) || !strcmp(c->draw, want))) { n++; sprintf(b, "used     in line %d of \"%s\": %s %s", k + 2, p, k < 0 ? "form" : ct_name[c->type], k < 0 ? f->name : c->name); output(b); }
        }
    }
    if (uses) for (i = 0; i < prj.nmenu; i++) if (prj.menu[i].click[0] && !strcmp(prj.menu[i].click, want)) { char t[42], *q; strcpy(t, prj.menu[i].text); q = strchr(t, '\t'); if (q) *q = 0; n++; sprintf(b, "used     by the menu entry %s", t); output(b); }
    free(f); return n;
}
static int best, best_file; static long best_line;
static void choose(int what, long line, int fn) {
    int s = what == H_DEF ? 4 : what == H_DECL ? 3 : what == H_MEMBER ? (member ? 6 : 1) : 0; if (what == H_LOCAL) s = !at_file && line <= cur_line && fn == (cur_fn < 0 ? fn : cur_fn) ? 5 : 0;
    if (member && what != H_MEMBER) s = s ? 1 : 0; if (!at_file && line == cur_line && s) s = 0;       /* there already: another one */
    if (s && (s > best || (s == 5 && best == 5))) { best = s; best_file = at_file; best_line = line; }
}
static int fn_ok(int fn) { return !at_file || cur_fn < 0 || fn == cur_fn; }
void look_declared(void) {
    Win *w = win_top(); char p[130]; if (!w || w->kind != W_EDIT || !ask(w) || in_forms(0)) return;
    best = 0; found = choose; all_files(); if (!list) return; strcpy(p, list[best_file < nlist ? best_file : 0]); free(list); list = NULL;
    if (best) open_file(p, best_line + 1); else app_alert(1, "[1][No other place declares|that name.][ OK ]");
}
static int nfound; static long last_line; static int last_file;
static void tell(int what, long line, int fn) {
    char b[330], *s = D->l[line]; (void)fn; (void)fn_ok; if (what == H_USE && !strncmp(list[at_file], tool_dir, strlen(tool_dir)) && !strncmp(list[at_file] + strlen(tool_dir), "LIB\\", 4)) return;      /* the library's own doings */
    if (nfound && line == last_line && at_file == last_file) return; last_line = line; last_file = at_file; nfound++; while (*s == ' ' || *s == '\t') s++; sprintf(b, "%s in line %ld of \"%s\": %.100s", hname[what], line + 1, list[at_file], s); { char *q; for (q = b; *q; q++) if (*q == '\t') *q = ' '; } output_more(b);
}
void look_used(void) {
    Win *w = win_top(); char b[80]; static char here[130]; if (!w || w->kind != W_EDIT || !ask(w)) return; strcpy(here, cur_path); cur_path = here; output_clear();
    sprintf(b, "%s:", *want ? want : want_s); output(b); nfound = 0; nfound = in_forms(1); { int k = nfound; nfound = 0; found = tell; all_files(); free(list); list = NULL; nfound += k; } sprintf(b, nfound == 1 ? "%d place." : "%d places. Double-click a line to go there.", nfound); output(b);
}
