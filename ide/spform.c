/* spform NAME.PRJ [-g] [-Llib] [-with=hints,keyboard,themes,looks,glass,svg] [-without=...]: writes FORMS.S, FORMS.H and BUILD.RSP; then: spcc @BUILD.RSP, spasm -Ftos BUILD.S
 * -native: FORMS.C and NATIVE.TXT as well, for scripts/native.sh
 * -cpu=386 (8086, 386+387): for PC GEM, whatever the project says; then: spcc86 @BUILD.RSP, spasm86 -Fdos32 (-Fdos16) BUILD.S */
#include "proj.h"
#include <string.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    static Proj p; char dir[260]; const char *f = NULL, *lib = "lib", *e; int g = 0, i, with = 0, without = 0, cpu = -1; char *s;
    for (i = 1; i < argc; i++) if (!strcmp(argv[i], "-g")) g = 1; else if (!strcmp(argv[i], "-native")) prj_native = 1; else if (!strncmp(argv[i], "-cpu=", 5)) { cpu = prj_cpu(argv[i] + 5); if (cpu < 0) f = NULL, with = -1; } else if (!strncmp(argv[i], "-with=", 6)) with = prj_options(argv[i] + 6); else if (!strncmp(argv[i], "-without=", 9)) without = prj_options(argv[i] + 9); else if (!strncmp(argv[i], "-L", 2)) lib = argv[i] + 2; else f = argv[i];
    if (!f || with < 0 || without < 0) { puts("usage: spform [-g] [-Llibdir] [-with=LIST] [-without=LIST] [-cpu=8086|386|386+387|...] [-native] NAME.PRJ\nLIST: hints, keyboard, themes, looks, glass, svg, with commas between them. They change what the project says."); return 1; }
    e = prj_load(&p, f); strcpy(dir, f); s = strrchr(dir, '/'); if (!s) s = strrchr(dir, '\\'); if (s) s[1] = 0; else *dir = 0;
    if (cpu >= 0) p.cpu = (short)cpu;
    p.with = (short)((p.with | with) & ~without); p.without = (short)((p.without | without) & ~with);
    /* make SPIDE_CPU=68000: the version of a SpriNTtoMac program for an ST. Memory counts there: of the themes it only has the colours */
    s = getenv("SPIDE_CPU"); if (s && !strcmp(s, "68000")) { p.with &= (short)~(OP_HINTS | OP_LOOKS | OP_GLASS | OP_SVG); p.without |= OP_HINTS | OP_LOOKS | OP_GLASS | OP_SVG; }
    if (!e) e = prj_generate(&p, dir, lib, g);
    if (e) { fprintf(stderr, "error: %s: %s\n", f, e); return 1; }
    return 0;
}
