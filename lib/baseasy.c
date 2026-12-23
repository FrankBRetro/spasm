/* files and settings for BASIC programs. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <basic.h>
#include <easy.h>
#include <string.h>
#include <stdio.h>
char *b_readfile(const char *path) { long n; char *f = file_read(path ? path : "", &n), *s, t[180]; if (!f) { sprintf(t, "can't read the file %.130s", path ? path : "(no name)"); b_error(t); } s = b_space(n); if (n) memcpy(s, f, n); free(f); return s; }
void b_writefile(const char *path, const char *s) { char t[180]; if (!file_write(path ? path : "", s ? s : "", b_length(s))) { sprintf(t, "can't write the file %.130s", path ? path : "(no name)"); b_error(t); } }
char *b_setting(const char *name, const char *otherwise) { const char *v = setting_text(name ? name : "", NULL); return b_new(v ? v : otherwise ? otherwise : ""); }
void b_setset(const char *name, const char *v) { if (name) set_setting_text(name, v ? v : ""); }
