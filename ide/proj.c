#include "proj.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
const char *const ct_name[CT_KINDS] = { "button", "check", "radio", "label", "edit", "box", "list", "canvas", "combo", "spin", "slider", "progress", "tabs" };
static const struct { const char *s; int f; } flagn[] = { { "default", CF_DEFAULT }, { "cancel", CF_CANCEL }, { "disabled", CF_DISABLED }, { "hidden", CF_HIDDEN }, { "checked", CF_CHECKED }, { "close", CF_CLOSE } };
#define NFLAG 6
static const char *const cpu_name[CPU_KINDS] = { "68000", "68030", "68030+68882", "68040" }, *const cpu_opt[CPU_KINDS] = { "", " -m68030", " -m68030 -m68882", " -m68040" };
static const char *const kind_name[PK_KINDS] = { "form", "document", "documents", "accessory", "gem" }, *const form_name[] = { "window", "dialog", "document" };
const char *prj_ext(const Proj *p) { return !p->forms ? p->kind == PK_GEM ? "PRG" : "TOS" : p->kind == PK_ACCESSORY ? "ACC" : "PRG"; }
int in_library(const char *s) { return !*s || !strcmp(s, "app_quit") || !strncmp(s, "doc_menu_", 9) || !strncmp(s, "win_menu_", 9); }
static char err[120];
static const char *bad(const char *what, int line) { sprintf(err, "line %d: %.80s", line, what); return err; }

int has_ext(const char *f, const char *e) { int a = (int)strlen(f), b = (int)strlen(e), i; if (a < b) return 0; for (i = 0; i < b; i++) if (toupper((unsigned char)f[a-b+i]) != toupper((unsigned char)e[i])) return 0; return 1; }
int is_name(const char *s) { int i; if (!isalpha((unsigned char)*s) && *s != '_') return 0; for (i = 0; s[i]; i++) if (!isalnum((unsigned char)s[i]) && s[i] != '_') return 0; return i < NAMELEN; }

/* ---- reading: words, numbers, "strings", key=word ---- */
static char *word(char **pp, char *b, int size) {       /* the next word or string; NULL at the end */
    char *p = *pp; int n = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == ';' || *p == '\n' || *p == '\r') return NULL;
    if (*p == '"') {
        for (p++; *p && *p != '"' && *p != '\n'; p++) { char c = *p; if (c == '\\' && p[1]) { c = *++p; if (c == 'n') c = '\n'; else if (c == 't') c = '\t'; } if (n < size - 1) b[n++] = c; }
        if (*p == '"') p++;
    } else while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') { if (n < size - 1) b[n++] = *p; p++; }
    b[n] = 0; *pp = p; return b;
}
static int number(char **pp, short *v) { char b[20]; if (!word(pp, b, sizeof b) || (!isdigit((unsigned char)*b) && *b != '-')) return 0; *v = (short)atoi(b); return 1; }
static int key_is(const char *w, const char *k, char *to, int size) { size_t n = strlen(k); if (strncmp(w, k, n) || w[n] != '=') return 0; strncpy(to, w + n + 1, (size_t)size - 1); to[size-1] = 0; return 1; }

