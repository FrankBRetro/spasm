/* The text editor. */
#include "ide.h"
#define GUT 2                                   /* columns at the left for the breakpoint mark */
static char *dup_n(const char *s, int n) { char *p = malloc(n + 1); if (p) { memcpy(p, s, n); p[n] = 0; } return p; }
Doc *doc_new(void) { Doc *d = calloc(1, sizeof(Doc)); if (d) doc_add(d, ""); return d; }
static void step_free(Step *s) { int i; for (i = 0; i < s->oldn; i++) free(s->old[i]); free(s->old); free(s); }
void doc_free(Doc *d) { long i; Step *s; for (i = 0; i < d->n; i++) free(d->l[i]); free(d->l); free(d->st); while ((s = d->undo) != NULL) { d->undo = s->next; step_free(s); } free(d); }
/* puts n lines in place of m at y; the strings become the document's */
static int splice(Doc *d, long y, long m, char **s, long n) {
    long i, size = d->n - m + n;
    if (size > d->cap) { long c = size + size / 4 + 32; char **q = realloc(d->l, c * sizeof(char *)); if (!q) { cannot("the text cannot grow", "There is not enough memory."); return 0; } d->l = q; d->cap = c; }
    if (d->stn > y + 1) d->stn = y + 1;
    memmove(d->l + y + n, d->l + y + m, (d->n - y - m) * sizeof(char *)); for (i = 0; i < n; i++) d->l[y+i] = s[i]; d->n = size; return 1;
}
void doc_add(Doc *d, const char *s) { char *p = dup_n(s, strlen(s)); if (p) splice(d, d->n, 0, &p, 1); }
const char *doc_load(Doc *d, const char *path) {
    int h = Fopen(path, 0); long n, i, at, unix_ = 0, dos = 0; char *b; if (h < 0) return "The file cannot be opened.";
    n = Fseek(0, h, 2); Fseek(0, h, 0); b = malloc(n + 1); if (!b) { Fclose(h); return "There is not enough memory."; }
    n = Fread(h, n, b); Fclose(h); if (n < 0) { free(b); return "The file cannot be read."; }
    while (d->undo) { Step *t = d->undo; d->undo = t->next; step_free(t); }
    for (i = 0; i < d->n; i++) free(d->l[i]); d->n = 0; d->sel = d->typing = 0; d->cy = 0; d->cx = 0; if (n && b[n-1] == 26) n--;
    for (i = at = 0; i < n; i++) if (b[i] == '\n') { char *p; if (i > at && b[i-1] == '\r') dos++; else unix_++; p = dup_n(b + at, (i > at && b[i-1] == '\r' ? i - 1 : i) - at); if (!p || !splice(d, d->n, 0, &p, 1)) { free(b); return "There is not enough memory."; } at = i + 1; }
    { char *p = dup_n(b + at, n - at); if (p) splice(d, d->n, 0, &p, 1); } free(b); strcpy(d->path, path); d->lf = unix_ > dos; d->dirty = 0; return NULL;
}
const char *doc_save(Doc *d) {
    FILE *f = fopen(d->path, "w"); long i; if (!f) return "The file cannot be written.";
    for (i = 0; i < d->n; i++) { fputs(d->l[i], f); if (i < d->n - 1) fputs(d->lf ? "\n" : "\r\n", f); }           /* as they were */
    if (ferror(f) | fclose(f)) return "The disk is full."; d->dirty = 0; return NULL;
}

/* ---- where things are: columns count tabs as up to 8 ---- */
static int col_of(const char *s, int cx) { int c = 0, i; for (i = 0; i < cx && s[i]; i++) c = s[i] == '\t' ? (c | 7) + 1 : c + 1; return c; }
static int cx_of(const char *s, int col) { int c = 0, i; for (i = 0; s[i]; i++) { int n = s[i] == '\t' ? (c | 7) + 1 : c + 1; if (n > col) return i; c = n; } return i; }
long edit_height(Win *w) { return ((Doc *)w->d)->n; }
static void order(Doc *d, long *y0, int *x0, long *y1, int *x1) { int fwd = d->ay < d->cy || (d->ay == d->cy && d->ax <= d->cx); *y0 = fwd ? d->ay : d->cy; *x0 = fwd ? d->ax : d->cx; *y1 = fwd ? d->cy : d->ay; *x1 = fwd ? d->cx : d->ax; }

