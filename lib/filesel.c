/* A file selector that is an ordinary window: other programs and the program's own windows carry on.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <folder.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
static FORM fs; static CONTROL ct[FS_PARTS]; static const struct PLACE *laid;          /* the window as the theme has it, or NULL */ static char dir[130], shown[60], last[20]; static void (*tell)(const char *path); static char chosen[260], whole[130], seen[50]; static int ready;            /* a name longer than its field: all of it, and what shows */
enum { C_DIR = FS_DIR, C_LIST = FS_LIST, C_L1 = FS_L1, C_NAME = FS_NAME, C_L2 = FS_L2, C_MASK = FS_MASK, C_OK = FS_OK, C_CANCEL = FS_CANCEL };
#define FIELD (ct[C_NAME].w / 8 + (fs.win ? fs.ex / app_cw : 0))
#define HAS(i) (laid && !(ct[i].flags & CF_HIDDEN))
static void put_name(const char *n) { sprintf(whole, "%.126s", n); sprintf(seen, "%.*s", FIELD, n); ctl_set_text(&ct[C_NAME], seen); }
static const char *the_name(void) { const char *n = ctl_text(&ct[C_NAME]); return *seen && !strcmp(n, seen) ? whole : n; }
/* what a folder has in it, as lines: folders first, with the folder sign of the system's font. "" is the list of the drives */
static char *listing(const char *in, const char *mask, int up) {
    FILEINFO *v = NULL; char *b, *p, m[180]; int n, i; long len = 4;
    if (!in[0]) { long drives = Dsetdrv(Dgetdrv()); b = malloc(26 * 4 + 1); if (!b) return NULL; for (p = b, i = 0; i < 26; i++) if (drives >> i & 1) { sprintf(p, "\7%c:\n", 'A' + i); p += 4; } if (p > b) p[-1] = 0; else *p = 0; return b; }
    sprintf(m, "%s%s", in, *mask ? mask : "*.*"); n = strlen(m) > 126 ? 0 : folder_read(m, &v); if (n < 0) n = 0; for (i = 0; i < n; i++) len += strlen(v[i].name) + 2; b = malloc(len);
    if (b) { strcpy(b, "\7.."); p = b + 3; if (!up) *(p = b) = 0; for (i = 0; i < n; i++) if (!(v[i].attr & 2)) p += sprintf(p, "%s%c%s", p > b ? "\n" : "", v[i].folder ? 7 : ' ', v[i].name); } free(v); return b;
}

/* the drives, and below the one we are on the folders down to where we are. pick >= 0: goes to that line instead */
static void way(int pick)
{
    char b[600], *p = b, to[130];
    long drives = Dsetdrv(Dgetdrv());
    int i, n = 0, at = -1;
    for (i = 0; i < 26; i++)
    {
        const char *s = dir + 3;
        int deep = 1;
        if (!(drives >> i & 1))
        {
            continue;
        }
        if (n == pick)
        {
            sprintf(dir, "%c:\\", 'A' + i);
            return;
        }
        p += sprintf(p, "%s%c:", n ? "\n" : "", 'A' + i);
        n++;
        if (toupper(dir[0]) != 'A' + i)
        {
            continue;
        }
        at = n - 1;
        while (*s && p - b < 400)
        {
            int l = strcspn(s, "\\");
            p += sprintf(p, "\n%*s%.*s", 2 * deep, "", l > 40 ? 40 : l, s);
            s += l;
            s += *s != 0;
            if (n == pick)
            {
                sprintf(to, "%.*s", (int)(s - dir), dir);
                strcpy(dir, to);
                return;
            }
            at = n++;
            deep++;
        }
    }
    ctl_set_text(&ct[FS_PATH], b);
    ctl_set(&ct[FS_PATH], at);
}

/* the folder above, in a list of its own */
static void before(void)
{
    char up[130], *q, *b, *s;
    int n = strlen(dir), i = 0, at = -1;
    if (!n)
    {
        ctl_set_text(&ct[FS_LEFT], "");
        return;
    }
    strcpy(up, dir);
    up[n - 1] = 0;
    q = strrchr(up, '\\');
    s = q ? q + 1 : up;                         /* our name in it */
    b = NULL;
    {
        char name[130];
        strcpy(name, s);
        *s = 0;
        b = listing(up, "*.*", 0);
        if (!b)
        {
            return;
        }
        for (s = b; *s; i++)
        {
            int l = strcspn(s, "\n");
            if (*s == 7 && l == strlen(name) + 1 && !strncmp(s + 1, name, l - 1))
            {
                at = i;
            }
            s += l;
            s += *s != 0;
        }
    }
    ctl_set_text(&ct[FS_LEFT], b);
    free(b);
    ctl_set(&ct[FS_LEFT], at);
}

