/* The STREX kit's calls (rexxst.h, rxsdk.c) on top of strex.c, for old sources with a port: their files call these without a change, and rxsdk.c is left out.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <strex.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *s; long len; void *ticket; } RxsResult;
typedef long (*RxsHandler)(void *user, char *cmd, RxsResult *res);

static RxsHandler handler;
static void *owner;

static long command(char *cmd, char *arg)
{
    RxsResult r;
    char *line = malloc(strlen(cmd) + strlen(arg) + 2);
    long rc;
    if (!line)
    {
        return strex_fail("There is not enough memory.");
    }
    strcpy(line, cmd);
    if (*arg)
    {
        strcat(line, " ");
        strcat(line, arg);
    }
    memset(&r, 0, sizeof r);
    rc = handler(owner, line, &r);
    free(line);
    return rc;
}

void *rxs_open(const char *base, short id, RxsHandler fn, void *user)
{
    (void)id;
    handler = fn;
    owner = user;
    return strex_open(base, command) ? (void *)&handler : NULL;
}

void rxs_close(void *p)                         /* strex.c does it when the program ends */
{
    (void)p;
}

const char *rxs_name(void *p)
{
    return p ? strex_name() : "";
}

int rxs_available(void)
{
    return aes_count != 1;
}

int rxs_set_result(RxsResult *r, const char *s, long len)
{
    (void)r;
    if (len >= 0 && s[len])
    {
        char *t = malloc(len + 1);
        if (!t)
        {
            return 0;
        }
        memcpy(t, s, len);
        t[len] = 0;
        strex_result(t);
        free(t);
        return 1;
    }
    strex_result(s);
    return 1;
}

void *rxs_defer(RxsResult *r)
{
    return r->ticket = strex_hold();
}

int rxs_reply(void *p, void *ticket, long rc, const char *result, long len)
{
    (void)p;
    (void)len;
    if (!ticket)
    {
        return 0;
    }
    strex_answer(ticket, rc, result);
    return 1;
}

int rxs_message(void *p, short *m)              /* it has seen them already */
{
    (void)p;
    (void)m;
    return 0;
}

int rxs_message_later(void *p, short *m)
{
    (void)p;
    (void)m;
    return 0;
}

int rxs_pending(void *p)
{
    (void)p;
    return 0;
}

void rxs_idle(void *p)
{
    (void)p;
}
