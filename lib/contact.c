/* see contact.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <contact.h>
#include <strex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the number of the one that is meant, from lines such as "12 Ann Smith"; 0: none */
static int which(char *lines)
{
    static char show[1200];
    GRECT at;
    short x, y, b, k;
    char *s = lines, *o = show;
    int i;
    if (!strchr(lines, '\n'))
    {
        return atoi(lines);
    }
    while (*s && o < show + sizeof show - 90)   /* the names alone */
    {
        int n = strcspn(s, "\n"), skip = strcspn(s, " ") + 1, m = n - skip;
        m = m < 0 ? 0 : m > 80 ? 80 : m;
        if (o > show)
        {
            *o++ = '\n';
        }
        memcpy(o, s + skip, m);
        o += m;
        s += n;
        s += *s == '\n';
    }
    *o = 0;
    graf_mkstate(&x, &y, &b, &k);
    wind_rect(0, WF_WORKXYWH, &at);
    at.x = x > at.x + at.w - 200 ? at.x + at.w - 200 : x;
    at.x = at.x < 0 ? 0 : at.x;
    at.y = y > at.y + at.h / 2 ? at.y + at.h / 2 : y;
    at.w = 20 * app_cw;
    at.h = 1;
    i = _popup(&at, show, 0);
    for (s = lines; i > 0; i--)
    {
        s = strchr(s, '\n') + 1;
    }
    return i < 0 ? 0 : atoi(s);
}

char *contact_ask(const char *question, const char *what)
{
    static char name[42];
    char b[120], *found, *a = NULL;
    int rc, n;
    if (!app_ask(question, name, 40) || !*name)
    {
        return NULL;
    }
    sprintf(b, "FIND %s", name);
    graf_mouse(BUSYBEE, NULL);
    rc = strex_ask("FCONTACT", b, &found);
    graf_mouse(ARROW, NULL);
    if (rc)
    {
        app_say(rc < 0 ? "FContact can't be asked. It needs MultiTOS and REXXD of STREX, and has to run or be in the folder of programs." : "FContact did not understand.");
        free(found);
        return NULL;
    }
    if (!found || !*found)
    {
        sprintf(b, "FContact knows nobody with \"%s\".", name);
        app_say(b);
        free(found);
        return NULL;
    }
    n = which(found);
    free(found);
    if (!n)
    {
        return NULL;
    }
    sprintf(b, "%.60s %d", what, n);
    if (strex_ask("FCONTACT", b, &a) || !a || !*a)
    {
        app_say("FContact does not know that.");
        free(a);
        return NULL;
    }
    return a;
}

char *contact_address(void)
{
    return contact_ask("Whose address?", "ADDRESS");
}
