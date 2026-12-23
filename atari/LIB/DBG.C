/* The debugger's screen: a GEM dialog when the program uses GEM forms, the text screen otherwise.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <gem.h>
#include <tos.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdio.h>
extern unsigned long dbg_text, dbg_pc, dbg_regs[16]; extern unsigned short dbg_sr; extern char dbg_file[]; extern unsigned long long dbg_fp[8]; void dbg_done(void);
#define MAXL 5000
#define MAXB 32
typedef struct { unsigned long at; short line, file; } Line;
static Line lines[MAXL]; static int nlines; static char files[24][80]; static int nfiles;
static struct { unsigned long at; unsigned short old; short on; } bp[MAXB + 1]; static int nbp, active;     /* the last one is for one use */
static int mode, startline, startfile, skip; static unsigned long lastsp, oncesp, lastpc, memat;       /* mode: 0 run, 1 step instruction, 2 step line, 3 step over */
static char scr[19][78]; static char cmd[40];
static const char *const why[] = { "", "", "Bus error", "Address error", "Illegal instruction", "Division by zero", "CHK", "TRAPV", "Privilege violation", "Step" };

/* ---- the .DBG file: F file, L offset line, S offset name, B line file ---- */
static int fh; static char buf[1024]; static int bn, bi;
static int rch(void) { if (bi >= bn) { bn = Fread(fh, sizeof buf, buf); bi = 0; if (bn <= 0) return -1; } return (unsigned char)buf[bi++]; }
static int rline(char *b, int max) { int c, n = 0; while ((c = rch()) >= 0 && c != '\n') if (c != '\r' && n < max - 1) b[n++] = c; b[n] = 0; return c >= 0 || n; }
static int dopen(void) { fh = Fopen(dbg_file, 0); bn = bi = 0; return fh > 0; }
static long hex(char **p) { long v = 0; while (isxdigit(**p)) { v = v << 4 | (isdigit(**p) ? **p - '0' : (**p & 15) + 9); (*p)++; } while (**p == ' ') (*p)++; return v; }
static int symbol(const char *name, unsigned long *at) { char l[130], *p; int r = 0; if (!dopen()) return 0; while (!r && rline(l, sizeof l)) if (*l == 'S') { p = l + 2; *at = hex(&p) + dbg_text; if (!strcmp(p, name) || (*p == '_' && !strcmp(p + 1, name))) r = 1; } Fclose(fh); return r; }
static void nearest(unsigned long a, char *b) { char l[130], *p; unsigned long best = 0, v; *b = 0; if (!dopen()) return; while (rline(l, sizeof l)) if (*l == 'S') { p = l + 2; v = hex(&p) + dbg_text; if (v <= a && v >= best) { best = v; strncpy(b, p, 30); b[30] = 0; } } Fclose(fh); if (*b && a != best) sprintf(b + strlen(b), "+%lx", a - best); }
static Line *line_at(unsigned long a) { Line *r = NULL; int i; for (i = 0; i < nlines; i++) if (lines[i].at <= a && (!r || lines[i].at >= r->at)) r = &lines[i]; return r; }

/* ---- breakpoints ---- */
static int findbp(unsigned long a) { int i; for (i = 0; i <= MAXB; i++) if (bp[i].on && bp[i].at == a) return i; return -1; }
static void arm(int in) { int i; if (in == active) return; active = in; for (i = 0; i <= MAXB; i++) if (bp[i].on) { unsigned short *p = (unsigned short *)bp[i].at; if (in) { if (*p == 0x4afc) continue; bp[i].old = *p; *p = 0x4afc; } else if (bp[i].old) { *p = bp[i].old; bp[i].old = 0; } } }
static int toggle(unsigned long a) { int i = findbp(a); if (i >= 0) { bp[i].on = 0; return 0; } for (i = 0; i < MAXB; i++) if (!bp[i].on) { bp[i].at = a; bp[i].on = 1; bp[i].old = 0; return 1; } return 0; }
static const char *base(const char *f) { const char *p = f; for (; *f; f++) if (*f == '\\' || *f == '/' || *f == ':') p = f + 1; return p; }
static unsigned long addr_of_line(int file, int line) { int i, best = 0x7fff; unsigned long a = 0; for (i = 0; i < nlines; i++) if (lines[i].file == file && lines[i].line >= line && lines[i].line < best) { best = lines[i].line; a = lines[i].at; } return best < line + 20 ? a : 0; }

