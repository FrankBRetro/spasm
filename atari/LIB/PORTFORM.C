/* See portform.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <string.h>

void _form_message(short *m);

int (*portform_own)(short window);

/* path: a folder with a mask behind it, as the AES wants it */
short portform_fsel(char *path, char *name, short *button, const char *title)
{
    char p[260], mask[40], *q = strrchr(path, '\\');
    mask[0] = 0;
    p[0] = 0;
    if (q)
    {
        strncat(mask, q + 1, 39);
        strncat(p, path, q + 1 - path);
    }
    strncat(p, name, 128);
    *button = file_pick(p, title, mask);
    if (*button)
    {
        q = strrchr(p, '\\');
        strcpy(name, q ? q + 1 : p);
        if (q)
        {
            q[1] = 0;
            strcpy(path, p);
            strcat(path, mask);
        }
    }
    return 1;
}

int _app_take(int flags, short *msg, short *x, short *y, short *b, short *ks, short *key, short *n);
short portform_evnt_multi(int flags, int clicks, int mask, int state, int m1, int x1, int y1, int w1, int h1, int m2, int x2, int y2, int w2, int h2, short *msg, unsigned long ms, short *mx, short *my, short *mb, short *ks, short *key, short *br)
{
    GRECT a, b;
    int e;
    a.x = x1;
    a.y = y1;
    a.w = w1;
    a.h = h1;
    b.x = x2;
    b.y = y2;
    b.w = w2;
    b.h = h2;
    e = _app_take(flags, msg, mx, my, mb, ks, key, br);
    if (!e)
    {
        e = evnt_multi(flags, clicks, mask, state, m1, &a, m2, &b, msg, ms, mx, my, mb, ks, key, br);
    }
    if (e & MU_MESAG)
    {
        if (hook_first && hook_first(msg))
        {
            msg[0] = 0;
        }
        else if (msg[0] == AP_TERM || msg[0] == MN_SELECTED || (msg[0] >= WM_REDRAW && msg[0] < AC_OPEN && !(portform_own && portform_own(msg[3]))))
        {
            _form_message(msg);
            if (msg[0] != AP_TERM)
            {
                msg[0] = 0;
            }
        }
    }
    return e;
}
