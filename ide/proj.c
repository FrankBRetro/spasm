#include "proj.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
const char *const ct_name[CT_KINDS] = { "button", "check", "radio", "label", "edit", "box", "list", "canvas", "combo", "spin", "slider", "progress", "tabs", "image", "icon", "table", "files", "toolbar", "date", "grid", "pages" };
static const char *const across_name[] = { "left", "centre", "right", "stretch" }, *const down_name[] = { "top", "middle", "bottom", "stretch" };
static const struct { const char *s; int f; } flagn[] = { { "default", CF_DEFAULT }, { "cancel", CF_CANCEL }, { "disabled", CF_DISABLED }, { "hidden", CF_HIDDEN }, { "checked", CF_CHECKED }, { "close", CF_CLOSE }, { "bar", CF_BAR }, { "small", CF_SMALL }, { "secret", CF_SECRET } };
#define NFLAG 9
static const char *const cpu_name[CPU_KINDS] = { "68000", "68030", "68030+68882", "68040", "8086", "386", "386+387", "native" }, *const cpu_opt[CPU_KINDS] = { "", " -m68030", " -m68030 -m68882", " -m68040", " -m16", " -m32", " -m32 -m387", "" };
int prj_native;
#define NATIVE(p) (prj_native || (p)->cpu == CPU_NATIVE)
static const char *const kind_name[PK_KINDS] = { "form", "document", "documents", "accessory", "gem", "background" }, *const form_name[] = { "window", "dialog", "document", "background" };
int glass_of(const char *s) { int n = atoi(s); return !strcmp(s, "yes") ? 1 : !strcmp(s, "no") ? 2 : n >= 10 && n < 100 ? n : 0; }
void glass_say(int g, char *b) { if (g < 10) strcpy(b, g == 1 ? "yes" : g ? "no" : ""); else sprintf(b, "%d", g); }
static const char *const op_name[OP_KINDS] = { "hints", "keyboard", "themes", "looks", "glass", "svg" };
int prj_options(const char *s) { int o = 0, i; while (*s) { int m = (int)strcspn(s, ","); for (i = 0; i < OP_KINDS && !((int)strlen(op_name[i]) == m && !strncmp(op_name[i], s, (size_t)m)); i++) ; if (i == OP_KINDS) return -1; o |= 1 << i; s += m; if (*s) s++; } return o; }
int prj_has(const Proj *p) { int o = p->with, i; for (i = 0; i < p->nmenu; i++) { if (!strcmp(p->menu[i].click, "theme_choose")) o |= OP_THEMES; if (!strcmp(p->menu[i].click, "hints_menu")) o |= OP_HINTS; } if (PC_(p->cpu) && p->cpu != CPU_8086 && o & OP_THEMES) o |= OP_LOOKS; o &= ~p->without; if (PC_(p->cpu)) o &= ~(OP_GLASS | OP_SVG); if (!(o & OP_THEMES)) o &= ~(OP_LOOKS | OP_GLASS); return o; }
void prj_want(Proj *p, int o, int on) { if (on) { p->with |= (short)o; p->without &= (short)~o; } else { p->with &= (short)~o; if (prj_has(p) & o) p->without |= (short)o; } }
const char *prj_ext(const Proj *p) { if (PC_(p->cpu)) return p->forms || p->kind == PK_GEM ? "APP" : "EXE"; return !p->forms ? p->kind == PK_GEM ? "PRG" : "TOS" : p->kind == PK_ACCESSORY ? "ACC" : "PRG"; }
int in_library(const char *s) { return !*s || !strcmp(s, "app_quit") || !strncmp(s, "doc_menu_", 9) || !strncmp(s, "win_menu_", 9) || !strcmp(s, "theme_choose") || !strcmp(s, "hints_menu"); }
static char err[120]; static const char *const part_name[] = { "title", "close", "full", "size", "icon", "right", "bottom" };
int form_parts(const Form *f) { if (f->kind == FM_DESKTOP) return 0; if (f->kind == FM_DOCUMENT) return PT_SET - 1; if (f->parts & PT_SET) return f->parts & (PT_SET - 1); return PT_TITLE | (f->block ? 0 : PT_CLOSE | PT_ICON) | (f->sizable ? PT_FULL | PT_SIZE : 0); }
static const char *bad(const char *what, int line) { sprintf(err, "line %d: %.80s", line, what); return err; }

int has_ext(const char *f, const char *e) { int a = (int)strlen(f), b = (int)strlen(e), i; if (a < b) return 0; for (i = 0; i < b; i++) if (toupper((unsigned char)f[a-b+i]) != toupper((unsigned char)e[i])) return 0; return 1; }
int is_name(const char *s) { int i; if (!isalpha((unsigned char)*s) && *s != '_') return 0; for (i = 0; s[i]; i++) if (!isalnum((unsigned char)s[i]) && s[i] != '_') return 0; return i < NAMELEN; }

