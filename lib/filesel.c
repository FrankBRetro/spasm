/* A file selector that is an ordinary window: other programs and the program's own windows carry on.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>
static FORM fs; static CONTROL ct[8]; static char dir[130], shown[60]; static void (*tell)(const char *path); static char chosen[150]; static int ready;
enum { C_DIR, C_LIST, C_L1, C_NAME, C_L2, C_MASK, C_OK, C_CANCEL };
static int fits(const char *m, const char *s) { for (; *m; m++, s++) { if (*m == '*') { while (*m == '*') m++; if (m[0] == '.' && !strchr(s, '.')) return m[1] == '*'; for (; ; s++) { if (fits(m, s)) return 1; if (!*s) return 0; } } if (!*s || (*m != '?' && toupper(*m) != toupper(*s))) return 0; } return !*s; }
static int order(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
/* folders first: a letter 1 marks them while they are sorted, the folder sign of the system's font afterwards */
static void fill(void) {
    DTA d; void *old = Fgetdta(); char **v = NULL, *b, *p, m[130]; int n = 0, cap = 0, i; long len = 2, r; const char *mask = ctl_text(&ct[C_MASK]);
    graf_mouse(BUSYBEE, NULL);
    if (!dir[0]) { long drives = Dsetdrv(Dgetdrv()); b = malloc(26 * 4 + 1); if (!b) return; for (p = b, i = 0; i < 26; i++) if (drives >> i & 1) { sprintf(p, "\7%c:\n", 'A' + i); p += 4; } if (p > b) p[-1] = 0; else *p = 0; ctl_set_text(&ct[C_DIR], "Drives"); ctl_set_text(&ct[C_LIST], b); free(b); graf_mouse(ARROW, NULL); return; }
    Fsetdta(&d); strcpy(m, dir); strcat(m, "*.*");
    for (r = Fsfirst(m, 0x11); r >= 0; r = Fsnext()) {
        int folder = d.d_attrib & 0x10; if (!strcmp(d.d_fname, ".") || !strcmp(d.d_fname, "..") || (!folder && !fits(mask, d.d_fname))) continue;
        if (n == cap) { char **q = realloc(v, (cap = cap ? cap * 2 : 64) * sizeof(char *)); if (!q) break; v = q; } p = malloc(strlen(d.d_fname) + 2); if (!p) break; p[0] = folder ? 1 : 2; strcpy(p + 1, d.d_fname); len += strlen(p) + 1; v[n++] = p;
    }
    Fsetdta(old); if (n > 1) qsort(v, n, sizeof(char *), order); b = malloc(len + 4);
    if (b) { strcpy(b, "\7.."); p = b + 3; for (i = 0; i < n; i++) { *p++ = '\n'; strcpy(p, v[i]); *p = v[i][0] == 1 ? 7 : ' '; p += strlen(p); } }
    i = strlen(dir); sprintf(shown, i > 38 ? "...%s" : "%s", dir + (i > 38 ? i - 35 : 0)); ctl_set_text(&ct[C_DIR], shown); if (b) ctl_set_text(&ct[C_LIST], b); free(b); while (n) free(v[--n]); free(v); graf_mouse(ARROW, NULL);
}
static void enter(const char *n) {              /* into a folder or drive, or out of it */
    if (!strcmp(n, "..")) { char *p = dir + strlen(dir) - 1; if (p > dir) { *p = 0; while (p > dir && *p != '\\') p--; if (*p == '\\') p[1] = 0; else dir[0] = 0; } }
    else if (strlen(dir) + strlen(n) < 112) { strcat(dir, n); strcat(dir, "\\"); } fill();
}
static void on_list(FORM *f, CONTROL *c) { char b[40]; (void)f; ctl_line(c, b, sizeof b); if (b[0] == 7) enter(b + 1); else if (b[0]) ctl_set_text(&ct[C_NAME], b + 1); }
static char last[14]; static int remasked;
static void on_ok(FORM *f, CONTROL *c) {
    char *n = ctl_text(&ct[C_NAME]); (void)c; if (remasked) { remasked = 0; return; } if (!*n || !dir[0]) return;
    if (!strcmp(n, "..") || strchr(n, 92) || strchr(n, 42) || strchr(n, 63)) { ctl_set_text(&ct[C_NAME], ""); return; }
    sprintf(chosen, "%s%s", dir, n); { DTA d; void *old = Fgetdta(); long r; Fsetdta(&d); r = Fsfirst(chosen, 0x11); Fsetdta(old); if (r >= 0 && d.d_attrib & 0x10) { char t[20]; strcpy(t, n); ctl_set_text(&ct[C_NAME], ""); enter(t); return; } }
    f->result = 1; form_close(f);
}
static void on_twice(FORM *f, CONTROL *c) { if (ctl_value(c) >= 0) on_ok(f, c); }
static void on_key(FORM *f, CONTROL *c) { (void)c; remasked = 0; if ((f->keycode & 255) == 13 && strcmp(last, ctl_text(&ct[C_MASK]))) { strcpy(last, ctl_text(&ct[C_MASK])); fill(); remasked = 1; } }
static void on_done(FORM *f, CONTROL *c) { void (*t)(const char *) = tell; (void)c; tell = NULL; if (t) t(f->result ? chosen : NULL); }
static const char *const names[] = { "folder", "list", "l1", "name", "l2", "mask", "ok", "cancel" };
static void set(int i, int type, int x, int y, int w, int h, char *text) { CONTROL *c = &ct[i]; c->type = type; c->x = x; c->y = y; c->w = w; c->h = h; c->text = text; c->name = names[i]; }
static int prepare(const char *path, const char *title, const char *mask) {
    char *p; char name[16]; if (fs.win) return 0;
    if (!ready) {
        GRECT d; int h; wind_rect(0, WF_WORKXYWH, &d); h = d.h / app_ch - 10; if (h > 11) h = 11; if (h < 4) h = 4; h *= 16;       /* as many lines as the screen has room for */
        fs.name = "file"; fs.title = (char *)title; fs.kind = FK_DIALOG; fs.w = 336; fs.h = h + 128; fs.n = 8; fs.ctl = ct; fs.done = on_done; fs.key = on_key;
        set(C_DIR, CT_LABEL, 16, 8, 304, 16, ""); set(C_LIST, CT_LIST, 16, 32, 304, h, ""); set(C_L1, CT_LABEL, 16, h + 48, 48, 16, "Name:"); set(C_NAME, CT_EDIT, 64, h + 48, 96, 16, ""); set(C_L2, CT_LABEL, 176, h + 48, 48, 16, "Mask:"); set(C_MASK, CT_EDIT, 224, h + 48, 96, 16, "*.*"); set(C_OK, CT_BUTTON, 72, h + 88, 80, 16, "OK"); set(C_CANCEL, CT_BUTTON, 184, h + 88, 80, 16, "Cancel");
        ct[C_LIST].change = on_list; ct[C_LIST].click = on_twice; ct[C_OK].click = on_ok; ct[C_OK].flags = CF_DEFAULT; ct[C_CANCEL].flags = CF_CANCEL; if (!form_add(&fs)) return 0; ready = 1;
    }
    strncpy(dir, path, 125); p = strrchr(dir, '\\'); name[0] = 0; if (p) { if (strlen(p + 1) < 13 && !strchr(p, '*')) strcpy(name, p + 1); p[1] = 0; } else { dir[0] = 'A' + Dgetdrv(); dir[1] = ':'; Dgetpath(dir + 2, 0); if (dir[strlen(dir)-1] != '\\') strcat(dir, "\\"); if (strlen(path) < 13) strcpy(name, path); }
    if (dir[1] != ':') { char t[130]; strcpy(t, dir); sprintf(dir, "%c:%s", (int)('A' + Dgetdrv()), t); } form_title(&fs, title); ctl_set_text(&ct[C_NAME], name); ctl_set_text(&ct[C_MASK], mask); strcpy(last, ctl_text(&ct[C_MASK])); remasked = 0; fill(); ctl_focus(&ct[C_NAME]); return 1;
}
int file_ask(const char *path, const char *title, const char *mask, void (*done)(const char *path)) { if (fs.win) { form_show(&fs); return 0; } tell = NULL; if (!prepare(path, title, mask)) return 0; tell = done; if (form_show(&fs)) return 1; tell = NULL; return 0; }
int file_pick(char *path, const char *title, const char *mask) {
    char p[140], n[70]; short b = 0; char *q;
    if (app_multitask && aes_count != 1) { tell = NULL; if (!prepare(path, title, mask) || !form_modal(&fs)) return 0; strcpy(path, chosen); return 1; }
    strcpy(p, path); q = strrchr(p, '\\'); if (q) { strcpy(n, q + 1); q[1] = 0; } else { strcpy(n, p); p[0] = 'A' + Dgetdrv(); p[1] = ':'; Dgetpath(p + 2, 0); if (p[strlen(p)-1] != '\\') strcat(p, "\\"); } n[12] = 0; strcat(p, mask);
    wind_update(BEG_UPDATE); if (!fsel_exinput(p, n, &b, title)) b = 0; wind_update(END_UPDATE); if (!b || !n[0]) return 0; q = strrchr(p, '\\'); if (q) q[1] = 0; if (strlen(p) + strlen(n) > 126) return 0; strcpy(path, p); strcat(path, n); return 1;
}
