/* see folder.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <folder.h>
#include <tablelow.h>
#include <drag.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define ROOM 140
char *file_date(const FILEINFO *f, char *b) { if (f->date) sprintf(b, "%d-%02d-%02d", (f->date >> 9 & 127) + 1980, f->date >> 5 & 15, f->date & 31); else *b = 0; return b; }
char *file_time(const FILEINFO *f, char *b) { if (!f->date && !f->time) { *b = 0; return b; } sprintf(b, "%02d:%02d", f->time >> 11 & 31, f->time >> 5 & 63); return b; }

/* ---- files, and folders with all that is in them ---- */
#define there(p) (_file_kind(p) != 0)
int folder_make(const char *p) { return Dcreate(p) >= 0; }
int (*folder_step)(const char *path); static int stopped;
static int go_on(const char *p) { if (folder_step && !stopped && !folder_step(p)) stopped = 1; return !stopped; }
static int one(const char *from, const char *to) {
    long a = Fopen(from, 0), b, n, size = 32768; char *buf; int ok = 1; short when[2]; if (a < 0) return 0; while ((buf = malloc(size)) == NULL && size > 512) size /= 2; if (!buf) { Fclose(a); return 0; } b = Fcreate(to, 0); if (b < 0) { free(buf); Fclose(a); return 0; }
    when[0] = when[1] = 0; Fdatime(when, a, 0); while (ok && (n = Fread(a, size, buf)) != 0) if (n < 0 || Fwrite(b, n, buf) != n) ok = 0; if (ok && when[1]) Fdatime(when, b, 1); Fclose(a); if (Fclose(b) < 0) ok = 0; free(buf); if (!ok) Fdelete(to); return ok;
}
static int joined(char *b, const char *dir, const char *name) { int n = strlen(dir); if (n + strlen(name) > 126) return 0; strcpy(b, dir); if (n && b[n-1] != '\\') strcat(b, "\\"); strcat(b, name); return 1; }
static int within(const char *p, const char *in) { int n = strlen(in); while (n && in[n-1] == '\\') n--; while (n--) { if (toupper_(*p) != toupper_(*in)) return 0; p++; in++; } return !*p || *p == '\\'; }      /* p is in, or below it */
int file_copy(const char *from, const char *to) {
    FILEINFO *v; int n, i, ok = 1; char a[ROOM], b[ROOM]; if (!stricmp(from, to)) return 0; if (!file_is_folder(from)) return go_on(from) && one(from, to);
    if (within(to, from) || (!file_is_folder(to) && !folder_make(to)) || !joined(a, from, "*.*")) return 0; n = folder_read(a, &v); if (n < 0) return 0; for (i = 0; ok && i < n; i++) ok = joined(a, from, v[i].name) && joined(b, to, v[i].name) && file_copy(a, b); free(v); return ok;
}
int file_delete(const char *p) {
    FILEINFO *v; int n, i, ok = 1; char a[ROOM]; if (!file_is_folder(p)) return go_on(p) && Fdelete(p) >= 0; n = strlen(p); if (n < 4 || !joined(a, p, "*.*")) return 0;        /* never a whole drive */
    n = folder_read(a, &v); for (i = 0; i < n; i++) if (!joined(a, p, v[i].name) || !file_delete(a)) ok = 0; free(v); if (ok) { strcpy(a, p); n = strlen(a); if (a[n-1] == '\\') a[n-1] = 0; ok = Ddelete(a) >= 0; } return ok;
}
int file_move(const char *from, const char *to) { if (!stricmp(from, to)) return 0; if (file_is_folder(from) && within(to, from)) return 0; if (toupper_(*from) == toupper_(*to) && go_on(from) && Frename(0, from, to) >= 0) return 1; return !stopped && file_copy(from, to) && file_delete(from); }
int file_rename(const char *p, const char *name) { char b[ROOM]; int n = file_name(p) - p; if (n + strlen(name) > 126 || strchr(name, '\\')) return 0; memcpy(b, p, n); strcpy(b + n, name); return Frename(0, p, b) >= 0; }
static int each(const char *paths, const char *folder, int move) {        /* move: 0 copy, 1 move, 2 delete */
    char a[ROOM], b[ROOM], t[200]; int n, done = 0, all = 0; graf_mouse(BUSYBEE, NULL); stopped = 0;
    for (; *paths; paths += n + (paths[n] != 0)) {
        int ok; n = strcspn(paths, "\n"); if (!n || n > 126) continue; memcpy(a, paths, n); a[n] = 0; if (a[n-1] == '\\' && n > 3) a[n-1] = 0;
        if (move == 2) ok = file_delete(a);
        else { if (!joined(b, folder, file_name(a))) { sprintf(t, "%.60s: its path would be too long.", file_name(a)); graf_mouse(ARROW, NULL); app_say(t); break; } file_name_fit(b); if (!stricmp(a, b)) continue; if (n <= 3) { sprintf(b, "%.120s", folder); } else if (!all && there(b)) { int r; sprintf(t, "[2][%.28s|is there already. Replace it?][Replace|All|Skip]", file_name(a)); graf_mouse(ARROW, NULL); r = app_alert(1, t); graf_mouse(BUSYBEE, NULL); if (r == 3) continue; if (r == 2) all = 1; } ok = move ? file_move(a, b) : file_copy(a, b); }
        if (ok) { done++; continue; } if (stopped) break; sprintf(t, "%.60s could not be %s.", file_name(a), move == 2 ? "deleted" : move ? "moved" : "copied"); graf_mouse(ARROW, NULL); app_say(t); break;
    }
    stopped = 0; graf_mouse(ARROW, NULL); return done;
}
int files_copy(const char *paths, const char *folder) { return each(paths, folder, 0); }
int files_move(const char *paths, const char *folder) { return each(paths, folder, 1); }
int files_delete(const char *paths) { return each(paths, NULL, 2); }

