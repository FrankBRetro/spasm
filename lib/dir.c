/* Reading folders, with long names where the system and the drive have them. See folder.h. Copyright (c) 2026 Francis C Bullen. MIT licence.
 * Under MiNT and the like Dopendir and Fxattr are used; plain TOS answers those with EINVFN and gets Fsfirst, which knows 8.3 names only. */
#include <formlow.h>
#include <folder.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#define EINVFN_ (-32)
#define MAXPATH 126                             /* a whole path, with its name */
#define toupper_(c) toupper((c) & 255)
typedef struct { unsigned short mode; short index[2], dev, res, links, uid, gid; int32_t size, blksize, blocks; unsigned short mtime, mdate, atime, adate, ctime, cdate; short attr, more[7]; } XATTR_;
static struct { FILEINFO *v; int n, cap; char *names; long len, room; int full; } L;        /* while a folder is read */

const char *file_name(const char *p) { const char *q = p; for (; *p; p++) if ((*p == '\\' || *p == ':') && p[1]) q = p + 1; return q; }
int drive_there(int d) { return d >= 0 && d < 32 && Dsetdrv(Dgetdrv()) >> d & 1; }
static int by_name(const void *a, const void *b) { const FILEINFO *x = a, *y = b; if (x->folder != y->folder) return y->folder - x->folder; return stricmp(x->name, y->name); }
static void add(const char *name, int folder, int attr, long size, int date, int time) {
    FILEINFO *f; long k = strlen(name) + 1; if (L.full) return;
    if (L.n == L.cap) { FILEINFO *q = realloc(L.v, (L.cap + L.cap / 2 + 32) * sizeof(FILEINFO)); if (!q) { L.full = 1; return; } L.v = q; L.cap += L.cap / 2 + 32; }
    if (L.len + k > L.room) { char *q = realloc(L.names, L.room + L.room / 2 + 1024); if (!q) { L.full = 1; return; } L.names = q; L.room += L.room / 2 + 1024; }
    f = &L.v[L.n++]; f->name = (const char *)L.len; strcpy(L.names + L.len, name); L.len += k; f->folder = folder; f->attr = attr; f->size = size; f->date = date; f->time = time;       /* the name's place for now: the buffer still moves */
}
int folder_read(const char *path, FILEINFO **list) {
    char m[144], mask[64], buf[144]; const char *f = strrchr(path, '\\'); long r, h; int i, k, tries; *list = NULL; if (!f || strlen(path) > MAXPATH) return -1; memset(&L, 0, sizeof L);
    strcpy(mask, f[1] && strlen(f + 1) < 64 ? f + 1 : "*.*"); k = f - path + 1; memcpy(m, path, k); m[k] = 0; if (k > 1 && !(k == 3 && m[1] == ':')) m[k-1] = 0;
    h = Dopendir(m, 0);
    if (h == EINVFN_) {
        DTA d; void *old = Fgetdta(); memcpy(m, path, k); strcpy(m + k, "*.*"); Fsetdta(&d); r = Fsfirst(m, 0x17); if (r < 0 && r != -33 && r != -49) { Fsetdta(old); return -1; }
        for (; r >= 0 && !L.full; r = Fsnext()) { int folder = (d.d_attrib & 0x10) != 0; if (d.d_fname[0] == '.' || (!folder && !_fits(mask, d.d_fname))) continue; add(d.d_fname, folder, d.d_attrib, d.d_length, d.d_date, d.d_time); } Fsetdta(old);
    }
    else {
        if ((h >> 24 & 255) == 255) return -1; memcpy(m, path, k);
        for (tries = 0; !L.full; ) {
            XATTR_ x; const char *n = buf + 4; int folder; r = Dreaddir(sizeof buf, h, buf); if (r == -64 && tries++ < 1000) continue; if (r != 0) break;        /* -64: a name too long for any path */
            if (!strcmp(n, ".") || !strcmp(n, "..") || k + strlen(n) > MAXPATH) continue; strcpy(m + k, n); if (Fxattr(0, m, &x) < 0 && Fxattr(1, m, &x) < 0) memset(&x, 0, sizeof x);
            folder = (x.mode & 0xf000) == 0x4000; if (folder || _fits(mask, n)) add(n, folder, (x.attr & 0xef) | (folder ? 0x10 : 0) | (*n == '.' ? 2 : 0), x.size, x.mdate, x.mtime);
        }
        Dclosedir(h);
    }
    if (L.n) { FILEINFO *q = realloc(L.v, L.n * sizeof(FILEINFO) + L.len); if (!q) { free(L.v); free(L.names); return -1; } memcpy(q + L.n, L.names, L.len); for (i = 0; i < L.n; i++) q[i].name = (const char *)(q + L.n) + (intptr_t)q[i].name; if (L.n > 1) qsort(q, L.n, sizeof(FILEINFO), by_name); *list = q; }        /* one block: one free() */
    else free(L.v); free(L.names); return L.n;
}
/* 0: not there, 1: a file, 2: a folder */
int _file_kind(const char *p) {
    XATTR_ x; DTA d; void *old; int n = strlen(p); long r; char b[144]; if (!n || n > MAXPATH) return 0; strcpy(b, p); if (b[n-1] == '\\') b[--n] = 0; if (n == 2 && b[1] == ':') return drive_there(toupper_(*b) - 'A') ? 2 : 0;
    r = Fxattr(0, b, &x); if (r != EINVFN_) return r < 0 ? 0 : (x.mode & 0xf000) == 0x4000 ? 2 : 1;
    old = Fgetdta(); Fsetdta(&d); r = Fsfirst(b, 0x17); Fsetdta(old); return r < 0 ? 0 : d.d_attrib & 0x10 ? 2 : 1;
}
int file_is_folder(const char *p) { return _file_kind(p) == 2; }
int file_name_max(const char *path) {
    char b[144]; int k = file_name(path) - path; long r; if (k > MAXPATH) return 12; memcpy(b, path, k); b[k] = 0; if (!k) strcpy(b, "."); else if (k > 1 && b[k-1] == '\\' && !(k == 3 && b[1] == ':')) b[k-1] = 0;
    r = Dpathconf(b, 3); return r <= 12 ? 12 : r > MAXPATH ? MAXPATH : r;
}
/* a name that somebody has typed, for a drive with 8.3 names: as the system would cut it, so that we know what the file is called */
void file_name_fit(char *path) {
    char *n = (char *)file_name(path), b[14], *q; int i, k = 0, base; if (strlen(n) <= 12 && (q = strchr(n, '.'), base = q ? q - n : strlen(n), base > 0 && base <= 8 && (!q || (strlen(q) <= 4 && !strchr(q + 1, '.')))) && strcspn(n, " +,;=[]") == strlen(n)) return;
    if (!*n || file_name_max(path) > 12 || _file_kind(path)) return; q = strrchr(n, '.'); if (q == n) q = NULL; base = q ? q - n : strlen(n);
    for (i = 0; i < base && k < 8; i++) if (n[i] != '.' && n[i] != ' ') b[k++] = strchr("+,;=[]", n[i]) ? '_' : n[i]; if (!k) b[k++] = '_'; if (q && q[1]) { b[k++] = '.'; for (i = 1; q[i] && i < 4; i++) b[k++] = strchr("+,;=[] ", q[i]) ? '_' : q[i]; } b[k] = 0; strcpy(n, b);
}
