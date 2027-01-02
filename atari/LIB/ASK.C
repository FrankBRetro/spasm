/* Asking other programs through their STREX ports: strex_ask in strex.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <strex.h>
#include <share.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>

enum { LOOKUP = 0x525c, PORT, COMMAND, REPLY, FREE };
typedef struct
{
    long magic;
    short version, flags, client, pad;
    long rc;
    char *result;
    long reslen, cmdlen;
    char cmd[2];
} MSG;

static short kept[8][8];                        /* messages that must not be dealt with now, such as menu entries */
static int nkept, asking;

/* waits for one of our two messages; windows are redrawn meanwhile. 0: nothing came */
static int wait_for(int type, short *m, int tenths)
{
    short d;
    while (tenths > 0)
    {
        int e = evnt_multi(MU_MESAG | MU_TIMER, 0, 0, 0, 0, NULL, 0, NULL, m, 100, &d, &d, &d, &d, &d, &d);
        if (!(e & MU_MESAG))
        {
            tenths--;
        }
        else if (m[0] == type)
        {
            return 1;
        }
        else if (m[0] == WM_REDRAW)
        {
            _form_message(m);
        }
        else if (nkept < 8)
        {
            memcpy(kept[nkept++], m, 16);
        }
    }
    return 0;
}

/* the program that has this port, or -1 */
static int who(const char *port)
{
    short m[8];
    char b[10];
    int i, rexxd = appl_find("REXXD   ");
    if (rexxd < 0)
    {
        return -1;
    }
    memset(m, 0, sizeof m);
    m[0] = LOOKUP;
    m[1] = aes_info(2);
    strncpy(b, port, 10);
    for (i = 0; i < 5; i++)
    {
        m[3 + i] = b[2 * i] << 8 | (b[2 * i + 1] & 255);
    }
    appl_write(rexxd, 16, m);
    return wait_for(PORT, m, 20) ? m[3] : -1;
}

#ifdef __LP64__                                 /* a program in the Mac's own code: the message lies in the system's memory as an Atari has it */
#include <sprint64.h>
static int ask(int to, const char *command, char **result)
{
    long n = strlen(command), rc, k;
    char *q = Mxalloc(30 + n, 0x23), *r;
    short m[8];
    if (!q)
    {
        return -1;
    }
    memset(q, 0, 30 + n);
    nv_set_long(q, 0x5258534D);
    nv_set_word(q + 4, 1);
    nv_set_word(q + 6, 1);
    nv_set_word(q + 8, aes_info(2));
    nv_set_long(q + 24, n);
    strcpy(q + 28, command);
    memset(m, 0, sizeof m);
    m[0] = COMMAND;
    m[1] = aes_info(2);
    m[3] = nv_addr(q) >> 16;
    m[4] = nv_addr(q);
    if (!appl_write(to, 16, m) || !wait_for(REPLY, m, 100))
    {
        return -1;
    }
    rc = nv_long(q + 12);
    r = nv_ptr(nv_long(q + 16));
    k = nv_long(q + 20);
    if (r)
    {
        if (result && (*result = malloc(k + 1)) != NULL)
        {
            memcpy(*result, r, k);
            (*result)[k] = 0;
        }
        memset(m, 0, sizeof m);
        m[0] = FREE;
        m[1] = aes_info(2);
        m[3] = nv_addr(r) >> 16;
        m[4] = nv_addr(r);
        appl_write(to, 16, m);
    }
    Mfree(q);
    return (int)rc;
}
#else
static int ask(int to, const char *command, char **result)
{
    long n = strlen(command), rc;
    MSG *q = Mxalloc(sizeof *q + n, 0x23);      /* the other program can read and write it */
    short m[8];
    if ((long)q == -32)
    {
        q = Malloc(sizeof *q + n);
    }
    if ((long)q <= 0)
    {
        return -1;
    }
    memset(q, 0, sizeof *q);
    q->magic = 0x5258534DL;
    q->version = 1;
    q->flags = 1;
    q->client = aes_info(2);
    q->cmdlen = n;
    strcpy(q->cmd, command);
    memset(m, 0, sizeof m);
    m[0] = COMMAND;
    m[1] = q->client;
    m[3] = (unsigned long)q >> 16;
    m[4] = (unsigned long)q;
    if (!appl_write(to, 16, m) || !wait_for(REPLY, m, 100))
    {
        return -1;                              /* the memory stays: perhaps it still answers */
    }
    rc = q->rc;
    if (q->result)
    {
        if (result && (*result = malloc(q->reslen + 1)) != NULL)
        {
            memcpy(*result, q->result, q->reslen);
            (*result)[q->reslen] = 0;
        }
        memset(m, 0, sizeof m);
        m[0] = FREE;
        m[1] = q->client;
        m[3] = (unsigned long)q->result >> 16;
        m[4] = (unsigned long)q->result;
        appl_write(to, 16, m);
    }
    Mfree(q);
    return (int)rc;
}
#endif

int strex_ask(const char *program, const char *command, char **result)
{
    char port[12];
    int i, to, rc = -1;
    if (result)
    {
        *result = NULL;
    }
    if (asking || aes_count == 1 || appl_find("REXXD   ") < 0)
    {
        return -1;
    }
    asking = 1;
    strncpy(port, program, 9);
    port[9] = 0;
    if (!strchr(port, '.'))
    {
        strcat(port, ".1");
    }
    to = who(port);
    if (to < 0 && !strchr(program, '.') && share_running(program) < 0 && share_open(program, ""))
    {
        for (i = 0; i < 30 && to < 0; i++)      /* it takes a while to start */
        {
            short m[8];
            wait_for(-1, m, 5);
            to = who(port);
        }
    }
    if (to >= 0)
    {
        rc = ask(to, command, result);
    }
    asking = 0;
    while (nkept)                               /* back to the queue */
    {
        appl_write(aes_info(2), 16, kept[--nkept]);
    }
    return rc;
}
