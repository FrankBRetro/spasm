/* Command line. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "spasm.h"
#include "asm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(void) {
    puts("spasm " SPASM_VERSION " - 68000 family assembler, Motorola syntax\n"
         "usage: spasm [options] file.s\n"
         "  -o file          output file (default a.out)\n"
         "  -Fbin -Ftos -Fhunk -Fhunkexe -Felf -Fsrec   output format (default -Fbin)\n"
         "  -m68000 ... -m68060, -m68881, -m68851       processor\n"
         "  -Idir  -Dname[=value]                       include path, define a symbol\n"
         "  -L file          listing       -depend=list|make [-depfile file]\n"
         "  -devpac  -phxass  -no-opt      compatibility, no optimisation\n"
         "  -opt-allbra -opt-clr -opt-lsl  extra optimisations\n"
         "  -align -spaces -nocase -noesc  source options\n"
         "  -nosym -monst -tos-flags=n     program file options\n"
         "  -dbg=file        line numbers and symbols for the debugger\n"
         "  -quiet -w -maxerrors=n -wfail  messages");
}
static const char *val(int argc, char **argv, int *i, size_t skip) {    /* -xVALUE or -x VALUE */
    if (argv[*i][skip]) return argv[*i] + skip;
    if (*i + 1 >= argc) { fprintf(stderr, "option %s needs a value\n", argv[*i]); exit(1); }
    return argv[++*i];
}
/* @file: more arguments, one or several a line, "with spaces" */
static char **response(int *argc, char **argv) {
    static char *av[400]; int n = 0;
    for (int i = 0; i < *argc && n < 399; i++) {
        if (i == 0 || argv[i][0] != '@') { av[n++] = argv[i]; continue; }
        FILE *f = fopen(argv[i] + 1, "r"); int c; if (!f) { fprintf(stderr, "can't open <%s>\n", argv[i] + 1); exit(1); }
        while ((c = fgetc(f)) != EOF && n < 399) {
            if (c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
            char b[300]; int k = 0; bool q = false;
            for (; c != EOF && (q || (c != ' ' && c != '\n' && c != '\r' && c != '\t')); c = fgetc(f)) { if (c == '"') q = !q; else if (k < 299) b[k++] = (char)c; }
            b[k] = 0; av[n] = malloc((size_t)k + 1); if (!av[n]) exit(1); strcpy(av[n++], b);
        }
        fclose(f);
    }
    av[n] = NULL; *argc = n; return av;
}
#define IS(s) (!strcmp(a, s))
#define STARTS(s) (!strncmp(a, s, sizeof s - 1))
int main(int argc, char **argv) {
    argv = response(&argc, argv);
    const char *in = NULL;
    O.cpu = C000; O.opt = true; O.esc = true; O.maxerr = 5; O.fmt = "bin"; O.srecaddr = 4;
    init_tables(); asm_init(); cpu_init();
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (*a != '-' || !a[1]) { if (in) { fprintf(stderr, "more than one source file: <%s>\n", a); return 1; } in = a; }
        else if (IS("-o")) O.out = val(argc, argv, &i, 2);
        else if (IS("-L")) O.list = val(argc, argv, &i, 2);
        else if (STARTS("-I")) add_incdir(val(argc, argv, &i, 2));
        else if (STARTS("-D")) add_define(val(argc, argv, &i, 2));
        else if (STARTS("-F")) { O.fmt = a + 2; if (!fmt_known(O.fmt)) { fprintf(stderr, "output format <%s> is not supported\n", O.fmt); return 1; } }
        else if (IS("-devpac")) { O.devpac = true; O.opt = false; O.align = true; O.esc = false; O.nosym = true; }
        else if (IS("-phxass")) { O.esc = false; O.align = true; O.opt_allbra = true; O.nocase = true; }
        else if (IS("-no-opt")) O.opt = false;
        else if (IS("-opt-allbra")) O.opt_allbra = true;
        else if (IS("-opt-clr")) O.opt_clr = true;
        else if (IS("-opt-lsl")) O.opt_lsl = true;
        else if (IS("-opt-speed")) O.opt_clr = O.opt_lsl = true;
        else if (STARTS("-opt-") || IS("-showopt") || IS("-showcrit") || IS("-x") || IS("-allmp") || IS("-ldots") || IS("-guess-ext") || IS("-kick1hunks") || STARTS("-nowarn=") || IS("-unsshift") || IS("-rangewarnings") || IS("-chklabels") || IS("-warncomm")) ;    /* accepted, no effect */
        else if (STARTS("-dbg=")) { O.dbgfile = a + 5; O.dbgsrc = true; }
        else if (IS("-align")) O.align = true;
        else if (IS("-esc")) O.esc = true;
        else if (IS("-noesc")) O.esc = false;
        else if (IS("-spaces")) O.spaces = true;
        else if (IS("-nocase")) O.nocase = true;
        else if (IS("-nosym")) O.nosym = true;
        else if (IS("-monst") || IS("-hisoft")) O.monst = true, O.nosym = false;
        else if (STARTS("-tos-flags=")) O.tosflags = (uint32_t)strtoul(a + 11, NULL, 0);
        else if (IS("-s19")) O.srecaddr = 2;
        else if (IS("-s28")) O.srecaddr = 3;
        else if (IS("-s37")) O.srecaddr = 4;
        else if (IS("-quiet")) O.quiet = true;
        else if (IS("-w")) O.nowarn = true;
        else if (IS("-wfail")) O.wfail = true;
        else if (STARTS("-maxerrors=")) O.maxerr = atoi(a + 11);
        else if (IS("-depend=list")) O.depend = 1;
        else if (IS("-depend=make")) O.depend = 2;
        else if (STARTS("-depfile")) { const char *v = val(argc, argv, &i, 8); O.depfile = *v == '=' ? v + 1 : v; }
        else if (IS("-h") || IS("-help") || IS("--help")) { usage(); return 0; }
        else if (IS("-v") || IS("--version")) { puts("spasm " SPASM_VERSION); return 0; }
        else if (!strncmp(a, "-m", 2) && cpu_option(a + 2)) ;
        else { fprintf(stderr, "unknown option <%s>\n", a); return 1; }
    }
    if (!O.quiet) puts("spasm " SPASM_VERSION " (c) 2026 Francis C Bullen");
    if (!in) { fputs("no source file given\n", stderr); usage(); return 1; }
    O0 = O;
    if (!assemble(in)) return 1;
    if (O0.wfail && warn_count()) return 1;
    const char *fmt = O0.fmt; O = O0; O.fmt = fmt; if (!O.out) O.out = "a.out";
    if (O.depend) {
        FILE *f = O.depfile ? fopen(O.depfile, "w") : stdout;
        if (!f) { fprintf(stderr, "can't write <%s>\n", O.depfile); return 1; }
        write_deps(f); if (f != stdout) fclose(f); else if (!O.depfile) return 0;
    }
    if (!O.list && !O.dbgfile) forget_sources();
    write_output();
    if (g_errcount()) return 1;
    if (O.dbgfile) { FILE *f = fopen(O.dbgfile, "w"); if (!f) { fprintf(stderr, "can't write <%s>\n", O.dbgfile); return 1; } write_dbg(f); fclose(f); }
    if (O.list) { FILE *f = fopen(O.list, "w"); if (!f) { fprintf(stderr, "can't write <%s>\n", O.list); return 1; } write_listing(f); fclose(f); }
    if (!O.quiet) for (Sect *s = g_sects; s; s = s->next) if (s->pass == g_pass && s->size && s->type != S_OFFSET) printf("%s(%s):%12lu bytes\n", s->name, s->type == S_CODE ? "code" : s->type == S_DATA ? "data" : "bss", (unsigned long)s->size);
    return 0;
}