/* ---- reading: words, numbers, "strings", key=word ---- */
static int cut_off;                             /* a word was longer than there is room for */
static char *word(char **pp, char *b, int size) {       /* the next word or string; NULL at the end */
    char *p = *pp; int n = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == ';' || *p == '\n' || *p == '\r') return NULL;
    if (*p == '"') {
        for (p++; *p && *p != '"' && *p != '\n'; p++) { char c = *p; if (c == '\\' && p[1]) { c = *++p; if (c == 'n') c = '\n'; else if (c == 't') c = '\t'; } if (n < size - 1) b[n++] = c; else cut_off = 1; }
        if (*p == '"') p++;
    } else while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') {
        if (*p == '"' && n && b[n-1] == '=') { b[n] = 0; { int m = n; char *q = p; if (n < size - 1) { word(&q, b + n, size - n); n = m + (int)strlen(b + m); } p = q; } break; }       /* hint="some words" */
        if (n < size - 1) b[n++] = *p; p++; }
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
        else if (!strcmp(w, "version")) word(&q, p->version, sizeof p->version);
        else if (!strcmp(w, "about")) word(&q, p->about, sizeof p->about);
        else if (!strcmp(w, "type")) { if (!word(&q, w, sizeof w)) e = bad("type expected", n); else if (!strcmp(w, "asm")) p->type = PT_ASM; else if (!strcmp(w, "c")) p->type = PT_C; else if (!strcmp(w, "mixed")) p->type = PT_MIXED; else if (!strcmp(w, "basic")) p->type = PT_BASIC; else e = bad("type is asm, c, mixed or basic", n); }
        else if (!strcmp(w, "cpu")) { int i; if (!word(&q, w, sizeof w)) *w = 0; for (i = 0; i < CPU_KINDS && strcmp(w, cpu_name[i]); i++) ; if (i == CPU_KINDS) e = bad("cpu is 68000, 68030, 68030+68882 or 68040, or for a PC 8086, 386 or 386+387", n); else p->cpu = (short)i; }
        else if (!strcmp(w, "init")) word(&q, p->init, NAMELEN);
        else if (!strcmp(w, "early")) word(&q, p->early, NAMELEN);
        else if (!strcmp(w, "forms")) number(&q, &p->forms);
        else if (!strcmp(w, "kind")) { int i; if (!word(&q, w, sizeof w)) *w = 0; for (i = 0; i < PK_KINDS && strcmp(w, kind_name[i]); i++) ; if (i == PK_KINDS) e = bad("kind is form, document, documents, accessory or gem", n); else p->kind = (short)i; }
        else if (!strcmp(w, "multitask")) number(&q, &p->multitask);
        else if (!strcmp(w, "with") || !strcmp(w, "without")) { short *to = !strcmp(w, "with") ? &p->with : &p->without; while (!e && word(&q, w, sizeof w)) { int o = prj_options(w); if (o < 0) e = bad("hints, keyboard, themes, looks, glass or svg expected", n); else *to |= (short)o; } }
        else if (!strcmp(w, "file")) { if (p->nfile == MAXFILE) e = bad("too many files", n); else if (!word(&q, p->file[p->nfile], 64)) e = bad("file name expected", n); else p->nfile++; }
        else if (!strcmp(w, "menu") || !strcmp(w, "item") || !strcmp(w, "line")) {
            if (p->nmenu == MAXMENU - 1) { e = bad("too many menu items", n); break; }
            m = &p->menu[p->nmenu++]; m->kind = *w == 'm' ? MK_TITLE : *w == 'i' ? MK_ITEM : MK_LINE;
            if (m->kind != MK_LINE && !word(&q, m->text, sizeof m->text)) e = bad("text expected", n);
            while (!e && word(&q, w, sizeof w)) if (!strcmp(w, "disabled")) m->flags |= CF_DISABLED; else if (!strcmp(w, "checked")) m->flags |= CF_CHECKED; else if (!key_is(w, "click", m->click, NAMELEN) && !key_is(w, "open", m->opens, NAMELEN)) e = bad("click=, open=, disabled or checked expected", n);
        } else e = bad("unknown word", n);
    }
    fclose(f); if (!e && !*p->name) e = "This is not a project file."; return e;
}
static void put_str(FILE *f, const char *s) { fputc('"', f); for (; *s; s++) { if (*s == '\n') fputs("\\n", f); else if (*s == '\t') fputs("\\t", f); else { if (*s == '"' || *s == '\\') fputc('\\', f); fputc(*s, f); } } fputc('"', f); }
static const char *closed(FILE *f) { int e = ferror(f); if (fclose(f) || e) return "The disk is full or write-protected."; return NULL; }
/* a file whose lines ended with CR LF keeps them so. dos_lines: before it is written; keep_lines: afterwards */
static int dos_lines(const char *path) { FILE *f = fopen(path, "rb"); int c, was = 0; if (!f) return 0; while ((c = fgetc(f)) != EOF && c != '\n') was = c; fclose(f); return c == '\n' && was == '\r'; }
static const char *keep_lines(const char *path, int dos, const char *e) {
    FILE *f; char *b; long n, i; if (e || !dos) return e;
    f = fopen(path, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET); b = malloc(n + 1); if (!b) { fclose(f); return NULL; } n = (long)fread(b, 1, n, f); fclose(f);
    f = fopen(path, "wb"); if (!f) { free(b); return "The file can't be written."; } for (i = 0; i < n; i++) { if (b[i] == '\n' && (!i || b[i-1] != '\r')) fputc('\r', f); fputc(b[i], f); } free(b); return closed(f);
}
static void options(FILE *f, const char *w, int o) { int i; if (!o) return; fputs(w, f); for (i = 0; i < OP_KINDS; i++) if (o >> i & 1) fprintf(f, " %s", op_name[i]); fputc('\n', f); }
const char *prj_save(const Proj *p, const char *path) {
    static const char *const t[] = { "asm", "c", "mixed", "basic" }; int dos = dos_lines(path); FILE *f = fopen(path, "w"); int i; if (!f) return "The file can't be written.";
    fputs("; SpIDE project\nproject ", f); put_str(f, p->name); if (*p->version) { fputs("\nversion ", f); put_str(f, p->version); } if (*p->about) { fputs("\nabout ", f); put_str(f, p->about); } fprintf(f, "\ntype %s\nforms %d\n", t[p->type], p->forms); if (p->kind) fprintf(f, "kind %s\n", kind_name[p->kind]); if (p->multitask) fputs("multitask 1\n", f); if (p->cpu) fprintf(f, "cpu %s\n", cpu_name[p->cpu]); if (*p->init) fprintf(f, "init %s\n", p->init); if (*p->early) fprintf(f, "early %s\n", p->early); options(f, "with", p->with); options(f, "without", p->without);
    for (i = 0; i < p->nfile; i++) { fputs("file ", f); put_str(f, p->file[i]); fputc('\n', f); }
    for (i = 0; i < p->nmenu; i++) { const Menu *m = &p->menu[i]; if (m->kind == MK_LINE) { fputs(" line\n", f); continue; } fputs(m->kind == MK_TITLE ? "menu " : " item ", f); put_str(f, m->text); if (*m->opens) fprintf(f, " open=%s", m->opens); if (*m->click) fprintf(f, " click=%s", m->click); if (m->flags & CF_DISABLED) fputs(" disabled", f); if (m->flags & CF_CHECKED) fputs(" checked", f); fputc('\n', f); }
    return keep_lines(path, dos, closed(f));
}
static void item(Proj *p, int kind, const char *text, const char *click) { Menu *m = &p->menu[p->nmenu++]; m->kind = (short)kind; strcpy(m->text, text); strcpy(m->click, click); }
void prj_new(Proj *p, const char *name, int type, int forms, int kind) {
    memset(p, 0, sizeof *p); strncpy(p->name, name, NAMELEN - 1); strcpy(p->version, "1.0"); p->type = (short)type; p->forms = (short)forms; p->multitask = 1;
    p->kind = (short)(forms || kind == PK_GEM ? kind : 0); if (!forms || kind == PK_ACCESSORY) return;      /* accessories have no menu */
    item(p, MK_TITLE, "File", "");
    if (kind == PK_DOCUMENT || kind == PK_DOCUMENTS) { item(p, MK_ITEM, "New\t^N", "doc_menu_new"); item(p, MK_ITEM, "Open...\t^O", "doc_menu_open"); item(p, MK_LINE, "", ""); item(p, MK_ITEM, "Save\t^S", "doc_menu_save"); item(p, MK_ITEM, "Save as...", "doc_menu_save_as"); if (kind == PK_DOCUMENTS) { item(p, MK_LINE, "", ""); item(p, MK_ITEM, "Close\t^U", "doc_menu_close"); } item(p, MK_LINE, "", ""); }
    item(p, MK_ITEM, "Quit\t^Q", "app_quit");
    if (kind == PK_DOCUMENTS) { item(p, MK_TITLE, "Window", ""); item(p, MK_ITEM, "Tile", "win_menu_tile"); item(p, MK_ITEM, "Cascade", "win_menu_cascade"); item(p, MK_ITEM, "Next\t^W", "win_menu_next"); }
}
const char *frm_load(Form *f, const char *path) {
    FILE *h = fopen(path, "r"); char l[1000], w[110], *q; int n = 0, i, k; const char *e = NULL; Ctl *c;
    if (!h) return "The file can't be opened.";
    memset(f, 0, sizeof *f); cut_off = 0;
    while (!e && fgets(l, sizeof l, h)) {
        n++; q = l; if (!word(&q, w, sizeof w)) continue;
        if (!strcmp(w, "form")) {
            if (!word(&q, f->name, NAMELEN) || !word(&q, f->title, sizeof f->title) || !word(&q, w, sizeof w)) { e = bad("form name \"title\" window|dialog|document w h", n); break; }
            for (f->kind = 0; f->kind < FM_KINDS && strcmp(w, form_name[f->kind]); f->kind++) ; if (f->kind == FM_KINDS) { e = bad("window, dialog, document or background expected", n); break; } if (!number(&q, &f->w) || !number(&q, &f->h)) e = bad("size expected", n);
            while (!e && word(&q, w, sizeof w)) if (!strcmp(w, "modal")) f->block = 1; else if (!strcmp(w, "sizable")) f->sizable = 1; else if (!strcmp(w, "tool")) f->tool = 1; else if (!strncmp(w, "glass=", 6)) { f->glass = glass_of(w + 6); if (!f->glass) e = bad("glass= is yes, no or 10 to 99", n); } else if (!strncmp(w, "frame=", 6)) { const char *z = w + 6; f->parts = PT_SET; while (*z) { int m = (int)strcspn(z, ","); for (k = 0; k < 7; k++) if ((int)strlen(part_name[k]) == m && !strncmp(part_name[k], z, m)) f->parts |= (short)(1 << k); z += m; if (*z) z++; } } else if (!strncmp(w, "fill=", 5)) { char *z = strchr(w, ','); f->color = (short)atoi(w + 5); f->pattern = (short)(z ? atoi(z + 1) : 0); } else if (!strcmp(w, "remember")) f->remember |= 1; else if (!strcmp(w, "settings")) f->remember |= 2; else if (!key_is(w, "done", f->done, NAMELEN) && !key_is(w, "open", f->open, NAMELEN) && !key_is(w, "close", f->close, NAMELEN) && !key_is(w, "key", f->key, NAMELEN) && !key_is(w, "draw", f->draw, NAMELEN) && !key_is(w, "click", f->click, NAMELEN) && !key_is(w, "load", f->load, NAMELEN) && !key_is(w, "save", f->save, NAMELEN) && !key_is(w, "drop", f->drop, NAMELEN) && !key_is(w, "resize", f->resize, NAMELEN) && !key_is(w, "move", f->move, NAMELEN) && !key_is(w, "front", f->front, NAMELEN) && !key_is(w, "iconify", f->iconify, NAMELEN) && !key_is(w, "palette", f->palette, sizeof f->palette) && !key_is(w, "files", f->files, sizeof f->files)) e = bad("open=, close=, key=, done=, draw=, click=, load=, save=, files=, modal, sizable, remember or settings expected", n);
            continue;
        }
        for (k = 0; k < CT_KINDS && strcmp(w, ct_name[k]); k++) ;
        if (k == CT_KINDS) { e = bad("unknown word", n); break; }
        if (f->n == MAXCTL) { e = bad("too many controls", n); break; }
        c = &f->c[f->n++]; c->type = (short)k;
        if (!word(&q, c->name, NAMELEN) || !number(&q, &c->x) || !number(&q, &c->y) || !number(&q, &c->w) || !number(&q, &c->h) || !word(&q, c->text, sizeof c->text)) { e = bad("name x y w h \"text\" expected", n); break; } if (cut_off) { e = bad("the text is longer than 239 letters", n); break; }
        while (!e && word(&q, w, sizeof w)) {
            char t[12]; if (key_is(w, "click", c->click, NAMELEN) || key_is(w, "change", c->change, NAMELEN) || key_is(w, "draw", c->draw, NAMELEN) || key_is(w, "over", c->over, NAMELEN) || key_is(w, "drop", c->drop, NAMELEN) || key_is(w, "hint", c->hint, sizeof c->hint)) continue;
            if (key_is(w, "glass", t, sizeof t)) { c->glass = glass_of(t); if (!c->glass) e = bad("glass= is yes, no or 10 to 99", n); continue; }
            if (key_is(w, "page", t, sizeof t)) { c->page = (short)atoi(t); continue; }
            if (key_is(w, "across", t, sizeof t)) { if (!strcmp(t, "share")) { c->layout |= 16; continue; } for (i = 0; i < 4 && strcmp(t, across_name[i]); i++) ; if (i == 4) e = bad("across= is left, centre, right or stretch", n); else c->layout |= (short)i; continue; }
            if (key_is(w, "down", t, sizeof t)) { if (!strcmp(t, "share")) { c->layout |= 32; continue; } for (i = 0; i < 4 && strcmp(t, down_name[i]); i++) ; if (i == 4) e = bad("down= is top, middle, bottom or stretch", n); else c->layout |= (short)(i * 4); continue; }
            if (key_is(w, "tag", t, sizeof t)) { c->tag = atol(t); continue; }
            if (key_is(w, "max", t, sizeof t)) { c->max = (short)atoi(t); continue; }
            for (i = 0; i < NFLAG && strcmp(w, flagn[i].s); i++) ;
            if (i == NFLAG) e = bad("unknown property", n); else c->flags |= (short)flagn[i].f;
        }
    }
    fclose(h); if (!e && !*f->name) e = "This is not a form file."; return e;
}
const char *frm_save(const Form *f, const char *path) {
    int dos = dos_lines(path); FILE *h = fopen(path, "w"); int i, k; if (!h) return "The file can't be written.";
    fprintf(h, "; SpIDE form\nform %s ", f->name); put_str(h, f->title); fprintf(h, " %s %d %d", form_name[f->kind], f->w, f->h);
    if (f->block) fputs(" modal", h); if (f->sizable) fputs(" sizable", h); if (f->remember & 1) fputs(" remember", h); if (f->remember & 2) fputs(" settings", h); if (*f->done) fprintf(h, " done=%s", f->done); if (*f->open) fprintf(h, " open=%s", f->open); if (*f->close) fprintf(h, " close=%s", f->close); if (*f->key) fprintf(h, " key=%s", f->key); if (*f->draw) fprintf(h, " draw=%s", f->draw); if (*f->click) fprintf(h, " click=%s", f->click); if (*f->load) fprintf(h, " load=%s", f->load); if (*f->save) fprintf(h, " save=%s", f->save); if (*f->drop) fprintf(h, " drop=%s", f->drop); if (*f->resize) fprintf(h, " resize=%s", f->resize); if (*f->move) fprintf(h, " move=%s", f->move); if (*f->front) fprintf(h, " front=%s", f->front); if (*f->iconify) fprintf(h, " iconify=%s", f->iconify); if (*f->files) fprintf(h, " files=%s", f->files); if (f->tool) fputs(" tool", h); if (f->glass) { char g[8]; glass_say(f->glass, g); fprintf(h, " glass=%s", g); } if (f->parts & PT_SET) { int first = 1; fputs(" frame=", h); for (i = 0; i < 7; i++) if (f->parts >> i & 1) { fprintf(h, "%s%s", first ? "" : ",", part_name[i]); first = 0; } if (first) fputs("none", h); } if (f->color || f->pattern) fprintf(h, " fill=%d,%d", f->color, f->pattern); if (*f->palette) fprintf(h, " palette=%s", f->palette); fputc('\n', h);
    for (i = 0; i < f->n; i++) {
        const Ctl *c = &f->c[i]; fprintf(h, "%s %s %d %d %d %d ", ct_name[c->type], c->name, c->x, c->y, c->w, c->h); put_str(h, c->text);
        for (k = 0; k < NFLAG; k++) if (c->flags & flagn[k].f) fprintf(h, " %s", flagn[k].s);
        if (c->max) fprintf(h, " max=%d", c->max); if (c->page) fprintf(h, " page=%d", c->page); if (c->tag) fprintf(h, " tag=%ld", c->tag); if (c->layout & 19) fprintf(h, " across=%s", c->layout & 16 ? "share" : across_name[c->layout & 3]); if (c->layout & 44) fprintf(h, " down=%s", c->layout & 32 ? "share" : down_name[c->layout >> 2 & 3]); if (*c->click) fprintf(h, " click=%s", c->click); if (*c->change) fprintf(h, " change=%s", c->change); if (*c->draw) fprintf(h, " draw=%s", c->draw); if (*c->over) fprintf(h, " over=%s", c->over); if (*c->drop) fprintf(h, " drop=%s", c->drop); if (*c->hint) { fputs(" hint=", h); put_str(h, c->hint); } if (c->glass) { char g[8]; glass_say(c->glass, g); fprintf(h, " glass=%s", g); } fputc('\n', h);
    }
    return keep_lines(path, dos, closed(h));
}
void frm_new(Form *f, const char *name, int kind) {
    memset(f, 0, sizeof *f); strncpy(f->name, name, NAMELEN - 1); strncpy(f->title, name, 40); f->title[0] = (char)toupper((unsigned char)f->title[0]); f->kind = (short)kind; f->w = 320; f->h = kind == FM_DIALOG ? 128 : 192; if (kind == FM_DOCUMENT) { f->w = 480; f->h = 256; } if (kind == FM_DESKTOP) { f->w = 640; f->h = 368; }
    if (kind == FM_DIALOG) { Ctl *c = f->c; f->n = 2; strcpy(c->name, "ok"); strcpy(c->text, "OK"); c->x = 128; c->y = 96; c->w = 80; c->h = 16; c->flags = CF_DEFAULT | CF_CLOSE; c++; strcpy(c->name, "cancel"); strcpy(c->text, "Cancel"); c->x = 224; c->y = 96; c->w = 80; c->h = 16; c->flags = CF_CANCEL; }
}

