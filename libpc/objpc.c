/* Objects for PC GEM: drawing, finding and editing them, as the AES of an Atari does it, with the VDI.
 * So their trees and the routines that draw parts of them can be anywhere. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE. */
#include <stdint.h>
#include <gem.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
static int vh, cw, ch, colours;                 /* a workstation of its own: the program's stays as it was set */
static short pts[260], nums[140];
static void v(int op, int sub, int np, int ni)
{
    vdi_call(vh, op, sub, pts, np, nums, ni, NULL, 0, NULL, 0);
}
static void v1(int op, int n)
{
    nums[0] = n;
    v(op, 0, 0, 1);
}
static void station(void)
{
    short out[57], a, b, c, d;
    int i, h;
    if (vh)
    {
        return;
    }
    h = graf_handle(&a, &b, &c, &d);
    cw = a;
    ch = b;
    for (i = 0; i < 10; i++)
    {
        nums[i] = 1;
    }
    nums[10] = 2;
    vh = vdi_call(h, 100, 0, NULL, 0, nums, 11, NULL, 0, out, 45);
    colours = out[13];
    nums[0] = 0;
    nums[1] = 5;                                /* letters hang from their upper edge */
    v(39, 0, 0, 2);
    v1(104, 0);
}
static void rect(int x, int y, int w, int h)
{
    pts[0] = x;
    pts[1] = y;
    pts[2] = x + w - 1;
    pts[3] = y + h - 1;
}
static void fill(int x, int y, int w, int h, int pattern, int color, int mode)  /* pattern 0 white to 7 solid */
{
    if (w <= 0 || h <= 0)
    {
        return;
    }
    v1(32, mode);
    v1(23, pattern == 0 ? 0 : pattern == 7 ? 1 : 2);
    v1(24, pattern);
    v1(25, color);
    rect(x, y, w, h);
    v(114, 0, 2, 0);
}
static void frame(int x, int y, int w, int h, int thick, int color)     /* thick: as in an object, outside if it is negative */
{
    int i, n = thick < 0 ? -thick : thick;
    if (!thick)
    {
        return;
    }
    if (thick < 0)
    {
        x -= n;
        y -= n;
        w += 2 * n;
        h += 2 * n;
    }
    (void)i;
    fill(x, y, w, n, 7, color, 1);
    fill(x, y + h - n, w, n, 7, color, 1);
    fill(x, y + n, n, h - 2 * n, 7, color, 1);
    fill(x + w - n, y + n, n, h - 2 * n, 7, color, 1);
}
static void text(int x, int y, const char *s, int n, int color, int mode, int small, int grey)
{
    int i;
    if (n > 128)
    {
        n = 128;
    }
    for (i = 0; i < n && s[i]; i++)
    {
        nums[i] = (unsigned char)s[i];
    }
    if (!i)
    {
        return;
    }
    n = i;
    pts[0] = x;
    pts[1] = y;
    {
        short keep0 = nums[0], k[1];
        k[0] = mode;
        vdi_call(vh, 32, 0, NULL, 0, k, 1, NULL, 0, NULL, 0);
        k[0] = color;
        vdi_call(vh, 22, 0, NULL, 0, k, 1, NULL, 0, NULL, 0);
        k[0] = grey ? 2 : 0;
        vdi_call(vh, 106, 0, NULL, 0, k, 1, NULL, 0, NULL, 0);
        nums[0] = keep0;
    }
    (void)small;
    v(8, 0, 1, n);
}
static void clip_to(const GRECT *c)
{
    nums[0] = c != NULL;
    if (c)
    {
        rect(c->x, c->y, c->w, c->h);
    }
    v(129, 0, 2, 1);
}
/* the line that an editable text shows: the letters in the places that the template has for them */
static int shown(const TEDINFO *t, char *b)
{
    const char *m = t->te_ptmplt, *s = t->te_ptext;
    int n = 0;
    if (*s == '@')
    {
        s = "";
    }
    for (; *m && n < 128; m++)
    {
        b[n++] = *m == '_' && *s ? *s++ : *m;
    }
    b[n] = 0;
    return n;
}
static int slot(const TEDINFO *t, int idx)      /* in which place of the template letter idx is */
{
    const char *m = t->te_ptmplt;
    int i, last = 0;
    for (i = 0; m[i]; i++)
    {
        if (m[i] == '_')
        {
            if (!idx--)
            {
                return i;
            }
            last = i + 1;
        }
    }
    return last;
}
static int text_at(const OBJECT *o, int len, int x)     /* where it begins, as its justification says */
{
    const TEDINFO *t = (const TEDINFO *)o->ob_spec;
    return t->te_just == 1 ? x + o->ob_width - len * cw : t->te_just == 2 ? x + (o->ob_width - len * cw) / 2 : x;
}
static void one(OBJECT *t, int i, int x, int y)
{
    OBJECT *o = &t[i];
    int type = o->ob_type & 255, w = o->ob_width, h = o->ob_height, state = o->ob_state, thick = 0, edge = 1, on = state & OS_SELECTED, grey = state & OS_DISABLED;
    intptr_t spec = o->ob_spec;
    char b[132];
    const char *s = NULL;
    int n = 0, tx = x, ty = y, ink = 1, mode = 2;
    switch (type)
    {
    case G_BOX:
    case G_IBOX:
    case G_BOXCHAR:
        thick = (signed char)(spec >> 16);
        edge = spec >> 12 & 15;
        ink = spec >> 8 & 15;
        if (type != G_IBOX)
        {
            int p = spec >> 4 & 7;
            fill(x, y, w, h, p, spec & 15, 1);
        }
        if (type == G_BOXCHAR)
        {
            b[0] = spec >> 24;
            b[1] = 0;
            s = b;
            n = 1;
            tx = x + (w - cw) / 2;
        }
        break;
    case G_TEXT:
    case G_BOXTEXT:
    case G_FTEXT:
    case G_FBOXTEXT:
    {
        const TEDINFO *e = (const TEDINFO *)spec;
        ink = e->te_color >> 8 & 15;
        edge = e->te_color >> 12 & 15;
        if (type == G_BOXTEXT || type == G_FBOXTEXT)
        {
            thick = e->te_thickness;
            fill(x, y, w, h, e->te_color >> 4 & 7, e->te_color & 15, 1);
        }
        else
        {
            mode = e->te_color & 0x80 ? 1 : 2;
        }
        if (type == G_TEXT || type == G_BOXTEXT)
        {
            s = e->te_ptext;
            n = strlen(s);
        }
        else
        {
            n = shown(e, b);
            s = b;
        }
        tx = text_at(o, n, x);
        break;
    }
    case G_BUTTON:
        s = (const char *)spec;
        n = strlen(s);
        thick = -1 - (o->ob_flags & OF_EXIT ? 1 : 0) - (o->ob_flags & OF_DEFAULT ? 1 : 0);
        fill(x, y, w, h, 0, 0, 1);
        tx = x + (w - n * cw) / 2;
        break;
    case G_STRING:
    case G_TITLE:
        s = (const char *)spec;
        n = strlen(s);
        break;
    case G_IMAGE:
    {
        const short *k = (const short *)spec;   /* BITBLK: data, width in bytes, lines, x, y, colour */
        MFDB from, to;
        short p[8], c[2];
        memset(&from, 0, sizeof from);
        memset(&to, 0, sizeof to);
        from.fd_addr = *(void **)k;
        from.fd_wdwidth = k[2] / 2;
        from.fd_w = k[2] * 8;
        from.fd_h = k[3];
        from.fd_nplanes = 1;
        p[0] = p[1] = 0;
        p[2] = from.fd_w - 1;
        p[3] = from.fd_h - 1;
        p[4] = x;
        p[5] = y;
        p[6] = x + p[2];
        p[7] = y + p[3];
        c[0] = k[6];
        c[1] = 0;
        vrt_cpyfm(vh, 2, p, &from, &to, c);
        break;
    }
    case G_USERDEF:
    {
        struct
        {
            OBJECT *tree;
            short ob, before, now, x, y, w, h, cx, cy, cw, ch;
            intptr_t parm;
        } q;
        struct
        {
            int (*code)(void *);
            intptr_t parm;
        } *u = (void *)spec;
        q.tree = t;
        q.ob = i;
        q.before = q.now = state;
        q.x = x;
        q.y = y;
        q.w = w;
        q.h = h;
        q.cx = q.cy = 0;
        q.cw = q.ch = 32767;
        q.parm = u->parm;
        state = u->code(&q);
        on = state & OS_SELECTED;
        break;
    }
    }
    if (s && n)
    {
        ty = y + (h - ch) / 2;
        text(tx, ty, s, n, ink, mode, 0, grey && colours > 1);
    }
    frame(x, y, w, h, thick, edge);
    if (state & OS_OUTLINED)
    {
        frame(x, y, w, h, -3, 0);
        fill(x - 3, y - 3, w + 6, 1, 7, 1, 1);
        fill(x - 3, y + h + 2, w + 6, 1, 7, 1, 1);
        fill(x - 3, y - 3, 1, h + 6, 7, 1, 1);
        fill(x + w + 2, y - 3, 1, h + 6, 7, 1, 1);
    }
    if (state & OS_SHADOWED)
    {
        int k = thick < 0 ? -2 * thick : thick ? 2 * thick : 2, e = thick < 0 ? -thick : 0;
        fill(x + k, y + h + e, w + e, k, 7, 1, 1);
        fill(x + w + e, y + k, k, h + e, 7, 1, 1);
    }
    if (state & OS_CHECKED)
    {
        text(x + 2, y, "\010", 1, 1, 2, 0, 0);
    }
    if (state & OS_CROSSED)
    {
        v1(32, 2);
        v1(17, 1);
        pts[0] = x;
        pts[1] = y;
        pts[2] = x + w - 1;
        pts[3] = y + h - 1;
        v(6, 0, 2, 0);
        pts[1] = y + h - 1;
        pts[3] = y;
        v(6, 0, 2, 0);
    }
    if (on)
    {
        int k = thick > 0 ? thick : 0;
        fill(x + k, y + k, w - 2 * k, h - 2 * k, 7, 1, 3);
    }
}
static void tree(OBJECT *t, int i, int depth, int x, int y, const GRECT *clip)
{
    int k;
    OBJECT *o = &t[i];
    if (o->ob_flags & OF_HIDETREE)
    {
        return;
    }
    x += o->ob_x;
    y += o->ob_y;
    if (!clip || (x - 6 < clip->x + clip->w && y - 6 < clip->y + clip->h && x + o->ob_width + 6 > clip->x && y + o->ob_height + 6 > clip->y))
    {
        one(t, i, x, y);
    }
    if (depth > 0)
    {
        for (k = o->ob_head; k >= 0 && k != i; k = t[k].ob_next)
        {
            tree(t, k, depth - 1, x, y, clip);
        }
    }
}
static void above(OBJECT *t, int i, int *x, int *y)     /* where its parent is */
{
    short a, b;
    objc_offset(t, i, &a, &b);
    *x = a - t[i].ob_x;
    *y = b - t[i].ob_y;
}
static void draw(OBJECT *t, int i, int depth, const GRECT *clip)
{
    int x, y;
    station();
    above(t, i, &x, &y);
    clip_to(clip);
    tree(t, i, depth, x, y, clip);
}
static int find(OBJECT *t, int i, int depth, int mx, int my, int x, int y)
{
    OBJECT *o = &t[i];
    int k, r, best;
    x += o->ob_x;
    y += o->ob_y;
    if (o->ob_flags & OF_HIDETREE || mx < x || my < y || mx >= x + o->ob_width || my >= y + o->ob_height)
    {
        return -1;
    }
    best = i;
    if (depth > 0)
    {
        for (k = o->ob_head; k >= 0 && k != i; k = t[k].ob_next)
        {
            r = find(t, k, depth - 1, mx, my, x, y);
            best = r >= 0 ? r : best;
        }
    }
    return best;
}

