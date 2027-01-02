/* see share.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <share.h>
#include <drag.h>
#include <easy.h>
#include <folder.h>
#include <tos.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the clipboard ---- */

static int clip_folder(char *b)
{
    int n;
    char *q;
    *b = 0;
    if (!scrp_read(b) || !*b)                   /* nobody has made one yet */
    {
        sprintf(b, "%c:\\CLIPBRD\\", drive_there(2) ? 'C' : 'A');
        folder_make(b);
        if (!file_is_folder(b))
        {
            return 0;
        }
        scrp_write(b);
    }
    n = strlen(b);
    if (b[n-1] != '\\')                         /* some have the file's name in it */
    {
        q = strrchr(b, '\\');
        if (q && strchr(q, '.'))
        {
            q[1] = 0;
        }
        else
        {
            strcat(b, "\\");
        }
    }
    if (!file_is_folder(b))
    {
        folder_make(b);
    }
    return file_is_folder(b);
}

char *clip_path(const char *kind, char *b)
{
    if (!clip_folder(b))
    {
        *b = 0;
        return b;
    }
    strcat(b, "SCRAP.");
    strcat(b, kind);
    return b;
}

int clip_clear(void)
{
    char b[150];
    DTA d;
    void *old = Fgetdta();
    int n;
    if (!clip_folder(b))
    {
        return 0;
    }
    n = strlen(b);
    strcat(b, "SCRAP.*");
    Fsetdta(&d);
    while (Fsfirst(b, 0) == 0)
    {
        strcpy(b + n, d.d_fname);
        if (Fdelete(b))
        {
            break;
        }
        strcpy(b + n, "SCRAP.*");
    }
    Fsetdta(old);
    return 1;
}

int clip_put(const char *kind, const void *data, long size)
{
    char b[150];
    return *clip_path(kind, b) && file_write(b, data, size);
}

char *clip_get(const char *kind, long *size)
{
    char b[150];
    return *clip_path(kind, b) ? file_read(b, size) : NULL;
}

int clip_has(const char *kind)
{
    char b[150];
    return *clip_path(kind, b) && file_exists(b);
}

/* ---- files that others send ---- */

#define VA_START   0x4711
#define AV_STARTED 0x4738
#define DRAGDROP   63
#ifndef AP_DRAGDROP
#define AP_DRAGDROP DRAGDROP
#endif

extern int (*hook_share)(short *m);
extern int (*hook_out)(int win, int x, int y, int keys, const char *text);
extern int _drop_here(const char *text, const char *kind, int win, int x, int y, int keys);
extern char *_argv[];

static void (*opener)(const char *path);

/* a command line: words, with '...' or "..." around those that have spaces */
static int next_word(const char **p, char *b)
{
    const char *s = *p;
    char q = 0;
    int n = 0;
    while (*s == ' ')
    {
        s++;
    }
    if (!*s)
    {
        return 0;
    }
    if (*s == '\'' || *s == '"')
    {
        q = *s++;
    }
    for (; *s && (q || *s != ' '); s++)
    {
        if (q && *s == q)
        {
            if (s[1] != q)                      /* a double one stands for itself */
            {
                s++;
                break;
            }
            s++;
        }
        if (n < 139)
        {
            b[n++] = *s;
        }
    }
    b[n] = 0;
    *p = s;
    return 1;
}

static int pipe_wait(int h, long n)
{
    int i;
    for (i = 0; i < 80; i++)
    {
        long have = Finstat(h);
        if (have >= n)
        {
            return 1;
        }
        if (have < 0)
        {
            return 0;
        }
        evnt_timer(50);
    }
    return 0;
}