static Ctl *put(Form *f, int type, const char *name, const char *text, int x, int y, int w, int flags) { Ctl *c = &f->c[f->n++]; memset(c, 0, sizeof *c); c->type = (short)type; strcpy(c->name, name); strcpy(c->text, text); c->x = (short)x; c->y = (short)y; c->w = (short)w; c->h = 16; c->flags = (short)flags; return c; }
void about_form(Form *f, const Proj *p) {
    const char *s = p->about; char n[10], t[80]; int y = 16, k = 1; frm_new(f, "about", FM_DIALOG); f->n = 0; f->block = 1; strcpy(f->title, "About {name}");
    if (!*s) { put(f, CT_LABEL, "title", "{name} {version}", 16, y, 288, 0); put(f, CT_LABEL, "line1", "What it does", 16, y += 24, 288, 0); put(f, CT_LABEL, "line2", "Who made it", 16, y += 24, 288, 0); y += 16; }
    while (*s && k < 9) { int m = (int)strcspn(s, "\n"); memcpy(t, s, (size_t)(m > 79 ? 79 : m)); t[m > 79 ? 79 : m] = 0; sprintf(n, "line%d", k++); put(f, CT_LABEL, n, t, 16, y, 288, 0); if (m * 8 > f->w - 32) f->w = (short)(m * 8 + 32); s += m; if (*s) s++; y += 16; }
    for (k = 0; k < f->n; k++) f->c[k].w = (short)(f->w - 32); put(f, CT_BUTTON, "ok", "OK", (f->w / 2 - 40) & ~7, y + 16, 80, CF_DEFAULT | CF_CLOSE); f->h = (short)(y + 48);
}
void prefs_form(Form *f) {
    frm_new(f, "prefs", FM_DIALOG); f->n = 0; f->block = 1; f->remember = 2; strcpy(f->title, "Preferences"); f->w = 320; f->h = 136;
    put(f, CT_CHECK, "sound", "Sound", 16, 16, 288, CF_CHECKED); put(f, CT_LABEL, "label1", "Your name:", 16, 48, 88, 0); put(f, CT_EDIT, "name", "", 112, 48, 160, 0)->max = 20;
    put(f, CT_BUTTON, "ok", "OK", 64, 96, 80, CF_DEFAULT | CF_CLOSE); put(f, CT_BUTTON, "cancel", "Cancel", 176, 96, 80, CF_CANCEL);
}
void tool_form(Form *f, const char *name) { Ctl *c; frm_new(f, name, FM_WINDOW); f->n = 0; f->tool = 1; f->remember = 1; f->w = 80; f->h = 128; c = put(f, CT_TOOLBAR, "tools", "Pen?\nLine?\nBox?\nFill?", 0, 0, 80, 0); c->h = 128; }
int menu_add(Proj *p, const char *text, const char *opens) {
    int i, k; for (i = 0; i < p->nmenu; i++) if (!strcmp(p->menu[i].opens, opens)) return 1; if (!p->nmenu || p->nmenu + 2 > MAXMENU - 1) return 0;
    for (i = 0; i < p->nmenu && strcmp(p->menu[i].click, "app_quit"); i++) ; if (i == p->nmenu) for (i = 1; i < p->nmenu && p->menu[i].kind != MK_TITLE; i++) ;
    for (k = p->nmenu - 1; k >= i; k--) p->menu[k+2] = p->menu[k]; memset(&p->menu[i], 0, 2 * sizeof(Menu)); p->menu[i].kind = MK_ITEM; strcpy(p->menu[i].text, text); strcpy(p->menu[i].opens, opens); p->menu[i+1].kind = MK_LINE; p->nmenu += 2; return 1;
}