void dbg_setup(void) {
    char l[130], *p; int f = 0, i; if (!dopen()) return;
    while (rline(l, sizeof l)) {
        if (*l == 'F') { for (f = 0; f < nfiles && strcmp(files[f], l + 2); f++) ; if (f == nfiles && nfiles < 24) { strncpy(files[f], l + 2, 79); nfiles++; } if (f > 23) f = 23; }
        else if (*l == 'L' && nlines < MAXL) { p = l + 2; lines[nlines].at = hex(&p) + dbg_text; lines[nlines].line = atoi(p); lines[nlines++].file = f; }
        else if (*l == 'B') { int n = atoi(l + 2); unsigned long a; p = strchr(l + 2, ' '); if (p) for (i = 0; i < nfiles; i++) if (!stricmp(base(files[i]), base(p + 1)) && (a = addr_of_line(i, n)) != 0 && findbp(a) < 0) toggle(a); }
    }
    Fclose(fh); arm(1);
}

/* ---- what is shown ---- */
static int okmem(unsigned long a) { return a >= 8 && a < 0x1000000; }
static void source(int n, Line *w) {            /* seven lines around the one we are at */
    char l[200], f[90]; int i, k = 0, h, first; for (i = 0; i < 7; i++) scr[n+i][0] = 0;
    if (!w) return; strcpy(f, files[w->file]); h = Fopen(f, 0); if (h <= 0) { sprintf(scr[n], "(%s cannot be opened)", base(f)); return; }
    fh = h; bn = bi = 0; first = w->line > 3 ? w->line - 3 : 1;
    while (k < first + 6 && rline(l, sizeof l)) if (++k >= first) { char *o = scr[n + k - first]; unsigned long a; int c = 8; char *p; sprintf(o, "%c%c%4d  ", k == w->line ? '>' : ' ', (a = addr_of_line(w->file, k)) != 0 && findbp(a) >= 0 && line_at(a)->line == k ? '*' : ' ', k); for (p = l; *p && c < 76; p++) if (*p == '\t') do o[c++] = ' '; while (c & 7 && c < 76); else o[c++] = *p < 32 ? '.' : *p; o[c] = 0; }
    Fclose(h);
}
static int atbp, showf; extern char *(*_fp_hook)(unsigned long long a, int conv, int prec, int alt);
static void fill(int n) {
    int i, j; char b[60]; Line *w = line_at(dbg_pc); if (w && !w->line) w = NULL;
    sprintf(scr[0], "%s", atbp ? "Breakpoint" : why[n]); if (w) sprintf(scr[0] + strlen(scr[0]), " at %s line %d", base(files[w->file]), w->line);
    for (j = 0; j < 2; j++) { sprintf(scr[1+j], "%c ", j ? 'A' : 'D'); for (i = 0; i < 8; i++) sprintf(scr[1+j] + strlen(scr[1+j]), "%08lX ", dbg_regs[j*8+i]); }
    nearest(dbg_pc, b); sprintf(scr[3], "PC %08lX %-32s SR %04X  %c%c%c%c%c", dbg_pc, b, dbg_sr & 0x7fff, dbg_sr & 16 ? 'X' : '-', dbg_sr & 8 ? 'N' : '-', dbg_sr & 4 ? 'Z' : '-', dbg_sr & 2 ? 'V' : '-', dbg_sr & 1 ? 'C' : '-');
    scr[4][0] = 0; source(5, w); scr[12][0] = 0;
    if (showf) showf = 0; else for (i = 0; i < 4; i++) { unsigned long a = memat + i * 16; char *o = scr[13+i]; sprintf(o, "%08lX  ", a); for (j = 0; j < 16; j++) sprintf(o + strlen(o), "%02X%s", okmem(a + j) ? *(unsigned char *)(a + j) : 0, j & 1 ? " " : ""); strcat(o, " "); for (j = 0; j < 16; j++) { int c = okmem(a + j) ? *(unsigned char *)(a + j) : 0; b[j] = c < 32 || c > 126 ? '.' : c; } b[16] = 0; strcat(o, b); }
    scr[17][0] = 0;
}
/* ---- commands: s n i c q, b line, m address or name, v name ---- */
static int value(const char *s, unsigned long *v) {     /* hex, a register, or a symbol */
    char t[40]; char *p = t; strncpy(t, s, 39); t[39] = 0;
    if ((*t == 'd' || *t == 'a' || *t == 'D' || *t == 'A') && t[1] >= '0' && t[1] <= '7' && !t[2]) { *v = dbg_regs[(tolower(*t) == 'a' ? 8 : 0) + t[1] - '0']; return 1; }
    if (symbol(t, v)) return 1; if (*p == '$') p++; if (!isxdigit(*p)) return 0; *v = hex(&p); return !*p;
}
static int command(char *c) {                   /* 1: the program goes on */
    unsigned long v; Line *w = line_at(dbg_pc); char *a = c + 1; while (*a == ' ') a++;
    switch (tolower(*c)) {
    case 'c': mode = 0; return 1; case 'i': mode = 1; return 1; case 's': mode = 2; return 1; case 'n': case 0: mode = 3; return 1; case 'q': mode = -1; return 1;
    case 'b': if (isdigit(*a) && w) { v = addr_of_line(w->file, atoi(a)); if (!v) { strcpy(scr[17], "There is no code on that line."); return 0; } } else if (!value(a, &v)) { strcpy(scr[17], "Unknown name."); return 0; } strcpy(scr[17], toggle(v & ~1UL) ? "Breakpoint set." : "Breakpoint removed."); return 0;
    case 'f': for (v = 0; v < 8; v++) sprintf(scr[13 + (v & 3)] + (v > 3 ? 38 : 0), "fp%ld  %-33.17g", v, dbg_fp[v]); showf = 1; return 0;
    case 'm': if (value(a, &v)) memat = v & ~1UL; else strcpy(scr[17], "Unknown name."); return 0;
    case 'v': {
        static char t[160]; if (!value(a, &v) || !okmem(v) || v & 1) { strcpy(scr[17], "Unknown name."); return 0; }
        sprintf(t, "%.20s at %lX: long %ld ($%lX), word %d, byte %d", a, v, *(long *)v, *(long *)v, *(short *)v, *(char *)v); if (_fp_hook) sprintf(t + strlen(t), ", %.10g", *(unsigned long long *)v); t[76] = 0; strcpy(scr[17], t); return 0; }
    }
    strcpy(scr[17], "s step  n over  i instruction  c go  b line  m address  v name  f FPU  q quit"); return 0;
}

