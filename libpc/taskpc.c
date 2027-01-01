/* The environment; and programs in the background, which DOS does not have. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE. */
#include <task.h>
#include <string.h>
#include <stdlib.h>
#include "dospc.h"
int task_start(TASK *t, const char *program, const char *args, const char *more)
{
    (void)program;
    (void)args;
    (void)more;
    memset(t, 0, sizeof *t);
    return 0;
}
int task_read(TASK *t, char *b, int size)
{
    (void)t;
    (void)b;
    (void)size;
    return -1;
}
void task_stop(TASK *t)
{
    (void)t;
}
char *getenv(const char *name)                  /* from the program's environment; the answer is good until the next call */
{
    static char b[260];
    unsigned short seg = 0;
    long at;
    int n = 0, k = strlen(name);
    char c;
    _dos_get(_psp * 16 + 0x2c, &seg, 2);
    for (at = seg * 16L; seg; )
    {
        for (n = 0; _dos_get(at++, &c, 1), c; )
        {
            if (n < 259)
            {
                b[n++] = c;
            }
        }
        b[n] = 0;
        if (!n)
        {
            break;
        }
        if (!strncmp(b, name, k) && b[k] == '=')
        {
            return b + k + 1;
        }
    }
    return NULL;
}