/* ---- program data ---- */
/* {name} and {version} in the texts of forms */
static const Proj *P;
static const char *filled(const char *s) {
    static char b[300]; int n = 0; if (!strchr(s, '{')) return s;
    while (*s && n < 239) { const char *v = !strncmp(s, "{name}", 6) ? P->name : !strncmp(s, "{version}", 9) ? P->version : NULL; if (v) { strcpy(b + n, v); n += (int)strlen(v); s = strchr(s, '}') + 1; } else b[n++] = *s++; } b[n] = 0; return b;
}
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
static const char *symbol(const Menu *m) { return in_library(m->click) ? m->opens : m->click; }          /* menu_NAME in the program */
static int has_pictures(const Ctl *c) { return *c->text && (c->type == CT_IMAGE || c->type == CT_ICON || (c->type == CT_BUTTON && *c->text == '=' && c->text[1]) || (c->type == CT_TOOLBAR && strchr(c->text, '='))); }
static int with_svg;                            /* the project wants an SVG beside each picture that has one */
static int memchr_(const char *s, int c, int n) { while (n--) if (*s++ == c) return 1; return 0; }
/* a picture: "NAME.IMG", or "COLOUR.IMG/MONO.IMG/LOW.IMG", or "*disk" from the library. part 0: what stands for it in a table; 1: the files */
static const char *picture(FILE *s, const char *dir, const char *t, int len, int k, int j, int part) {
    static const char *const v[] = { "a", "b", "c" }; int i, n, have[3]; char path[300]; if (len < 1) { if (!part) fputs("\tdc.l\t0\n", s); return NULL; }
    if (*t == '*') { if (!part) fprintf(s, "\tdc.l\t_pic_%.*s\n", len - 1, t + 1); return NULL; } if (!part) { fprintf(s, "\tdc.l\t.i%d_%d\n", k, j); return NULL; }
    for (i = 0, n = 0; i < 3; i++) { const char *q = t + n; int m = 0; while (n + m < len && q[m] != '/') m++; have[i] = m; n += m + 1; if (n > len) n = len; }
    fprintf(s, "\teven\n.i%d_%d:", k, j); for (i = 0; i < 3; i++) if (have[i]) fprintf(s, "\tdc.l\t.i%d_%d%s\n", k, j, v[i]); else fputs("\tdc.l\t0\n", s);
    {   /* NAME.SVG beside NAME.IMG */
        FILE *g = NULL; long z; int d; if (with_svg && have[0]) { sprintf(path, "%s%.*s", memchr_(t, ':', have[0]) || *t == '\\' ? "" : dir, have[0], t); d = (int)strlen(path); while (d && path[d-1] != '.' && path[d-1] != '\\' && path[d-1] != '/') d--; if (d && path[d-1] == '.') { strcpy(path + d, "SVG"); g = fopen(path, "rb"); if (!g) { strcpy(path + d, "svg"); g = fopen(path, "rb"); } } }
        if (!g) fputs("\tdc.l\t0\n", s); else { fseek(g, 0, SEEK_END); z = ftell(g); fclose(g); fprintf(s, "\tdc.l\t.i%d_%ds\n\teven\n.i%d_%ds:\tdc.l\t%ld\n\tincbin\t\"%s\"\n\teven\n", k, j, k, j, z, path); }
    }
    for (i = 0, n = 0; i < 3; i++) {
        const char *q = t + n; FILE *g; long z; n += have[i] + 1; if (n > len) n = len; if (!have[i]) continue; sprintf(path, "%s%.*s", memchr_(q, ':', have[i]) || *q == '\\' ? "" : dir, have[i], q); g = fopen(path, "rb");
        if (!g) { static char m[200]; sprintf(m, "the picture %.*s cannot be found.", have[i], q); return m; } fseek(g, 0, SEEK_END); z = ftell(g); fclose(g); fprintf(s, "\teven\n.i%d_%d%s:\tdc.l\t%ld\n\tincbin\t\"%s\"\n\teven\n", k, j, v[i], z, path);
    } return NULL;
}
/* the pictures in an object's text. An image: a line for each. An icon: after the caption lines with "normal>picked". A tool bar: "=picture". A button: "=picture caption" */
static const char *pictures(FILE *s, const char *dir, const Ctl *c, int k) {
    int part, j; const char *e = NULL; for (part = 0; part < 2; part++) {
        const char *t = c->text; if (!part) fprintf(s, "\teven\n.i%d:\n", k); if (c->type == CT_ICON) { t = strchr(t, '\n'); if (t) t++; }
        for (j = 0; t && *t && !e; j++) { int l = (int)strcspn(t, "\n"), a = l, skip = 0; if (c->type == CT_ICON) { a = (int)strcspn(t, ">\n"); } if (c->type == CT_BUTTON) { skip = 1; a = (int)strcspn(t, " \n"); } if (c->type == CT_TOOLBAR) { if (*t == '=') { skip = 1; for (a = 1; a < l && t[a] != ':'; a++) ; if (a > 1 && (t[a-1] == '!' || t[a-1] == '?')) a--; if (memchr_(t, ' ', a)) a = (int)strcspn(t, " "); } else a = 0; }
            e = picture(s, dir, t + skip, a - skip, k, j, part); if (!e && c->type == CT_ICON) e = picture(s, dir, t + a + 1, a < l ? l - a - 1 : 0, k, 100 + j, part); t += l; if (*t) t++; }
        if (!part) fputs("\tdc.l\t0,0\n", s); } return e;
}
static void routine(FILE *h, const char *s) { if (*s && !in_library(s)) fprintf(h, "/* routine %s */\nvoid %s(FORM *f, CONTROL *c);\n", s, s); }       /* the comment is for BASIC */
/* takes the entries out that need a part of the library which the program does not get, and lines and titles that are left alone */
static void without_entry(Proj *p, const char *click) {
    int i, k; for (i = 0; i < p->nmenu; i++) if (!strcmp(p->menu[i].click, click)) {
        int from = i, n = 1; if (from && p->menu[from-1].kind == MK_LINE && (from + 1 == p->nmenu || p->menu[from+1].kind != MK_ITEM)) { from--; n++; } else if (from && p->menu[from-1].kind == MK_TITLE && from + 1 < p->nmenu && p->menu[from+1].kind == MK_LINE) n++;
        if (from && p->menu[from-1].kind == MK_TITLE && (from + n == p->nmenu || p->menu[from+n].kind == MK_TITLE)) { from--; n++; }
        for (k = from; k + n < p->nmenu; k++) p->menu[k] = p->menu[k+n]; p->nmenu -= (short)n; i = from - 1;
    }
}
static const char *generate(const Proj *p, const char *dir, const char *lib, int debug, int has);
#ifdef NATIVE_PROGRAMS                          /* only in spform and NATIVE.TTP: SpIDE itself has to fit into an ST with 4 MB beside the compiler */
/* ---- native programs ---- the same in C: for the computer's own compiler, which has structures of another size. See docs/NATIVE.md */
typedef struct { int has, widgets, docs, places, about, desk, hintm; long used; } NATIVEPARTS;
/* code for the 68000 is no use there: NAME.C64, or NAME.C86 if that is there, takes the place of NAME.S */
static int native_twin(const char *dir, char *name)
{
    static const char *const ext[] = { "C64", "C86", "c64", "c86" };
    char b[300];
    int i;
    for (i = 0; i < 4; i++)
    {
        FILE *f;
        strcpy(name + strlen(name) - (i ? 3 : 1), ext[i]);
        sprintf(b, "%s%s", dir, name);
        f = fopen(b, "r");
        if (f)
        {
            fclose(f);
            return 1;
        }
    }
    return 0;
}
/* NATIVE.TXT: what the program is, and then its C files, one a line */
static const char *native_list(const Proj *p, const char *dir)
{
    char path[300];
    FILE *s;
    int i;
    sprintf(path, "%sNATIVE.TXT", dir);
    s = fopen(path, "w");
    if (!s)
    {
        return "NATIVE.TXT can't be written.";
    }
    fprintf(s, "%s\n", p->forms || p->kind == PK_GEM ? "gem" : "tos");
    for (i = 0; i < p->nfile; i++)
    {
        static char m[200];
        char name[70];
        strcpy(name, p->file[i]);
        if (has_ext(name, ".BAS"))
        {
            fclose(s);
            sprintf(m, "%.64s: a native program cannot have BASIC in it yet.", name);
            return m;
        }
        if (has_ext(name, ".S") && !native_twin(dir, name))
        {
            fclose(s);
            sprintf(m, "%.64s is for the 68000. A native program needs the same in C, with the ending C64.", p->file[i]);
            return m;
        }
        if (!has_ext(name, ".FRM") && !has_ext(name, ".H") && (has_ext(name, ".C") || has_ext(name, ".C64") || has_ext(name, ".C86")))
        {
            fprintf(s, "%s\n", name);
        }
    }
    if (p->forms)
    {
        fputs("FORMS.C\n", s);
    }
    return closed(s);
}
static void c_text(FILE *f, const char *s)
{
    int i;
    fputc('"', f);
    for (i = 0; s[i]; i++)
    {
        int c = s[i] & 255;
        fprintf(f, c < 32 || c > 126 || c == '"' || c == '\\' || c == '?' ? "\\%03o" : "%c", c);
    }
    fputc('"', f);
}
static void c_string(FILE *f, const char *name, int n, int k, const char *s)    /* it may be written to */
{
    fprintf(f, "static char %s%d_%d[] = ", name, n, k);
    c_text(f, s);
    fputs(";\n", f);
}
static const char *fn(const char *s)
{
    return *s ? s : "0";
}
/* a file, after its length */
static int c_file(FILE *f, const char *name, const char *path)
{
    FILE *g = fopen(path, "rb");
    long n = 0;
    int c;
    if (!g)
    {
        return 0;
    }
    fseek(g, 0, SEEK_END);
    n = ftell(g);
    rewind(g);
    fprintf(f, "static const struct { int32_t n; unsigned char b[%ld]; } %s = { %ld, {", n ? n : 1, name, n);
    for (n = 0; (c = fgetc(g)) != EOF; n++)
    {
        fprintf(f, n % 24 ? "%d," : "\n%d,", c);
    }
    fputs(n ? "\n} };\n" : "0 } };\n", f);
    fclose(g);
    return 1;
}
/* as picture() */
static void c_picture(FILE *f, const char *dir, const char *t, int len, const char *name)
{
    int i, n = 0;
    char path[400], own[4][80], file[60];
    for (i = 0; i < 4; i++)
    {
        strcpy(own[i], "0");
    }
    for (i = 0; i < 3; i++)
    {
        int m = 0;
        const char *q;
        if (n > len)
        {
            n = len;
        }
        q = t + n;
        while (n + m < len && q[m] != '/')
        {
            m++;
        }
        n += m + 1;
        if (!m)
        {
            continue;
        }
        sprintf(path, "%s%.*s", memchr_(q, ':', m) || *q == '\\' ? "" : dir, m, q);
        sprintf(file, "%s%c", name, 'a' + i);
        if (c_file(f, file, path))
        {
            sprintf(own[i], "&%s", file);
        }
        if (!i && with_svg && strrchr(path, '.'))
        {
            strcpy(strrchr(path, '.') + 1, "SVG");
            sprintf(file, "%ss", name);
            if (c_file(f, file, path) || (strcpy(strrchr(path, '.') + 1, "svg"), c_file(f, file, path)))
            {
                sprintf(own[3], "&%s", file);
            }
        }
    }
    fprintf(f, "static const PICTURE %s = { %s, %s, %s, %s };\n", name, own[0], own[1], own[2], own[3]);
}
/* as pictures(): the table, whose lines are kept until the pictures themselves are written */
static void c_pictures(FILE *f, const char *dir, const Ctl *c, int n, int k)
{
    static char list[6000];
    const char *t = c->text;
    int j, at = 0;
    if (c->type == CT_ICON)
    {
        t = strchr(t, '\n');
        t = t ? t + 1 : NULL;
    }
    for (j = 0; t && *t; j++)
    {
        int l = (int)strcspn(t, "\n"), a = l, skip = 0, half;
        if (c->type == CT_ICON)
        {
            a = (int)strcspn(t, ">\n");
        }
        if (c->type == CT_BUTTON)
        {
            skip = 1;
            a = (int)strcspn(t, " \n");
        }
        if (c->type == CT_TOOLBAR)
        {
            if (*t == '=')
            {
                skip = 1;
                for (a = 1; a < l && t[a] != ':'; a++)
                {
                }
                if (a > 1 && (t[a - 1] == '!' || t[a - 1] == '?'))
                {
                    a--;
                }
                if (memchr_(t, ' ', a))
                {
                    a = (int)strcspn(t, " ");
                }
            }
            else
            {
                a = 0;
            }
        }
        for (half = 0; half < (c->type == CT_ICON ? 2 : 1); half++)
        {
            const char *q = half ? t + a + 1 : t + skip;
            int len = half ? a < l ? l - a - 1 : 0 : a - skip;
            char name[40];
            if (at > (int)sizeof list - 80)
            {
                break;
            }
            if (len < 1)
            {
                at += sprintf(list + at, "0, ");
            }
            else if (*q == '*')
            {
                at += sprintf(list + at, "&pic_%.*s, ", len - 1, q + 1);
            }
            else
            {
                sprintf(name, "i%d_%d_%d", n, k, half * 100 + j);
                c_picture(f, dir, q, len, name);
                at += sprintf(list + at, "&%s, ", name);
            }
        }
        t += l;
        if (*t)
        {
            t++;
        }
    }
    fprintf(f, "static const PICTURE *const i%d_%d[] = { %.*s0, 0 };\n", n, k, at, list);
}
/* FORMS.C. What can go wrong has gone wrong in generate() already */
static const char *native_forms(const Proj *p, const char *dir, const NATIVEPARTS *q)
{
    static const char *const objects[] = { "image", "icon", "table", "files", "toolbar", "date", "grid" };
    char path[300], all[300];
    Form *f = malloc(sizeof *f);
    FILE *s;
    int i, k, n = 0;
    if (!f)
    {
        return "Not enough memory.";
    }
    sprintf(path, "%sFORMS.C", dir);
    s = fopen(path, "w");
    if (!s)
    {
        free(f);
        return "FORMS.C can't be written.";
    }
    fputs("/* made by SpIDE from the project's forms, for a native program: changes here are lost */\n#include \"FORMS.H\"\n#include <formlow.h>\n#include <icon.h>\n#include <doc.h>\n\n", s);
    for (i = 0; i < p->nfile; i++)
    {
        if (!has_ext(p->file[i], ".FRM"))
        {
            continue;
        }
        sprintf(path, "%s%s", dir, p->file[i]);
        if (frm_load(f, path))
        {
            continue;
        }
        n++;
        c_string(s, "title", n, 0, filled(f->title));
        c_string(s, "files", n, 0, f->files);
        for (k = 0; k < f->n; k++)
        {
            c_string(s, "text", n, k, filled(f->c[k].text));
            if (has_pictures(&f->c[k]))
            {
                c_pictures(s, dir, &f->c[k], n, k);
            }
        }
        if (*f->palette)
        {
            sprintf(path, "%s%s", dir, f->palette);
            sprintf(all, "pal%d", n);
            c_file(s, all, path);
        }
        fprintf(s, "CONTROL ctls_%s[%d] =\n{\n", f->name, f->n ? f->n : 1);
        for (k = 0; k < f->n; k++)
        {
            const Ctl *c = &f->c[k];
            fprintf(s, "    { .type = %d, .x = %d, .y = %d, .w = %d, .h = %d, .flags = %d, .max = %d, .text = text%d_%d, .click = %s, .change = %s, .draw = %s, .name = \"%s\",\n",
                c->type, c->x, c->y, c->w, c->h, c->flags, c->max, n, k, fn(c->click), fn(c->change), fn(c->draw), c->name);
            fprintf(s, "      .form = &frm_%s, .page = %d, .layout = %d, .tag = %ld, .over = %s, .drop = %s, .glass = %d", f->name, c->page, c->layout, c->tag, fn(c->over), fn(c->drop), c->glass);
            if (has_pictures(c))
            {
                fprintf(s, ", .picture = i%d_%d", n, k);
            }
            if (q->has & OP_HINTS && *c->hint)
            {
                fputs(", .hint = ", s);
                c_text(s, c->hint);
            }
            fputs(" },\n", s);
        }
        fprintf(s, "%s};\nFORM frm_%s =\n{\n    .name = \"%s\", .title = title%d_0, .kind = %d, .w = %d, .h = %d, .n = %d, .ctl = ctls_%s,\n", f->n ? "" : "    { 0 }\n", f->name, f->name, n, f->kind, f->w, f->h, f->n, f->name);
        fprintf(s, "    .open = %s, .close = %s, .key = %s, .done = %s, .block = %d, .draw = %s, .click = %s, .load = %s, .save = %s, .files = files%d_0,\n",
            fn(f->open), fn(f->close), fn(f->key), fn(f->done), f->block, fn(f->draw), fn(f->click), fn(f->load), fn(f->save), n);
        fprintf(s, "    .remember = %d, .sizable = %d, .drop = %s, .color = %d, .pattern = %d, .tool = %d, .resize = %s, .move = %s, .front = %s, .iconify = %s, .parts = %d, .glass = %d",
            f->remember, f->sizable, fn(f->drop), f->color, f->pattern, f->tool, fn(f->resize), fn(f->move), fn(f->front), fn(f->iconify), f->parts, f->glass);
        if (*f->palette)
        {
            fprintf(s, ", .palette = &pal%d", n);
        }
        fputs("\n};\n\n", s);
    }
    fputs("FORM *app_forms[] = { ", s);
    for (i = 0; i < p->nfile; i++)
    {
        if (has_ext(p->file[i], ".FRM"))
        {
            sprintf(path, "%s%s", dir, p->file[i]);
            frm_load(f, path);
            fprintf(s, "&frm_%s, ", f->name);
        }
    }
    free(f);
    fputs("0 };\n", s);
    for (i = 0; i < p->nmenu; i++)
    {
        c_string(s, "entry", 0, i, p->menu[i].text);
    }
    fputs("MENUITEM app_menu[] =\n{\n", s);
    for (i = 0; i < p->nmenu; i++)
    {
        const Menu *m = &p->menu[i];
        fprintf(s, "    { %d, entry0_%d, (HANDLER)%s, 0, %s%s, %d },\n", m->kind, i, fn(m->click), *m->opens ? "&frm_" : "0", m->opens, m->flags);
    }
    fprintf(s, "    { %d, 0, 0, 0, 0, 0 }\n};\n", MK_END);
    fputs("const char app_name[] = ", s);
    c_text(s, p->name);
    fputs(", app_version[] = ", s);
    c_text(s, p->version);
    fputs(", app_about[] = ", s);
    sprintf(all, "[0][%s][OK]", *p->about ? p->about : p->name);
    for (i = 4; i < (int)strlen(all) - 5; i++)
    {
        all[i] = all[i] == '\n' ? '|' : all[i] == '[' || all[i] == ']' || all[i] == '|' ? ' ' : all[i];
    }
    c_text(s, all);
    fprintf(s, ";\nFORM *app_about_form = %s;\nconst short app_multitask = %d, app_multidoc = %d;\n", q->about ? "&frm_about" : "0", p->multitask, p->kind == PK_DOCUMENTS);
    if (*p->init)
    {
        fprintf(s, "void (*app_init)(void) = (void (*)(void))%s;\n", p->init);
    }
    else
    {
        fputs("void (*app_init)(void) = 0;\n", s);
    }
    fputs("int _doc_event(int, FORM *, void *), _place_form(FORM *, GRECT *, int), alert_window(int, const char *), _keys_event(int, FORM *, int, int, const GRECT *), _hints_kept(int);\n"
        "void _widget_draw(CONTROL *, const GRECT *), _widget_click(CONTROL *, int, int);\nlong _theme_event(int, void *, const GRECT *), _glass_event(int, void *);\n"
        "int _svg_put(const int32_t *, int, int, int, int, int);\n", s);
    fprintf(s, "int (*doc_hook)(int, FORM *, void *) = %s;\n", q->docs ? "_doc_event" : "0");
    fprintf(s, "int (*place_hook)(FORM *, GRECT *, int) = %s;\n", q->places ? "_place_form" : "0");
    fprintf(s, "int (*alert_hook)(int, const char *) = %s;\n", p->multitask ? "alert_window" : "0");
    fprintf(s, "void (*widget_draw)(CONTROL *, const GRECT *) = %s;\n", q->widgets ? "_widget_draw" : "0");
    fprintf(s, "void (*widget_click)(CONTROL *, int, int) = %s;\n", q->widgets ? "_widget_click" : "0");
    fprintf(s, "int (*desk_hook)(int, FORM *, CONTROL *, void *) = %s;\n", q->desk ? "_desk_event" : "0");
    fprintf(s, "long (*theme_hook)(int, void *, const GRECT *) = %s;\n", q->has & OP_THEMES ? "_theme_event" : "0");
    fprintf(s, "const struct LOOK_ *const *const looks_list = %s;\n", q->has & OP_LOOKS ? "_looks" : "0");
    fprintf(s, "long (*glass_hook)(int, void *) = %s;\n", q->has & OP_GLASS ? "_glass_event" : "0");
    fprintf(s, "int (*svg_hook)(const int32_t *, int, int, int, int, int) = %s;\n", q->has & OP_SVG ? "_svg_put" : "0");
    fprintf(s, "int (*keys_hook)(int, FORM *, int, int, const GRECT *) = %s;\n", q->has & OP_KEYS ? "_keys_event" : "0");
    fprintf(s, "int (*_hint_look)(CONTROL *, int, int) = %s;\n", q->has & OP_HINTS || q->used >> CT_TOOLBAR & 1 ? "_hint_over" : "0");
    fprintf(s, "int (*hint_keep)(int) = %s;\nOBJECT_HOOK object_hook[] = { ", q->hintm ? "_hints_kept" : "0");
    for (i = 0; i < 7; i++)
    {
        if (q->used >> (CT_IMAGE + i) & 1)
        {
            fprintf(s, "_%s_object, ", objects[i]);
        }
        else
        {
            fputs("0, ", s);
        }
    }
    fputs("0 };\nint main(void)\n{\n", s);
    if (*p->early)
    {
        fprintf(s, "    void %s();\n    %s();\n", p->early, p->early);
    }
    fputs("    return app_run();\n}\n", s);
    return closed(s);
}
#endif
/* Code for the 68000 is no use on a PC. NAME.A86, in the PC's assembler, or NAME.C86, in C, takes the place of NAME.S there. 0: there is neither */
static int pc_twin(const char *dir, char *name)
{
    static const char *const ext[] = { "A86", "C86", "a86", "c86" };
    char b[300];
    int i;
    for (i = 0; i < 4; i++)
    {
        FILE *f;
        strcpy(name + strlen(name) - (i ? 3 : 1), ext[i]);
        sprintf(b, "%s%s", dir, name);
        f = fopen(b, "r");
        if (f)
        {
            fclose(f);
            return 1;
        }
    }
    return 0;
}
int prj_cpu(const char *n)
{
    int i;
    for (i = 0; i < CPU_KINDS; i++)
    {
        if (!strcmp(cpu_name[i], n))
        {
            return i;
        }
    }
    return -1;
}
void prj_pc_lib(const char *lib, char *pc)      /* LIB: LIBPC, lib: libpc */
{
    int n = (int)strlen(lib);
    strcpy(pc, lib);
    while (n > 1 && (pc[n - 1] == '/' || pc[n - 1] == '\\'))
    {
        n--;
    }
    strcpy(pc + n, n && pc[n - 1] == 'B' ? "PC" : "pc");
}
const char *prj_generate(const Proj *p, const char *dir, const char *lib, int debug) {
    int has = prj_has(p); Proj *q; const char *e; if (!p->forms || ((has & OP_THEMES || !(p->without & OP_THEMES)) && (has & OP_HINTS || !(p->without & OP_HINTS)))) return generate(p, dir, lib, debug, has);
    q = malloc(sizeof *q); if (!q) return "Not enough memory."; *q = *p; if (!(has & OP_THEMES)) without_entry(q, "theme_choose"); if (!(has & OP_HINTS)) without_entry(q, "hints_menu"); e = generate(q, dir, lib, debug, has); free(q); return e;
}
static const char *generate(const Proj *p, const char *dir, const char *lib, int debug, int has) {
    char path[300], a[40], b[40], c[40], opened[MAXMENU]; FILE *s, *h; Form *f; int ex, i, k, n = 0, widgets = 0, docs = 0, places = 0, about = 0, desk = 0, hintm = 0; long used = 0; const char *e; const char *r; P = p; with_svg = has & OP_SVG; memset(opened, 0, sizeof opened);
    const char *jsr = p->cpu == CPU_8086 ? "call\tfar" : PC_(p->cpu) ? "call" : "jsr", *near_ = PC_(p->cpu) ? "\tsection\tnear\n" : "", *back = PC_(p->cpu) ? "\tsection\tdata\n" : "";      /* variables that are no arrays and no structures: spcc86 wants them there */
    sprintf(path, "%sBUILD.RSP", dir); s = fopen(path, "w"); if (!s) return "BUILD.RSP can't be written.";
    if (p->forms) fputs("-forms ", s); if (PC_(p->cpu)) { prj_pc_lib(lib, path); fprintf(s, "\"-L%s\" ", path); } fprintf(s, "-quiet \"-L%s\" \"-I%s\"%s%s%s -o \"%sBUILD.S\"\n", lib, *dir ? dir : ".", cpu_opt[p->cpu], debug ? " -g" : NATIVE(p) ? " -w64" : "", p->type == PT_ASM && !p->forms ? " -nostart" : p->forms && p->kind == PK_ACCESSORY && !PC_(p->cpu) ? " -acc" : "", dir); { for (i = 0, k = 0; p->name[i] && k < 8; i++) if (isalnum((unsigned char)p->name[i])) a[k++] = (char)toupper((unsigned char)p->name[i]); a[k] = 0; if (k) fprintf(s, "-name %s\n", a); }
    if (debug) fprintf(s, "\"-dbg=%sBUILD.DBG\"\n", dir);
    for (i = 0; i < p->nfile; i++) if (has_ext(p->file[i], ".C") || has_ext(p->file[i], ".BAS") || has_ext(p->file[i], ".S")) { strcpy(path, p->file[i]); if (PC_(p->cpu) && has_ext(path, ".S") && !pc_twin(dir, path)) continue; fprintf(s, "\"%s%s\"\n", dir, path); }
    if (p->forms) fprintf(s, "\"%sFORMS.S\"\n", dir);
    if ((r = closed(s))) return r; ex = exports(p, dir);
#ifdef NATIVE_PROGRAMS
    if (NATIVE(p) && (e = native_list(p, dir)) != NULL) return e;
#endif
    if (!p->forms) return NULL;
    f = malloc(sizeof *f); if (!f) return "Not enough memory.";
    sprintf(path, "%sFORMS.S", dir); s = fopen(path, "w"); sprintf(path, "%sFORMS.H", dir); h = fopen(path, "w"); if (!s || !h) { free(f); return "FORMS.S or FORMS.H can't be written."; }
    for (i = 0; i < p->nfile && !has_ext(p->file[i], ".BAS"); i++) ;
    fputs("; made by SpIDE from the project's forms: changes here are lost\n\tsection\ttext\n_main:\n", s); if (*p->early) fprintf(s, "\t%s\t_%s\n", jsr, p->early); if (i < p->nfile) fprintf(s, "\t%s\t_b_start\n", jsr); fprintf(s, "\tjmp\t%s_app_run\n\tsection\tdata\n\teven\n", p->cpu == CPU_8086 ? "far " : "");
    fputs("/* made by SpIDE from the project's forms: changes here are lost */\n#ifndef FORMS_H\n#define FORMS_H\n#include <form.h>\n", h); if (ex) fputs("#include \"EXPORTS.H\"\n", h);
    for (i = 0; i < p->nfile; i++) if (has_ext(p->file[i], ".FRM")) {
        sprintf(path, "%s%s", dir, p->file[i]); e = frm_load(f, path); if (e) { static char m[200]; sprintf(m, "%s: %s", p->file[i], e); fclose(s); fclose(h); free(f); return m; }
        n++; for (k = 0; k < p->nmenu; k++) if (!strcmp(p->menu[k].opens, f->name)) opened[k] = 1; fprintf(h, "extern FORM frm_%s;\n", f->name); { const char *r_[8]; routine(h, f->drop); routine(h, f->resize); routine(h, f->move); routine(h, f->front); routine(h, f->iconify); if (!strcmp(f->name, "about")) about = 1; r_[0] = f->open; r_[1] = f->close; r_[2] = f->key; r_[3] = f->done; r_[4] = f->draw; r_[5] = f->click; r_[6] = f->load; r_[7] = f->save; for (k = 0; k < 8; k++) routine(h, r_[k]); for (k = 0; k < f->n; k++) { routine(h, f->c[k].click); routine(h, f->c[k].change); routine(h, f->c[k].draw); routine(h, f->c[k].over); routine(h, f->c[k].drop); } }
        fprintf(s, "\teven\n_frm_%s:\n\tdc.l\t.n,.t\n\tdc.w\t%d,%d,%d,%d\n\tdc.l\t%s,%s", f->name, f->kind, f->w, f->h, f->n, f->n ? ".c" : "0", lab(f->open, a)); fprintf(s, ",%s,%s", lab(f->close, a), lab(f->key, b)); fprintf(s, ",%s\n\tdc.w\t%d\n\tdcb.w\t10,0\n\tdcb.l\t5,0\n", lab(f->done, a), f->block); fprintf(s, "\tdc.l\t%s,%s", lab(f->draw, a), lab(f->click, b)); fprintf(s, ",%s,%s,.f\n\tdcb.l\t5,0\n\tdc.w\t%d,%d,0,0,0\n", lab(f->load, a), lab(f->save, b), f->remember, f->sizable); fprintf(s, "\tdc.l\t%s\n\tdc.w\t%d,%d\n\tdc.l\t%s\n\tdc.w\t0,0,%d\n", lab(f->drop, a), f->color, f->pattern, *f->palette ? ".pal" : "0", f->tool); fprintf(s, "\tdc.l\t%s,%s", lab(f->resize, a), lab(f->move, b)); fprintf(s, ",%s,%s\n\tdc.w\t0,0,%d\n\tdcb.w\t6,0\n\tdc.w\t%d,0\n.c:\n", lab(f->front, a), lab(f->iconify, b), f->parts, f->glass); desk |= f->kind == FM_DESKTOP; places |= f->remember; if (f->kind == FM_DOCUMENT && !docs) { docs = 1; fputs("#include <doc.h>\n", h); }
        for (k = 0; k < f->n; k++) { Ctl *q = &f->c[k]; char pic[10]; if (has_pictures(q)) sprintf(pic, ".i%d", k); else strcpy(pic, "0"); fprintf(s, "\tdc.w\t%d,%d,%d,%d,%d,%d,%d\n\tdc.l\t.t%d,%s,%s,%s,.n%d,0,_frm_%s\n\tdc.w\t0,0,%d\n\tdcb.l\t4,0\n\tdc.w\t%d\n\tdc.l\t%ld,%s,0,0,", q->type, q->x, q->y, q->w, q->h, q->flags, q->max, k, lab(q->click, a), lab(q->change, b), lab(q->draw, c), k, f->name, q->page, q->layout, q->tag, pic); fprintf(s, "%s,%s", lab(q->over, a), lab(q->drop, b)); if (has & OP_HINTS && *q->hint) fprintf(s, ",.h%d", k); else fputs(",0", s); fprintf(s, "\n\tdc.w\t%d\n", q->glass); used |= 1L << q->type; if (q->type == CT_BUTTON && has_pictures(q)) used |= 1L << CT_IMAGE; if ((q->type >= CT_COMBO && q->type < CT_IMAGE) || q->type == CT_TOOLBAR) widgets = 1; fprintf(h, "extern CONTROL %s_%s;\n", f->name, q->name); if (NATIVE(p)) fprintf(h, "#ifdef __SPRINT64__\n%s%s%s#define %s_%s ctls_%s[%d]\n#endif\n", k ? "" : "extern CONTROL ctls_", k ? "" : f->name, k ? "" : "[];\n", f->name, q->name, f->name, k); }
        bytes(s, ".n", f->name); bytes(s, ".t", filled(f->title)); bytes(s, ".f", f->files);
        for (k = 0; k < f->n; k++) { sprintf(a, ".n%d", k); bytes(s, a, f->c[k].name); sprintf(a, ".t%d", k); bytes(s, a, filled(f->c[k].text)); if (has & OP_HINTS && *f->c[k].hint) { sprintf(a, ".h%d", k); bytes(s, a, f->c[k].hint); } }
        for (k = 0; k < f->n; k++) if (has_pictures(&f->c[k])) { e = pictures(s, dir, &f->c[k], k); if (e) { static char m[260]; sprintf(m, "%s: %s", p->file[i], e); fclose(s); fclose(h); free(f); return m; } }
        if (*f->palette) { FILE *g; long z; sprintf(path, "%s%s", dir, f->palette); g = fopen(path, "rb"); if (!g) { static char m[260]; sprintf(m, "%s: the palette %s cannot be found.", p->file[i], f->palette); fclose(s); fclose(h); free(f); return m; } fseek(g, 0, SEEK_END); z = ftell(g); fclose(g); fprintf(s, "\teven\n.pal:\tdc.l\t%ld\n\tincbin\t\"%s\"\n\teven\n", z, path); }
        for (k = 0; k < f->n; k++) fprintf(s, "_%s_%s\tequ\t_frm_%s+%d\n", f->name, f->c[k].name, f->name, 184 + 96 * k);
    }
    fputs("\teven\n_app_forms:\n", s); for (i = 0; i < p->nfile; i++) if (has_ext(p->file[i], ".FRM")) { sprintf(path, "%s%s", dir, p->file[i]); frm_load(f, path); fprintf(s, "\tdc.l\t_frm_%s\n", f->name); }
    for (i = 0; i < p->nmenu; i++) hintm |= !strcmp(p->menu[i].click, "hints_menu"); if (has & (OP_THEMES | OP_KEYS)) widgets = 1;       /* their windows have combo boxes */
    fprintf(s, "\tdc.l\t0\n%s", near_); fprintf(s, "_app_init:\tdc.l\t%s\n_app_multitask:\tdc.w\t%d\n_app_multidoc:\tdc.w\t%d\n_doc_hook:\tdc.l\t%s\n_place_hook:\tdc.l\t%s\n_alert_hook:\tdc.l\t%s\n_widget_draw:\tdc.l\t%s\n_widget_click:\tdc.l\t%s\n_desk_hook:\tdc.l\t%s\n_theme_hook:\tdc.l\t%s\n_looks_list:\tdc.l\t%s\n_glass_hook:\tdc.l\t%s\n_svg_hook:\tdc.l\t%s\n_keys_hook:\tdc.l\t%s\n__hint_look:\tdc.l\t%s\n_hint_keep:\tdc.l\t%s\n", lab(p->init, a), p->multitask, p->kind == PK_DOCUMENTS, docs ? "__doc_event" : "0", places ? "__place_form" : "0", p->multitask ? "_alert_window" : "0", widgets ? "__widget_draw" : "0", widgets ? "__widget_click" : "0", desk ? "__desk_event" : "0", has & OP_THEMES ? "__theme_event" : "0", has & OP_LOOKS ? "__looks" : "0", has & OP_GLASS ? "__glass_event" : "0", has & OP_SVG ? "__svg_put" : "0", has & OP_KEYS ? "__keys_event" : "0", has & OP_HINTS || used >> CT_TOOLBAR & 1 ? "__hint_over" : "0", hintm ? "__hints_kept" : "0");
    { static const char *const n_[] = { "image", "icon", "table", "files", "toolbar", "date", "grid" }; fprintf(s, "%s_object_hook:\n", back); for (i = 0; i < 7; i++) if (used >> (CT_IMAGE + i) & 1) fprintf(s, "\tdc.l\t__%s_object\n", n_[i]); else fputs("\tdc.l\t0\n", s); fputs("_app_menu:\n", s); if (used >> CT_ICON & 1 || desk) fputs("#include <icon.h>\n#include <drag.h>\n", h); if (used >> CT_TABLE & 1) fputs("#include <table.h>\n", h); if (used >> CT_FILES & 1) fputs("#include <folder.h>\n#include <drag.h>\n", h); if (used >> CT_TOOLBAR & 1) fputs("#include <toolbar.h>\n", h); if (used >> CT_DATE & 1) fputs("#include <date.h>\n", h); if (used >> CT_GRID & 1) fputs("#include <grid.h>\n", h); if (has & OP_THEMES) fputs("#include <theme.h>\n", h); if (has & OP_HINTS) fputs("#include <hint.h>\n", h); }
    for (i = 0; i < p->nmenu; i++) { const Menu *m = &p->menu[i]; { const char *t = symbol(m); for (k = 0; k < i && strcmp(symbol(&p->menu[k]), t); k++) ; if (*t && k == i) { fprintf(s, "_menu_%s:\n", t); fprintf(h, "extern MENUITEM menu_%s;\n", t); if (NATIVE(p)) fprintf(h, "#ifdef __SPRINT64__\n#define menu_%s app_menu[%d]\n#endif\n", t, i); } } if (*m->opens) sprintf(b, "_frm_%s", m->opens); else strcpy(b, "0"); fprintf(s, "\tdc.w\t%d\n\tdc.l\tMT%d,%s\n\tdc.w\t0\n\tdc.l\t%s\n\tdc.w\t%d\n", m->kind, i, lab(m->click, a), b, m->flags); }
    fprintf(s, "\tdc.w\t3\n\tdc.l\t0,0\n\tdc.w\t0\n\tdc.l\t0\n\tdc.w\t0\n%s_app_about_form:\tdc.l\t%s\n%s", near_, about ? "_frm_about" : "0", back); fprintf(h, "#define APP_VERSION \"%s\"\n", p->version);
    for (i = 0; i < p->nmenu; i++) routine(h, p->menu[i].click); routine(h, p->init); fclose(h); free(f); sprintf(path, "%sFORMS.H", dir); h = fopen(path, "a"); if (!h) { fclose(s); return "FORMS.H can't be written."; } fputs("#endif\n", h);
    for (i = 0; i < p->nmenu; i++) { sprintf(a, "MT%d", i); bytes(s, a, p->menu[i].text); }
    { char ab[260]; bytes(s, "_app_name", p->name); bytes(s, "_app_version", p->version); if (*p->about) { char t[170]; int j; strcpy(t, p->about); for (j = 0; t[j]; j++) if (t[j] == '\n') t[j] = '|'; else if (t[j] == '[' || t[j] == ']' || t[j] == '|') t[j] = ' '; sprintf(ab, "[0][%s][OK]", t); } else sprintf(ab, "[0][%s][OK]", p->name); bytes(s, "_app_about", ab); }
    for (i = 0; i < p->nmenu; i++) if (*p->menu[i].opens && !opened[i]) { static char m[90]; sprintf(m, "The menu opens the form %s, which the project does not have.", p->menu[i].opens); fclose(s); fclose(h); return m; }
    e = closed(s); r = closed(h);
#ifdef NATIVE_PROGRAMS
    if (!e && !r && n && NATIVE(p)) { NATIVEPARTS q; q.has = has; q.used = used; q.widgets = widgets; q.docs = docs; q.places = places; q.about = about; q.desk = desk; q.hintm = hintm; e = native_forms(p, dir, &q); }
#endif
    return e ? e : r ? r : n ? NULL : "The project has no form yet.";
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
const char *add_handler(const char *path, const char *name, const char *about) {
    FILE *f; const char *t = about ? about : "", *mark = has_ext(path, ".BAS") ? "' " : has_ext(path, ".C") ? "" : "; "; int c = has_ext(path, ".C"), first = 1; int dos = dos_lines(path); if (find_handler(path, name)) return NULL;
    f = fopen(path, "a"); if (!f) return "The source file can't be written.";
    fputc('\n', f); while (*t) { int n = (int)strcspn(t, "\n"); fprintf(f, "%s%s%.*s", c ? first ? "/* " : "   " : "", mark, n, t); t += n; if (*t) t++; fputs(c && !*t ? " */\n" : "\n", f); first = 0; }
    if (has_ext(path, ".BAS")) fprintf(f, "PROCEDURE %s\n  \nRETURN\n", name);
    else if (has_ext(path, ".C")) fprintf(f, "void %s(FORM *f, CONTROL *c)\n{\n    \n}\n", name); else fprintf(f, "_%s:\n\t\n\trts\n", name);
    return keep_lines(path, dos, closed(f));
}
