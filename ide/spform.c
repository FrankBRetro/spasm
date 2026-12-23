/* spform NAME.PRJ [-g] [-Llib]: writes FORMS.S, FORMS.H and BUILD.RSP; then: spcc @BUILD.RSP, spasm -Ftos BUILD.S */
#include "proj.h"
#include <string.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    static Proj p; char dir[260]; const char *f = NULL, *lib = "lib", *e; int g = 0, i; char *s;
    for (i = 1; i < argc; i++) if (!strcmp(argv[i], "-g")) g = 1; else if (!strncmp(argv[i], "-L", 2)) lib = argv[i] + 2; else f = argv[i];
    if (!f) { puts("usage: spform [-g] [-Llibdir] NAME.PRJ"); return 1; }
    e = prj_load(&p, f); strcpy(dir, f); s = strrchr(dir, '/'); if (!s) s = strrchr(dir, '\\'); if (s) s[1] = 0; else *dir = 0;
    if (!e) e = prj_generate(&p, dir, lib, g);
    if (e) { fprintf(stderr, "error: %s: %s\n", f, e); return 1; }
    return 0;
}