/* ---- colours ---- */
int coloured = 1;
static int state(Doc *d, long y) {              /* does line y start inside a comment? */
    if (is_source(d->path) != 1) return 0; if (d->n + 1 > d->stcap) { char *q = realloc(d->st, d->n + 200); if (!q) return 0; d->st = q; d->stcap = d->n + 200; } if (!d->stn) { d->st[0] = 0; d->stn = 1; }
    while (d->stn <= y) { d->st[d->stn] = classify(d->l[d->stn-1], 1, d->st[d->stn-1], NULL, 0); d->stn++; } return d->st[y];
}
static const char pens16[] = { 1, 11, 10, 12, 15, 13 }, pens4[] = { 1, 3, 2, 1, 2, 1 };
static void run(int x, int y, const char *s, int n) { int k; for (; n > 0; s += k, x += k * app_tw, n -= k) { k = n > 128 ? 128 : n; v_gtextn(app_vdi, x, y, s, k); } }       /* the VDI takes 128 characters at once */
static void coloured_text(int x, int y, const char *b, const char *k, int n) {
    const char *pen = app_colours >= 16 ? pens16 : pens4; int i = 0, j;
    while (i < n) { int c = pen[k[i]]; for (j = i + 1; j < n && (b[j] == ' ' || pen[k[j]] == c); j++) ; vst_color(app_vdi, c); run(x + i * app_tw, y, b + i, j - i); i = j; } vst_color(app_vdi, 1);
}
static void row(Win *w, long y, const GRECT *clip) {    /* one line, padded so that nothing needs clearing first */
    static char b[520], kind[520], ks[600]; int lang; Doc *d = w->d; GRECT r; int gut = w->kind == W_EDIT ? GUT : 1, cols = w->work.w / app_tw + 1, i, c = 0; const char *s = y < d->n ? d->l[y] : ""; int off = w->left;
    r.x = w->work.x; r.y = w->work.y + (y - w->top) * app_th; r.w = w->work.w; r.h = app_th; if (r.y + r.h > clip->y + clip->h) r.h = clip->y + clip->h - r.y; if (cols > 510) cols = 510; memset(b, ' ', cols); b[cols] = 0;
    if (w->kind == W_EDIT && y < d->n && bp_at(d->path, y + 1)) b[0] = '*';
    lang = coloured && app_colours >= 4 && w->kind == W_EDIT && y < d->n ? is_source(d->path) : 0; if (lang) { classify(s, lang, state(d, y), ks, sizeof ks); memset(kind, S_TEXT, cols); }
    for (i = 0; s[i]; i++) { if (s[i] == '\t') { c = (c | 7) + 1; continue; } if (c >= off + cols - gut) break; if (c >= off) { b[gut + c - off] = s[i]; if (lang) kind[gut + c - off] = i < sizeof ks ? ks[i] : S_TEXT; } c++; }
    if (lang) coloured_text(r.x, r.y, b, kind, cols); else run(r.x, r.y, b, cols);
    if (d->sel && y < d->n) {
        long y0, y1; int x0, x1, a, e; order(d, &y0, &x0, &y1, &x1);
        if (y >= y0 && y <= y1) { a = y == y0 ? col_of(s, x0) : 0; e = y == y1 ? col_of(s, x1) : col_of(s, 9999) + 1; a -= off; e -= off; if (a < 0) a = 0; if (e > a) { r.x += (gut + a) * app_tw; r.w = (e - a) * app_tw; vswr_mode(app_vdi, 3); vsf_color(app_vdi, 1); vsf_interior(app_vdi, 1); vr_recfl(app_vdi, &r); vswr_mode(app_vdi, 1); } }
    }
    if (y == d->cy && !d->sel && (w->kind == W_EDIT || w->kind == W_PROJ || w->kind == W_OUT) && win_top() == w) {
        r.x = w->work.x; r.w = w->work.w; vswr_mode(app_vdi, 3); vsf_color(app_vdi, 1); vsf_interior(app_vdi, 1);
        if (w->kind == W_EDIT) { r.x += (gut + col_of(s, d->cx) - off) * app_tw; r.w = 2; if (col_of(s, d->cx) >= off) vr_recfl(app_vdi, &r); } else if (d->n > 1 || d->l[0][0]) vr_recfl(app_vdi, &r);
        vswr_mode(app_vdi, 1);
    }
}
void edit_draw(Win *w, const GRECT *clip) { long y = w->top + (clip->y - w->work.y) / app_th, e = w->top + (clip->y + clip->h - 1 - w->work.y) / app_th; vswr_mode(app_vdi, 1); vst_color(app_vdi, 1); vst_effects(app_vdi, 0); for (; y <= e; y++) row(w, y, clip); }
static void lines(Win *w, long a, long b) { GRECT r; if (a > b) { long t = a; a = b; b = t; } if (a < w->top) a = w->top; if (b > w->top + w->rows) b = w->top + w->rows; if (a > b) return; r = w->work; r.y += (a - w->top) * app_th; r.h = (b - a + 1) * app_th; win_area(w, &r); }
/* scrolls if the cursor is outside; true if everything was drawn again */
static int follow(Win *w) {
    Doc *d = w->d; long t = w->top, l = w->left; int c = col_of(d->l[d->cy], d->cx), vis = w->cols - GUT;
    if (d->cy < t) t = d->cy; if (d->cy >= t + w->rows) t = d->cy - w->rows + 1; if (c < l) l = c - 8 < 0 ? 0 : c - 8; if (c >= l + vis) l = c - vis + 8;
    if (t == w->top && l == w->left) return 0;
    w->top = t; w->left = l; win_sliders(w); win_redraw(w); return 1;
}
void edit_view(Win *w) { Doc *d = w->d; if (d->cy >= d->n) d->cy = d->n - 1; if (d->cx > strlen(d->l[d->cy])) d->cx = strlen(d->l[d->cy]); if (!follow(w)) win_redraw(w); win_sliders(w); }
void edit_goto(Win *w, long line) { Doc *d = w->d; if (line < 1) line = 1; if (line > d->n) line = d->n; d->cy = line - 1; d->cx = 0; d->sel = 0; d->typing = 0; w->top = d->cy - w->rows / 2; if (w->top < 0) w->top = 0; w->left = 0; win_sliders(w); win_redraw(w); }