const char *prj_load(Proj *p, const char *path) {
    FILE *f = fopen(path, "r"); char l[300], w[80], *q; int n = 0; const char *e = NULL; Menu *m;
    if (!f) return "The file can't be opened.";
    memset(p, 0, sizeof *p);
    while (!e && fgets(l, sizeof l, f)) {
        n++; q = l; if (!word(&q, w, sizeof w)) continue;
        if (!strcmp(w, "project")) { if (!word(&q, p->name, sizeof p->name)) e = bad("name expected", n); }
        else if (!strcmp(w, "about")) word(&q, p->about, sizeof p->about);
        else if (!strcmp(w, "type")) { if (!word(&q, w, sizeof w)) e = bad("type expected", n); else if (!strcmp(w, "asm")) p->type = PT_ASM; else if (!strcmp(w, "c")) p->type = PT_C; else if (!strcmp(w, "mixed")) p->type = PT_MIXED; else if (!strcmp(w, "basic")) p->type = PT_BASIC; else e = bad("type is asm, c, mixed or basic", n); }
        else if (!strcmp(w, "cpu")) { int i; if (!word(&q, w, sizeof w)) *w = 0; for (i = 0; i < CPU_KINDS && strcmp(w, cpu_name[i]); i++) ; if (i == CPU_KINDS) e = bad("cpu is 68000, 68030, 68030+68882 or 68040", n); else p->cpu = (short)i; }
        else if (!strcmp(w, "init")) word(&q, p->init, NAMELEN);
        else if (!strcmp(w, "forms")) number(&q, &p->forms);
        else if (!strcmp(w, "kind")) { int i; if (!word(&q, w, sizeof w)) *w = 0; for (i = 0; i < PK_KINDS && strcmp(w, kind_name[i]); i++) ; if (i == PK_KINDS) e = bad("kind is form, document, documents, accessory or gem", n); else p->kind = (short)i; }
        else if (!strcmp(w, "multitask")) number(&q, &p->multitask);
        else if (!strcmp(w, "file")) { if (p->nfile == MAXFILE) e = bad("too many files", n); else if (!word(&q, p->file[p->nfile], 64)) e = bad("file name expected", n); else p->nfile++; }
        else if (!strcmp(w, "menu") || !strcmp(w, "item") || !strcmp(w, "line")) {
            if (p->nmenu == MAXMENU - 1) { e = bad("too many menu items", n); break; }
            m = &p->menu[p->nmenu++]; m->kind = *w == 'm' ? MK_TITLE : *w == 'i' ? MK_ITEM : MK_LINE;
            if (m->kind != MK_LINE && !word(&q, m->text, sizeof m->text)) e = bad("text expected", n);
            while (!e && word(&q, w, sizeof w)) if (!key_is(w, "click", m->click, NAMELEN)) e = bad("click=name expected", n);
        } else e = bad("unknown word", n);
    }
    fclose(f); if (!e && !*p->name) e = "This is not a project file."; return e;
}
static void put_str(FILE *f, const char *s) { fputc('"', f); for (; *s; s++) { if (*s == '\n') fputs("\\n", f); else if (*s == '\t') fputs("\\t", f); else { if (*s == '"' || *s == '\\') fputc('\\', f); fputc(*s, f); } } fputc('"', f); }
static const char *closed(FILE *f) { int e = ferror(f); if (fclose(f) || e) return "The disk is full or write-protected."; return NULL; }
const char *prj_save(const Proj *p, const char *path) {
    static const char *const t[] = { "asm", "c", "mixed", "basic" }; FILE *f = fopen(path, "w"); int i; if (!f) return "The file can't be written.";
    fputs("; SpIDE project\nproject ", f); put_str(f, p->name); fputs("\nabout ", f); put_str(f, p->about); fprintf(f, "\ntype %s\nforms %d\n", t[p->type], p->forms); if (p->kind) fprintf(f, "kind %s\n", kind_name[p->kind]); if (p->multitask) fputs("multitask 1\n", f); if (p->cpu) fprintf(f, "cpu %s\n", cpu_name[p->cpu]); if (*p->init) fprintf(f, "init %s\n", p->init);
    for (i = 0; i < p->nfile; i++) { fputs("file ", f); put_str(f, p->file[i]); fputc('\n', f); }
    for (i = 0; i < p->nmenu; i++) { const Menu *m = &p->menu[i]; if (m->kind == MK_LINE) { fputs(" line\n", f); continue; } fputs(m->kind == MK_TITLE ? "menu " : " item ", f); put_str(f, m->text); if (*m->click) fprintf(f, " click=%s", m->click); fputc('\n', f); }
    return closed(f);
}
static void item(Proj *p, int kind, const char *text, const char *click) { Menu *m = &p->menu[p->nmenu++]; m->kind = (short)kind; strcpy(m->text, text); strcpy(m->click, click); }
void prj_new(Proj *p, const char *name, int type, int forms, int kind) {
    memset(p, 0, sizeof *p); strncpy(p->name, name, NAMELEN - 1); p->type = (short)type; p->forms = (short)forms; p->multitask = 1;
    p->kind = (short)(forms || kind == PK_GEM ? kind : 0); if (!forms || kind == PK_ACCESSORY) return;      /* accessories have no menu */
    item(p, MK_TITLE, "File", "");
    if (kind == PK_DOCUMENT || kind == PK_DOCUMENTS) { item(p, MK_ITEM, "New\t^N", "doc_menu_new"); item(p, MK_ITEM, "Open...\t^O", "doc_menu_open"); item(p, MK_LINE, "", ""); item(p, MK_ITEM, "Save\t^S", "doc_menu_save"); item(p, MK_ITEM, "Save as...", "doc_menu_save_as"); if (kind == PK_DOCUMENTS) { item(p, MK_LINE, "", ""); item(p, MK_ITEM, "Close\t^U", "doc_menu_close"); } item(p, MK_LINE, "", ""); }
    item(p, MK_ITEM, "Quit\t^Q", "app_quit");
    if (kind == PK_DOCUMENTS) { item(p, MK_TITLE, "Window", ""); item(p, MK_ITEM, "Tile", "win_menu_tile"); item(p, MK_ITEM, "Cascade", "win_menu_cascade"); item(p, MK_ITEM, "Next\t^W", "win_menu_next"); }
}
const char *frm_load(Form *f, const char *path) {
    FILE *h = fopen(path, "r"); char l[400], w[100], *q; int n = 0, i, k; const char *e = NULL; Ctl *c;
    if (!h) return "The file can't be opened.";
    memset(f, 0, sizeof *f);
    while (!e && fgets(l, sizeof l, h)) {
        n++; q = l; if (!word(&q, w, sizeof w)) continue;
        if (!strcmp(w, "form")) {
            if (!word(&q, f->name, NAMELEN) || !word(&q, f->title, sizeof f->title) || !word(&q, w, sizeof w)) { e = bad("form name \"title\" window|dialog|document w h", n); break; }
            for (f->kind = 0; f->kind < 3 && strcmp(w, form_name[f->kind]); f->kind++) ; if (f->kind == 3) { e = bad("window, dialog or document expected", n); break; } if (!number(&q, &f->w) || !number(&q, &f->h)) e = bad("size expected", n);
            while (!e && word(&q, w, sizeof w)) if (!strcmp(w, "modal")) f->block = 1; else if (!strcmp(w, "remember")) f->remember = 1; else if (!key_is(w, "done", f->done, NAMELEN) && !key_is(w, "open", f->open, NAMELEN) && !key_is(w, "close", f->close, NAMELEN) && !key_is(w, "key", f->key, NAMELEN) && !key_is(w, "draw", f->draw, NAMELEN) && !key_is(w, "click", f->click, NAMELEN) && !key_is(w, "load", f->load, NAMELEN) && !key_is(w, "save", f->save, NAMELEN) && !key_is(w, "files", f->files, sizeof f->files)) e = bad("open=, close=, key=, done=, draw=, click=, load=, save=, files= or modal expected", n);
            continue;
        }
        for (k = 0; k < CT_KINDS && strcmp(w, ct_name[k]); k++) ;
        if (k == CT_KINDS) { e = bad("unknown word", n); break; }
        if (f->n == MAXCTL) { e = bad("too many controls", n); break; }
        c = &f->c[f->n++]; c->type = (short)k;
        if (!word(&q, c->name, NAMELEN) || !number(&q, &c->x) || !number(&q, &c->y) || !number(&q, &c->w) || !number(&q, &c->h) || !word(&q, c->text, sizeof c->text)) { e = bad("name x y w h \"text\" expected", n); break; }
        while (!e && word(&q, w, sizeof w)) {
            char t[12]; if (key_is(w, "click", c->click, NAMELEN) || key_is(w, "change", c->change, NAMELEN) || key_is(w, "draw", c->draw, NAMELEN)) continue;
            if (key_is(w, "page", t, sizeof t)) { c->page = (short)atoi(t); continue; }
            if (key_is(w, "max", t, sizeof t)) { c->max = (short)atoi(t); continue; }
            for (i = 0; i < NFLAG && strcmp(w, flagn[i].s); i++) ;
            if (i == NFLAG) e = bad("unknown property", n); else c->flags |= (short)flagn[i].f;
        }
    }
    fclose(h); if (!e && !*f->name) e = "This is not a form file."; return e;
}
const char *frm_save(const Form *f, const char *path) {
    FILE *h = fopen(path, "w"); int i, k; if (!h) return "The file can't be written.";
    fprintf(h, "; SpIDE form\nform %s ", f->name); put_str(h, f->title); fprintf(h, " %s %d %d", form_name[f->kind], f->w, f->h);
    if (f->block) fputs(" modal", h); if (f->remember) fputs(" remember", h); if (*f->done) fprintf(h, " done=%s", f->done); if (*f->open) fprintf(h, " open=%s", f->open); if (*f->close) fprintf(h, " close=%s", f->close); if (*f->key) fprintf(h, " key=%s", f->key); if (*f->draw) fprintf(h, " draw=%s", f->draw); if (*f->click) fprintf(h, " click=%s", f->click); if (*f->load) fprintf(h, " load=%s", f->load); if (*f->save) fprintf(h, " save=%s", f->save); if (*f->files) fprintf(h, " files=%s", f->files); fputc('\n', h);
    for (i = 0; i < f->n; i++) {
        const Ctl *c = &f->c[i]; fprintf(h, "%s %s %d %d %d %d ", ct_name[c->type], c->name, c->x, c->y, c->w, c->h); put_str(h, c->text);
        for (k = 0; k < NFLAG; k++) if (c->flags & flagn[k].f) fprintf(h, " %s", flagn[k].s);
        if (c->max) fprintf(h, " max=%d", c->max); if (c->page) fprintf(h, " page=%d", c->page); if (*c->click) fprintf(h, " click=%s", c->click); if (*c->change) fprintf(h, " change=%s", c->change); if (*c->draw) fprintf(h, " draw=%s", c->draw); fputc('\n', h);
    }
    return closed(h);
}
void frm_new(Form *f, const char *name, int kind) {
    memset(f, 0, sizeof *f); strncpy(f->name, name, NAMELEN - 1); strncpy(f->title, name, 40); f->title[0] = (char)toupper((unsigned char)f->title[0]); f->kind = (short)kind; f->w = 320; f->h = kind == FM_DIALOG ? 128 : 192; if (kind == FM_DOCUMENT) { f->w = 480; f->h = 256; }
    if (kind == FM_DIALOG) { Ctl *c = f->c; f->n = 2; strcpy(c->name, "ok"); strcpy(c->text, "OK"); c->x = 128; c->y = 96; c->w = 80; c->h = 16; c->flags = CF_DEFAULT | CF_CLOSE; c++; strcpy(c->name, "cancel"); strcpy(c->text, "Cancel"); c->x = 224; c->y = 96; c->w = 80; c->h = 16; c->flags = CF_CANCEL; }
}

