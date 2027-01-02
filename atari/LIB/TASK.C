/* see task.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <task.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
extern char *_basepage;

/* the words of a command line, each with a 0 behind it: what stands between quotes is one. Between two letters \001 even quotes stay */
static char *words(char *o, const char *s)
{
    while (*s)
    {
        int in = 0;
        while (*s == ' ')
        {
            s++;
        }
        if (!*s)
        {
            break;
        }
        for (; *s && (in || *s != ' '); s++)
        {
            if (*s == 1)
            {
                for (s++; *s && *s != 1; s++)
                {
                    *o++ = *s;
                }
                if (!*s)
                {
                    break;
                }
            }
            else if (*s == '"')
            {
                in = !in;
            }
            else
            {
                *o++ = *s;
            }
        }
        *o++ = 0;
    }
    return o;
}

#ifdef __SPRINT64__                             /* SpriNT gives the new program what the stub for the 68030 has; here is only what is added to it */
#define ENVIRONMENT NULL
#else
#define ENVIRONMENT (*(const char **)(_basepage + 0x2c))
#endif

/* our environment, and what is new in it */
static char *surroundings(const char *program, const char *args, const char *more, int argv)
{
    const char *e = ENVIRONMENT, *p;
    long n = 0;
    char *b, *q;
    for (p = e; p && *p; p += strlen(p) + 1)
    {
        n += strlen(p) + 1;
    }
    b = q = malloc(n + strlen(program) + strlen(args) + (more ? strlen(more) : 0) + 20);
    if (!b)
    {
        return NULL;
    }
    for (p = e; p && *p; p += strlen(p) + 1)
    {
        if (!strncmp(p, "ARGV=", 5))
        {
            break;                              /* always the last one */
        }
        strcpy(q, p);
        q += strlen(q) + 1;
    }
    if (more)
    {
        strcpy(q, more);
        q += strlen(q) + 1;
    }
    if (argv)
    {
        strcpy(q, "ARGV=");
        q += 6;
        strcpy(q, program);
        q += strlen(q) + 1;
        q = words(q, args);
    }
    if (q == b)
    {
        *q++ = 0;
    }
    *q = 0;
    return b;
}

int task_start(TASK *t, const char *program, const char *args, const char *more)
{
    static int number;
    char name[24], tail[130], *env = NULL;
    long h, w, r, out, err;
    int n = strlen(args), longer = n > 124 || strchr(args, 1) != NULL;
    memset(t, 0, sizeof *t);
    if (Pgetpid() < 0)
    {
        return 0;
    }
    if ((more || longer) && (env = surroundings(program, args, more, longer)) == NULL)
    {
        return 0;
    }
    number = (number + 1) % 1000;
    sprintf(name, "U:\\PIPE\\T%d.%03d", (int)Pgetpid(), number);
    h = Fcreate(name, 0);
    if (h < 0)
    {
        free(env);
        return 0;
    }
    w = Fopen(name, 1);
    if (w < 0)
    {
        Fclose((int)h);
        free(env);
        return 0;
    }
    tail[0] = longer ? 127 : n;
    memcpy(tail + 1, args, longer ? 124 : n);
    tail[(longer ? 124 : n) + 1] = 0;
    out = Fdup(1);                              /* it gets our output and error channels, for as long as it takes to start it */
    err = Fdup(2);
    Fforce(1, (int)w);
    Fforce(2, (int)w);
    r = Pexec(100, program, tail, env);
    Fforce(1, (int)out);
    Fforce(2, (int)err);
    Fclose((int)out);
    Fclose((int)err);
    Fclose((int)w);
    free(env);
    if (r <= 0)
    {
        Fclose((int)h);
        return 0;
    }
    t->pid = (short)r;
    t->pipe = (short)h;
    Psetpgrp((int)r, (int)r);                   /* so that task_stop reaches what it starts */
    return 1;
}

int task_read(TASK *t, char *buf, int size)
{
    long n = t->pipe ? Finstat(t->pipe) : 0, r;
    *buf = 0;
    if (n > 0 && n < 0x7fff0000)
    {
        n = Fread(t->pipe, n < size - 1 ? n : size - 1, buf);
        if (n > 0)
        {
            buf[n] = 0;
            return (int)n;
        }
    }
    if (t->ended)
    {
        if (t->pipe)
        {
            Fclose(t->pipe);
            t->pipe = 0;
        }
        return -1;
    }
    r = Pwaitpid(t->pid, 1, NULL);
    if (r)                                      /* old MiNTs have the exit code in the low byte, others in the next. It is read once more: it may have printed something just before */
    {
        t->ended = 1;
        t->code = r < 0 ? 0 : r & 255 ? r & 255 : r >> 8 & 255;
    }
    return 0;
}

void task_stop(TASK *t)
{
    if (!t->ended && t->pid > 0)
    {
        if (Pkill(-t->pid, 15) < 0)
        {
            Pkill(t->pid, 15);
        }
    }
}

#ifndef __SPRINT64__                            /* the computer's C library has it */
char *getenv(const char *name)
{
    char *p = *(char **)(_basepage + 0x2c);
    int n = strlen(name);
    for (; p && *p; p += strlen(p) + 1)
    {
        if (!strncmp(p, name, n) && p[n] == '=')
        {
            return p + n + 1;
        }
        if (!strncmp(p, "ARGV=", 5))
        {
            break;
        }
    }
    return NULL;
}
#endif