/* somebody drops something on one of our windows */
static void receive(short *m)
{
    static const char like[33] = "ARGS.CSV.TXT.GEM.IMG.WAV\0\0\0\0\0\0\0\0";
    char name[24], head[130], c = 0, *b, *t, word[140];
    const char *p;
    long h, size;
    int len, tries = 8;
    sprintf(name, "U:\\PIPE\\DRAGDROP.%c%c", m[7] >> 8 & 255, m[7] & 255);
    h = Fopen(name, 2);
    if (h < 0)
    {
        return;
    }
    Psignal(13, (void (*)(long))1);             /* it may hang up on us */
    Fwrite(h, 1, &c);
    Fwrite(h, 32, like);
    while (tries-- && pipe_wait(h, 2) && Fread(h, 2, head) == 2)
    {
        len = (head[0] & 255) << 8 | (head[1] & 255);
        if (len < 8 || len > 128 || Fread(h, len, head) != len)
        {
            break;
        }
        head[len] = 0;
        size = (long)(head[4] & 255) << 24 | (long)(head[5] & 255) << 16 | (head[6] & 255) << 8 | (head[7] & 255);
        head[4] = 0;
        for (p = like; *p && memcmp(p, head, 4); p += 4)
        {
        }
        if (!*p || size < 0 || (b = malloc(size + 1)) == NULL)
        {
            c = 2;                              /* another kind, please */
            Fwrite(h, 1, &c);
            continue;
        }
        c = 0;
        Fwrite(h, 1, &c);
        for (len = 0, t = b; t < b + size; t += len)
        {
            len = Fread(h, b + size - t, t);
            if (len <= 0)
            {
                break;
            }
        }
        *t = 0;
        Fclose(h);
        if (!strcmp(head, "ARGS"))              /* a line for each, as from our own windows */
        {
            t = malloc(size + 2);
            if (t)
            {
                *t = 0;
                for (p = b; next_word(&p, word); )
                {
                    if (*t)
                    {
                        strcat(t, "\n");
                    }
                    strcat(t, word);
                }
                free(b);
                b = t;
            }
        }
        if (!_drop_here(b, head, m[3], m[4], m[5], m[6]) && opener && !strcmp(head, "ARGS"))
        {
            for (t = b; *t; t += len)
            {
                len = strcspn(t, "\n");
                if (len < 139)
                {
                    memcpy(word, t, len);
                    word[len] = 0;
                    opener(word);
                }
                len += t[len] != 0;
            }
        }
        free(b);
        return;
    }
    Fclose(h);
}

/* ours are dropped on another program's window. 1: it took them */
static int send(int win, int x, int y, int keys, const char *text)
{
    static char pair[2] = { 'A', 'A' };
    char name[24], like[33], c, *b, *q;
    const char *s;
    short m[8], who = -1, d;
    long h = -1;
    int i, r = 0;
    if (aes_count == 1 || !wind_get(win, 20, &who, &d, &d, &d) || who < 0)
    {
        return 0;
    }
    for (i = 0; i < 26 && h < 0; i++)
    {
        pair[1] = pair[1] == 'Z' ? 'A' : pair[1] + 1;
        sprintf(name, "U:\\PIPE\\DRAGDROP.%c%c", pair[0], pair[1]);
        h = Fcreate(name, 2);
    }
    if (h < 0 || (b = malloc(strlen(text) * 2 + 40)) == NULL)
    {
        return 0;
    }
    Psignal(13, (void (*)(long))1);
    m[0] = AP_DRAGDROP;
    m[1] = aes_info(2);
    m[2] = 0;
    m[3] = win;
    m[4] = x;
    m[5] = y;
    m[6] = keys;
    m[7] = pair[0] << 8 | pair[1];
    if (appl_write(who, 16, m) && pipe_wait(h, 1) && Fread(h, 1, &c) == 1 && !c && pipe_wait(h, 32) && Fread(h, 32, like) == 32)
    {
        q = b + 24;
        for (s = text; *s; )                    /* the paths, in quotes if they need them */
        {
            int n = strcspn(s, "\n"), quoted = memcmp(s, "\"", 1) && strcspn(s, " ") < n;
            if (q > b + 24)
            {
                *q++ = ' ';
            }
            if (quoted)
            {
                *q++ = '\'';
            }
            memcpy(q, s, n);
            q += n;
            if (quoted)
            {
                *q++ = '\'';
            }
            s += n;
            s += *s != 0;
        }
        *q++ = 0;
        memset(b, 0, 24);
        b[1] = 16;                              /* the head: its length, the kind, how much, a name, a file name */
        memcpy(b + 2, "ARGS", 4);
        for (i = 0; i < 4; i++)
        {
            b[6 + i] = (q - (b + 24)) >> (24 - 8 * i);
        }
        strcpy(b + 10, "Files");
        if (Fwrite(h, 18, b) == 18 && pipe_wait(h, 1) && Fread(h, 1, &c) == 1 && !c)
        {
            r = Fwrite(h, q - (b + 24), b + 24) > 0;
        }
    }
    free(b);
    Fclose(h);
    return r;
}