/* ---- the two screens ---- */
extern int *dbg_gemvar;                         /* spcc points it at app_vdi if the program uses forms */
#define app_vdi (dbg_gemvar && *dbg_gemvar)
static OBJECT tree[30]; static TEDINFO ted;
static int button(int n, const char *s, int x, int fl) { OBJECT *o = &tree[n]; o->ob_next = n + 1; o->ob_head = o->ob_tail = -1; o->ob_type = G_BUTTON; o->ob_flags = OF_SELECTABLE | OF_EXIT | fl; o->ob_state = 0; o->ob_spec = (long)s; o->ob_x = x; o->ob_width = 10; o->ob_height = 1; o->ob_y = 20; return n; }
/* under a multitasking AES: in a window, and the screen is not locked while the program stands still. What arrives for
 * the program's own windows is kept and sent again when it goes on. */
static int ask_window(OBJECT *t) {
    static short kept[16][8]; short m[8], x, y, b, ks, key, n, idx = 0, no, nk, nx; int nkept = 0, i, w, edit = 19, e, k = 0, kind = NAME | MOVER; GRECT r, o, c;
    form_center(t, &o); r.x = t->ob_x; r.y = t->ob_y; r.w = t->ob_width; r.h = t->ob_height; t->ob_state = 0; wind_calc(WC_BORDER, kind, &r, &o); wind_rect(0, WF_WORKXYWH, &c); if (o.y < c.y) o.y = c.y; if (o.x < c.x) o.x = c.x;
    w = wind_create(kind, &o); if (w < 0) return -1; wind_str(w, WF_NAME, " Debugger "); wind_open(w, &o); wind_rect(w, WF_WORKXYWH, &r); t->ob_x = r.x; t->ob_y = r.y; graf_mouse(ARROW, NULL);
    while (!k) {
        e = evnt_multi(MU_MESAG | MU_BUTTON | MU_KEYBD, 1, 1, 1, 0, NULL, 0, NULL, m, 0, &x, &y, &b, &ks, &key, &n);
        if (e & MU_MESAG) {
            if (m[0] != MN_SELECTED && m[3] != w) { if (nkept < 16) memcpy(kept[nkept++], m, 16); continue; }
            if (m[0] == WM_REDRAW) { c.x = m[4]; c.y = m[5]; c.w = m[6]; c.h = m[7]; wind_update(BEG_UPDATE); graf_mouse(M_OFF, NULL); if (idx >= 0) objc_edit(t, edit, 0, &idx, ED_END); wind_rect(w, WF_FIRSTXYWH, &o); while (o.w && o.h) { if (rc_intersect(&c, &o)) objc_draw(t, 0, 8, &o); wind_rect(w, WF_NEXTXYWH, &o); } objc_edit(t, edit, 0, &idx, ED_INIT); graf_mouse(M_ON, NULL); wind_update(END_UPDATE); }
            else if (m[0] == WM_TOPPED) wind_set(w, WF_TOP, w, 0, 0, 0); else if (m[0] == WM_MOVED) { wind_set(w, WF_CURRXYWH, m[4], m[5], m[6], m[7]); wind_rect(w, WF_WORKXYWH, &r); t->ob_x = r.x; t->ob_y = r.y; }
            else if (m[0] == MN_SELECTED && nkept < 16) memcpy(kept[nkept++], m, 16);
        }
        if (e & MU_KEYBD) { if (!form_keybd(t, edit, 0, key, &no, &nk)) k = no; else if (nk) objc_edit(t, edit, nk, &idx, ED_CHAR); }
        if (e & MU_BUTTON && !k && wind_find(x, y) == w && (i = objc_find(t, 0, 8, x, y)) > 0 && !form_button(t, i, n, &nx)) k = nx;
    }
    wind_close(w); wind_delete(w); for (i = 0; i < nkept; i++) appl_write(aes_info(2), 16, kept[i]); return k & 0x7fff;
}
static int ask_gem(void) {
    short cw, ch, bw, bh; GRECT r; int i, k; static char tmpl[31]; OBJECT *t = tree;
    graf_handle(&cw, &ch, &bw, &bh);
    for (i = 0; i < 18; i++) { t[i+1].ob_next = i + 2; t[i+1].ob_head = t[i+1].ob_tail = -1; t[i+1].ob_type = G_STRING; t[i+1].ob_flags = t[i+1].ob_state = 0; t[i+1].ob_spec = (long)scr[i]; t[i+1].ob_x = 1; t[i+1].ob_y = i + 1; t[i+1].ob_width = 76; t[i+1].ob_height = 1; }
    memset(tmpl, '_', 30); ted.te_ptext = cmd; ted.te_ptmplt = tmpl; ted.te_pvalid = "X"; ted.te_font = 3; ted.te_color = 0x1180; ted.te_txtlen = ted.te_tmplen = 31; cmd[0] = 0;
    t[19].ob_next = 20; t[19].ob_head = t[19].ob_tail = -1; t[19].ob_type = G_FTEXT; t[19].ob_flags = OF_EDITABLE; t[19].ob_state = 0; t[19].ob_spec = (long)&ted; t[19].ob_x = 1; t[19].ob_y = 19; t[19].ob_width = 30; t[19].ob_height = 1;
    button(20, "Step", 1, 0); button(21, "Over", 13, 0); button(22, "Go on", 25, 0); button(23, "Command", 37, OF_DEFAULT); button(24, "Quit", 67, OF_LASTOB); t[24].ob_next = 0;
    t[0].ob_next = -1; t[0].ob_head = 1; t[0].ob_tail = 24; t[0].ob_type = G_BOX; t[0].ob_flags = 0; t[0].ob_state = OS_OUTLINED; t[0].ob_spec = 0x21100; t[0].ob_x = t[0].ob_y = 0; t[0].ob_width = 78; t[0].ob_height = 22;
    for (i = 0; i < 25; i++) { t[i].ob_x *= cw; t[i].ob_y *= ch; t[i].ob_width *= cw; t[i].ob_height *= ch; }
    k = -1; if (aes_count != 1) k = ask_window(t);
    if (k < 0) { wind_update(BEG_UPDATE); wind_update(BEG_MCTRL); form_center(t, &r); form_dial(FMD_START, &r); graf_mouse(ARROW, NULL); objc_draw(t, 0, 8, &r); k = form_do(t, 19) & 0x7fff; form_dial(FMD_FINISH, &r); wind_update(END_MCTRL); wind_update(END_UPDATE); }
    if (k == 20) strcpy(cmd, "s"); else if (k == 21) strcpy(cmd, "n"); else if (k == 22) strcpy(cmd, "c"); else if (k == 24) strcpy(cmd, "q"); else if (!cmd[0]) strcpy(cmd, "?");
    return command(cmd);
}
static void put(const char *s) { Cconws(s); }
static int ask_text(void) { int i; static char in[44]; for (i = 0; i < 18; i++) if (scr[i][0]) { put("\r\n"); put(scr[i]); } put("\r\ndebug> "); in[0] = 38; in[1] = 0; Cconrs(in); in[2 + (unsigned char)in[1]] = 0; put("\r\n"); return command(in + 2); }