/* ---- program data ---- */
static void bytes(FILE *f, const char *lab, const char *s) { int i; fprintf(f, "%s:", lab); for (i = 0; s[i]; i++) fprintf(f, i % 16 ? ",%d" : i ? "\n\tdc.b\t%d" : "\tdc.b\t%d", (unsigned char)s[i]); fputs(i ? ",0\n" : "\tdc.b\t0\n", f); }
static const char *lab(const char *h, char *b) { if (*h) sprintf(b, "_%s", h); else strcpy(b, "0"); return b; }
static int strnicmp_(const char *a, const char *b, size_t n) { for (; n; n--, a++, b++) if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) return 1; return 0; }
/* EXPORTS.H: what a BASIC file offers to C and assembler */
static const char *of_type(char c) { return c == '%' || c == '!' ? "int " : c == '&' ? "short " : c == '|' ? "unsigned char " : c == '$' ? "const char *" : "double "; }
static int exports(const Proj *p, const char *dir) {
    char t[300], l[300], *q; FILE *o = NULL, *f; int i, n, fn; for (i = 0; i < p->nfile && !has_ext(p->file[i], ".BAS"); i++) ; if (i == p->nfile) return 0;
    sprintf(t, "%s%s", strchr(p->file[i], ':') ? "" : dir, p->file[i]); f = fopen(t, "r"); if (!f) return 0; sprintf(t, "%sEXPORTS.H", dir); o = fopen(t, "w"); if (!o) { fclose(f); return 0; }
    fprintf(o, "/* made by SpIDE from %s: what is marked EXPORT there. Changes here are lost */\n#ifndef EXPORTS_H\n#define EXPORTS_H\n", p->file[i]);
    while (fgets(l, sizeof l, f)) {
        q = l; if (!word(&q, t, sizeof t) || strnicmp_(t, "EXPORT", 7) || !word(&q, t, sizeof t)) continue; fn = !strnicmp_(t, "FUNCTION", 9); while (*q == ' ' || *q == '\t') q++;
        for (n = 0; isalnum((unsigned char)q[n]) || q[n] == '_'; n++) ; if (!n) continue; fprintf(o, "%s%.*s(", fn ? of_type(q[n]) : "void ", n, q); q += n; while (*q && *q != '(' && *q != '\n' && *q != ' ') q++; while (*q == ' ') q++;
        if (*q == '(') for (q++, i = 0; ; i++) { while (*q == ' ') q++; for (n = 0; isalnum((unsigned char)q[n]) || q[n] == '_'; n++) ; if (!n) { if (!i) fputs("void", o); break; } fprintf(o, "%s%s%.*s", i ? ", " : "", of_type(q[n]), n, q); q += n; while (*q && *q != ',' && *q != ')' && *q != '\n') q++; if (*q != ',') break; q++; } else fputs("void", o);
        fputs(");\n", o);
    }
    fputs("#endif\n", o); fclose(o); fclose(f); return 1;
}
static void routine(FILE *h, const char *s) { if (*s && !in_library(s)) fprintf(h, "/* routine %s */\n", s); }       /* for BASIC */
const char *prj_generate(const Proj *p, const char *dir, const char *lib, int debug) {
    char path[300], a[40], b[40], c[40]; FILE *s, *h; Form *f; int ex, i, k, n = 0, widgets = 0, docs = 0, places = 0; const char *e; const char *r;
    sprintf(path, "%sBUILD.RSP", dir); s = fopen(path, "w"); if (!s) return "BUILD.RSP can't be written.";
    if (p->forms) fputs("-forms ", s); fprintf(s, "-quiet -L%s -I%s%s%s%s -o \"%sBUILD.S\"\n", lib, *dir ? dir : ".", cpu_opt[p->cpu], debug ? " -g" : "", p->type == PT_ASM && !p->forms ? " -nostart" : p->forms && p->kind == PK_ACCESSORY ? " -acc" : "", dir);
    if (debug) fprintf(s, "\"-dbg=%sBUILD.DBG\"\n", dir);
    for (i = 0; i < p->nfile; i++) if (has_ext(p->file[i], ".C") || has_ext(p->file[i], ".BAS") || has_ext(p->file[i], ".S")) fprintf(s, "\"%s%s\"\n", dir, p->file[i]);
    if (p->forms) fprintf(s, "\"%sFORMS.S\"\n", dir);
    if ((r = closed(s))) return r; ex = exports(p, dir);
    if (!p->forms) return NULL;
    f = malloc(sizeof *f); if (!f) return "Not enough memory.";
    sprintf(path, "%sFORMS.S", dir); s = fopen(path, "w"); sprintf(path, "%sFORMS.H", dir); h = fopen(path, "w"); if (!s || !h) { free(f); return "FORMS.S or FORMS.H can't be written."; }
    for (i = 0; i < p->nfile && !has_ext(p->file[i], ".BAS"); i++) ;
    fprintf(s, "; made by SpIDE from the project's forms: changes here are lost\n\tsection\ttext\n_main:%s\tjmp\t_app_run\n\tsection\tdata\n\teven\n", i < p->nfile ? "\tjsr\t_b_start\n" : "");
    fputs("/* made by SpIDE from the project's forms: changes here are lost */\n#ifndef FORMS_H\n#define FORMS_H\n#include <form.h>\n", h); if (ex) fputs("#include \"EXPORTS.H\"\n", h);
    for (i = 0; i < p->nfile; i++) if (has_ext(p->file[i], ".FRM")) {
        sprintf(path, "%s%s", dir, p->file[i]); e = frm_load(f, path); if (e) { static char m[200]; sprintf(m, "%s: %s", p->file[i], e); fclose(s); fclose(h); free(f); return m; }
        n++; fprintf(h, "extern FORM frm_%s;\n", f->name); { const char *r_[8]; r_[0] = f->open; r_[1] = f->close; r_[2] = f->key; r_[3] = f->done; r_[4] = f->draw; r_[5] = f->click; r_[6] = f->load; r_[7] = f->save; for (k = 0; k < 8; k++) routine(h, r_[k]); for (k = 0; k < f->n; k++) { routine(h, f->c[k].click); routine(h, f->c[k].change); routine(h, f->c[k].draw); } }
        fprintf(s, "\teven\n_frm_%s:\n\tdc.l\t.n,.t\n\tdc.w\t%d,%d,%d,%d\n\tdc.l\t%s,%s", f->name, f->kind, f->w, f->h, f->n, f->n ? ".c" : "0", lab(f->open, a)); fprintf(s, ",%s,%s", lab(f->close, a), lab(f->key, b)); fprintf(s, ",%s\n\tdc.w\t%d\n\tdcb.w\t10,0\n\tdcb.l\t5,0\n", lab(f->done, a), f->block); fprintf(s, "\tdc.l\t%s,%s", lab(f->draw, a), lab(f->click, b)); fprintf(s, ",%s,%s,.f\n\tdcb.l\t5,0\n\tdc.w\t%d\n.c:\n", lab(f->load, a), lab(f->save, b), f->remember); places |= f->remember; if (f->kind == FM_DOCUMENT && !docs) { docs = 1; fputs("#include <doc.h>\n", h); }
        for (k = 0; k < f->n; k++) { Ctl *q = &f->c[k]; fprintf(s, "\tdc.w\t%d,%d,%d,%d,%d,%d,%d\n\tdc.l\t.t%d,%s,%s,%s,.n%d,0,_frm_%s\n\tdc.w\t0,0,%d\n\tdcb.l\t4,0\n", q->type, q->x, q->y, q->w, q->h, q->flags, q->max, k, lab(q->click, a), lab(q->change, b), lab(q->draw, c), k, f->name, q->page); if (q->type >= CT_COMBO) widgets = 1; fprintf(h, "extern CONTROL %s_%s;\n", f->name, q->name); }
        bytes(s, ".n", f->name); bytes(s, ".t", f->title); bytes(s, ".f", f->files);
        for (k = 0; k < f->n; k++) { sprintf(a, ".n%d", k); bytes(s, a, f->c[k].name); sprintf(a, ".t%d", k); bytes(s, a, f->c[k].text); }
        for (k = 0; k < f->n; k++) fprintf(s, "_%s_%s\tequ\t_frm_%s+%d\n", f->name, f->c[k].name, f->name, 120 + 64 * k);
    }
    fputs("\teven\n_app_forms:\n", s); for (i = 0; i < p->nfile; i++) if (has_ext(p->file[i], ".FRM")) { sprintf(path, "%s%s", dir, p->file[i]); frm_load(f, path); fprintf(s, "\tdc.l\t_frm_%s\n", f->name); }
    fprintf(s, "\tdc.l\t0\n_app_init:\tdc.l\t%s\n_app_multitask:\tdc.w\t%d\n_app_multidoc:\tdc.w\t%d\n_doc_hook:\tdc.l\t%s\n_place_hook:\tdc.l\t%s\n_alert_hook:\tdc.l\t%s\n_widget_draw:\tdc.l\t%s\n_widget_click:\tdc.l\t%s\n_app_menu:\n", lab(p->init, a), p->multitask, p->kind == PK_DOCUMENTS, docs ? "__doc_event" : "0", places ? "__place_form" : "0", p->multitask ? "_alert_window" : "0", widgets ? "__widget_draw" : "0", widgets ? "__widget_click" : "0");
    for (i = 0; i < p->nmenu; i++) { const Menu *m = &p->menu[i]; if (*m->click && !in_library(m->click)) { fprintf(s, "_menu_%s:\n", m->click); fprintf(h, "extern MENUITEM menu_%s;\n", m->click); } fprintf(s, "\tdc.w\t%d\n\tdc.l\tMT%d,%s\n\tdc.w\t0\n", m->kind, i, lab(m->click, a)); }
    fputs("\tdc.w\t3\n\tdc.l\t0,0\n\tdc.w\t0\n", s);
    for (i = 0; i < p->nmenu; i++) routine(h, p->menu[i].click); routine(h, p->init); fclose(h); free(f); sprintf(path, "%sFORMS.H", dir); h = fopen(path, "a"); if (!h) { fclose(s); return "FORMS.H can't be written."; } fputs("#endif\n", h);
    for (i = 0; i < p->nmenu; i++) { sprintf(a, "MT%d", i); bytes(s, a, p->menu[i].text); }
    { char ab[260]; bytes(s, "_app_name", p->name); if (*p->about) { char t[170]; int j; strcpy(t, p->about); for (j = 0; t[j]; j++) if (t[j] == '\n') t[j] = '|'; else if (t[j] == '[' || t[j] == ']' || t[j] == '|') t[j] = ' '; sprintf(ab, "[0][%s][OK]", t); } else sprintf(ab, "[0][%s][OK]", p->name); bytes(s, "_app_about", ab); }
    e = closed(s); r = closed(h); return e ? e : r ? r : n ? NULL : "The project has no form yet.";
}

