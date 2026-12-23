/* see easy.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <easy.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
extern const char _prog_name[];                 /* from spcc: the name of the program's first source file */

char *file_read(const char *path, long *size) {
    long h = Fopen(path, 0), n; char *b = NULL; if (size) *size = 0; if (h < 0) return NULL;
    n = Fseek(0, h, 2); Fseek(0, h, 0); if (n >= 0 && (b = malloc(n + 1)) != NULL) { if (n && Fread(h, n, b) != n) { free(b); b = NULL; } else { b[n] = 0; if (size) *size = n; } }
    Fclose(h); return b;
}
int file_exists(const char *path) { long h = Fopen(path, 0); if (h < 0) return 0; Fclose(h); return 1; }
int file_write(const char *path, const void *data, long size) {
    char t[140]; const char *q, *leaf = path; long h; int ok; if (strlen(path) > 126) return 0;
    for (q = path; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') leaf = q + 1; if (!*leaf) return 0; memcpy(t, path, leaf - path); strcpy(t + (leaf - path), "SAVING.$$$");
    h = Fcreate(t, 0); if (h < 0) return 0; ok = !size || Fwrite(h, size, data) == size; if (Fclose(h) < 0) ok = 0;
    if (ok && file_exists(path) && Fdelete(path) < 0) ok = 0; if (ok && Frename(0, t, path) < 0) return 0;     /* then the new one is at least there under the other name */
    if (!ok) Fdelete(t); return ok;
}

/* the settings: lines NAME=value, read once and written at each change */
static char *all, file[140];
static void load(void) {
    int n, i; if (all) return; file[0] = 'A' + Dgetdrv(); file[1] = ':'; Dgetpath(file + 2, 0); n = strlen(file); if (file[n-1] != '\\') file[n++] = '\\'; for (i = 0; i < 8 && _prog_name[i]; i++) file[n++] = _prog_name[i]; strcpy(file + n, ".INF");
    all = file_read(file, NULL); if (!all) all = calloc(1, 1);
}
static char *find(const char *name) { char *p; int n = strlen(name); load(); for (p = all; p && *p; ) { if (!strncmp(p, name, n) && p[n] == '=') return p; p = strchr(p, '\n'); if (p) p++; } return NULL; }
const char *setting_text(const char *name, const char *otherwise) { static char ring[4][200]; static int at; char *v, *p = find(name); int n; if (!p) return otherwise; v = ring[at++ & 3]; p += strlen(name) + 1; n = strcspn(p, "\r\n"); if (n > 199) n = 199; memcpy(v, p, n); v[n] = 0; return v; }
long setting_number(const char *name, long otherwise) { const char *v = setting_text(name, NULL); return v && *v ? atol(v) : otherwise; }
int set_setting_text(const char *name, const char *value) {
    char *p = find(name), *n, *e; int k, a, vl = strcspn(value, "\r\n"); if (!all) return 0; if (vl > 199) vl = 199; if (p && strcspn(p + strlen(name) + 1, "\r\n") == vl && !strncmp(p + strlen(name) + 1, value, vl)) return 1;
    e = p ? strchr(p, '\n') : NULL; if (!p) p = all + strlen(all); a = p - all; e = e ? e + 1 : p + strlen(p); n = malloc(strlen(all) + strlen(name) + vl + 6); if (!n) return 0;
    memcpy(n, all, a); k = a; if (k && n[k-1] != '\n') { n[k++] = '\r'; n[k++] = '\n'; } strcpy(n + k, name); k += strlen(name); n[k++] = '='; memcpy(n + k, value, vl); k += vl; n[k++] = '\r'; n[k++] = '\n'; strcpy(n + k, e); free(all); all = n; return file_write(file, all, strlen(all));
}
int set_setting_number(const char *name, long value) { char b[14]; sprintf(b, "%ld", value); return set_setting_text(name, b); }
