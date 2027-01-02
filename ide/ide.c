/* SpIDE: windows, menus, projects, building and running. */
#include "ide.h"
#include <easy.h>
/* the menu calls these with no form and no control */
#define KIND (NAME | CLOSER | FULLER | MOVER | SIZER | UPARROW | DNARROW | VSLIDE | LFARROW | RTARROW | HSLIDE)
#define MAXBP 40
Win *wins; Proj prj; int have_prj, prj_dirty; char prj_path[130], prj_dir[130], tool_dir[130]; GRECT desk;
static struct { char path[130]; long line; } bps[MAXBP]; static int nbps;
static int nwin, mint, multi; static int stage, debugging, after, pid, sav1, sav2, logh; static char find_what[42]; int describe = 1;      /* stage: 0 idle, 1 compiling, 2 assembling, 3 the native version */

/* ---- small things ---- */
const char *leaf(const char *p) { const char *q = p; for (; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') q = p + 1; return q; }
void path_of(char *o, const char *file) { if (strchr(file, ':') || *file == '\\') strcpy(o, file); else { strcpy(o, prj_dir); strcat(o, file); } }
/* an alert has lines of at most 30 letters or so: the reason is folded */
int cannot(const char *what, const char *why) {
    static char b[260]; char t[160], *p = b; if (rexx_cannot(what, why)) return 1; int col = 0, i, n; sprintf(t, "Cannot go on: %.60s. %.80s", what, why); strcpy(b, "[3]["); p += 4;
    for (i = 0; t[i]; i += n) { for (n = 0; t[i+n] && t[i+n] != ' '; n++) ; if (col && col + n >= 30) { *p++ = '|'; col = 0; } else if (col) { *p++ = ' '; col++; } if (n > 30) { memcpy(p, t + i, 27); strcpy(p + 27, "..."); p += 30; } else { memcpy(p, t + i, n); p += n; } col += n; while (t[i+n] == ' ') n++; }
    strcpy(p, "][ OK ]"); return app_alert(1, b);
}
int ask_save(const char *name) { char b[120]; sprintf(b, "[2][Save the changes to|%.26s?][Save|Discard|Cancel]", name); return app_alert(1, b); }
int pick(char *path, const char *title, const char *mask) {     /* path: in the suggestion, out the choice */
    char p[140]; if (leaf(path) == path) { strcpy(p, *prj_dir ? prj_dir : tool_dir); strcat(p, path); } else strcpy(p, path); if (!file_pick(p, title, mask)) return 0; strcpy(path, p); return 1;
}
static int exists(const char *p) { long h = Fopen(p, 0); if (h < 0) return 0; Fclose(h); return 1; }
void set_text(CONTROL *c, const char *s) { ctl_set_text(c, s); }

/* ---- windows ---- */
Win *win_find(int h) { Win *w; for (w = wins; w; w = w->next) if (w->h == h) return w; return NULL; }
Win *win_top(void) { short h, d; wind_get(0, WF_TOP, &h, &d, &d, &d); { Win *w = h > 0 ? win_find(h) : NULL; return w ? w : insp_window(); } }
static int dirty(Win *w) { return w->kind == W_EDIT ? ((Doc *)w->d)->dirty : w->kind == W_FORM ? ((Design *)w->d)->dirty : w->kind == W_PROJ ? prj_dirty : 0; }
static char *path_in(Win *w) { return w->kind == W_EDIT ? ((Doc *)w->d)->path : w->kind == W_FORM ? ((Design *)w->d)->path : w->kind == W_PROJ ? prj_path : w->name; }
void win_title(Win *w) { char *p = path_in(w); sprintf(w->name, "%s%s%.60s ", dirty(w) ? "*" : " ", w->kind == W_PROJ ? "Project " : "", w->kind == W_OUT ? "Output" : *p ? leaf(p) : "UNTITLED"); if (w->h) wind_str(w->h, WF_NAME, w->name); }
static void extent(Win *w, long *rows, long *cols) { if (w->kind == W_FORM) { Design *d = w->d; *rows = d->f.h / 16 + 3; if (*rows < 16) *rows = 16; *cols = d->f.w / 8 + 14; } else { *rows = edit_height(w); *cols = 200; } }
static int slide(long at, long all, long seen) { return all <= seen ? 0 : at * 1000 / (all - seen); }
static int part(long all, long seen) { return all <= seen ? 1000 : seen * 1000 / all; }
void win_sliders(Win *w) { long r, c; extent(w, &r, &c); wind_set(w->h, WF_VSLSIZE, part(r, w->rows), 0, 0, 0); wind_set(w->h, WF_VSLIDE, slide(w->top, r, w->rows), 0, 0, 0); wind_set(w->h, WF_HSLSIZE, part(c, w->cols), 0, 0, 0); wind_set(w->h, WF_HSLIDE, slide(w->left, c, w->cols), 0, 0, 0); }
static void measure(Win *w) { long r, c; wind_rect(w->h, WF_WORKXYWH, &w->work); w->rows = w->work.h / (w->kind == W_FORM ? app_ch : app_th); w->cols = w->work.w / (w->kind == W_FORM ? app_cw : app_tw); if (w->rows < 1) w->rows = 1; extent(w, &r, &c); if (w->top > r - w->rows) w->top = r - w->rows; if (w->top < 0) w->top = 0; if (w->left > c - w->cols) w->left = c - w->cols; if (w->left < 0) w->left = 0; }
void win_area(Win *w, GRECT *a) {
    GRECT r; if (!w->h) return; wind_update(BEG_UPDATE); graf_mouse(M_OFF, NULL); wind_rect(w->h, WF_FIRSTXYWH, &r);
    while (r.w && r.h) { if (rc_intersect(&desk, &r) && rc_intersect(a, &r) && rc_intersect(&w->work, &r)) { vs_clip(app_vdi, 1, &r); if (w->icon) { vswr_mode(app_vdi, 1); vsf_interior(app_vdi, 0); vr_recfl(app_vdi, &w->work); app_text(w->work.x + 2, w->work.y + w->work.h / 2 - app_ch / 2, w->name, w->work.w - 2); } else if (w->kind == W_FORM) design_draw(w, &r); else edit_draw(w, &r); vs_clip(app_vdi, 0, &r); } wind_rect(w->h, WF_NEXTXYWH, &r); }
    graf_mouse(M_ON, NULL); wind_update(END_UPDATE);
}
void win_redraw(Win *w) { GRECT r = w->work; win_area(w, &r); if (w->kind == W_FORM) insp_refresh(w); }
static int win_make(Win *w, const GRECT *r) { int k = KIND; if (aes_version >= 0x410) k |= SMALLER; w->h = wind_create(k, &desk); if (w->h < 0) { w->h = 0; return 0; } win_title(w); wind_open(w->h, r); measure(w); win_sliders(w); return 1; }
Win *win_open(int kind, const char *name, void *d, const GRECT *r) {
    Win *w = calloc(1, sizeof(Win)), *o = win_top(); GRECT q; (void)name; if (!w) return NULL; w->kind = kind; w->d = d;
    if (r) q = *r; else { int n = nwin++ % 5; q.x = desk.x + desk.w / 5 + n * 2 * app_cw; q.y = desk.y + n * app_ch + 2; q.w = desk.w - desk.w / 5 - 12 * app_cw; q.h = desk.h - 7 * app_ch - 4; if (kind == W_FORM) { q.x = desk.x + desk.w / 5 + n * app_cw; q.w = desk.w - desk.w / 5 - 6 * app_cw; q.h += 2 * app_ch; } }
    if (!win_make(w, &q)) { free(w); app_alert(1, "[3][There are no more windows.|Please close one that you|do not need.][ OK ]"); return NULL; } w->next = wins; wins = w; if (o) win_redraw(o); menus(); return w;       /* the old one loses its cursor */
}
static void win_kill(Win *w) { Win **p; wind_close(w->h); wind_delete(w->h); for (p = &wins; *p; p = &(*p)->next) if (*p == w) { *p = w->next; break; } if (w->kind == W_FORM) { free(((Design *)w->d)->undo); free(w->d); } else doc_free(w->d); free(w); menus(); }
static void to_top(Win *w) { Win *o = win_top(); wind_set(w->h, WF_TOP, w->h, 0, 0, 0); if (o && o != w) win_redraw(o); win_redraw(w); menus(); }
static Win *by_kind(int k) { Win *w; for (w = wins; w; w = w->next) if (w->kind == k) return w; return NULL; }
static Win *by_path(const char *p) { Win *w; for (w = wins; w; w = w->next) if (w->kind <= W_FORM && !stricmp(path_in(w), p)) return w; return NULL; }

/* ---- breakpoints ---- */
static int bp_find(const char *p, long l) { int i; for (i = 0; i < nbps; i++) if (bps[i].line == l && !stricmp(bps[i].path, p)) return i; return -1; }
int bp_at(const char *p, long l) { return nbps && bp_find(p, l) >= 0; }
int bp_toggle(const char *p, long l) { int i = bp_find(p, l); if (i >= 0) { bps[i] = bps[--nbps]; return 0; } if (nbps == MAXBP || !*p) return 0; strcpy(bps[nbps].path, p); bps[nbps++].line = l; return 1; }
void bp_move(const char *p, long from, long delta) { int i; for (i = 0; i < nbps; i++) if (bps[i].line >= from && !stricmp(bps[i].path, p)) bps[i].line += delta; }

/* ---- output ---- */
static Win *out_win(void) { Win *w = by_kind(W_OUT); GRECT r; Doc *d; if (w) return w; d = doc_new(); if (!d) return NULL; d->readonly = 1; r = desk; r.h = 7 * app_ch; r.y = desk.y + desk.h - r.h - 2; r.w -= 2; return win_open(W_OUT, "", d, &r); }
void output_clear(void) { Win *w = out_win(); Doc *d; if (!w) return; d = w->d; while (d->n > 1) free(d->l[--d->n]); d->l[0][0] = 0; d->cy = 0; w->top = 0; win_redraw(w); win_sliders(w); }
void output(const char *s) { Win *w = out_win(); Doc *d; if (!w) return; d = w->d; if (d->n == 1 && !d->l[0][0]) { char *p = strdup(s); if (p) { free(d->l[0]); d->l[0] = p; } } else doc_add(d, s); d->cy = d->n - 1; edit_view(w); }

/* many lines at once: draw at the end */
void output_more(const char *s) { Win *w = out_win(); if (w) doc_add(w->d, s); }
Doc *doc_of(const char *p) { Win *w = by_path(p); return w && w->kind == W_EDIT ? w->d : NULL; }
Design *design_of(const char *p) { Win *w = by_path(p); return w && w->kind == W_FORM ? w->d : NULL; }
void open_object(const char *p, int n) { Design *d; Win *w; open_file(p, 0); d = design_of(p); if (d && n < d->f.n) { d->sel = n; w = by_path(p); win_redraw(w); menus(); } }

/* ---- files ---- */
void open_file(const char *path, long line) {
    Win *w = by_path(path); const char *e;
    if (has_ext(path, ".IMG")) { picture_open(path); return; }
    if (!w && has_ext(path, ".FRM")) { Design *d = calloc(1, sizeof(Design)); if (!d) { cannot("the form cannot be opened", "There is not enough memory."); return; } e = frm_load(&d->f, path); if (e) { cannot(leaf(path), e); free(d); return; } strcpy(d->path, path); d->sel = -1; w = win_open(W_FORM, "", d, NULL); if (!w) free(d); return; }
    if (!w) { Doc *d = doc_new(); if (!d) return; if ((e = doc_load(d, path)) != NULL) { cannot(leaf(path), e); doc_free(d); return; } w = win_open(W_EDIT, "", d, NULL); if (!w) { doc_free(d); return; } } else to_top(w);
    if (line && w->kind == W_EDIT) edit_goto(w, line);
}
static const char *prj_store(void) { const char *e = prj_save(&prj, prj_path); if (!e) prj_dirty = 0; return e; }
static int save_as(Win *w) { char p[140]; if (w->kind != W_EDIT) return 0; strcpy(p, path_in(w)); if (!pick(p, "Save as", "*.*")) return 0; if (stricmp(p, path_in(w)) && exists(p) && app_alert(2, "[2][This file exists already.|Replace it?][Replace|Cancel]") == 2) return 0; strcpy(path_in(w), p); return 1; }
static int save(Win *w) {
    const char *e; if (w->kind == W_OUT || !dirty(w) && *path_in(w)) return 1; if (!*path_in(w) && !save_as(w)) return 0;
    graf_mouse(BUSYBEE, NULL); e = w->kind == W_EDIT ? doc_save(w->d) : w->kind == W_FORM ? design_save(w->d) : prj_store(); graf_mouse(ARROW, NULL); win_title(w); if (e) { cannot(leaf(path_in(w)), e); return 0; } return 1;
}
static int save_everything(void) { Win *w; for (w = wins; w; w = w->next) if (dirty(w) && !save(w)) return 0; if (prj_dirty) { const char *e = prj_store(); if (e) { cannot(leaf(prj_path), e); return 0; } } return 1; }
void win_close(Win *w) { if (dirty(w) && w->kind != W_PROJ) { int r = ask_save(*path_in(w) ? leaf(path_in(w)) : "UNTITLED"); if (r == 3 || (r == 1 && !save(w))) return; } win_kill(w); }
static int close_all(void) {                    /* false: the user wants to stay */
    Win *w; if (!picture_leave()) return 0; for (w = wins; w; w = w->next) if (dirty(w) && w->kind != W_PROJ) { int r; to_top(w); r = ask_save(*path_in(w) ? leaf(path_in(w)) : "UNTITLED"); if (r == 3 || (r == 1 && !save(w))) return 0; }
    if (have_prj && prj_dirty) { int r = ask_save(leaf(prj_path)); const char *e; if (r == 3) return 0; if (r == 1 && (e = prj_store()) != NULL) { cannot(leaf(prj_path), e); return 0; } prj_dirty = 0; }
    while (wins) win_kill(wins); have_prj = 0; nbps = 0; nwin = 0; menus(); return 1;
}

/* ---- the project ---- */
void prj_changed(void) {                        /* the project window's list */
    Win *w = by_kind(W_PROJ); Doc *d; int i; if (!have_prj) return;
    if (!w) { GRECT r; d = doc_new(); if (!d) return; d->readonly = 1; r = desk; r.w = desk.w / 5 - 2; r.h -= 7 * app_ch + 6; w = win_open(W_PROJ, "", d, &r); if (!w) return; }
    d = w->d; while (d->n > 1) free(d->l[--d->n]); d->l[0][0] = 0; for (i = 0; i < prj.nfile; i++) { char *p = strdup(prj.file[i]); if (!p) break; if (!i) { free(d->l[0]); d->l[0] = p; } else { doc_add(d, p); free(p); } }
    if (d->cy >= d->n) d->cy = d->n - 1; win_title(w); measure(w); win_sliders(w); win_redraw(w);
}
static int prj_add(const char *f) { int i; for (i = 0; i < prj.nfile; i++) if (!stricmp(prj.file[i], f)) return 1; if (prj.nfile == MAXFILE) { cannot("the file cannot be added", "A project has room for 40 files."); return 0; } if (strlen(f) > 63) { cannot("the file cannot be added", "Its name with the folder has more than 63 letters. Copy it into the project's folder."); return 0; } strcpy(prj.file[prj.nfile++], f); prj_dirty = 1; return 1; }
static void set_dir(void) { strcpy(prj_dir, prj_path); *(char *)leaf(prj_dir) = 0; }
static void load_project(const char *p) { const char *e; if (!close_all()) return; e = prj_load(&prj, p); if (e) { cannot(leaf(p), e); return; } strcpy(prj_path, p); set_dir(); have_prj = 1; prj_dirty = 0; prj_changed(); menus(); app_recent(p); }
static int put_file(const char *name, const char *text) { char p[140]; FILE *f; path_of(p, name); if (exists(p)) return 1; f = fopen(p, "w"); if (!f) return 0; for (; *text; text++) { if (*text == '\n') fputc('\r', f); fputc(*text, f); } return !fclose(f); }
/* a file to start with, from the library's folder; C gets the chosen brace style */
static int put_source(const char *name, const char *text) { char *t = has_ext(name, ".C") ? braces(text, kr_braces, 0) : NULL; int ok = put_file(name, t ? t : text); free(t); return ok; }
static int copy_start(const char *name, const char *from) {
    char p[150], *t, *a, *b; int ok; sprintf(p, "%sLIB\\%s", tool_dir, from); t = file_read(p, NULL); if (!t) return put_file(name, "#include \"FORMS.H\"\n"); for (a = b = t; *a; a++) if (*a != '\r') *b++ = *a; *b = 0; ok = put_source(name, t); free(t); return ok;
}
/* a form of the project by the name in it; the file's name in b. 0: there is none. NULL, and all: the names, with \n between them */
static int form_file(const char *name, char *b, char *all, int max) {
    char p[140]; int i, n = 0; Form *f = malloc(sizeof(Form)); if (!f) return 0; if (all) *all = 0;
    for (i = 0; i < prj.nfile; i++) if (has_ext(prj.file[i], ".FRM")) { Design *d; const char *is; path_of(p, prj.file[i]); d = design_of(p); if (d) is = d->f.name; else if (frm_load(f, p)) continue; else is = f->name; if (all && strlen(all) + strlen(is) < max - 2) { if (n) strcat(all, "\n"); strcat(all, is); } n++; if (name && !strcmp(is, name)) { strcpy(b, prj.file[i]); free(f); return 1; } }
    free(f); return !name && n;
}
int form_names(char *all, int max) { char b[70]; *all = 0; return have_prj && form_file(NULL, b, all, max); }
static int write_form(const char *file, const Form *f) { char p[140]; path_of(p, file); if (!exists(p) && frm_save(f, p)) { cannot("the form cannot be written", "The disk is full or write-protected."); return 0; } return 1; }
static int about_make(void) { Form *f; int ok; char b[70]; if (form_file("about", b, NULL, 0)) return 1; f = malloc(sizeof(Form)); if (!f) return 0; about_form(f, &prj); ok = write_form("ABOUT.FRM", f) && prj_add("ABOUT.FRM"); free(f); if (ok) { prj.about[0] = 0; prj_dirty = 1; } return ok; }
void about_edit(void) { char b[70], p[140]; if (!have_prj || !prj.forms || prj.kind == PK_ACCESSORY) { app_alert(1, "[1][The About box belongs to the|menu bar, which this program|does not have.][ OK ]"); return; } if (!about_make()) return; prj_changed(); if (form_file("about", b, NULL, 0)) { path_of(p, b); open_file(p, 0); } }
/* a project has a folder with its own name: C:\WORK\HELLO\HELLO.PRJ. The first tells whether a folder is that of a project, and leaves it; the
   second makes it, unless we are in it already */
static int out_of_own(char *dir, const char *prj) {
    int n = strlen(dir), k, i; { const char *z = strrchr(prj, '.'); k = z ? z - prj : strlen(prj); } if (n < k + 4 || dir[n-1] != '\\' || dir[n-k-2] != '\\') return 0; for (i = 0; i < k; i++) if (toupper(dir[n-k-1+i]) != toupper(prj[i])) return 0; dir[n-k-1] = 0; return 1;
}
static void into_own(char *p) {
    char dir[140], file[130], *z; int k; strcpy(dir, p); *(char *)leaf(dir) = 0; if (out_of_own(dir, leaf(p))) return; strcpy(file, leaf(p)); z = strrchr(file, '.'); k = z ? z - file : strlen(file); if (!k || strlen(dir) + 2 * k + 14 > 100) return;
    strcat(dir, file); dir[strlen(dir) - strlen(file) + k] = 0; Dcreate(dir); sprintf(p, "%s\\%s", dir, file);       /* if it cannot be made, writing the project says so */
}
static const char *pc_start(int mixed, int forms, int cpu)      /* the first assembler file of a project for a PC */
{
    if (mixed)
    {
        return cpu == CPU_8086 ? "; int twice(int n)    far; keep si, di, bp and ds, the result is in dx:ax\n\tsection\ttext\n\tpiece\n_twice:\tpush\tbp\n\tmov\tbp, sp\n\tmov\tax, [bp+6]\n\tmov\tdx, [bp+8]\n\tadd\tax, ax\n\tadc\tdx, dx\n\tpop\tbp\n\tretf\n"
            : "; int twice(int n)    keep ebx, esi, edi and ebp, the result is in eax\n\tsection\ttext\n_twice:\n\tmov\teax, [esp+4]\n\tadd\teax, eax\n\tret\n";
    }
    if (forms)
    {
        return "; the program's routines\n\tsection\ttext\n";
    }
    return cpu == CPU_8086 ? "\tsection\ttext\n__start16:\n\tmov\tdx, hello\n\tpush\tcs\n\tpop\tds\n\tmov\tah, 9\t\t\t; writes up to the $\n\tint\t$21\n\tmov\tax, $4c00\t\t; the end\n\tint\t$21\nhello:\tdc.b\t\"Hello!\",13,10,\"$\"\n"
        : "; with 32 bits the library starts a program: this is its main\n\tsection\ttext\n_main:\n\tpush\thello\n\tcall\t_puts\n\tpop\tecx\n\txor\teax, eax\n\tret\n\tsection\tdata\nhello:\tdc.b\t\"Hello!\",0\n";
}
void file_newprj(void) {
    char p[140], n[12], b[16], *t; int type, forms, kind, docs, ok, cpu, multi_; Form *f;
    ctl_set_text(&newprj_name, ""); for (;;) { if (form_modal(&frm_newprj) != &newprj_ok - frm_newprj.ctl + 1) return; strcpy(n, ctl_text(&newprj_name)); if (is_name(n)) break; app_alert(1, "[1][A project's name has up to 8|letters and digits and starts|with a letter.][ OK ]"); }
    for (t = n; *t; t++) *t = toupper(*t); type = ctl_value(&newprj_basic) ? PT_BASIC : ctl_value(&newprj_asm) ? PT_ASM : ctl_value(&newprj_c) ? PT_C : PT_MIXED; forms = !ctl_value(&newprj_text) && !ctl_value(&newprj_gem); kind = ctl_value(&newprj_doc) ? PK_DOCUMENT : ctl_value(&newprj_docs) ? PK_DOCUMENTS : ctl_value(&newprj_acc) ? PK_ACCESSORY : ctl_value(&newprj_gem) ? PK_GEM : ctl_value(&newprj_back) ? PK_BACKGROUND : PK_FORM; if (kind == PK_GEM && type == PT_BASIC) { app_alert(1, "[1][GEM by hand needs C or|assembler: I have chosen C.][ OK ]"); type = PT_C; } docs = kind == PK_DOCUMENT || kind == PK_DOCUMENTS;
    multi_ = ctl_value(&newprj_multi); cpu = ctl_value(&newprj_target);
    strcpy(p, *prj_dir ? prj_dir : tool_dir); if (*prj_dir) out_of_own(p, leaf(prj_path)); strcat(p, n); strcat(p, ".PRJ"); if (!pick(p, "Where to put the project", "*.PRJ") || !close_all()) return; if (!exists(p)) into_own(p);
    if (exists(p) && app_alert(2, "[2][This project exists already.|Replace it?][Replace|Cancel]") == 2) return;
    prj_new(&prj, n, type, forms, kind); prj.cpu = cpu; prj.multitask = multi_; strcpy(prj_path, p); set_dir(); have_prj = 1; ok = 1;
    if (type == PT_BASIC) { sprintf(b, "%s.BAS", n); prj_add(b); ok &= docs ? copy_start(b, "NEWDOCB.TXT") : put_file(b, forms ? "' The procedures that the forms call\n" : "PRINT \"Hello!\"\n"); }
    else if (type != PT_ASM) { sprintf(b, "%s.C", n); prj_add(b); ok &= docs ? copy_start(b, "NEWDOC.TXT") : kind == PK_GEM ? copy_start(b, "NEWGEM.TXT") : put_source(b, forms ? "#include \"FORMS.H\"\n" : type == PT_C ? "#include <stdio.h>\n\nint main(void)\n{\n    printf(\"Hello!\\n\");\n    return 0;\n}\n" : "#include <stdio.h>\n#include \"EXPORTS.H\"               /* greeting: in MORE.BAS */\n\nint twice(int n);              /* in ROUTINES.S */\n\nint main(void)\n{\n    printf(\"Twice 4 is %d.\\n\", twice(4));\n    printf(\"%s\\n\", greeting(\"Atari\", 21));\n    return 0;\n}\n"); }
    if (type == PT_ASM || type == PT_MIXED) { if (type == PT_ASM) sprintf(b, "%s.S", n); else strcpy(b, "ROUTINES.S"); prj_add(b); ok &= put_file(b, PC_(cpu) ? pc_start(type == PT_MIXED, forms, cpu) : type == PT_MIXED ? "; int twice(int n)    keep d3-d7/a2-a6, the result is in d0\n\tsection\ttext\n_twice:\n\tmove.l\t4(sp),d0\n\tadd.l\td0,d0\n\trts\n" : forms ? "; the program's routines: d3-d7/a2-a6 must be kept\n\tsection\ttext\n" : "\tsection\ttext\nstart:\n\tpea\thello\n\tmove.w\t#9,-(sp)\t\t; Cconws\n\ttrap\t#1\n\taddq.l\t#6,sp\n\tclr.w\t-(sp)\t\t\t; Pterm0\n\ttrap\t#1\n\n\tsection\tdata\nhello:\tdc.b\t\"Hello!\",13,10,0\n"); }
    if (type == PT_MIXED && kind != PK_GEM) { prj_add("MORE.BAS"); ok &= copy_start("MORE.BAS", "NEWMIX.TXT"); }
    if (forms) {
        prj_add("MAIN.FRM"); path_of(p, "MAIN.FRM"); if (!exists(p) && (f = malloc(sizeof(Form))) != NULL) {
            frm_new(f, "main", docs ? FM_DOCUMENT : FM_WINDOW); strcpy(f->title, n);
            if (docs) strcpy(f->files, "*.TXT"); if (docs && type != PT_ASM) { strcpy(f->open, "main_open"); if (type != PT_BASIC) strcpy(f->close, "main_close"); strcpy(f->key, "main_key"); strcpy(f->draw, "main_draw"); strcpy(f->load, "main_load"); strcpy(f->save, "main_save"); }
            ok &= !frm_save(f, p); free(f);
        }
        if (kind == PK_BACKGROUND && (f = malloc(sizeof(Form))) != NULL) { frm_new(f, "back", FM_DESKTOP); ok &= write_form("BACK.FRM", f) && prj_add("BACK.FRM"); free(f); }
        if (kind != PK_ACCESSORY) ok &= about_make();
    }
    if (!ok || prj_store()) cannot("the project cannot be written", "The disk is full or write-protected."); prj_changed(); path_of(p, forms && !docs ? "MAIN.FRM" : prj.file[0]); open_file(p, 0);
}
static int in_dir(const char *p) { int n = strlen(prj_dir), i; for (i = 0; i < n; i++) if (toupper(p[i]) != toupper(prj_dir[i])) return 0; return !strchr(p + n, '\\'); }
int pick_image(char *name) { char p[140]; strcpy(p, prj_dir); if (!pick(p, "Choose a picture", "*.IMG") || strlen(p) > 78) return 0; strcpy(name, in_dir(p) ? leaf(p) : p); return 1; }
void prj_addfile(void) { char p[140]; strcpy(p, prj_dir); if (!pick(p, "Add to the project", "*.*")) return; if (prj_add(in_dir(p) ? leaf(p) : p)) prj_changed(); }
void prj_remove(void) { Win *w = by_kind(W_PROJ); char b[120]; int i; if (!w || !prj.nfile) return; i = ((Doc *)w->d)->cy; if (i >= prj.nfile) return; sprintf(b, "[2][Take %.24s|out of the project? The file stays on|the disk.][Remove|Cancel]", leaf(prj.file[i])); if (app_alert(2, b) == 2) return; for (; i < prj.nfile - 1; i++) strcpy(prj.file[i], prj.file[i+1]); prj.nfile--; prj_dirty = 1; prj_changed(); }
void form_new_(void) {
    char p[140], b[16], *q; Form *f; ctl_set_text(&newform_name, ""); for (;;) { if (form_modal(&frm_newform) != &newform_ok - frm_newform.ctl + 1) return; if (ctl_value(&newform_about)) { about_edit(); return; } if (ctl_value(&newform_prefs) && !*ctl_text(&newform_name)) ctl_set_text(&newform_name, "prefs"); if (is_name(ctl_text(&newform_name))) break; app_alert(1, "[1][A name is made of letters,|digits and _ and starts with|a letter.][ OK ]"); }
    strcpy(b, ctl_text(&newform_name)); for (q = b; *q; q++) *q = toupper(*q); strcat(b, ".FRM"); path_of(p, b); if (exists(p)) { app_alert(1, "[1][There is a form of that|name already.][ OK ]"); return; }
    f = malloc(sizeof(Form)); if (!f) return; if (ctl_value(&newform_tool)) tool_form(f, ctl_text(&newform_name)); else frm_new(f, ctl_text(&newform_name), ctl_value(&newform_document) ? FM_DOCUMENT : ctl_value(&newform_desktop) ? FM_DESKTOP : ctl_value(&newform_dialog) ? FM_DIALOG : FM_WINDOW); if (ctl_value(&newform_prefs)) { prefs_form(f); strcpy(f->name, ctl_text(&newform_name)); } if (frm_save(f, p)) { cannot("the form cannot be written", "The disk is full or write-protected."); free(f); return; } free(f);
    if (prj_add(b)) { if (!prj.forms) { prj.forms = 1; if (!prj.nmenu) { Proj *t = malloc(sizeof(Proj)); if (t) { prj_new(t, "X", 0, 1, PK_FORM); memcpy(prj.menu, t->menu, sizeof prj.menu); prj.nmenu = t->nmenu; free(t); } } } if (ctl_value(&newform_prefs) && prj.kind != PK_ACCESSORY && !menu_add(&prj, "Preferences...", ctl_text(&newform_name))) app_alert(1, "[1][The menu has no room for|another entry. The form is|there.][ OK ]"); prj_changed(); open_file(p, 0); }
}
static const char *const lang_ext[] = { "", ".C", ".S", ".BAS" }, *const lang_name[] = { "", "C", "Assembler", "BASIC" };
static int source_lang(const char *f) { int k; for (k = 3; k && !has_ext(f, lang_ext[k]); k--) ; return k; }         /* 1 C, 2 assembler, 3 BASIC, 0 none */
static int file_of(int lang) { int i; for (i = 0; i < prj.nfile; i++) if (source_lang(prj.file[i]) == lang) return i; return -1; }
/* in which languages n routines are; 0: not there yet. Each file is read once */
void routine_langs(const char *const *name, int n, char *lang) {
    char p[140]; int i, j; long k; memset(lang, 0, n);
    for (i = 0; i < prj.nfile; i++) { int l = source_lang(prj.file[i]); Doc *d, *own = NULL; if (!l) continue; path_of(p, prj.file[i]); d = doc_of(p); if (!d) { d = own = doc_new(); if (!d) return; if (doc_load(d, p)) { doc_free(own); continue; } } for (k = 0; k < d->n; k++) for (j = 0; j < n; j++) if (!lang[j] && *name[j] && find_in_line(d->l[k], name[j], lang_of(p))) lang[j] = l; if (own) doc_free(own); }
}
/* the project gets a file for a language that it has none of yet */
static int new_language(int lang) {
    char b[16]; int k; strcpy(b, lang == 1 ? "ROUTINES.C" : lang == 2 ? "ROUTINES.S" : "MORE.BAS"); if (lang == 1) { char *q; sprintf(b, "%.8s", leaf(prj_path)); q = strchr(b, '.'); if (q) *q = 0; strcat(b, ".C"); }
    k = prj.nfile; if (!prj_add(b) || !put_source(b, lang == 1 ? prj.forms ? "#include \"FORMS.H\"\n" : "" : lang == 2 ? "; d3-d7/a2-a6 must be kept\n\tsection\ttext\n" : "' The procedures that the forms call\n")) { prj.nfile = k; return 0; } prj.type = PT_MIXED; prj_changed(); return 1;
}
/* in which language a new routine is to be written, if the project has files in several: 0 the first pass decides, -1 none */
static int which_language(const char *name) {
    int have[3], n = 0, i, k; char b[160]; for (k = 1; k < 4; k++) if (file_of(k) >= 0) have[n++] = k; if (n < 2) return 0;
    sprintf(b, "[2][%.29s|is new. Write it in...][", name); for (i = 0; i < n; i++) { if (i) strcat(b, "|"); strcat(b, lang_name[have[i]]); } strcat(b, "]"); i = app_alert(1, b); return i < 1 || i > n ? -1 : have[i-1];
}
static int find_routine(const char *name, char *p, long *line) {
    int i; long k; Win *w; for (i = 0; i < prj.nfile; i++) if (source_lang(prj.file[i])) { path_of(p, prj.file[i]); w = by_path(p); if (w) { Doc *d = w->d; for (k = 0; k < d->n; k++) if (find_in_line(d->l[k], name, lang_of(p))) { *line = k + 1; return 1; } } else if ((k = find_handler(p, name)) != 0) { *line = k; return 1; } } return 0;
}
/* finds a routine in the project, open windows first, or adds it; then shows it. want: the language it should be in, 0 as it is */
static void handler(const char *name, int show, int want) {
    char p[140]; int i, pass, lang; long k; Win *w; const char *e; if (!have_prj) { app_alert(1, "[1][Code belongs to a project.|Please open one first.][ OK ]"); return; }
    if (find_routine(name, p, &k)) {
        char b[200], old[NAMELEN + 8], q[140]; long z; int is = source_lang(p); if (!show) return; if (!want || want == is) { open_file(p, k); return; }
        for (i = 1; ; i++) { sprintf(old, i < 2 ? "%.40s_old" : "%.40s_old%d", name, i); if (!find_routine(old, q, &z)) break; } sprintf(b, "[2][%.29s|is in %s. Write it anew|in %s? The old one is|kept as|%.29s][Write|Go to it|Cancel]", name, lang_name[is], lang_name[want], old); i = app_alert(1, b); if (i == 3) return; open_file(p, k); if (i == 2) return;
        w = win_top_edit(); if (!w || !edit_rename(w, name, old)) return;
    }
    lang = want ? want : show ? which_language(name) : 0; if (lang < 0) return; if (lang && file_of(lang) < 0 && !new_language(lang)) return;
    for (pass = lang; pass < 4; pass++) for (i = 0; i < prj.nfile; i++) if (has_ext(prj.file[i], pass ? lang_ext[pass] : prj.type == PT_BASIC ? ".BAS" : prj.type == PT_ASM ? ".S" : ".C")) {
        path_of(p, prj.file[i]); w = by_path(p); if (w && !save(w)) return; if ((e = add_handler(p, name, event_text(lang_of(p)))) != NULL) { cannot(leaf(p), e); return; }
        if (w) { long t = w->top; if ((e = doc_load(w->d, p)) != NULL) { cannot(leaf(p), e); return; } w->top = t; }
        if (!show) { if (w) edit_view(w); return; } k = find_handler(p, name); open_file(p, k + (lang_of(p) == 1 ? 2 : 1)); w = win_top_edit(); if (w) edit_key(w, 0x4d36, K_LSHIFT); return;       /* to the end of the empty line */
    }
    app_alert(1, "[1][The project has no source|file for the code. Please add|one.][ OK ]");
}

void open_handler(const char *name, int lang) { handler(name, 1, lang); }

/* ---- the menu editor ---- */
void mbar_pick(FORM *f, CONTROL *c);
static Menu *me; static int men, me_code; static char me_forms[600];
static void set_opens(const char *name) { const char *p = me_forms; int k = 0, n = strlen(name); while (*p) { int l = strcspn(p, "\n"); if (l == n && !strncmp(p, name, n)) break; p += l; if (*p) p++; k++; } ctl_set(&menued_opens, *name && *p ? k : 0); }
static void me_show(int sel) { static char *b; char *p; int i; if (!b) b = malloc(MAXMENU * 48); if (!b) return; p = b; *p = 0; for (i = 0; i < men; i++) { strcpy(p, me[i].kind == P_TITLE ? "" : "   "); strcat(p, me[i].kind == P_LINE ? "----------" : me[i].text); for (; *p; p++) if (*p == '\t') *p = ' '; *p++ = '\n'; *p = 0; } if (p > b) p[-1] = 0; ctl_set_text(&menued_list, b); if (sel >= 0 && sel < men) { ctl_set(&menued_list, sel); mbar_pick(NULL, NULL); } }
void mbar_pick(FORM *f, CONTROL *c) { int i = ctl_value(&menued_list); char t[42], *q; (void)f; (void)c; if (i < 0 || i >= men) return; strcpy(t, me[i].text); q = strchr(t, '\t'); if (q) *q++ = 0; ctl_set_text(&menued_text, t); ctl_set_text(&menued_short, q ? q : ""); ctl_set_text(&menued_click, me[i].click); set_opens(me[i].opens); ctl_set(&menued_grey, (me[i].flags & P_DISABLED) != 0); ctl_set(&menued_tick, (me[i].flags & P_CHECKED) != 0); ctl_set(me[i].kind == P_TITLE ? &menued_title : me[i].kind == P_ITEM ? &menued_item : &menued_line, 1); }
static int me_take(Menu *m) { const char *s = ctl_text(&menued_click); memset(m, 0, sizeof *m); m->kind = ctl_value(&menued_title) ? P_TITLE : ctl_value(&menued_item) ? P_ITEM : P_LINE; if (m->kind != P_LINE) { strcpy(m->text, ctl_text(&menued_text)); if (!m->text[0]) { app_alert(1, "[1][Please type the entry's text|first.][ OK ]"); return 0; } if (m->kind == P_ITEM && *ctl_text(&menued_short)) { strcat(m->text, "\t"); strcat(m->text, ctl_text(&menued_short)); } } if (m->kind == P_ITEM) { if (*s && !is_name(s)) { app_alert(1, "[1][The routine's name is made of|letters, digits and _.][ OK ]"); return 0; } strcpy(m->click, s); if (ctl_value(&menued_opens) > 0) ctl_line(&menued_opens, m->opens, NAMELEN); m->flags = (ctl_value(&menued_grey) ? P_DISABLED : 0) | (ctl_value(&menued_tick) ? P_CHECKED : 0); } return 1; }
/* the routine of an entry, which gets a name if it has none; then to it */
static void name_entry(Menu *m) { int n = 5, i; if (*m->click) return; strcpy(m->click, "menu_"); for (i = 0; m->text[i] && m->text[i] != '\t' && n < 24; i++) if (isalnum(m->text[i])) m->click[n++] = tolower(m->text[i]); m->click[n] = 0; }
void menu_code(int i, int lang) { Menu *m = &prj.menu[i]; if (!*m->click) { name_entry(m); prj_dirty = 1; prj_changed(); } if (in_library(m->click)) { app_alert(1, "[1][That routine is in the|library: see Look up.][ OK ]"); return; } event_of_menu(m); open_handler(m->click, lang); event_of_menu(NULL); }
void mbar_code(FORM *f, CONTROL *c) { Menu m; int i = ctl_value(&menued_list); (void)c; if (i < 0 || !me_take(&m)) return; if (m.kind != P_ITEM) { app_alert(1, "[1][Only entries have a routine.][ OK ]"); return; } me[i] = m; me_code = i; form_close(f); }
void mbar_add(FORM *f, CONTROL *c) { Menu m; int i = ctl_value(&menued_list), k; (void)f; (void)c; if (men >= MAXMENU - 1 || !me_take(&m)) return; i = i < 0 ? men : i + 1; for (k = men; k > i; k--) me[k] = me[k-1]; me[i] = m; men++; me_show(i); }
void mbar_change(FORM *f, CONTROL *c) { Menu m; int i = ctl_value(&menued_list); (void)f; (void)c; if (i >= 0 && me_take(&m)) { me[i] = m; me_show(i); } }
void mbar_delete(FORM *f, CONTROL *c) { int i = ctl_value(&menued_list), k; (void)f; (void)c; if (i < 0) return; for (k = i; k < men - 1; k++) me[k] = me[k+1]; men--; me_show(i < men ? i : men - 1); }
static void me_swap(int d) { int i = ctl_value(&menued_list); Menu m; if (i < 0 || i + d < 0 || i + d >= men) return; m = me[i]; me[i] = me[i+d]; me[i+d] = m; me_show(i + d); }
void mbar_up(FORM *f, CONTROL *c) { (void)f; (void)c; me_swap(-1); }
void mbar_down(FORM *f, CONTROL *c) { (void)f; (void)c; me_swap(1); }
void menu_editor(void) {
    me = malloc(sizeof prj.menu); if (!me) return; memcpy(me, prj.menu, sizeof prj.menu); men = prj.nmenu; me_code = -1; strcpy(me_forms, "(no form)\n"); form_file(NULL, NULL, me_forms + 10, sizeof me_forms - 10); ctl_set_text(&menued_opens, me_forms); me_show(0);
    for (;;) { if (form_modal(&frm_menued) != &menued_ok - frm_menued.ctl + 1 && me_code < 0) { free(me); return; } if (!men || me[0].kind == P_TITLE) break; app_alert(1, "[1][The first entry must be a|menu's title.][ OK ]"); }
    memcpy(prj.menu, me, sizeof prj.menu); prj.nmenu = men; free(me); prj_dirty = 1; prj_changed();
    for (men = 0; men < prj.nmenu; men++) if (prj.menu[men].kind == P_ITEM && men != me_code && !in_library(prj.menu[men].click)) { event_of_menu(&prj.menu[men]); handler(prj.menu[men].click, 0, 0); event_of_menu(NULL); }       /* those that do not exist yet */
    if (me_code >= 0) menu_code(me_code, 0);
}
void pprop_themed(FORM *f, CONTROL *c) { (void)f; ctl_enable(&pprop_looks, ctl_value(c)); ctl_enable(&pprop_glass, ctl_value(c)); }
void prj_props(void) {
    int r; char *q; ctl_set_text(&pprop_name, prj.name); ctl_set_text(&pprop_version, prj.version); ctl_enable(&pprop_aboutbox, prj.forms && prj.kind != PK_ACCESSORY); ctl_set_text(&pprop_init, prj.init); ctl_set(prj.type == PT_BASIC ? &pprop_basic : prj.type == PT_ASM ? &pprop_asm : prj.type == PT_C ? &pprop_c : &pprop_mixed, 1); ctl_set(&pprop_multi, prj.multitask); r = prj_has(&prj); ctl_set(&pprop_hints, (r & OP_HINTS) != 0); ctl_set(&pprop_keys, (r & OP_KEYS) != 0); ctl_set(&pprop_themes, (r & OP_THEMES) != 0); ctl_set(&pprop_looks, (r & OP_LOOKS) != 0); ctl_enable(&pprop_hints, prj.forms); ctl_enable(&pprop_keys, prj.forms); ctl_enable(&pprop_themes, prj.forms); ctl_enable(&pprop_looks, r & OP_THEMES); ctl_set(&pprop_glass, (r & OP_GLASS) != 0); ctl_enable(&pprop_glass, r & OP_THEMES); ctl_set(&pprop_svg, (r & OP_SVG) != 0); ctl_enable(&pprop_svg, prj.forms); ctl_set(&pprop_target, prj.cpu);
    r = form_modal(&frm_pprop); if (!r) return; if (*ctl_text(&pprop_name)) strcpy(prj.name, ctl_text(&pprop_name)); strcpy(prj.version, ctl_text(&pprop_version)); for (q = prj.version; *q; q++) if (*q == '"' || *q == '\\') *q = ' '; strcpy(prj.init, is_name(ctl_text(&pprop_init)) ? ctl_text(&pprop_init) : ""); prj.type = ctl_value(&pprop_basic) ? PT_BASIC : ctl_value(&pprop_asm) ? PT_ASM : ctl_value(&pprop_c) ? PT_C : PT_MIXED; prj.cpu = ctl_value(&pprop_target); prj.multitask = ctl_value(&pprop_multi); prj_want(&prj, OP_HINTS, ctl_value(&pprop_hints)); prj_want(&prj, OP_KEYS, ctl_value(&pprop_keys)); prj_want(&prj, OP_THEMES, ctl_value(&pprop_themes)); prj_want(&prj, OP_LOOKS, ctl_value(&pprop_looks) && ctl_value(&pprop_themes)); prj_want(&prj, OP_GLASS, ctl_value(&pprop_glass) && ctl_value(&pprop_themes)); prj_want(&prj, OP_SVG, ctl_value(&pprop_svg)); prj_dirty = 1; prj_changed(); if (r == &pprop_aboutbox - frm_pprop.ctl + 1) about_edit();
}

/* ---- building: SPCC.TTP, then SPASM.TTP; in the background if the system can. For a PC: SPCC86 and SPASM86. On a PC they are .EXE ---- */
#ifdef __MSDOS__
#define TOOLS ".EXE"
#else
#define TOOLS ".TTP"
#endif
static const char *tool_of(int stage)
{
    static const char *const t[2][2] = { { "SPCC" TOOLS, "SPASM" TOOLS }, { "SPCC86" TOOLS, "SPASM86" TOOLS } };
    return stage == 3 ? "NATIVE" TOOLS : t[PC_(prj.cpu)][stage == 2];
}
static char prg[140]; static void run(int dbg); static void start_tool(void);
static void show_log(void) { char p[140], l[200]; FILE *f; path_of(p, "BUILD.LOG"); f = fopen(p, "r"); if (!f) return; while (fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; if (*l) output(l); } fclose(f); Fdelete(p); }
static long launch(const char *tool, const char *rsp) {        /* output goes to BUILD.LOG */
    char p[140], t[130]; long r; sprintf(p, "%s%s", tool_dir, tool); sprintf(t + 1, strchr(prj_dir, ' ') ? "\"@%s%s\"" : "@%s%s", prj_dir, rsp); t[0] = strlen(t + 1);
    { char l[140]; path_of(l, "BUILD.LOG"); logh = Fcreate(l, 0); } if (logh > 0) { sav1 = Fdup(1); Fforce(1, logh); if (mint) { sav2 = Fdup(2); Fforce(2, logh); } }
    graf_mouse(BUSYBEE, NULL); r = Pexec(mint ? 100 : 0, p, t, NULL); if (mint) graf_mouse(ARROW, NULL);
    if (logh > 0) { Fforce(1, sav1); Fclose(sav1); if (mint) { Fforce(2, sav2); Fclose(sav2); } Fclose(logh); } return r;
}
/* A program for a PC goes to the folder that Doze shows as its drive D: as well, so that it can be tried there at once */
static int pc_folder(char *p)                   /* with a \ at its end. 0: there is none */
{
    const char *s = setting_text("prefs.pcdir", "");
    int n;
    strcpy(p, s);
    if (!*p)
    {
        strcpy(p, tool_dir);                    /* beside SpIDE's folder */
        n = strlen(p) - 1;
        while (n > 2 && p[n - 1] != '\\')
        {
            n--;
        }
        strcpy(p + (n > 2 ? n : 3), "DOZE\\DRIVE_D");
    }
    n = strlen(p);
    if (n && p[n - 1] == '\\')
    {
        p[n - 1] = 0;
    }
    if (Fattrib(p, 0, 0) < 0 && Fsfirst(p, 16) < 0)
    {
        return 0;
    }
    strcat(p, "\\");
    return 1;
}
static void pc_install(void)
{
#ifndef __MSDOS__
    char to[200], t[230];
    long n;
    char *b;
    int ok;
    if (!PC_(prj.cpu) || !pc_folder(to))
    {
        return;
    }
    strcat(to, leaf(prg));
    b = file_read(prg, &n);
    ok = b && file_write(to, b, n);
    free(b);
    sprintf(t, ok ? "It is in %s, too: on D: in Doze." : "It could not be copied to %s.", to);
    output(t);
#endif
}
static void finish(int ok) { if (ok) pc_install(); stage = 0; hook_ms = 0; graf_mouse(ARROW, NULL); menus(); output(ok ? "Done." : "Stopped. Double-click a line above to see the place."); rexx_built(ok); if (ok && after) { int d = after == 2; after = 0; run(d); } else after = 0; }
/* for NATIVE.TTP, which is a native program itself: SpIDE's folder, the project's, the program that gets the native version, too, and the project */
static int native_arguments(void)
{
    char p[140];
    FILE *f;
    path_of(p, "NATIVE.RSP");
    f = fopen(p, "w");
    if (!f)
    {
        return 0;
    }
    fprintf(f, "%s\n%s\n%s\n%s\n", tool_dir, prj_dir, prg, prj_path);
    fclose(f);
    return 1;
}
static void next_stage(long r) {                /* the tool of this stage has ended */
    show_log(); if (r) { if (r < 0) output(r == -33 ? stage == 3 ? "NATIVE" TOOLS " is missing. It belongs in SPIDE's folder: docs/NATIVE.md says how it is made. The program for the Atari is ready." : PC_(prj.cpu) ? "SPCC86" TOOLS " or SPASM86" TOOLS " is missing. They belong in SPIDE's folder." : "SPCC" TOOLS " or SPASM" TOOLS " is missing. They belong in SPIDE's folder." : r == -39 ? "There is not enough memory for the tool." : "The tool could not be run."); finish(0); return; }
    if (stage == 1) { stage = 2; start_tool(); return; }
    if (stage == 2 && prj.cpu == CPU_NATIVE && !debugging && native_arguments()) { stage = 3; start_tool(); return; }
    if (debugging) { char p[140]; FILE *f; int i; path_of(p, "BUILD.DBG"); f = fopen(p, "a"); if (f) { for (i = 0; i < nbps; i++) fprintf(f, "B %ld %s\n", bps[i].line, leaf(bps[i].path)); fclose(f); } }
    finish(1);
}
static void start_tool(void) { long r; output(stage == 1 ? "Compiling..." : stage == 2 ? "Assembling..." : "The native version..."); r = launch(tool_of(stage), stage == 1 ? "BUILD.RSP" : stage == 2 ? "ASM.RSP" : "NATIVE.RSP"); if (mint && r > 0) { pid = r; hook_ms = 100; } else { graf_mouse(ARROW, NULL); next_stage(r); } }
static void timer(void) { long r; if (!stage) return; r = Pwaitpid(pid, 1, NULL); if (!r) return; hook_ms = 0; next_stage(r < 0 ? r : (r & 0xffff) != 0); }       /* old MiNTs have the exit code in the low byte, others in the next */
static int build(int dbg) {
    const char *e; char p[140]; FILE *f; static char lib[140]; if (!have_prj || stage || !save_everything()) return 0;
    output_clear(); { Win *w = out_win(); if (w && w != win_top()) to_top(w); } sprintf(lib, "%sLIB", tool_dir); debugging = dbg; e = prj_generate(&prj, prj_dir, lib, dbg); if (e) { char t[200]; sprintf(t, "%.190s", e); output(t); after = 0; return 0; }
    { const char *n = leaf(prj_path), *z = strrchr(n, '.'); int k = 0; strcpy(prg, prj_dir); { char *q = prg + strlen(prg); for (; n < z && k < 8; n++) if (isalnum(*n) || *n == '_' || *n == '-') q[k++] = *n; if (!k) q[k++] = 'P'; sprintf(q + k, ".%s", prj_ext(&prj)); } }          /* the program itself keeps to 8.3: it goes to other people's drives */
    path_of(p, "ASM.RSP"); f = fopen(p, "w"); if (!f) { cannot("ASM.RSP cannot be written", "The disk is full or write-protected."); return 0; } if (PC_(prj.cpu)) fprintf(f, "-quiet -Fdos%d -stack=%ld -o", prj.cpu == CPU_8086 ? 16 : 32, prj.cpu == CPU_8086 ? 20480L : 65536L); else fprintf(f, "-quiet -align -Ftos -o"); fprintf(f, " \"%s\"\n", prg); if (dbg) fprintf(f, "\"-dbg=%sBUILD.DBG\"\n", prj_dir); fprintf(f, "\"%sBUILD.S\"\n", prj_dir); fclose(f);
    stage = 1; menus(); start_tool(); return 1;
}
void _form_windows(int open);                   /* lib/form.c: closes all windows of forms, here the inspector's, and opens them again */
static void run(int dbg) {
    char tail[2], dir[130]; long r; Win *w; (void)dbg;
#ifndef __MSDOS__
    if (PC_(prj.cpu))                           /* not here: in Doze, if that can run beside us */
    {
        char p[200];
        int n;
        tail[0] = tail[1] = 0;
        if (pc_folder(p))
        {
            n = strlen(p) - 1;
            while (n && p[n - 1] != '\\')
            {
                n--;
            }
            strcpy(p + n, "DOZE.PRG");
        }
        if (!multi || !exists(p) || !shel_write(1, 1, 100, p, tail))
        {
            output("A program for a PC. It runs in Doze, or on a PC.");
        }
        return;
    }
#endif
    tail[0] = tail[1] = 0; if (!exists(prg)) return; Dgetpath(dir, 0); if (!*dir) strcpy(dir, "\\"); Dsetdrv(toupper(prg[0]) - 'A'); { char d[130]; strcpy(d, prj_dir); if (strlen(d) > 3) d[strlen(d) - 1] = 0; Dsetpath(d[1] == ':' ? d + 2 : d); }
    if (multi) { if (!shel_write(prj.kind == PK_ACCESSORY ? 3 : 1, prj.forms || prj.kind == PK_GEM, 100, prg, tail)) app_alert(1, "[3][The program could not be|started.][ OK ]"); }
    else {
        struct { Win *w; GRECT r; } o[24]; int n = 0; for (w = wins; w && n < 24; w = w->next) { o[n].w = w; wind_rect(w->h, WF_CURRXYWH, &o[n++].r); wind_close(w->h); wind_delete(w->h); w->h = 0; }
        _form_windows(0); app_suspend(); if (!prj.forms && prj.kind != PK_GEM) { graf_mouse(M_OFF, NULL); Cconws("\033E\033e"); } r = Pexec(0, prg, tail, NULL); if (!prj.forms && prj.kind != PK_GEM) { Cconws("\r\nPress a key."); Cnecin(); Cconws("\033f"); graf_mouse(M_ON, NULL); } app_resume(); _form_windows(1);
        while (n--) { win_make(o[n].w, &o[n].r); } if (r) { char t[60]; sprintf(t, "The program ended with %ld.", r); output(t); }
    }
    Dsetdrv(toupper(tool_dir[0]) - 'A'); Dsetpath(dir);
}
/* for rexx.c */
int ide_busy(void) { return stage; }
int ide_build(int dbg) { after = 0; return build(dbg); }
int ide_can_run(void) { return multi && !stage && *prg && exists(prg); }
void ide_run(void) { run(0); }
int ide_exists(const char *p) { return exists(p); }
int ide_save(void) { int r = save_everything(); prj_changed(); return r; }
void ide_open(const char *p) { if (has_ext(p, ".PRJ")) load_project(p); else open_file(p, 0); }
void win_front(Win *w) { to_top(w); }
void build_only(void) { after = 0; build(0); }
void build_run(void) { if (stage) return; after = 1; if (!build(0)) after = 0; }
void build_debug(void) { if (stage) return; if (have_prj && PC_(prj.cpu)) { app_alert(1, "[1][The debugger is for programs|of the Atari only.][ OK ]"); return; } if (!nbps && app_alert(1, "[1][No breakpoint is set: the|program will only stop if it|crashes.][ OK |Cancel]") == 2) return; after = 2; if (!build(1)) after = 0; }
void bp_menu(void) { Win *w = win_top(); if (w && w->kind == W_EDIT) { bp_toggle(path_in(w), ((Doc *)w->d)->cy + 1); win_redraw(w); } }
void bp_clear(void) { Win *w; nbps = 0; for (w = wins; w; w = w->next) if (w->kind == W_EDIT) win_redraw(w); }

/* ---- menu ---- */
void file_new(void) { Doc *d = doc_new(); if (d && !win_open(W_EDIT, "", d, NULL)) doc_free(d); }
void file_open(void) { char p[140]; strcpy(p, prj_dir); if (!pick(p, "Open", "*.*")) return; if (has_ext(p, ".PRJ")) load_project(p); else open_file(p, 0); }
void file_save(void) { Win *w = win_top(); if (picture_top()) pic_save(NULL, NULL); else if (w) save(w); }
void file_saveas(void) { Win *w = win_top(); if (w && w->kind == W_EDIT && save_as(w)) { ((Doc *)w->d)->dirty = 1; save(w); } }
void file_saveall(void) { save_everything(); prj_changed(); }
void file_close(void) { Win *w = win_top(); if (w) win_close(w); }
void file_quit(void) { if (stage) { app_alert(1, "[1][The project is still being|built. Please wait.][ OK ]"); return; } if (close_all()) app_quit(); }
#define DO(e, f) { Win *w = win_top(); if (w && w->kind == W_EDIT) { e; } else if (w && w->kind == W_FORM) { f; } }
static void undo_there(void);
void edit_mundo(void) { if (picture_top()) { pic_undo(NULL, NULL); return; } undo_there(); }
static void undo_there(void) DO(edit_undo(w), design_undo(w))
void edit_mcut(void) DO(edit_cut(w, 0), design_copy(w, 1))
void edit_mcopy(void) DO(edit_cut(w, 1), design_copy(w, 0))
void edit_mpaste(void) DO(edit_paste(w), design_paste(w))
void edit_mdelete(void) DO(if (((Doc *)w->d)->sel) edit_key(w, 0x537f, 0), design_delete(w))
void edit_mall(void) DO(edit_all(w), (void)0)
static void not_found(void) { app_alert(1, "[1][The text was not found.][ OK ]"); }
void edit_mfind(void) { Win *w = win_top(); if (!w || w->kind != W_EDIT || form_modal(&frm_find) != &find_ok - frm_find.ctl + 1) return; strcpy(find_what, ctl_text(&find_text)); if (!edit_find(w, find_what, ctl_value(&find_exact), ctl_value(&find_top))) not_found(); menus(); }
void edit_mnext(void) { Win *w = win_top(); if (w && w->kind == W_EDIT && *find_what && !edit_find(w, find_what, ctl_value(&find_exact), 0)) not_found(); }
void edit_mreplace(void) { Win *w = win_top(); int r, n; char b[80]; if (!w || w->kind != W_EDIT) return; for (;;) { r = form_modal(&frm_repl); if (!r) return; strcpy(find_what, ctl_text(&repl_from)); if (r == &repl_all - frm_repl.ctl + 1) { n = edit_replace(w, find_what, ctl_text(&repl_to), 1); sprintf(b, "[1][%d %s replaced.][ OK ]", n, n == 1 ? "place" : "places"); app_alert(1, b); return; } edit_replace(w, find_what, ctl_text(&repl_to), 0); if (!((Doc *)w->d)->sel) { not_found(); return; } } }
void edit_mgoto(void) { Win *w = win_top(); if (!w || w->kind != W_EDIT || form_modal(&frm_goline) != &goline_ok - frm_goline.ctl + 1) return; edit_goto(w, atol(ctl_text(&goline_line))); }
static void prefs_read(void) { kr_braces = setting_number("prefs.kr", 0); align_braces = setting_number("prefs.align", 1); describe = setting_number("prefs.describe", 1); coloured = app_colours >= 4 && setting_number("prefs.colours", 1); menu_check(&menu_colours_toggle, coloured); }
void prefs_done(FORM *f, CONTROL *c) { Win *w; (void)c; if (!f->result) return; prefs_read(); for (w = wins; w; w = w->next) if (w->kind == W_EDIT) win_redraw(w); }
void edit_mbraces(void) { Win *w = win_top_edit(); if (w && !edit_braces(w)) app_alert(1, "[1][The braces are in the chosen|style already. File, Prefer-|ences changes it.][ OK ]"); }
void colours_toggle(void) { Win *w; coloured = !coloured; set_setting_number("prefs.colours", coloured); menu_check(&menu_colours_toggle, coloured); for (w = wins; w; w = w->next) if (w->kind == W_EDIT) win_redraw(w); }
void form_mprops(void) DO((void)0, design_props(w))
void form_mevents(void) DO((void)0, design_events(w))
void form_mtree(void) DO((void)0, design_tree(w))
void form_mcode(void) DO((void)0, design_code(w))
void win_mproject(void) { Win *w = by_kind(W_PROJ); if (w) to_top(w); else prj_changed(); }
void win_moutput(void) { Win *w = out_win(); if (w) to_top(w); }
void win_mcycle(void) { Win *t = win_top(), *w; if (!wins) return; w = t && t->next ? t->next : wins; if (w != t) to_top(w); }
void help_show(void) { char p[140]; Win *w; sprintf(p, "%sSPIDE.TXT", tool_dir); open_file(p, 0); w = win_top(); if (w && w->kind == W_EDIT && !stricmp(path_in(w), p)) ((Doc *)w->d)->readonly = 1; }
void menus(void) {
    Win *w = win_top(); int e = w && w->kind == W_EDIT, f = w && w->kind == W_FORM, s = f && ((Design *)w->d)->sel >= 0, idle = have_prj && !stage;
    menu_enable(&menu_file_save, (w && w->kind != W_OUT) || picture_top()); menu_enable(&menu_file_saveas, e); menu_enable(&menu_file_saveall, wins != NULL); menu_enable(&menu_file_close, w != NULL);
    menu_enable(&menu_edit_mundo, e || f || picture_top()); menu_enable(&menu_edit_mcut, e || s); menu_enable(&menu_edit_mcopy, e || s); menu_enable(&menu_edit_mpaste, e || f); menu_enable(&menu_edit_mdelete, e || s); menu_enable(&menu_edit_mall, e); menu_enable(&menu_edit_mfind, e); menu_enable(&menu_edit_mnext, e && *find_what); menu_enable(&menu_edit_mreplace, e); menu_enable(&menu_edit_mgoto, e);
    menu_enable(&menu_act_insert, have_prj && (e || f)); menu_enable(&menu_look_declared, e); menu_enable(&menu_look_used, e);
    menu_enable(&menu_form_new_, have_prj); menu_enable(&menu_form_mprops, f); menu_enable(&menu_form_mcode, f && have_prj); menu_enable(&menu_form_mevents, f && have_prj); menu_enable(&menu_form_mtree, f); menu_enable(&menu_about_edit, have_prj && prj.forms && prj.kind != PK_ACCESSORY); menu_enable(&menu_edit_mbraces, e && is_source(path_in(w)) == 1); menu_enable(&menu_menu_editor, have_prj && prj.forms); menu_enable(&menu_prj_addfile, have_prj); menu_enable(&menu_prj_remove, have_prj && prj.nfile); menu_enable(&menu_prj_props, have_prj);
    menu_enable(&menu_build_only, idle); menu_enable(&menu_build_run, idle); menu_enable(&menu_build_debug, idle); menu_enable(&menu_bp_menu, e); menu_enable(&menu_bp_clear, e); menu_enable(&menu_win_mproject, have_prj); menu_enable(&menu_win_mcycle, wins != NULL);
}

/* ---- events of our own windows ---- */
static void scroll(Win *w, long top, long left) {
    long r, c; extent(w, &r, &c); if (top > r - w->rows) top = r - w->rows; if (top < 0) top = 0; if (left > c - w->cols) left = c - w->cols; if (left < 0) left = 0; if (top == w->top && left == w->left) return;
    w->top = top; w->left = left; win_sliders(w); win_redraw(w);
}
static int message(short *m) {
    Win *w; GRECT r; long rows, cols;
    if (m[0] == AP_TERM) { if (stage || !close_all()) { short t[8]; memset(t, 0, sizeof t); t[0] = 51; shel_write(10, 0, 0, (char *)t, NULL); return 1; } return 0; }
    w = win_find(m[3]); if (!w) return 0; r.x = m[4]; r.y = m[5]; r.w = m[6]; r.h = m[7];
    switch (m[0]) {
    case WM_REDRAW: win_area(w, &r); break;
    case WM_TOPPED: { int along = w->kind == W_FORM && w == insp_window(); short x, y, b, k; to_top(w); if (!along) break; graf_mkstate(&x, &y, &b, &k); if (wind_find(x, y) == w->h && x >= w->work.x && y >= w->work.y && x < w->work.x + w->work.w && y < w->work.y + w->work.h) design_click(w, x, y, 1, k); break; }          /* from the inspector: the click that brings the form also chooses the object */
    case WM_BOTTOMED: wind_set(w->h, WF_BOTTOM, 0, 0, 0, 0); menus(); break; case WM_NEWTOP: case WM_ONTOP: case WM_UNTOPPED: win_redraw(w); menus(); break;
    case WM_CLOSED: win_close(w); break;
    case WM_FULLED: if (w->fulled) wind_rect(w->h, WF_PREVXYWH, &r); else wind_rect(w->h, WF_FULLXYWH, &r); w->fulled = !w->fulled; wind_set(w->h, WF_CURRXYWH, r.x, r.y, r.w, r.h); measure(w); win_sliders(w); break;
    case WM_SIZED: if (r.w < 20 * app_cw) r.w = 20 * app_cw; if (r.h < 7 * app_ch) r.h = 7 * app_ch; w->fulled = 0; /* fall through */
    case WM_MOVED: wind_set(w->h, WF_CURRXYWH, r.x, r.y, r.w, r.h); measure(w); win_sliders(w); break;
    case WM_ARROWED: rows = w->rows > 1 ? w->rows - 1 : 1; cols = w->cols > 1 ? w->cols - 1 : 1; switch (m[4]) { case WA_UPPAGE: scroll(w, w->top - rows, w->left); break; case WA_DNPAGE: scroll(w, w->top + rows, w->left); break; case WA_UPLINE: scroll(w, w->top - 1, w->left); break; case WA_DNLINE: scroll(w, w->top + 1, w->left); break; case WA_LFPAGE: scroll(w, w->top, w->left - cols); break; case WA_RTPAGE: scroll(w, w->top, w->left + cols); break; case WA_LFLINE: scroll(w, w->top, w->left - 1); break; case WA_RTLINE: scroll(w, w->top, w->left + 1); break; } break;
    case WM_VSLID: extent(w, &rows, &cols); scroll(w, (rows - w->rows) * m[4] / 1000, w->left); break;
    case WM_HSLID: extent(w, &rows, &cols); scroll(w, w->top, (cols - w->cols) * m[4] / 1000); break;
    case WM_ICONIFY: w->icon = 1; wind_set(w->h, WF_ICONIFY, r.x, r.y, r.w, r.h); measure(w); break; case WM_UNICONIFY: w->icon = 0; wind_set(w->h, WF_UNICONIFY, r.x, r.y, r.w, r.h); measure(w); win_sliders(w); break;
    default: return 0;
    }
    return 1;
}
static int button(int h, int x, int y, int n, int ks) { Win *w = win_find(h); if (!w || w->icon) return 0; if (w != win_top()) { to_top(w); return 1; } if (w->kind == W_FORM) design_click(w, x, y, n, ks); else edit_click(w, x, y, n, ks); return 1; }
static int key(int h, int k, int ks) {
    Win *w = win_find(h); int sc = k >> 8 & 255, a = k & 255;
    if (sc == 0x44) { insp_show(); return 1; } if (sc == 0x62) { if (ks & 3) act_insert(); else if (w && w->kind == W_EDIT) api_look(); else help_show(); return 1; } if (!w) return 0; if (sc == 0x61) { edit_mundo(); return 1; }
    if (w->kind == W_FORM) design_key(w, k, ks); else if (w->kind == W_PROJ && (a == 127 || a == 8)) prj_remove(); else edit_key(w, k, ks); return 1;
}
extern char *_argv[];                           /* the words of the command line, from start.s */
/* a project or files that were dropped on SpIDE's icon */
static void open_given(void)
{
    char p[140], *a; int i;
    for (i = 1; (a = _argv[i]) != NULL; i++)
    {
        if (strlen(a) + strlen(tool_dir) > 126) continue;
        if (a[0] == '\\') sprintf(p, "%c:%s", tool_dir[0], a);
        else sprintf(p, "%s%s", a[1] == ':' ? "" : tool_dir, a);
        if (exists(p)) ide_open(p);
        else cannot(leaf(p), "The file cannot be opened.");
    }
}
void ide_init(void) {
    int n; long d; wind_rect(0, WF_WORKXYWH, &desk); mint = Pgetpid() > 0; multi = aes_count != 1; d = Dgetdrv(); tool_dir[0] = 'A' + d; tool_dir[1] = ':'; Dgetpath(tool_dir + 2, 0); n = strlen(tool_dir); if (tool_dir[n-1] != '\\') strcat(tool_dir, "\\");
    hook_message = message; hook_button = button; hook_key = key; hook_timer = timer; menus(); menu_enable(&menu_colours_toggle, app_colours >= 4); prefs_read(); rexx_open(); if (setting_number("insp.open", 0)) insp_show();
    open_given();
}