/* ---- changes, all of them through here ---- */
static void changed(Win *w) { Doc *d = w->d; if (!d->dirty) { d->dirty = 1; win_title(w); } }
static int replace(Win *w, long y, long m, char **s, long n, int typing) {
    Doc *d = w->d; Step *t = d->undo; long i;
    if (typing && d->typing && t && t->y == y && m == 1 && n == 1 && t->newn == 1) { free(d->l[y]); d->l[y] = s[0]; if (d->stn > y + 1) d->stn = y + 1; changed(w); return 1; }      /* goes on in the same line: one step to undo */
    t = calloc(1, sizeof(Step)); if (t) { t->old = malloc((m + 1) * sizeof(char *)); if (!t->old) { free(t); t = NULL; } }
    if (t) { for (i = 0; i < m; i++) t->old[i] = d->l[y+i]; t->y = y; t->oldn = m; t->newn = n; t->cy = d->cy; t->cx = d->cx; } else for (i = 0; i < m; i++) free(d->l[y+i]);
    if (!splice(d, y, m, s, n)) return 0;
    if (t) { Step *q; int k = 0; t->next = d->undo; d->undo = t; for (q = t; q->next; q = q->next) if (++k == 40) { step_free(q->next); q->next = NULL; break; } }
    if (n != m) bp_move(d->path, y + 1 + (m < n ? m : n), n - m); d->typing = typing; changed(w); return 1;
}
void edit_undo(Win *w) {
    Doc *d = w->d; Step *t = d->undo; long i; if (!t) return;
    for (i = 0; i < t->newn; i++) free(d->l[t->y+i]); splice(d, t->y, t->newn, t->old, t->oldn); if (t->oldn != t->newn) bp_move(d->path, t->y + 1 + (t->oldn < t->newn ? t->oldn : t->newn), t->oldn - t->newn);
    d->cy = t->cy; d->cx = t->cx; d->sel = 0; d->typing = 0; d->undo = t->next; free(t->old); free(t); edit_view(w);
}
static char *join(const char *a, int na, const char *b, int nb, const char *c) { int nc = strlen(c); char *p = malloc(na + nb + nc + 1); if (!p) { cannot("the text cannot be changed", "There is not enough memory."); return NULL; } memcpy(p, a, na); memcpy(p + na, b, nb); strcpy(p + na + nb, c); return p; }
static int del_sel(Win *w) { Doc *d = w->d; long y0, y1; int x0, x1; char *p; if (!d->sel) return 0; order(d, &y0, &x0, &y1, &x1); d->sel = 0; p = join(d->l[y0], x0, "", 0, d->l[y1] + x1); if (!p) return 1; d->cy = y0; d->cx = x0; replace(w, y0, y1 - y0 + 1, &p, 1, 0); edit_view(w); return 1; }
static void insert(Win *w, const char *s, long n) {     /* text with line ends */
    Doc *d = w->d; long i, at = 0, k = 1; char **v; const char *l; if (d->readonly) return; del_sel(w); l = d->l[d->cy];
    for (i = 0; i < n; i++) if (s[i] == '\n') k++; v = malloc(k * sizeof(char *)); if (!v) return; k = 0;
    for (i = 0; i <= n; i++) if (i == n || s[i] == '\n') { int len = i - at; if (len && s[i-1] == '\r' && i < n) len--; if (!k && i == n) v[k] = join(l, d->cx, s, n, l + d->cx); else if (!k) v[k] = join(l, d->cx, s, len, ""); else if (i == n) v[k] = join("", 0, s + at, len, l + d->cx); else v[k] = dup_n(s + at, len); if (!v[k]) return; at = i + 1; k++; }
    { long y = d->cy; int x = k == 1 ? d->cx + n : strlen(v[k-1]) - strlen(l + d->cx); replace(w, y, 1, v, k, 0); d->cy = y + k - 1; d->cx = x; } free(v); edit_view(w);
}