/* ---- handlers in source files ---- */
int lang_of(const char *f) { return has_ext(f, ".C") ? 1 : has_ext(f, ".BAS") ? 2 : 0; }
int find_in_line(const char *l, const char *name, int c) {      /* is this the line that defines it? */
    int n = (int)strlen(name); const char *p;
    if (!c) { if (*l == '_') l++; return !strncmp(l, name, (size_t)n) && l[n] == ':'; }
    if (c == 2) { while (*l == ' ' || *l == '\t') l++; if (strnicmp_(l, "PROCEDURE", 9) || (l[9] != ' ' && l[9] != '\t')) return 0; for (l += 9; *l == ' ' || *l == '\t'; l++) ; return !strnicmp_(l, name, (size_t)n) && !isalnum((unsigned char)l[n]) && l[n] != '_'; }
    if (*l == ' ' || *l == '\t' || *l == '#' || *l == '/' || *l == '}') return 0;
    p = strstr(l, name); if (!p || p == l || isalnum((unsigned char)p[-1]) || p[-1] == '_') return 0;
    p += n; while (*p == ' ') p++;
    return *p == '(' && !strchr(p, ';');
}
int find_handler(const char *path, const char *name) {
    FILE *f = fopen(path, "r"); char l[256]; int n = 0, r = 0; if (!f) return 0;
    while (!r && fgets(l, sizeof l, f)) { n++; if (find_in_line(l, name, lang_of(path))) r = n; }
    fclose(f); return r;
}
const char *add_handler(const char *path, const char *name) {
    FILE *f; if (find_handler(path, name)) return NULL;
    f = fopen(path, "a"); if (!f) return "The source file can't be written.";
    if (has_ext(path, ".BAS")) fprintf(f, "\nPROCEDURE %s\n\nRETURN\n", name);
    else if (has_ext(path, ".C")) fprintf(f, "\nvoid %s(FORM *f, CONTROL *c)\n{\n}\n", name); else fprintf(f, "\n; 4(sp) = the form, 8(sp) = the control\n_%s:\n\trts\n", name);
    return closed(f);
}