static int message(short *m)
{
    char b[140];
    const char *p;
    if (m[0] == AP_DRAGDROP)
    {
        receive(m);
        return 1;
    }
    if (m[0] == VA_START)
    {
#ifdef __LP64__
        {
            void *nv_ptr(unsigned int a);
            p = nv_ptr((unsigned int)(unsigned short)m[3] << 16 | (unsigned short)m[4]);
        }
#else
        p = *(const char **)(m + 3);
#endif
        if (p && opener)
        {
            while (next_word(&p, b))
            {
                opener(b);
            }
        }
        if (m[1] != aes_info(2))                /* the other one may have its memory back */
        {
            m[0] = AV_STARTED;
            appl_write(m[1], 16, m);
        }
        return 1;
    }
    return m[0] == AV_STARTED;
}

void share_listen(void (*open)(const char *path))
{
    hook_share = message;
    hook_out = send;
    opener = open;
}

void share_files(void (*open)(const char *path))
{
    char b[140];
    const char *a;
    int i;
    share_listen(open);
    for (i = 1; (a = _argv[i]) != NULL; i++)
    {
        if (strlen(a) < 139 && *a)
        {
            strcpy(b, a);
            open(b);
        }
    }
}

int share_running(const char *program)
{
    char n[10];
    const char *s = file_name(program);
    int i;
    if (aes_count == 1)
    {
        return -1;
    }
    for (i = 0; i < 8; i++)
    {
        n[i] = *s && *s != '.' ? toupper(*s++) : ' ';
    }
    n[8] = 0;
    return appl_find(n);
}

int share_open(const char *program, const char *file)
{
    static char *given;                         /* memory that the other one may read: for the last eight */
    static int turn;
    char p[140], b[150];
    short m[8];
    int id = share_running(program);
    sprintf(b, strchr(file, ' ') ? "\"%.140s\"" : "%.140s", file);
    if (id >= 0)
    {
        if (!given)
        {
            given = (char *)Mxalloc(8 * 160, 0x20);
            if ((long)given <= 0)
            {
                given = malloc(8 * 160);
            }
        }
        if (given)
        {
            char *g = given + (turn++ & 7) * 160;
            strcpy(g, b);
            memset(m, 0, sizeof m);
            m[0] = VA_START;
            m[1] = aes_info(2);
#ifdef __LP64__
            {
                unsigned int nv_addr(const void *p);            /* where it is for the others */
                m[3] = nv_addr(g) >> 16;
                m[4] = nv_addr(g);
            }
#else
            *(char **)(m + 3) = g;
#endif
            return appl_write(id, 16, m) != 0;
        }
    }
    if (strchr(program, '\\'))
    {
        strcpy(p, program);
    }
    else
    {
        /* SpriNT can be in a folder of its own: then it says so */
        const char *in = getenv("SPRINTDIR");
        char apps[60];

        sprintf(apps, "%.48s\\APPS", in ? in : "C:");
        sprintf(p, "%.90s\\%s\\%s.PRG", setting_text("apps", apps), program, program);
    }
    return file_exists(p) && program_run(p, b);
}

#define SH_WDRAW 72
void share_changed(const char *path)
{
    short m[8];
    int id;
    if (aes_count == 1)
    {
        return;
    }
    memset(m, 0, sizeof m);
    m[0] = SH_WDRAW;
    m[1] = aes_info(2);
    m[3] = path[0] && path[1] == ':' ? toupper(path[0]) - 'A' : -1;
    appl_write(0, 16, m);
    id = share_running("FDESK");
    if (id > 0 && id != aes_info(2))
    {
        appl_write(id, 16, m);
    }
}