/* ---- the clipboard: SCRAP.TXT ---- */
static int scrap_path(char *p) { char b[140]; int n; b[0] = 0; if (!scrp_read(b) || !b[0]) return 0; n = strlen(b); if (b[n-1] != '\\') { char *q = strrchr(b, '\\'); if (q && strchr(q, '.')) q[1] = 0; else strcat(b, "\\"); } strcpy(p, b); strcat(p, "SCRAP.TXT"); return 1; }
static char *own; static long ownn;
int scrap_write(const char *s, long n) { char p[160]; int h, ok = 0; if (scrap_path(p) && (h = Fcreate(p, 0)) > 0) { ok = Fwrite(h, n, s) == n; Fclose(h); } free(own); own = ok ? NULL : dup_n(s, n); ownn = n; return ok || own; }      /* no clipboard folder: keep it ourselves */
char *scrap_read(void) { char p[160], *b; int h; long n; if (own) return dup_n(own, ownn); if (!scrap_path(p) || (h = Fopen(p, 0)) < 0) return NULL; n = Fseek(0, h, 2); Fseek(0, h, 0); b = malloc(n + 1); if (b) { n = Fread(h, n, b); b[n < 0 ? 0 : n] = 0; } Fclose(h); return b; }
void edit_cut(Win *w, int copy_only) {
    Doc *d = w->d; long y0, y1, y, n = 0; int x0, x1; char *b, *p; if (!d->sel) return; order(d, &y0, &x0, &y1, &x1);
    for (y = y0; y <= y1; y++) n += strlen(d->l[y]) + 2; b = p = malloc(n + 1); if (!b) { cannot("the text cannot be copied", "There is not enough memory."); return; }
    for (y = y0; y <= y1; y++) { char *s = d->l[y] + (y == y0 ? x0 : 0); int k = y == y1 ? d->l[y] + x1 - s : strlen(s); memcpy(p, s, k); p += k; if (y < y1) { *p++ = '\r'; *p++ = '\n'; } }
    if (scrap_write(b, p - b) && !copy_only && !d->readonly) del_sel(w); free(b);
}
void edit_paste(Win *w) { char *b = scrap_read(); if (b) { insert(w, b, strlen(b)); free(b); } }
void edit_all(Win *w) { Doc *d = w->d; d->sel = 1; d->ay = d->ax = 0; d->cy = d->n - 1; d->cx = strlen(d->l[d->cy]); win_redraw(w); }

/* ---- find ---- */
static int same(const char *a, const char *b, int n, int exact) { while (n--) { if (exact ? *a != *b : toupper(*a) != toupper(*b)) return 0; a++; b++; } return 1; }
int edit_find(Win *w, const char *s, int exact, int from_start) {
    Doc *d = w->d; long y = from_start ? 0 : d->cy, k; int n = strlen(s), x = from_start ? 0 : d->cx, i; if (!n) return 0;
    for (k = 0; k <= d->n; k++) { const char *l = d->l[y]; int m = strlen(l) - n; for (i = x; i <= m; i++) if (same(l + i, s, n, exact)) { d->sel = 1; d->typing = 0; d->ay = d->cy = y; d->ax = i; d->cx = i + n; if (!follow(w)) win_redraw(w); return 1; } x = 0; if (++y == d->n) y = 0; }
    return 0;
}
int edit_replace(Win *w, const char *from, const char *to, int all) {      /* the found text, or every one */
    Doc *d = w->d; int n = strlen(from), k = 0; long y; if (!n || d->readonly) return 0;
    if (!all) { if (d->sel && d->ay == d->cy && d->cx - d->ax == n && same(d->l[d->cy] + d->ax, from, n, 0)) { insert(w, to, strlen(to)); k = 1; } edit_find(w, from, 0, 0); return k; }
    for (y = 0; y < d->n; y++) { int x = 0; while (d->l[y][x]) { if (same(d->l[y] + x, from, n, 0) && strlen(d->l[y] + x) >= n) { char *p = join(d->l[y], x, to, strlen(to), d->l[y] + x + n); if (!p) return k; replace(w, y, 1, &p, 1, 0); x += strlen(to); k++; } else x++; } }
    d->sel = 0; edit_view(w); return k;
}