static void fill(void) {
    char *b; int i, room = ct[C_DIR].w / 8 - 3; if (room > 57) room = 57;
    graf_mouse(BUSYBEE, NULL); b = listing(dir, ctl_text(&ct[C_MASK]), 1);
    i = strlen(dir); if (!i) strcpy(shown, "Drives"); else if (HAS(FS_PATH)) sprintf(shown, "Disk %.2s", dir); else sprintf(shown, i > room ? "...%s" : "%s", dir + (i > room ? i - room + 3 : 0)); ctl_set_text(&ct[C_DIR], shown);
    if (b) ctl_set_text(&ct[C_LIST], b); free(b); if (HAS(FS_PATH)) way(-1); if (HAS(FS_LEFT)) before(); graf_mouse(ARROW, NULL);
}
static void enter(const char *n) {              /* into a folder or drive, or out of it */
    if (!strcmp(n, "..")) { char *p = dir + strlen(dir) - 1; if (p > dir) { *p = 0; while (p > dir && *p != '\\') p--; if (*p == '\\') p[1] = 0; else dir[0] = 0; } }
    else if (strlen(dir) + strlen(n) < 112) { strcat(dir, n); strcat(dir, "\\"); } fill();
}
static void on_list(FORM *f, CONTROL *c) { char b[140]; (void)f; ctl_line(c, b, sizeof b); if (b[0] == 7) { if (_by_key || (laid && !HAS(FS_LEFT))) put_name(""); else enter(b + 1); } else if (b[0]) put_name(b + 1); }
static void on_path(FORM *f, CONTROL *c) { (void)f; way((int)ctl_value(c)); put_name(""); fill(); }
static void on_up(FORM *f, CONTROL *c) { (void)f; (void)c; if (dir[0]) { put_name(""); enter(".."); } }
static void on_disks(FORM *f, CONTROL *c) { (void)f; (void)c; dir[0] = 0; put_name(""); fill(); }
static void on_left(FORM *f, CONTROL *c) { char b[140]; (void)f; ctl_line(c, b, sizeof b); if (!b[0] || !dir[0]) return; if (b[0] == 7 && _by_key) return; enter(".."); if (b[0] == 7) enter(b + 1); else put_name(b + 1); }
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
static int folders_only;                        /* folder_pick: a folder is what is wanted */
int file_or_folder;                             /* file_pick: OK without a name takes the folder that is shown, or picked. Set it before each call */
/* the folder that is picked in the list, or typed, or else the one that is shown */
static void on_folder(FORM *f)
{
    char n[130], b[140];
    sprintf(n, "%.129s", the_name());
    if (*n && (strchr(n, '\\') || n[1] == ':' || !strcmp(n, "..")) && !typed(n)) return;
    ctl_line(&ct[C_LIST], b, sizeof b);
    if (!*n && b[0] == 7) sprintf(n, "%.129s", b + 1);
    if (!strcmp(n, "..")) *n = 0;
    if (!dir[0] && !*n) { app_say("Choose a drive first."); return; }
    if (strlen(dir) + strlen(n) > 125) { app_say("The name is too long for this folder."); return; }
    sprintf(chosen, "%s%s", dir, n);
    if (*n && file_is_folder(chosen)) strcat(chosen, "\\"); else strcpy(chosen, dir);     /* one of the files: the folder that it is in */
    f->result = 1; form_close(f);
}
static void on_ok(FORM *f, CONTROL *c) {
    if (folders_only) { if (remasked) { remasked = 0; return; } on_folder(f); return; }
    char n[130]; (void)c; if (remasked) { remasked = 0; return; } sprintf(n, "%.129s", the_name()); if (!*n && file_or_folder && dir[0]) { on_folder(f); return; } if (!*n) { char b[140]; ctl_line(&ct[C_LIST], b, sizeof b); if (b[0] == 7) enter(b + 1); return; }
    if (!dir[0] || !strcmp(n, "..") || strchr(n, 92) || strchr(n, 42) || strchr(n, 63) || n[1] == ':') if (!typed(n)) return;
    if (strlen(dir) + strlen(n) > 126) { app_say("The name is too long for this folder."); return; } sprintf(chosen, "%s%s", dir, n); if (file_is_folder(chosen)) { char t[130]; strcpy(t, n); put_name(""); enter(t); return; } file_name_fit(chosen);
    f->result = 1; form_close(f);
}
static void on_twice(FORM *f, CONTROL *c) { if (folders_only) { char b[140]; ctl_line(c, b, sizeof b); if (b[0] == 7) enter(b + 1); return; } if (ctl_value(c) >= 0) { remasked = 0; on_ok(f, c); } }
static void on_key(FORM *f, CONTROL *c) { (void)c; remasked = 0; if ((f->keycode & 255) == 13 && strcmp(last, ctl_text(&ct[C_MASK]))) { sprintf(last, "%.19s", ctl_text(&ct[C_MASK])); fill(); remasked = 1; } }
static void on_done(FORM *f, CONTROL *c) { void (*t)(const char *) = tell; (void)c; tell = NULL; folders_only = 0; if (t) t(f->result ? chosen : NULL); }
static const char *const names[] = { "folder", "list", "l1", "name", "l2", "mask", "ok", "cancel", "l3", "path", "up", "disks", "left" };
static void set(int i, int type, int x, int y, int w, int h, char *text) { CONTROL *c = &ct[i]; c->type = type; c->x = x; c->y = y; c->w = w; c->h = h; c->text = text; c->name = names[i]; }
/* the parts as the theme wants them; those that it does not have are hidden */
static void as_theme(const struct PLACE *p, int h, int save)
{
    static const char type[] = { CT_LABEL, CT_LIST, CT_LABEL, CT_EDIT, CT_LABEL, CT_EDIT, CT_BUTTON, CT_BUTTON, CT_LABEL, CT_COMBO, CT_BUTTON, CT_BUTTON, CT_LIST };
    int i, top = 0;
    for (i = 0; i < FS_PARTS; i++)
    {
        set(i, type[i], 0, 0, 80, 16, "");
        ct[i].flags = CF_HIDDEN;
    }
    for (i = 0; p[i].what >= 0; i++)
    {
        if (p[i].what == FS_LIST)
        {
            top = p[i].y;
        }
    }
    for (; p->what >= 0; p++)
    {
        int y = p->y > 900 ? p->y - 1000 + top + h : p->y;
        const char *s = p->text ? p->text : "";
        if (p->what == FS_SIZE)
        {
            fs.w = p->x;
            fs.h = y;
            continue;
        }
        if (p->what == FS_OK && save && !strcmp(s, "Open"))
        {
            s = "Save";
        }
        set(p->what, type[p->what], p->x, y, p->w, p->h ? p->h : h, (char *)s);
        ct[p->what].flags = 0;
    }
    ct[FS_PATH].change = on_path;
    ct[FS_UP].click = on_up;
    ct[FS_DISKS].click = on_disks;
    ct[FS_LEFT].change = on_left;
}
/* the user can make the window bigger: the list and the fields grow, and the rest stays at its edge */
static int grows(int i)
{
    const CONTROL *c = &ct[i], *l = &ct[C_LIST];
    if (i >= fs.n || c->flags & CF_HIDDEN || c->x >= l->x + l->w)
    {
        return 0;
    }
    return i == C_LIST || i == C_NAME || i == FS_PATH || i == C_DIR || (i == C_MASK && c->w >= l->w / 2);
}
static void anchors(void)
{
    const CONTROL *l = &ct[C_LIST];
    int i, k;
    for (i = 0; i < fs.n; i++)
    {
        CONTROL *c = &ct[i];
        int right = c->type == CT_BUTTON && c->x + c->w / 2 > l->x + l->w / 2;
        if (i == C_LIST || i == FS_LEFT)
        {
            c->layout = (i == C_LIST ? WIDER : AT_LEFT) | HIGHER;
            continue;
        }
        for (k = 0; k < fs.n; k++)                  /* beside something that grows */
        {
            right |= grows(k) && ct[k].x < c->x && ct[k].y < c->y + c->h && c->y < ct[k].y + ct[k].h;
        }
        c->layout = (grows(i) ? WIDER : right ? AT_RIGHT : AT_LEFT) | (c->y > l->y + l->h / 2 ? AT_BOTTOM : AT_TOP);
    }
}
static int prepare(const char *path, const char *title, const char *mask) {
    char *p; char name[130]; const struct PLACE *look = theme_hook ? (const struct PLACE *)theme_hook(TH_FILES, NULL, NULL) : NULL; static int saving; int save = !strncmp(title, "Save", 4) || !strncmp(title, "Write", 5) || !strncmp(title, "Where", 5); if (fs.win) return 0;
    if (ready && (look != laid || (look && save != saving))) { form_drop(&fs); memset(ct, 0, sizeof ct); memset(&fs, 0, sizeof fs); ready = 0; }
    if (!ready) {
        GRECT d; int h; wind_rect(0, WF_WORKXYWH, &d); h = d.h / app_ch - 12; if (h > 11) h = 11; if (h < 4) h = 4; h *= 16;       /* as many lines as the screen has room for */
        fs.name = "file"; fs.title = (char *)title; fs.kind = FK_DIALOG; fs.w = 400; fs.h = h + 152; fs.n = look ? FS_PARTS : 8; laid = look; saving = save; fs.ctl = ct; fs.done = on_done; fs.key = on_key;
        if (look) as_theme(look, h, save); else {
        set(C_DIR, CT_LABEL, 16, 8, 368, 16, ""); set(C_LIST, CT_LIST, 16, 32, 368, h, ""); set(C_L1, CT_LABEL, 16, h + 48, 48, 16, "Name:"); set(C_NAME, CT_EDIT, 64, h + 48, 320, 16, ""); set(C_L2, CT_LABEL, 16, h + 72, 48, 16, "Mask:"); set(C_MASK, CT_EDIT, 64, h + 72, 72, 16, "*.*"); set(C_OK, CT_BUTTON, 104, h + 112, 80, 16, "OK"); set(C_CANCEL, CT_BUTTON, 216, h + 112, 80, 16, "Cancel"); }
        fs.sizable = 1; anchors();
        ct[C_LIST].change = on_list; ct[C_LIST].click = on_twice; ct[C_OK].click = on_ok; ct[C_OK].flags |= CF_DEFAULT; ct[C_CANCEL].flags |= CF_CANCEL; if (!form_add(&fs)) return 0; ready = 1;
    }
    strncpy(dir, path, 125); p = strrchr(dir, '\\'); name[0] = 0; if (p) { if (!strchr(p, '*')) strcpy(name, p + 1); p[1] = 0; } else { dir[0] = 'A' + Dgetdrv(); dir[1] = ':'; Dgetpath(dir + 2, 0); if (dir[strlen(dir)-1] != '\\') strcat(dir, "\\"); sprintf(name, "%.126s", path); }
    if (dir[1] != ':') { char t[130]; strcpy(t, dir); sprintf(dir, "%c:%.123s", (int)('A' + Dgetdrv()), t); } form_title(&fs, title); put_name(name); ctl_set_text(&ct[C_MASK], mask); sprintf(last, "%.19s", ctl_text(&ct[C_MASK])); remasked = 0; fill(); ctl_focus(&ct[C_NAME]); return 1;
}
int file_ask(const char *path, const char *title, const char *mask, void (*done)(const char *path)) { if (fs.win) { form_show(&fs); return 0; } tell = NULL; if (!prepare(path, title, mask)) return 0; tell = done; if (form_show(&fs)) return 1; tell = NULL; return 0; }
static int pick(char *path, const char *title, const char *mask) {
    char p[256], n[256]; short b = 0;          /* 256 each: we have told the AES that we take long names */ char *q;
    if (app_multitask && aes_count != 1) { tell = NULL; if (!prepare(path, title, mask) || !form_modal(&fs)) return 0; strcpy(path, chosen); return 1; }
    strcpy(p, path); q = strrchr(p, '\\'); if (q) { strcpy(n, q + 1); q[1] = 0; } else { strcpy(n, p); p[0] = 'A' + Dgetdrv(); p[1] = ':'; Dgetpath(p + 2, 0); if (p[strlen(p)-1] != '\\') strcat(p, "\\"); } if (strlen(n) > 12 && !(aes_version >= 0x400 && aes_count == 1 && file_name_max(path) > 12)) n[0] = 0; strcat(p, mask);          /* other file selectors have room for 8.3 */
    wind_update(BEG_UPDATE); if (!fsel_exinput(p, n, &b, title)) b = 0; wind_update(END_UPDATE); if (!b || (!n[0] && !folders_only && !file_or_folder)) return 0; q = strrchr(p, '\\'); if (q) q[1] = 0; if (strlen(p) + strlen(n) > 126) return 0; strcpy(path, p); strcat(path, n); file_name_fit(path); return 1;
}
int file_pick(char *path, const char *title, const char *mask)
{
    int ok = pick(path, title, mask);
    file_or_folder = 0;
    return ok;
}
/* a folder: the one that is shown, or picked in it. The path ends with a backslash, before and after */
int folder_pick(char *path, const char *title)
{
    int ok;
    folders_only = 1;
    ok = file_pick(path, title, "*.*");
    folders_only = 0;
    if (ok && !file_is_folder(path)) path[file_name(path) - path] = 0;          /* the system's file selector: one of the files in it */
    if (ok && *path && path[strlen(path) - 1] != '\\') strcat(path, "\\");
    return ok;
}