static void run(void) { dbg_sr &= 0x7fff; arm(1); }
static void trace(void) { lastpc = dbg_pc; lastsp = dbg_regs[15]; dbg_sr |= 0x8000; }
void dbg_stop(int n) {
    int b, once; Line *w; unsigned long sp = dbg_regs[15]; arm(0); if (skip) { skip = 0; if (n == 9) { run(); return; } }       /* past a breakpoint: now run */
    once = n == 4 && bp[MAXB].on && bp[MAXB].at == dbg_pc; if (once && sp < oncesp) { skip = 1; trace(); return; }              /* a deeper call of the same routine */
    if (once || n != 9) bp[MAXB].on = 0; for (b = 0; b < MAXB && !(bp[b].on && bp[b].at == dbg_pc); b++) ; if (b == MAXB) b = -1;
    if (mode >= 2 && b < 0 && (n == 9 || once)) {
        w = line_at(dbg_pc); if (w && !w->line) w = NULL;       /* no source: the library */
        if (n == 9 && sp == lastsp - 4 && okmem(sp) && (mode == 3 || !w)) { unsigned long ret = *(unsigned long *)sp; if (ret > lastpc && ret <= lastpc + 6) { bp[MAXB].at = ret; bp[MAXB].on = 1; bp[MAXB].old = 0; oncesp = sp + 4; run(); return; } }      /* a call: run it, stop behind it */
        if (!w) { run(); return; }                              /* back in the library: until a breakpoint */
        if (w->at != dbg_pc || (w->line == startline && w->file == startfile)) { trace(); return; } n = 9;
    }
    if (!memat) memat = sp & ~1UL;
    atbp = n == 4 && b >= 0; fill(n);
    while (!(app_vdi ? ask_gem() : ask_text())) { char keep[78]; strcpy(keep, scr[17]); fill(n); strcpy(scr[17], keep); }
    if (mode < 0) { dbg_done(); Pterm0(); }
    w = line_at(dbg_pc); startline = w ? w->line : -1; startfile = w ? w->file : -1;
    if (mode) trace(); else if (b >= 0 || findbp(dbg_pc) >= 0) { skip = 1; trace(); } else run();
}