/* ---- a text that is typed ---- */
static void cursor(OBJECT *t, int ob, int idx)
{
    TEDINFO *e = (TEDINFO *)t[ob].ob_spec;
    short x, y;
    char b[132];
    int n = shown(e, b);
    objc_offset(t, ob, &x, &y);
    x = text_at(&t[ob], n, x) + slot(e, idx) * cw;
    y += (t[ob].ob_height - ch) / 2;
    station();
    clip_to(NULL);
    fill(x, y - 2, 1, ch + 4, 7, 1, 3);
}
static void redraw(OBJECT *t, int ob)           /* the letters only */
{
    TEDINFO *e = (TEDINFO *)t[ob].ob_spec;
    short x, y;
    char b[132];
    int n = shown(e, b);
    objc_offset(t, ob, &x, &y);
    station();
    clip_to(NULL);
    text(text_at(&t[ob], n, x), y + (t[ob].ob_height - ch) / 2, b, n, e->te_color >> 8 & 15, 1, 0, 0);
}
static int fits(TEDINFO *e, int idx, int *c)    /* may this letter be there? */
{
    const char *m = e->te_pvalid;
    int k = m && *m ? m[idx < (int)strlen(m) ? idx : (int)strlen(m) - 1] : 'X', a = *c;
    if (a < ' ')
    {
        return 0;
    }
    switch (k)
    {
    case '9':
        return isdigit(a);
    case 'A':
        *c = toupper(a);
        return isalpha(a) || a == ' ';
    case 'a':
        return isalpha(a) || a == ' ';
    case 'N':
        *c = toupper(a);
        return isalnum(a) || a == ' ';
    case 'n':
        return isalnum(a) || a == ' ';
    case 'F':
    case 'f':
    case 'P':
    case 'p':
        *c = toupper(a);
        return a > ' ';
    }
    return 1;
}
static int edit(OBJECT *t, int ob, int key, short *idx, int what)
{
    TEDINFO *e = (TEDINFO *)t[ob].ob_spec;
    char *s = e->te_ptext;
    int n, i = *idx, c = key & 255, places = 0;
    const char *m;
    if (*s == '@')
    {
        *s = 0;
    }
    n = strlen(s);
    if (what == ED_INIT)
    {
        *idx = n;
        cursor(t, ob, n);
        return 1;
    }
    if (what == ED_END)
    {
        cursor(t, ob, i);
        return 1;
    }
    if (what != ED_CHAR)
    {
        return 1;
    }
    for (m = e->te_ptmplt; *m; m++)
    {
        places += *m == '_';
    }
    if (places > e->te_txtlen - 1)
    {
        places = e->te_txtlen - 1;
    }
    cursor(t, ob, i);
    i = i > n ? n : i;
    if ((key & 0xff00) == 0x4b00 && (!c || c == 0xe0))
    {
        i -= i > 0;
    }
    else if ((key & 0xff00) == 0x4d00 && (!c || c == 0xe0))
    {
        i += i < n;
    }
    else if ((key & 0xff00) == 0x4700 && (!c || c == 0xe0))
    {
        i = 0;
    }
    else if ((key & 0xff00) == 0x4f00 && (!c || c == 0xe0))
    {
        i = n;
    }
    else
    {
        if (c == 27)
        {
            *s = 0;
            i = 0;
        }
        else if (c == 8)
        {
            if (i > 0)
            {
                i--;
                memmove(s + i, s + i + 1, n - i);
            }
        }
        else if (c == 127 || (key & 0xff00) == 0x5300)
        {
            if (i < n)
            {
                memmove(s + i, s + i + 1, n - i);
            }
        }
        else if (c >= ' ' && places > 0)
        {
            if (fits(e, i, &c) && i < places)
            {
                memmove(s + i + 1, s + i, n - i + 1);
                s[i++] = c;
                s[places] = 0;
            }
            else
            {
                const char *q = strchr(e->te_ptmplt, c);        /* a letter of the template: on to behind it */
                int k = 0;
                if (q && c != '_' && c != ' ')
                {
                    for (m = e->te_ptmplt; m < q; m++)
                    {
                        k += *m == '_';
                    }
                    if (k > i)
                    {
                        while (i < k)
                        {
                            s[i++] = ' ';
                        }
                        s[i] = 0;
                    }
                }
            }
        }
        redraw(t, ob);
    }
    *idx = i;
    cursor(t, ob, i);
    return 1;
}
/* ---- a dialog without the library's forms ---- */
static int editable(OBJECT *t, int from, int step)      /* the next one; 0: there is none */
{
    int n, i;
    for (n = 0; !(t[n].ob_flags & OF_LASTOB); n++)
    {
    }
    for (i = from + step; i >= 0 && i <= n; i += step)
    {
        if (t[i].ob_flags & OF_EDITABLE && !(t[i].ob_flags & OF_HIDETREE) && !(t[i].ob_state & OS_DISABLED))
        {
            return i;
        }
    }
    return step > 0 && from >= 0 ? editable(t, -1, 1) : 0;
}
static void change(OBJECT *t, int ob, int state, int show)
{
    if (t[ob].ob_state == state)
    {
        return;
    }
    t[ob].ob_state = state;
    if (show)
    {
        draw(t, ob, 8, NULL);
    }
}
static int parent(OBJECT *t, int o)
{
    int up;
    for (up = t[o].ob_next; up > 0 && t[up].ob_tail != o; up = t[o].ob_next)
    {
        o = up;
    }
    return up;
}
static int button(OBJECT *t, int ob, int clicks, short *next)   /* as form_button: 0 ends the dialog */
{
    OBJECT *o = &t[ob];
    int f = o->ob_flags;
    *next = 0;
    if (o->ob_state & OS_DISABLED)
    {
        return 1;
    }
    if (f & OF_TOUCHEXIT)
    {
        *next = ob | (clicks > 1 ? 0x8000 : 0);
        return 0;
    }
    if (f & OF_SELECTABLE)
    {
        if (f & OF_RBUTTON)
        {
            int p = parent(t, ob), k;
            for (k = t[p].ob_head; k >= 0 && k != p; k = t[k].ob_next)
            {
                if (k != ob && t[k].ob_flags & OF_RBUTTON)
                {
                    change(t, k, t[k].ob_state & ~OS_SELECTED, 1);
                }
            }
            change(t, ob, o->ob_state | OS_SELECTED, 1);
        }
        else
        {
            change(t, ob, o->ob_state ^ OS_SELECTED, 1);
        }
        if (f & OF_EXIT)
        {
            *next = ob;
            return 0;
        }
    }
    *next = f & OF_EDITABLE ? ob : 0;
    return 1;
}
static int keybd(OBJECT *t, int ob, int key, short *next, short *left)
{
    int c = key & 255, i;
    *next = ob;
    *left = key;
    if (c == 13)
    {
        for (i = 0; ; i++)
        {
            if (t[i].ob_flags & OF_DEFAULT)
            {
                change(t, i, t[i].ob_state | OS_SELECTED, 1);
                *next = i;
                return 0;
            }
            if (t[i].ob_flags & OF_LASTOB)
            {
                break;
            }
        }
        *left = 0;
    }
    else if (c == 9 || (key & 0xff00) == 0x5000 || (key & 0xff00) == 0x4800)
    {
        *next = editable(t, ob, (key & 0xff00) == 0x4800 || (key & 0xff00) == 0x0f00 && !c ? -1 : 1);
        *next = *next ? *next : ob;
        *left = 0;
    }
    return 1;
}
static int dialog(OBJECT *t, int ob)
{
    short idx = 0, next, left, mx, my, mb, ks, key, br, msg[8];
    int at = 0, go = 1;
    if (!ob)
    {
        ob = editable(t, -1, 1);
    }
    wind_update(BEG_UPDATE);
    wind_update(BEG_MCTRL);
    next = ob;
    while (go)
    {
        int e;
        if (next != at)
        {
            if (at)
            {
                edit(t, at, 0, &idx, ED_END);
            }
            at = next;
            if (at)
            {
                edit(t, at, 0, &idx, ED_INIT);
            }
        }
        e = evnt_multi(MU_KEYBD | MU_BUTTON, 2, 1, 1, 0, NULL, 0, NULL, msg, 0, &mx, &my, &mb, &ks, &key, &br);
        if (e & MU_KEYBD)
        {
            go = keybd(t, at, key, &next, &left);
            if (go && left && at)
            {
                edit(t, at, left, &idx, ED_CHAR);
            }
        }
        if (e & MU_BUTTON)
        {
            short n;
            ob = find(t, 0, 8, mx, my, 0, 0);
            if (ob < 0)
            {
                continue;
            }
            go = button(t, ob, br, &n);
            if (!go || n)
            {
                next = n;
            }
            if (go)
            {
                evnt_button(1, 1, 0, &mx, &my, &mb, &ks);
            }
        }
    }
    if (at)
    {
        edit(t, at, 0, &idx, ED_END);
    }
    wind_update(END_MCTRL);
    wind_update(END_UPDATE);
    return next;
}
int _obj_aes(int op, short *in, short *out, void **addr)
{
    OBJECT *t = addr[0];
    GRECT c;
    switch (op)
    {
    case 42:
        memcpy(&c, in + 2, 8);
        draw(t, in[0], in[1], &c);
        out[0] = 1;
        return 1;
    case 43:
    {
        int x = 0, y = 0;
        if (in[0])
        {
            above(t, in[0], &x, &y);
        }
        out[0] = find(t, in[0], in[1], in[2], in[3], x, y);
        return 1;
    }
    case 46:
    {
        short idx = in[2];
        out[0] = edit(t, in[0], in[1], &idx, in[3]);
        out[1] = idx;
        return 1;
    }
    case 47:
        memcpy(&c, in + 2, 8);
        if (t[in[0]].ob_state != in[6])
        {
            t[in[0]].ob_state = in[6];
            if (in[7])
            {
                draw(t, in[0], 8, &c);
            }
        }
        out[0] = 1;
        return 1;
    case 50:
        out[0] = dialog(t, in[0]);
        return 1;
    case 54:                                    /* in the middle of the screen, on a column of letters */
    {
        GRECT d;
        int b = t->ob_state & OS_OUTLINED ? 3 : 0;
        wind_rect(0, WF_WORKXYWH, &d);
        t->ob_x = (d.x + (d.w - t->ob_width) / 2) & ~7;
        t->ob_y = d.y + (d.h - t->ob_height) / 2;
        out[0] = 1;
        out[1] = t->ob_x - b;
        out[2] = t->ob_y - b;
        out[3] = t->ob_width + 2 * b;
        out[4] = t->ob_height + 2 * b;
        return 1;
    }
    case 55:
        out[0] = keybd(t, in[0], in[1], &out[1], &out[2]);
        return 1;
    case 56:
        out[0] = button(t, in[0], in[1], &out[1]);
        return 1;
    case 114:                                   /* letters to pixels */
    {
        short a, b, d, e, *p = &t[in[0]].ob_x;
        int i;
        graf_handle(&a, &b, &d, &e);
        for (i = 0; i < 4; i++)
        {
            p[i] = (p[i] & 255) * (i & 1 ? b : a) + (signed char)(p[i] >> 8);
        }
        out[0] = 1;
        return 1;
    }
    }
    return 0;
}