/* ---- programs ---- */
static int ends(const char *p, const char *e) { int n = strlen(p), k = strlen(e); return n > k && !stricmp(p + n - k, e); }
#ifdef __SPRINT__
#define IS_EXE(p) ends(p, ".EXE")               /* SpriNTtoDOS runs those of PC GEM and of Windows 3.1 */
#else
#define IS_EXE(p) 0
#endif
int file_is_program(const char *p) { return IS_EXE(p) || ends(p, ".PRG") || ends(p, ".APP") || ends(p, ".GTP") || ends(p, ".TOS") || ends(p, ".TTP") || ends(p, ".ACC"); }
int program_run(const char *path, const char *tail) {
    char t[128], dir[130], d[130]; long r; int gem = IS_EXE(path) || ends(path, ".PRG") || ends(path, ".APP") || ends(path, ".GTP"), acc = ends(path, ".ACC"), n = strlen(tail), drv = Dgetdrv(); char *q; if (n > 125) n = 125; t[0] = n; memcpy(t + 1, tail, n); t[n+1] = 0; if (!there(path)) return 0;
    Dgetpath(dir, 0); if (!*dir) strcpy(dir, "\\"); strcpy(d, path); q = (char *)file_name(d); if (q > d + 3) q[-1] = 0; else *q = 0; if (d[1] == ':') Dsetdrv(toupper_(*d) - 'A'); Dsetpath(d[1] == ':' ? d + 2 : d);
    if (aes_count != 1) r = shel_write(acc ? 3 : 1, gem, 100, path, t) > 0;
    else { FORM *k = _desk_form; if (k) wind_set(0, WF_NEWDESK, 0, 0, 0, 0); _form_windows(0); app_suspend(); if (!gem) { graf_mouse(M_OFF, NULL); Cconws("\033E\033e"); } r = Pexec(0, path, t, NULL); if (!gem) { Cconws("\r\nPress a key."); Cnecin(); Cconws("\033f"); graf_mouse(M_ON, NULL); } app_resume(); _form_windows(1); if (k) form_redraw(k); r = r >= -1; }
    Dsetdrv(drv); Dsetpath(dir); return r != 0;
}

