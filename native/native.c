/*
 * native.c - NATIVE.TTP, SpIDE's tool for native programs: it lets the computer's own compiler do its work
 *
 * SpIDE. Copyright (c) 2027 Francis C Bullen. MIT licence.
 *
 * It is a native program itself (make native-tool NATIVE=../SpriNTtoMac/native), so it only runs where SpriNTtoMac allows those.
 * NATIVE @FILE: four lines, SpIDE's folder, the project's folder, the program, the project. First it writes FORMS.C and NATIVE.TXT. In SpIDE's folder are NATIVE.SH, LIB and NATIVE.CFG,
 * whose first line says where SpriNTtoMac's ncc.sh is, with the computer's own name for it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <sys/wait.h>
#include "sprint64.h"
#include "../ide/proj.h"

static char spide[300], project[300], program[300], description[300], ncc[PATH_MAX];

static int line(FILE *f, char *b, int n)
{
    if (!fgets(b, n, f))
    {
        return 0;
    }
    b[strcspn(b, "\r\n")] = 0;
    return *b != 0;
}

/* a name for the shell, in quotes */
static char *quoted(const char *s)
{
    char *b = malloc(strlen(s) * 4 + 3), *q = b;
    *q++ = '\'';
    for (; *s; s++)
    {
        if (*s == '\'')
        {
            q += sprintf(q, "'\\''");
        }
        else
        {
            *q++ = *s;
        }
    }
    *q++ = '\'';
    *q = 0;
    return b;
}

/* "/Users/.../MAIN.C:12:5: error: what" becomes what SpIDE can show: error in line 12 of "C:\...\MAIN.C": what */
static void tell(char *l, const char *here)
{
    char *kind = strstr(l, ": error: "), *p;
    const char *word = "error", *name;
    long n;
    int k = (int)strlen(here);
    if (!kind)
    {
        kind = strstr(l, ": fatal error: ");
    }
    if (!kind)
    {
        kind = strstr(l, ": warning: ");
        word = "warning";
    }
    if (!kind)
    {
        char *gone = strstr(l, "ndefined reference to `"), *mac = strstr(l, "\", referenced from");
        if (gone)                               /* the linkers of Linux and of the Mac */
        {
            gone = strchr(gone, '`') + 1;
            gone[strcspn(gone, "'")] = 0;
        }
        else if (mac && strchr(l, '_'))
        {
            *mac = 0;
            gone = strchr(l, '_') + 1;
        }
        if (gone)
        {
            printf("error: a native program has no %s\n", gone);
        }
        else if (!strncmp(l, "error: ", 7))
        {
            puts(l);
        }
        return;
    }
    *kind = 0;
    p = l;                                      /* NAME:LINE or NAME:LINE:COLUMN */
    while ((p = strchr(p, ':')) != NULL && !isdigit((unsigned char)p[1]))
    {
        p++;
    }
    if (!p)
    {
        return;
    }
    *p = 0;
    n = atol(p + 1);
    name = l;
    printf("%s in line %ld of \"", word, n);
    if (!strncmp(name, here, (size_t)k))
    {
        name += k;
        printf("%s%s", project, *name == '/' ? name + 1 : name);
    }
    else
    {
        printf("%s", name);
    }
    printf("\": %s\n", strstr(kind + 1, ": ") + 2);
}

int main(int argc, char **argv)
{
    char script[PATH_MAX], lib[PATH_MAX], own[PATH_MAX], out[PATH_MAX], b[400], *cmd;
    static char l[4000];
    FILE *f = argc == 2 && argv[1][0] == '@' ? fopen(argv[1] + 1, "r") : NULL;
    static Proj p;
    const char *e;
    int r;
    if (!f || !line(f, spide, sizeof spide) || !line(f, project, sizeof project) || !line(f, program, sizeof program) || !line(f, description, sizeof description))
    {
        puts("NATIVE @FILE: SpIDE calls this itself");
        return 1;
    }
    fclose(f);
    prj_native = 1;
    snprintf(b, sizeof b, "%sLIB", spide);
    e = prj_load(&p, description);
    e = e ? e : prj_generate(&p, project, b, 0);
    if (e)
    {
        printf("error: %s\n", e);
        return 1;
    }
    snprintf(b, sizeof b, "%sNATIVE.CFG", spide);
    f = fopen(b, "r");
    if (!f || !line(f, ncc, sizeof ncc))
    {
        printf("error: %s is missing. Its first line says where SpriNTtoMac's native/ncc.sh is, for example /Users/me/SpriNTtoMac/native/ncc.sh\n", b);
        return 1;
    }
    fclose(f);
    snprintf(b, sizeof b, "%sNATIVE.SH", spide);
    r = nv_path(b, script, sizeof script) != NULL;
    snprintf(b, sizeof b, "%sLIB", spide);
    r = r && nv_path(b, lib, sizeof lib) != NULL;
    snprintf(b, sizeof b, "%s.", project);
    r = r && nv_path(b, own, sizeof own) != NULL && nv_path(program, out, sizeof out) != NULL;
    if (!r)
    {
        puts("error: the project is not in a folder of this computer");
        return 1;
    }
    r = (int)strlen(own);
    if (r > 2 && !strcmp(own + r - 2, "/."))
    {
        own[r - 2] = 0;
    }
    if (asprintf(&cmd, "sh %s %s %s %s %s %s 2>&1", quoted(script), quoted(ncc), quoted(lib), quoted(own), quoted(out), quoted(out)) < 0)
    {
        return 1;
    }
    f = popen(cmd, "r");
    if (!f)
    {
        puts("error: the computer's shell could not be started");
        return 1;
    }
    while (fgets(l, sizeof l, f))
    {
        l[strcspn(l, "\r\n")] = 0;
        tell(l, own);
    }
    r = pclose(f);
    return WIFEXITED(r) ? WEXITSTATUS(r) : 1;
}
