/* A file selector that is an ordinary window: other programs and the program's own windows carry on.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <folder.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
static FORM fs; static CONTROL ct[8]; static char dir[130], shown[60], last[20]; static void (*tell)(const char *path); static char chosen[260], whole[130], seen[50]; static int ready;            /* a name longer than its field: all of it, and what shows */
enum { C_DIR, C_LIST, C_L1, C_NAME, C_L2, C_MASK, C_OK, C_CANCEL };
#define FIELD 40
static void put_name(const char *n) { sprintf(whole, "%.126s", n); sprintf(seen, "%.*s", FIELD, n); ctl_set_text(&ct[C_NAME], seen); }
static const char *the_name(void) { const char *n = ctl_text(&ct[C_NAME]); return *seen && !strcmp(n, seen) ? whole : n; }
/* folders first, with the folder sign of the system's font */
static void fill(void) {
    FILEINFO *v = NULL; char *b, *p, m[180]; int n, i; long len = 4; const char *mask = ctl_text(&ct[C_MASK]);
    graf_mouse(BUSYBEE, NULL);
    if (!dir[0]) { long drives = Dsetdrv(Dgetdrv()); b = malloc(26 * 4 + 1); if (!b) return; for (p = b, i = 0; i < 26; i++) if (drives >> i & 1) { sprintf(p, "\7%c:\n", 'A' + i); p += 4; } if (p > b) p[-1] = 0; else *p = 0; ctl_set_text(&ct[C_DIR], "Drives"); ctl_set_text(&ct[C_LIST], b); free(b); graf_mouse(ARROW, NULL); return; }
    sprintf(m, "%s%s", dir, *mask ? mask : "*.*"); n = strlen(m) > 126 ? 0 : folder_read(m, &v); if (n < 0) n = 0; for (i = 0; i < n; i++) len += strlen(v[i].name) + 2; b = malloc(len);
    if (b) { strcpy(b, "\7.."); p = b + 3; for (i = 0; i < n; i++) if (!(v[i].attr & 2)) p += sprintf(p, "\n%c%s", v[i].folder ? 7 : ' ', v[i].name); }
    i = strlen(dir); sprintf(shown, i > 43 ? "...%s" : "%s", dir + (i > 43 ? i - 40 : 0)); ctl_set_text(&ct[C_DIR], shown); if (b) ctl_set_text(&ct[C_LIST], b); free(b); free(v); graf_mouse(ARROW, NULL);
}
static void enter(const char *n) {              /* into a folder or drive, or out of it */
    if (!strcmp(n, "..")) { char *p = dir + strlen(dir) - 1; if (p > dir) { *p = 0; while (p > dir && *p != '\\') p--; if (*p == '\\') p[1] = 0; else dir[0] = 0; } }
    else if (strlen(dir) + strlen(n) < 112) { strcat(dir, n); strcat(dir, "\\"); } fill();
}
static void on_list(FORM *f, CONTROL *c) { char b[140]; (void)f; ctl_line(c, b, sizeof b); if (b[0] == 7) enter(b + 1); else if (b[0]) put_name(b + 1); }
static int remasked;
/* one step from the folder that is shown; 0: there is no such folder */
static int step(const char *n)
{
    int k = strlen(dir), long_names;
    if (!*n || !strcmp(n, ".")) return 1;
    if (!strcmp(n, ".."))
    {
        if (k > 3) { dir[--k] = 0; while (dir[k-1] != '\\') k--; dir[k] = 0; }
        return 1;
    }
    if (k + strlen(n) > 112) return 0;
    long_names = file_name_max(dir) > 12; strcpy(dir + k, n);
    if (!file_is_folder(dir)) { dir[k] = 0; return 0; }
    if (!long_names) for (; dir[k]; k++) dir[k] = toupper(dir[k]);
    strcat(dir, "\\"); return 1;
}
/* what was typed has a folder, a drive or a mask in it: goes there. 1: then comes a file, whose name is left in n */
static int typed(char *n)
{
    char was[130], b[80], *s = n, *q; strcpy(was, dir);
    if (s[0] && s[1] == ':')
    {
        int k = toupper(s[0]) - 'A';
        if (k < 0 || k > 25 || !(Dsetdrv(Dgetdrv()) >> k & 1)) { app_say("There is no such drive."); return 0; }
        sprintf(dir, "%c:\\", 'A' + k); s += 2;
    }
    else if (!dir[0]) { app_say("Choose a drive first."); return 0; }
    if (*s == '\\') { dir[3] = 0; while (*s == '\\') s++; }
    while ((q = strchr(s, '\\')) != NULL)
    {
        *q = 0;
        if (!step(s)) { sprintf(b, "There is no folder %.40s.", s); strcpy(dir, was); app_say(b); return 0; }
        s = q + 1;
    }
    if (strchr(s, '*') || strchr(s, '?')) { ctl_set_text(&ct[C_MASK], s); sprintf(last, "%.19s", ctl_text(&ct[C_MASK])); s = ""; }
    if (step(s)) { put_name(""); fill(); return 0; }        /* a folder, or nothing after the last one */
    memmove(n, s, strlen(s) + 1); if (strcmp(dir, was)) { fill(); put_name(n); } return 1;
}
static void on_ok(FORM *f, CONTROL *c) {
    char n[130]; (void)c; if (remasked) { remasked = 0; return; } sprintf(n, "%.129s", the_name()); if (!*n) return;
    if (!dir[0] || !strcmp(n, "..") || strchr(n, 92) || strchr(n, 42) || strchr(n, 63) || n[1] == ':') if (!typed(n)) return;
    if (strlen(dir) + strlen(n) > 126) { app_say("The name is too long for this folder."); return; } sprintf(chosen, "%s%s", dir, n); if (file_is_folder(chosen)) { char t[130]; strcpy(t, n); put_name(""); enter(t); return; } file_name_fit(chosen);
    f->result = 1; form_close(f);
}
static void on_twice(FORM *f, CONTROL *c) { if (ctl_value(c) >= 0) on_ok(f, c); }
static void on_key(FORM *f, CONTROL *c) { (void)c; remasked = 0; if ((f->keycode & 255) == 13 && strcmp(last, ctl_text(&ct[C_MASK]))) { sprintf(last, "%.19s", ctl_text(&ct[C_MASK])); fill(); remasked = 1; } }
static void on_done(FORM *f, CONTROL *c) { void (*t)(const char *) = tell; (void)c; tell = NULL; if (t) t(f->result ? chosen : NULL); }
static const char *const names[] = { "folder", "list", "l1", "name", "l2", "mask", "ok", "cancel" };
static void set(int i, int type, int x, int y, int w, int h, char *text) { CONTROL *c = &ct[i]; c->type = type; c->x = x; c->y = y; c->w = w; c->h = h; c->text = text; c->name = names[i]; }
static int prepare(const char *path, const char *title, const char *mask) {
    char *p; char name[130]; if (fs.win) return 0;
    if (!ready) {
        GRECT d; int h; wind_rect(0, WF_WORKXYWH, &d); h = d.h / app_ch - 12; if (h > 11) h = 11; if (h < 4) h = 4; h *= 16;       /* as many lines as the screen has room for */
        fs.name = "file"; fs.title = (char *)title; fs.kind = FK_DIALOG; fs.w = 400; fs.h = h + 152; fs.n = 8; fs.ctl = ct; fs.done = on_done; fs.key = on_key;
        set(C_DIR, CT_LABEL, 16, 8, 368, 16, ""); set(C_LIST, CT_LIST, 16, 32, 368, h, ""); set(C_L1, CT_LABEL, 16, h + 48, 48, 16, "Name:"); set(C_NAME, CT_EDIT, 64, h + 48, FIELD * 8, 16, ""); set(C_L2, CT_LABEL, 16, h + 72, 48, 16, "Mask:"); set(C_MASK, CT_EDIT, 64, h + 72, 72, 16, "*.*"); set(C_OK, CT_BUTTON, 104, h + 112, 80, 16, "OK"); set(C_CANCEL, CT_BUTTON, 216, h + 112, 80, 16, "Cancel");
        ct[C_LIST].change = on_list; ct[C_LIST].click = on_twice; ct[C_OK].click = on_ok; ct[C_OK].flags = CF_DEFAULT; ct[C_CANCEL].flags = CF_CANCEL; if (!form_add(&fs)) return 0; ready = 1;
    }
    strncpy(dir, path, 125); p = strrchr(dir, '\\'); name[0] = 0; if (p) { if (!strchr(p, '*')) strcpy(name, p + 1); p[1] = 0; } else { dir[0] = 'A' + Dgetdrv(); dir[1] = ':'; Dgetpath(dir + 2, 0); if (dir[strlen(dir)-1] != '\\') strcat(dir, "\\"); sprintf(name, "%.126s", path); }
    if (dir[1] != ':') { char t[130]; strcpy(t, dir); sprintf(dir, "%c:%.123s", (int)('A' + Dgetdrv()), t); } form_title(&fs, title); put_name(name); ctl_set_text(&ct[C_MASK], mask); sprintf(last, "%.19s", ctl_text(&ct[C_MASK])); remasked = 0; fill(); ctl_focus(&ct[C_NAME]); return 1;
}
int file_ask(const char *path, const char *title, const char *mask, void (*done)(const char *path)) { if (fs.win) { form_show(&fs); return 0; } tell = NULL; if (!prepare(path, title, mask)) return 0; tell = done; if (form_show(&fs)) return 1; tell = NULL; return 0; }
int file_pick(char *path, const char *title, const char *mask) {
    char p[256], n[256]; short b = 0;          /* 256 each: we have told the AES that we take long names */ char *q;
    if (app_multitask && aes_count != 1) { tell = NULL; if (!prepare(path, title, mask) || !form_modal(&fs)) return 0; strcpy(path, chosen); return 1; }
    strcpy(p, path); q = strrchr(p, '\\'); if (q) { strcpy(n, q + 1); q[1] = 0; } else { strcpy(n, p); p[0] = 'A' + Dgetdrv(); p[1] = ':'; Dgetpath(p + 2, 0); if (p[strlen(p)-1] != '\\') strcat(p, "\\"); } if (strlen(n) > 12 && !(aes_version >= 0x400 && aes_count == 1 && file_name_max(path) > 12)) n[0] = 0; strcat(p, mask);          /* other file selectors have room for 8.3 */
    wind_update(BEG_UPDATE); if (!fsel_exinput(p, n, &b, title)) b = 0; wind_update(END_UPDATE); if (!b || !n[0]) return 0; q = strrchr(p, '\\'); if (q) q[1] = 0; if (strlen(p) + strlen(n) > 126) return 0; strcpy(path, p); strcat(path, n); file_name_fit(path); return 1;
}