/* ---- keys and mouse ---- */
static int wordch(int c) { return isalnum(c) || c == '_'; }
/* after a change within a line: that line, or all if a comment now ends elsewhere */
static void one_line(Win *w, int was) { Doc *d = w->d; if (follow(w)) return; if (d->cy + 1 < d->n && state(d, d->cy + 1) != was) win_redraw(w); else lines(w, d->cy, d->cy); }
static int next_state(Doc *d) { return d->cy + 1 < d->n ? state(d, d->cy + 1) : 0; }
/* the indent of the line with the { that a } at the cursor belongs to; 0: there is none */
static int partner(Doc *d, char *b) {
    static char ks[600]; long y; int depth = 0, i, k;
    for (y = d->cy - 1; y >= 0 && d->cy - y < 4000; y--) {
        const char *s = d->l[y]; if (!strchr(s, '{') && !strchr(s, '}')) continue; classify(s, 1, state(d, y), ks, sizeof ks); i = strlen(s); if (i > sizeof ks) i = sizeof ks;
        while (--i >= 0) if (ks[i] == S_TEXT) { if (s[i] == '}') depth++; else if (s[i] == '{' && !depth--) { for (k = 0; k < 70 && (s[k] == ' ' || s[k] == '\t'); k++) b[k] = s[k]; b[k] = 0; return 1; } }
    }
    return 0;
}
static int blank(const char *s, int n) { while (n--) if (s[n] != ' ' && s[n] != '\t') return 0; return 1; }
/* a line that begins with a case or default of a switch */
static int is_case(const char *s) { while (*s == ' ' || *s == '\t') s++; return (!strncmp(s, "case", 4) && !wordch(s[4])) || (!strncmp(s, "default", 7) && !wordch(s[7])); }
/* the indent of the case before the one at the cursor, in the same switch; 0: there is none */
static int sibling(Doc *d, char *b) {
    static char ks[600]; long y; int depth = 0, i, k;
    for (y = d->cy - 1; y >= 0 && d->cy - y < 4000; y--)
    {
        const char *s = d->l[y];
        if (strchr(s, '{') || strchr(s, '}'))
        {
            classify(s, 1, state(d, y), ks, sizeof ks); i = strlen(s); if (i > sizeof ks) i = sizeof ks;
            while (--i >= 0) if (ks[i] == S_TEXT)
            {
                if (s[i] == '}') depth++;
                else if (s[i] == '{' && !depth--) return 0;
            }
        }
        if (!depth && is_case(s) && !state(d, y))
        {
            for (k = 0; k < 70 && (s[k] == ' ' || s[k] == '\t'); k++) b[k] = s[k];
            b[k] = 0; return 1;
        }
    }
    return 0;
}
static void type_(Win *w, int c) {
    Doc *d = w->d; char b[2], *p; int was; del_sel(w); was = next_state(d); b[0] = c; b[1] = 0;
    if (c == '}' && align_braces && is_source(d->path) == 1 && blank(d->l[d->cy], d->cx) && !state(d, d->cy)) { char in[80]; if (partner(d, in)) { strcat(in, "}"); p = join(in, strlen(in), "", 0, d->l[d->cy] + d->cx); if (!p) return; replace(w, d->cy, 1, &p, 1, 1); d->cx = strlen(in); one_line(w, was); return; } }
    p = join(d->l[d->cy], d->cx, b, 1, d->l[d->cy] + d->cx); if (!p) return; replace(w, d->cy, 1, &p, 1, 1); d->cx++;
    /* a case goes under the one before it */
    if (c == ':' && align_braces && is_source(d->path) == 1 && is_case(p) && !p[d->cx] && !state(d, d->cy))
    {
        char in[80], *q; int k = strspn(p, " \t");
        if (sibling(d, in) && col_of(in, strlen(in)) < col_of(p, k) && (q = join(in, strlen(in), "", 0, p + k)) != NULL) { d->cx += strlen(in) - k; replace(w, d->cy, 1, &q, 1, 1); }
    }
    one_line(w, was);
}
static void newline(Win *w) {                   /* keeps the indent; after a { it goes further in, and the { to a line of its own if that is the style */
    Doc *d = w->d; char b[90], *t; int i = 0, e, com; const char *l; del_sel(w); l = d->l[d->cy]; b[0] = '\n'; while (i < d->cx && i < 70 && (l[i] == ' ' || l[i] == '\t')) { b[i+1] = l[i]; i++; }
    if (align_braces && is_source(d->path) == 1 && !(com = state(d, d->cy)) && l[i] != '#' && (t = join(l, d->cx, "", 0, "")) != NULL) {
        e = code_end(t, &com); if (!com && e && t[e-1] == '{') {
            char *o = !kr_braces && blank(l + d->cx, strlen(l + d->cx)) ? braces(t, 0, 0) : NULL, *q = o ? strrchr(o, '\n') : NULL; int tab = i && b[1] == '\t'; memcpy(b + 1 + i, tab ? "\t" : "    ", 4); i += tab ? 1 : 4;
            if (q) { char *v[3]; v[0] = dup_n(o, q - o); v[1] = dup_n(q + 1, strlen(q + 1)); v[2] = dup_n(b + 1, i); if (v[0] && v[1] && v[2] && !strchr(v[0], '\n')) { replace(w, d->cy, 1, v, 3, 0); d->cy += 2; d->cx = i; free(o); free(t); edit_view(w); return; } }
            free(o);
        }
        else if (!com && e && t[e-1] == ':' && is_case(t)) { int tab = i && b[1] == '\t'; memcpy(b + 1 + i, tab ? "\t" : "    ", 4); i += tab ? 1 : 4; }          /* what belongs to a case goes further in */
        free(t);
    }
    insert(w, b, i + 1);
}
/* the whole file or the marked lines get the chosen style; 0: nothing to change */
int edit_braces(Win *w) {
    Doc *d = w->d; long y0 = 0, y1 = d->n - 1, y, n = 0; int x0, x1; char *b, *p, *o, **v; if (d->readonly || is_source(d->path) != 1) return 0; if (d->sel) { order(d, &y0, &x0, &y1, &x1); if (!x1 && y1 > y0) y1--; }
    for (y = y0; y <= y1; y++) n += strlen(d->l[y]) + 1; b = p = malloc(n + 1); if (!b) { cannot("the braces cannot be moved", "There is not enough memory."); return 0; }
    for (y = y0; y <= y1; y++) { strcpy(p, d->l[y]); p += strlen(p); if (y < y1) *p++ = '\n'; } *p = 0; o = braces(b, kr_braces, state(d, y0)); n = o ? strcmp(o, b) != 0 : 0; free(b); if (!o) { cannot("the braces cannot be moved", "There is not enough memory."); return 0; } if (!n) { free(o); return 0; }
    for (n = 1, p = o; *p; p++) if (*p == '\n') n++; v = malloc(n * sizeof(char *)); if (!v) { free(o); return 0; } for (n = 0, p = o; ; ) { int k = strcspn(p, "\n"); v[n++] = dup_n(p, k); if (!p[k]) break; p += k + 1; }
    replace(w, y0, y1 - y0 + 1, v, n, 0); free(v); free(o); d->sel = 0; edit_view(w); return 1;
}
/* the name in the cursor's line; large and small letters are the same, for BASIC */
int edit_rename(Win *w, const char *from, const char *to) { Doc *d = w->d; char *l = d->l[d->cy], *p; int n = strlen(from), i; if (d->readonly) return 0; for (i = 0; l[i]; i++) if ((!i || !wordch(l[i-1]) || (i == 1 && *l == '_')) && same(l + i, from, n, 0) && !wordch(l[i+n])) { p = join(l, i, to, strlen(to), l + i + n); if (!p) return 0; replace(w, d->cy, 1, &p, 1, 0); edit_view(w); return 1; } return 0; }
/* ---- for api.c ---- */
Win *win_top_edit(void) { Win *w = win_top(); return w && w->kind == W_EDIT ? w : NULL; }
const char *edit_indent(Win *w) { static char b[72]; Doc *d = w->d; const char *l = d->l[d->cy]; long y = d->cy; int i = 0; while (!*l && y > 0) l = d->l[--y]; while (i < 70 && (l[i] == ' ' || l[i] == '\t')) { b[i] = l[i]; i++; } if (l[i] == '{' && i < 67) { memcpy(b + i, "    ", 4); i += 4; } b[i] = 0; return b; }
static void word_at(Doc *d, int *a, int *e) { const char *l = d->l[d->cy]; int x = d->sel && d->ay == d->cy && d->ax < d->cx ? d->ax : d->cx; *a = x; while (*a && wordch(l[*a-1])) --*a; *e = *a; while (wordch(l[*e])) ++*e; if (*e > *a && l[*e] == '$') ++*e; }
int edit_word(Win *w, char *b, int max) { Doc *d = w->d; int a, e, n; const char *l = d->l[d->cy]; word_at(d, &a, &e); n = e - a; if (!n || isdigit(l[a]) || n >= max) { *b = 0; return 0; } memcpy(b, l + a, n); b[n] = 0; return blank(l, a) && blank(l + e, strlen(l + e)) ? 1 : 2; }       /* 1: alone in its line, 2: not */
void edit_drop_word(Win *w) { Doc *d = w->d; int a, e; if (d->readonly) return; word_at(d, &a, &e); d->sel = 1; d->ay = d->cy; d->ax = a; d->cx = e; del_sel(w); }
void edit_put(Win *w, const char *t, int stay) {                /* whole lines before the cursor's; an empty one is replaced. stay: the cursor goes to the last of them */
    Doc *d = w->d; long n = 0, k = 0; const char *p; char **v; int empty = blank(d->l[d->cy], strlen(d->l[d->cy])); if (d->readonly) return; for (p = t; *p; p++) if (*p == '\n') n++; v = malloc((n + 1) * sizeof(char *)); if (!v) return;
    for (p = t; *p; ) { int l = strcspn(p, "\n"); v[k++] = dup_n(p, l); p += l; if (*p) p++; } d->sel = 0;
    if (empty) replace(w, d->cy, 1, v, k, 0); else { v[k] = dup_n(d->l[d->cy], strlen(d->l[d->cy])); replace(w, d->cy, 1, v, k + 1, 0); } d->cy += stay ? k - 1 : k; if (stay) d->cx = strlen(d->l[d->cy]); free(v); edit_view(w);
}
static void rub(Win *w, int fwd, int word) {
    Doc *d = w->d; char *p, *l; int x = d->cx; if (del_sel(w)) return; l = d->l[d->cy];
    if (fwd ? !l[x] : !x) { long y = fwd ? d->cy : d->cy - 1; int n; if (y < 0 || y + 1 >= d->n) return; n = strlen(d->l[y]); p = join(d->l[y], n, "", 0, d->l[y+1]); if (!p) return; if (!fwd) { d->cy = y; d->cx = n; } replace(w, y, 2, &p, 1, 0); edit_view(w); return; }
    { int a = x, b = x, was = next_state(d); if (fwd) { b++; if (word) while (l[b] && wordch(l[b]) == wordch(l[b-1])) b++; } else { a--; if (word) while (a && wordch(l[a-1]) == wordch(l[a])) a--; } p = join(l, a, "", 0, l + b); if (!p) return; replace(w, d->cy, 1, &p, 1, !word); d->cx = a; one_line(w, was); }
}
void edit_key(Win *w, int key, int ks) {
    Doc *d = w->d; int a = key & 255, k = key >> 8 & 255, sh = ks & 3, ct = ks & K_CTRL, len = strlen(d->l[d->cy]), was = d->sel; long y = d->cy; int x = d->cx, want = -1, move = 1;
    switch (k) {
    case 0x48: case 0x50: { int dir = k == 0x48 ? -1 : 1; want = col_of(d->l[y], x); y += sh ? dir * (w->rows > 1 ? w->rows - 1 : 1) : dir; if (sh) w->top += dir * (w->rows - 1); if (y < 0) y = 0; if (y >= d->n) y = d->n - 1; if (w->top > d->n - w->rows) w->top = d->n - w->rows; if (w->top < 0) w->top = 0; break; }
    case 0x4b: case 0x73: if (sh) x = 0; else if (ct && x) { x--; while (x && !(wordch(d->l[y][x]) && !wordch(d->l[y][x-1]))) x--; } else if (x) x--; else if (y) { y--; x = strlen(d->l[y]); } break;
    case 0x4d: case 0x74: if (sh) x = len; else if (ct && x < len) { while (x < len && wordch(d->l[y][x])) x++; while (x < len && !wordch(d->l[y][x])) x++; } else if (x < len) x++; else if (y < d->n - 1) { y++; x = 0; } break;
    case 0x47: case 0x77: if (sh || a == '7') { y = d->n - 1; x = strlen(d->l[y]); } else y = x = 0; break;
    default: move = 0;
    }
    if (w->kind != W_EDIT) { if (a == 13) { edit_click(w, w->work.x, w->work.y + (d->cy - w->top) * app_th, 2, 0); return; } if (move) { long o = d->cy; d->cy = y; if (!follow(w)) { lines(w, o, o); lines(w, y, y); } } return; }
    if (move) { long o = d->cy; int pg = sh && (k == 0x48 || k == 0x50); d->typing = 0; d->cy = y; d->cx = want >= 0 ? cx_of(d->l[y], want) : x; d->sel = 0; if (pg) { follow(w); win_sliders(w); win_redraw(w); } else if (!follow(w)) { if (was) win_redraw(w); else { lines(w, o, o); if (o != y) lines(w, y, y); } } return; }
    if (d->readonly) return;
    if (k == 0x0e) rub(w, 0, ct); else if (k == 0x53) { if (sh && !d->sel) { char *p = dup_n("", 0); d->cx = 0; if (d->n > 1) { long at = d->cy; if (at == d->n - 1) d->cy--; replace(w, at, 1, &p, 0, 0); free(p); } else replace(w, 0, 1, &p, 1, 0); edit_view(w); } else rub(w, 1, ct); }
    else if (a == 13 && !(ct && k == 0x32)) newline(w); else if (ct || ks & K_ALT) return; else if (a == 9 || (a >= 32 && a != 127)) type_(w, a);
}
void edit_click(Win *w, int x, int y, int clicks, int ks) {
    Doc *d = w->d; long ny = w->top + (y - w->work.y) / app_th, o = d->cy; int was = d->sel, nx; short mx, my, mb, k;
    if (ny >= d->n) ny = d->n - 1; d->typing = 0;
    if (w->kind != W_EDIT) { d->cy = ny; lines(w, o, o); lines(w, ny, ny); if (clicks > 1) { if (w->kind == W_PROJ && ny < prj.nfile) { char p[140]; path_of(p, prj.file[ny]); open_file(p, 0); } if (w->kind == W_OUT) { char *s = d->l[ny], *q, *e; long n; while (ny > 0 && *s == '>') s = d->l[--ny]; q = strstr(s, "in line "); if (q) { n = atol(q + 8); q = strchr(q, '"'); e = q ? strchr(q + 1, '"') : NULL; if (e) { char p[140]; strncpy(p, q + 1, e - q - 1); p[e - q - 1] = 0; open_file(p, n); } } } } return; }
    if (x < w->work.x + GUT * app_tw) { bp_toggle(d->path, ny + 1); lines(w, ny, ny); return; }        /* the margin: breakpoints */
    nx = cx_of(d->l[ny], (x - w->work.x) / app_tw - GUT + w->left);
    if (ks & 3) { if (!d->sel) { d->ay = d->cy; d->ax = d->cx; } d->sel = 1; d->cy = ny; d->cx = nx; win_redraw(w); return; }
    d->cy = ny; d->cx = nx; d->sel = 0; if (was) win_redraw(w); else { lines(w, o, o); lines(w, ny, ny); }
    if (clicks > 1) { char *l = d->l[ny]; int a = nx, b = nx; while (a && wordch(l[a-1])) a--; while (l[b] && wordch(l[b])) b++; if (b > a) { d->sel = 1; d->ay = ny; d->ax = a; d->cx = b; lines(w, ny, ny); } return; }
    d->ay = ny; d->ax = nx; wind_update(BEG_MCTRL);
    for (;;) {                                  /* drag: mark; scrolls at the edges */
        long oy = d->cy; int ox = d->cx; graf_mkstate(&mx, &my, &mb, &k); if (!(mb & 1)) break;
        if (my < w->work.y && w->top) { w->top--; win_redraw(w); } if (my >= w->work.y + w->work.h && w->top + w->rows < d->n) { w->top++; win_redraw(w); }
        ny = w->top + (my - w->work.y) / app_th; if (my < w->work.y) ny = w->top; if (ny >= d->n) ny = d->n - 1; nx = cx_of(d->l[ny], mx < w->work.x ? 0 : (mx - w->work.x) / app_tw - GUT + w->left); if (ny == oy && nx == ox) continue;
        d->cy = ny; d->cx = nx; d->sel = d->cy != d->ay || d->cx != d->ax; lines(w, oy, ny);
    }
    wind_update(END_MCTRL); win_sliders(w);
}