/* the disks, as if they were folders: "C: NAME" */
static int disks(FILEINFO **list) {
    FILEINFO *v = calloc(26, sizeof(FILEINFO) + 20); char *q = (char *)(v + 26); int i, n = 0; DTA d; void *old = Fgetdta(); *list = v; if (!v) return -1; Fsetdta(&d);
    for (i = 0; i < 26; i++) if (drive_there(i)) { char p[8]; v[n].name = q; v[n].folder = 1; sprintf(p, "%c:\\*.*", 'A' + i); d.d_fname[0] = 0; if (i < 2 || Fsfirst(p, 8) < 0 || !(d.d_attrib & 8)) d.d_fname[0] = 0; q += sprintf(q, *d.d_fname ? "%c: %.12s" : "%c:", 'A' + i, d.d_fname) + 1; n++; }        /* a floppy would have to turn for its name */
    Fsetdta(old); return n;
}
/* ---- the Files object ---- */
typedef struct { char dir[ROOM], mask[64]; FILEINFO *v; int n, most; char *picked; } SHOWN;         /* most: the letters of the longest name */
int (*files_look)(const char *folder, const FILEINFO *f, const PICTURE **icon);
#define T(c) ((TABLE *)(c)->data)
#define S(c) ((SHOWN *)T(c)->more)
static int order(const ROW *a, const ROW *b, int col, int down) { const FILEINFO *x = (const FILEINFO *)a->tag, *y = (const FILEINFO *)b->tag; int r; if (x->folder != y->folder) return y->folder - x->folder; r = col == 1 ? (x->size < y->size ? -1 : x->size > y->size) : col >= 2 ? (x->date != y->date ? (x->date < y->date ? -1 : 1) : x->time < y->time ? -1 : x->time > y->time) : 0; if (!r) r = stricmp(x->name, y->name); return down ? -r : r; }
char *files_path(CONTROL *c, int i, char *b) { const FILEINFO *f = (const FILEINFO *)table_tag(c, i); *b = 0; if (f && T(c) && S(c) && *S(c)->dir == '*') { sprintf(b, "%.2s\\", f->name); return b; } if (f && T(c) && S(c)) { joined(b, S(c)->dir, f->name); if (f->folder) strcat(b, "\\"); } return b; }
static void path_(CONTROL *c, int i, char *b) { files_path(c, i, b); }
static int open_(CONTROL *c, int i) { const FILEINFO *f = (const FILEINFO *)table_tag(c, i); char b[ROOM]; if (!f || !f->folder) return 0; files_path(c, i, b); if (strlen(b) + strlen(S(c)->mask) > 126) return 1; strcat(b, S(c)->mask); files_show(c, b); if (c->change) c->change(c->form, c); return 1; }
static void fill(CONTROL *c, FILEINFO *v, int n);
void files_show(CONTROL *c, const char *path) {
    TABLE *t = T(c); SHOWN *s; const char *q; int i, n; char b[ROOM]; FILEINFO *v; if (!t || !(s = S(c)) || strlen(path) > 124) return; strcpy(b, path); if (!strchr(b, '*') && b[strlen(b)-1] != '\\' && file_is_folder(b)) strcat(b, "\\"); q = strrchr(b, '\\'); if (!q) return; graf_mouse(BUSYBEE, NULL); n = folder_read(b, &v); graf_mouse(ARROW, NULL); if (n < 0) { if (c->form) app_say("The folder cannot be read."); return; }
    strcpy(s->mask, q[1] && strlen(q + 1) < 64 ? q + 1 : "*.*"); i = q - b + 1; if (i != strlen(s->dir) || memcmp(s->dir, b, i)) { t->first = 0; table_clear(c); } memcpy(s->dir, b, i); s->dir[i] = 0; fill(c, v, n);
}
void files_disks(CONTROL *c) { FILEINFO *v; int n; if (!T(c) || !S(c) || (n = disks(&v)) < 0) return; if (*S(c)->dir != '*') { T(c)->first = 0; table_clear(c); } strcpy(S(c)->dir, "*"); strcpy(S(c)->mask, "*.*"); fill(c, v, n); }
/* what was picked and is still there stays picked */
static void fill(CONTROL *c, FILEINFO *v, int n) {
    TABLE *t = T(c); SHOWN *s = S(c); char line[200], d[14], m[14]; int i, k = 0, had = 0, first = t->first; const char **was = NULL; for (i = -1; (i = table_picked(c, i)) >= 0; ) had++; if (had && (was = malloc(had * sizeof *was)) != NULL) for (i = -1; (i = table_picked(c, i)) >= 0; ) was[k++] = ((const FILEINFO *)t->row[i].tag)->name;
    table_clear(c); t->first = first;
    s->most = 13; for (i = 0; i < n; i++) if ((int)strlen(v[i].name) >= s->most) s->most = strlen(v[i].name) + 1;        /* and the sign in front */ t->tall = s->most > 13;
    for (i = 0; i < n; i++) { int r; const PICTURE *pic = *s->dir == '*' ? &pic_disk : v[i].folder ? &pic_folder : file_is_program(v[i].name) ? &pic_program : &pic_file; int how = *s->dir != '*' && files_look ? files_look(s->dir, &v[i], &pic) : 1; if (!how) continue; if (v[i].folder) sprintf(line, "\7%s\t\t%s\t%s", v[i].name, file_date(&v[i], d), file_time(&v[i], m)); else sprintf(line, " %s\t%ld\t%s\t%s", v[i].name, v[i].size, file_date(&v[i], d), file_time(&v[i], m)); r = table_add(c, line + (t->icons != 0), how >= 16 ? how - 16 : v[i].attr & 2 ? 9 : 0, (long)&v[i]); if (r < 0) break; table_icon(c, r, pic); { int j; for (j = 0; j < k; j++) if (!strcmp(was[j], v[i].name)) t->row[r].picked = 1; } }
    free(was); free(s->v); s->v = v; s->n = n; c->value = table_picked(c, -1); if (t->sort >= 0) table_sort(c, t->sort, t->down); ctl_redraw(c);
}
void files_refresh(CONTROL *c) { char b[ROOM]; if (T(c) && S(c) && *S(c)->dir == '*') files_disks(c); else if (T(c) && S(c) && *S(c)->dir) { strcpy(b, S(c)->dir); strcat(b, S(c)->mask); files_show(c, b); } }
void files_up(CONTROL *c) { char b[ROOM], *q; if (!T(c) || !S(c) || *S(c)->dir == '*') return; if (strlen(S(c)->dir) <= 3) { files_disks(c); if (c->change) c->change(c->form, c); return; } strcpy(b, S(c)->dir); b[strlen(b)-1] = 0; q = strrchr(b, '\\'); if (!q) return; strcpy(q + 1, S(c)->mask); files_show(c, b); if (c->change) c->change(c->form, c); }
const char *files_folder(CONTROL *c) { return T(c) && S(c) && *S(c)->dir != '*' ? S(c)->dir : ""; }
const char *files_picked(CONTROL *c) { SHOWN *s; int i, n = 0; char *q; if (!T(c) || !(s = S(c))) return ""; for (i = -1; (i = table_picked(c, i)) >= 0; ) n++; free(s->picked); s->picked = q = malloc(n * ROOM + 1); if (!q) return ""; *q = 0; for (i = -1; (i = table_picked(c, i)) >= 0; ) { if (q > s->picked) *q++ = '\n'; files_path(c, i, q); q += strlen(q); } return s->picked; }
void files_view(CONTROL *c, int icons) { if (T(c) && T(c)->icons != (icons != 0)) { table_view(c, icons); files_refresh(c); } }
/* the names get what the other columns leave, 20 letters at least if they are so long */
static void widths(CONTROL *c)
{
    TABLE *t = T(c); GRECT r; int room, k;
    ctl_rect(c, &r); room = r.w / app_cw - (c->flags & CF_BAR ? 4 : 6);                /* the borders, the bar and a space in each column */
    for (k = 1; k < t->ncol; k++) room -= t->col[k].width + 1;
    if (room < 20) room = 20;
    t->col[0].width = S(c)->most > room ? room : S(c)->most < 13 ? 13 : S(c)->most;
}
long _files_object(CONTROL *c, int what, void *p) {
    TABLE *t; SHOWN *s;
    switch (what) {
    case O_MAKE: { char *keep = c->text; c->text = "Name:13\nSize:9>\nDate:10\nTime:5"; _table_object(c, O_MAKE, NULL); c->text = keep; if ((t = T(c)) == NULL) return 0; t->more = calloc(1, sizeof(SHOWN)); t->order = order; t->open = open_; t->path = path_; if (t->more) strcpy(S(c)->mask, "*.*"); return 0; }
    case O_DRAW: if (T(c) && S(c) && !*S(c)->dir) { char b[ROOM]; if (*c->text) strcpy(b, c->text); else { b[0] = 'A' + Dgetdrv(); b[1] = ':'; Dgetpath(b + 2, 0); if (b[strlen(b)-1] != '\\') strcat(b, "\\"); } strcpy(S(c)->dir, "?"); { FORM *f = c->form; c->form = NULL; (void)f; files_show(c, b); c->form = f; } } if (T(c) && S(c)) widths(c); break;
    case O_FREE: if (T(c) && (s = S(c)) != NULL) { free(s->v); free(s->picked); free(s); T(c)->more = NULL; } break;
    case O_TEXT: files_show(c, p); return 0; case O_GET: if (p) { static char b[140]; *b = 0; return (long)files_path(c, c->value, b); } return (long)files_folder(c);          /* p: the chosen one, for ctl_line */
    case O_DROP: { const char *to = files_folder(c); int r = *to ? files_copy(drop_text(), to) : 0; (void)r; files_refresh(c); if (drop_from() && drop_from() != c && drop_from()->type == CT_FILES) files_refresh(drop_from()); return 1; }
    }
    return _table_object(c, what, p);
}
