/* Everything with the keyboard: only in programs whose project has the setting "Keyboard". Copyright (c) 2026 Francis C Bullen.
 * MIT licence.
 *
 * Tab, Shift Tab   to the next object, or back: not only text fields. In documents and grids, where Tab is a key like others, it is
 *                  Control Tab; Esc goes back to the document
 * Space            presses what has the keys: a button, a box to tick, a button of a tool bar, the list of a combo box
 * cursor keys      choose in it, or move the number of a slider; between buttons they go to the next one
 * Alternate        with the letter that is underlined: to that object, and it is pressed
 * F10              the menus, with the cursor keys and Return
 * Return and Undo  the default button and Cancel, as in every GEM dialog */
#include <formlow.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>

#define V app_vdi
#define KEYS(c) (object_hook[(c)->type - CT_IMAGE])
enum { UP = 0x48, DOWN = 0x50, LEFT = 0x4b, RIGHT = 0x4d, HOME = 0x47, F10_ = 0x44, TAB = 0x0f };

static int field(CONTROL *c)
{
    return c->type == CT_EDIT || (c->type == CT_COMBO && c->max);
}

/* the chosen one of a group stands for all of it */
static int stands(CONTROL *c)
{
    FORM *f = c->form;
    int i, any = 0;
    CONTROL *g = _form_group(c), *first = NULL;
    for (i = 0; i < f->n; i++)
    {
        CONTROL *o = &f->ctl[i];
        if (o->type == CT_RADIO && _form_group(o) == g && ctl_usable(o))
        {
            first = first ? first : o;
            any |= o->value != 0;
        }
    }
    return any ? c->value != 0 : c == first;
}

static int can_have(CONTROL *c)
{
    if (!ctl_usable(c))
    {
        return 0;
    }
    switch (c->type)
    {
        case CT_RADIO:
            return stands(c);
        case CT_LABEL:
        case CT_IMAGE:
            return c->click != NULL;
        case CT_BOX:
        case CT_CANVAS:
        case CT_PROGRESS:
        case CT_PAGES:
            return 0;
    }
    return 1;
}

/* the keys go to the first list if nothing has been given them */
static CONTROL *quiet(FORM *f)
{
    int i;
    for (i = 0; i < f->n; i++)
    {
        CONTROL *c = &f->ctl[i];
        if ((c->type == CT_TABLE || c->type == CT_FILES || c->type == CT_DATE || c->type == CT_GRID) && ctl_usable(c))
        {
            return c;
        }
    }
    return NULL;
}

/* back to the document, or to no object in particular */
static void nobody(FORM *f)
{
    CONTROL *c = _form_focus(f);
    if (!f->edit)
    {
        f->idx = 0;
        if (c)
        {
            ctl_redraw(c);
        }
    }
}

static void go(FORM *f, int by)
{
    CONTROL *c = _form_focus(f);
    int i, n;
    c = c || f->doc ? c : quiet(f);
    i = c ? c - f->ctl : by > 0 ? -1 : f->n;
    for (n = 0; n <= f->n; n++)
    {
        i += by;
        if (i < 0 || i >= f->n)
        {
            if (f->doc && c)                    /* after the last one it is the document's turn */
            {
                nobody(f);
                return;
            }
            i = i < 0 ? f->n - 1 : 0;
        }
        if (can_have(&f->ctl[i]))
        {
            ctl_focus(&f->ctl[i]);
            return;
        }
    }
}

/* ---- what the objects do ---- */

static int lines(CONTROL *c)
{
    const char *s = c->text;
    int n = *s != 0;
    for (; *s; s++)
    {
        n += *s == '\n';
    }
    return n;
}

static void change(CONTROL *c, long v)
{
    long old = c->value;
    ctl_set(c, v);
    if (c->value != old && c->change)
    {
        _by_key = 1;
        c->change(c->form, c);
        _by_key = 0;
    }
}

/* one can see that it goes down */
static void down(CONTROL *c)
{
    OBJECT *o = &c->form->tree[c->ob];
    o->ob_state |= OS_SELECTED;
    ctl_redraw(c);
    evnt_timer(80);
    o->ob_state &= ~OS_SELECTED;
    ctl_redraw(c);
    ctl_press(c);
}

static void drop_down(CONTROL *c)
{
    GRECT r;
    int i;
    ctl_rect(c, &r);
    i = _popup(&r, c->text, (int)c->value);
    if (i >= 0)
    {
        change(c, i);
    }
}

static void other_radio(CONTROL *c, int by)
{
    FORM *f = c->form;
    CONTROL *g = _form_group(c);
    int i = c - f->ctl, n;
    for (n = 0; n < f->n; n++)
    {
        CONTROL *o;
        i = (i + by + f->n) % f->n;
        o = &f->ctl[i];
        if (o->type == CT_RADIO && _form_group(o) == g && ctl_usable(o))
        {
            ctl_press(o);
            if (f->win)
            {
                ctl_focus(o);
            }
            return;
        }
    }
}

static int number(CONTROL *c, int k, int more)
{
    long step = c->step, all = c->high - c->low;
    if (more)
    {
        step = all / 10 - all / 10 % c->step;
        step = step < c->step ? c->step : step;
    }
    if (k == UP || k == RIGHT)
    {
        change(c, c->value > c->high - step ? c->high : c->value + step);
    }
    else if (k == DOWN || k == LEFT)
    {
        change(c, c->value < c->low + step ? c->low : c->value - step);
    }
    else if (k == HOME)
    {
        change(c, more ? c->high : c->low);
    }
    else
    {
        return 0;
    }
    return 1;
}

/* a line of a list: also the first one that begins with a letter */
static int line(CONTROL *c, int k, int a, int more)
{
    int n = lines(c), v = (int)c->value, page, j;
    GRECT r;
    ctl_rect(c, &r);
    page = c->type == CT_LIST && r.h / app_ch > 1 ? r.h / app_ch - 1 : 5;
    if (!n)
    {
        return 0;
    }
    if (k == UP)
    {
        v -= more ? page : 1;
    }
    else if (k == DOWN)
    {
        v += more ? page : 1;
    }
    else if (k == HOME)
    {
        v = more || a ? n - 1 : 0;
    }
    else if (a > 32 && a < 127)
    {
        for (j = 1; j <= n; j++)
        {
            const char *s = c->text;
            int m = (v + j + n) % n;
            while (m--)
            {
                s = strchr(s, '\n') + 1;
            }
            while (*s == ' ')
            {
                s++;
            }
            if ((*s & 0xdf) == (a & 0xdf))
            {
                v = (v + j + n) % n;
                break;
            }
        }
        if (j > n)
        {
            return 1;
        }
    }
    else
    {
        return 0;
    }
    change(c, v < 0 ? 0 : v >= n ? n - 1 : v);
    return 1;
}

static CONTROL *default_of(FORM *f)
{
    int i;
    for (i = 0; i < f->n; i++)
    {
        if (f->ctl[i].type == CT_BUTTON && f->ctl[i].flags & CF_DEFAULT && ctl_usable(&f->ctl[i]))
        {
            return &f->ctl[i];
        }
    }
    return NULL;
}

/* 1: the key was for this object */
static int object(CONTROL *c, int key, int ks)
{
    FORM *f = c->form;
    int a = key & 255, k = key >> 8 & 255, more = (ks & 3) != 0, press = a == 32 || (a == 13 && !default_of(f)), dir = k == LEFT || k == UP ? -1 : k == RIGHT || k == DOWN ? 1 : 0;
    GRECT r;
    switch (c->type)
    {
        case CT_BUTTON:
            if (press)
            {
                down(c);
                return 1;
            }
            break;
        case CT_CHECK:
            if (press)
            {
                ctl_press(c);
                return 1;
            }
            break;
        case CT_RADIO:
            if (press)
            {
                ctl_press(c);
                return 1;
            }
            if (dir)
            {
                other_radio(c, dir);
                return 1;
            }
            break;
        case CT_LABEL:
        case CT_IMAGE:
            if (press)
            {
                ctl_rect(c, &r);
                f->x = f->mx = r.w / 2;
                f->y = f->my = r.h / 2;
                f->clicks = 1;
                ctl_press(c);
                return 1;
            }
            break;
        case CT_ICON:
            if (a == 32)
            {
                c->flags ^= CF_PICKED;
                ctl_redraw(c);
                if (c->change)
                {
                    c->change(f, c);
                }
                return 1;
            }
            if (a == 13)
            {
                ctl_press(c);
                return 1;
            }
            break;
        case CT_LIST:
            if (press)
            {
                if (c->value >= 0)
                {
                    ctl_press(c);
                }
                return 1;
            }
            return line(c, k, a, more);
        case CT_COMBO:
            if (press)
            {
                drop_down(c);
                return 1;
            }
            return line(c, k, a, more);
        case CT_SPIN:
        case CT_SLIDER:
            return number(c, k, more);
        case CT_TABS:
            if (dir)
            {
                int n = lines(c), v = (int)c->value + dir;
                change(c, v < 0 ? n - 1 : v >= n ? 0 : v);
                return 1;
            }
            break;
        case CT_TOOLBAR:
            return KEYS(c)(c, O_KEY, &ks) != 0;
        case CT_TABLE:
        case CT_FILES:
        case CT_DATE:
            if ((a == 13 && default_of(f)) || !(dir || k == HOME || a == 13 || (a >= 32 && a < 127) || (k >= 0x78 && k <= 0x80 && !a)))
            {
                return 0;                       /* Undo and the function keys are not for it */
            }
            KEYS(c)(c, O_KEY, &ks);
            return 1;
        case CT_GRID:
            return 0;                           /* form.c gives it the keys */
    }
    if (dir)
    {
        go(f, dir);
        return 1;
    }
    return 0;
}

/* ---- the underlined letters ---- */

enum { MOST = 60 };

/* each object gets the first letter of its text that nobody has yet; the first letters of all words before the others */
static void letters(FORM *f, char *of, char *at)
{
    long taken = 0;
    int turn, i, j;
    memset(of, 0, f->n > MOST ? MOST : f->n);
    for (turn = 0; turn < 3; turn++)
    {
        for (i = 0; i < f->n && i < MOST; i++)
        {
            CONTROL *c = &f->ctl[i];
            const char *s = c->text;
            int ok = c->type == CT_BUTTON || c->type == CT_CHECK || c->type == CT_RADIO || (c->type == CT_LABEL && !c->click && !strchr(s, '\\') && i + 1 < f->n && can_have(&f->ctl[i + 1]) && f->ctl[i + 1].type >= CT_EDIT);
            if (!ok || of[i] || *s == '=' || !ctl_usable(c))
            {
                continue;
            }
            for (j = 0; s[j] && s[j] != '\n'; j++)
            {
                int l = s[j] >= 'a' && s[j] <= 'z' ? s[j] - 32 : s[j];
                if (l < 'A' || l > 'Z' || taken >> (l - 'A') & 1 || (turn == 0 && j) || (turn == 1 && j && s[j - 1] != ' '))
                {
                    continue;
                }
                taken |= 1L << (l - 'A');
                of[i] = l;
                at[i] = j;
                break;
            }
        }
    }
}

/* the letter on a key: the scan code, as this keyboard has it. TOS gives none with Alternate */
static int letter_of(int k)
{
    static const char us[] = "\20QWERTYUIOP\36ASDFGHJKL\54ZXCVBNM";
    const char *t = (const char *)Keytbl(), *p;
    int i, first = 0;
    if (t)
    {
        i = (*(const unsigned char *const *)t)[k & 127];
        i = i >= 'a' && i <= 'z' ? i - 32 : i;
        return i >= 'A' && i <= 'Z' ? i : 0;
    }
    for (p = us; *p; p++)
    {
        if (*p < 'A')
        {
            first = *p;
        }
        else if (k == first++)
        {
            return *p;
        }
    }
    return 0;
}

static int by_letter(FORM *f, int k)
{
    char of[MOST], at[MOST];
    int l = letter_of(k), i;
    if (!l)
    {
        return 0;
    }
    letters(f, of, at);
    for (i = 0; i < f->n && i < MOST; i++)
    {
        if (of[i] == l)
        {
            CONTROL *c = &f->ctl[i];
            if (c->type == CT_LABEL)
            {
                ctl_focus(c + 1);
                return 1;
            }
            if (c->type == CT_BUTTON)
            {
                down(c);
                return 1;
            }
            ctl_press(c);
            if (f->win && !f->edit)
            {
                ctl_focus(c);
            }
            return 1;
        }
    }
    return 0;
}

static void underline(CONTROL *c, int at)
{
    OBJECT *o = &c->form->tree[c->ob];
    GRECT r;
    short p[4];
    const char *s = c->text;
    int x, y, w;
    ctl_rect(c, &r);
    x = r.x;
    y = r.y;
    if (c->type == CT_BUTTON)
    {
        w = _form_measure(s, strlen(s));
        x += (r.w - w) / 2;
        y += (r.h - app_ch) / 2;
    }
    else if (c->type != CT_LABEL)
    {
        objc_offset(c->form->tree, c->ob + 2, &p[0], &p[1]);
        x = p[0];
        y = p[1];
    }
    if (o->ob_state & OS_SELECTED && c->type == CT_BUTTON)
    {
        return;
    }
    x += _form_measure(s, at);
    p[0] = x;
    p[1] = p[3] = y + app_ch - 1;
    p[2] = x + _form_measure(s + at, 1) - 2;
    v_pline(V, 2, p);
}

/* ---- drawing: a dotted line around what has the keys ---- */

static void ring(CONTROL *c)
{
    GRECT r;
    short p[10];
    int in = 0;
    ctl_rect(c, &r);
    if (field(c) || c->type == CT_GRID)
    {
        return;
    }
    if (c->type == CT_TOOLBAR)
    {
        struct PARTOF q;
        memset(&q, 0, sizeof q);
        q.keys = 1;
        if (KEYS(c)(c, O_PART, &q))
        {
            r = q.r;
            in = 2;
        }
    }
    else if (c->type == CT_BUTTON)
    {
        in = r.h > app_ch + 4 ? 3 : _theme_part && app_ch > 8 ? 2 : 1;
    }
    else if (c->type == CT_TABS)
    {
        r.h = app_ch + app_ch / 4;
        in = 1;
    }
    else
    {
        in = -2;
    }
    r.x += in;
    r.y += in;
    r.w -= 2 * in;
    r.h -= 2 * in;
    if (PART(PT_FOCUS, r.x, r.y, r.w, r.h, 0))
    {
        return;
    }
    p[0] = p[6] = p[8] = r.x;
    p[1] = p[3] = p[9] = r.y;
    p[2] = p[4] = r.x + r.w - 1;
    p[5] = p[7] = r.y + r.h - 1;
    vsl_type(V, 3);
    vsl_color(V, app_ink);
    v_pline(V, 5, p);
    vsl_type(V, 1);
}

static void draw(FORM *f, const GRECT *clip)
{
    char of[MOST], at[MOST];
    CONTROL *c = _form_focus(f);
    int i, any = 0;
    for (i = 0; i < f->n && !any; i++)          /* most of the time only a list or the like is drawn again */
    {
        GRECT r;
        if (f->ctl[i].type <= CT_LABEL)
        {
            ctl_rect(&f->ctl[i], &r);
            any = rc_intersect(clip, &r);
        }
    }
    if (any)
    {
        letters(f, of, at);
    }
    vs_clip(V, 1, clip);
    vswr_mode(V, 2);
    vsl_color(V, app_ink);
    _form_font(1);
    for (i = 0; any && i < f->n && i < MOST; i++)
    {
        if (of[i])
        {
            underline(&f->ctl[i], at[i]);
        }
    }
    _form_font(0);
    if (c)
    {
        ring(c);
    }
    vswr_mode(V, 1);
    vs_clip(V, 0, clip);
}

/* ---- the menus ---- */

enum { ROOM = 1600 };

/* the entries of a title, as lines for _popup, with their shortcuts to the right. of: which entries they are */
static void entries(MENUITEM *m, char *b, MENUITEM **of)
{
    MENUITEM *k;
    int wide = 0, n = 0, left, right;
    char *o = b;
    for (k = m; k->kind == MK_ITEM || k->kind == MK_LINE; k++)
    {
        const char *t = strchr(k->text ? k->text : "", '\t');
        if (k->kind == MK_ITEM)
        {
            left = t ? t - k->text + 1 + strlen(t) : strlen(k->text);
            wide = left > wide ? left : wide;
        }
    }
    wide = wide > 60 ? 60 : wide;
    for (k = m; (k->kind == MK_ITEM || k->kind == MK_LINE) && o - b < ROOM - 80 && n < 40; k++)
    {
        const char *t;
        if (k->kind == MK_ITEM && !*k->text)
        {
            continue;
        }
        if (o > b)
        {
            *o++ = '\n';
        }
        of[n++] = k;
        if (k->kind == MK_LINE)
        {
            *o++ = 1;
            memset(o, '-', wide + 1);
            o += wide + 1;
            continue;
        }
        if (!menu_run(k, 0))
        {
            *o++ = 1;
        }
        *o++ = k->flags & CF_CHECKED ? 8 : ' ';
        t = strchr(k->text, '\t');
        left = t ? t - k->text : strlen(k->text);
        right = t ? strlen(t + 1) : 0;
        left = left > 60 ? 60 : left;
        memcpy(o, k->text, left);
        o += left;
        for (; t && left < wide - right; left++)
        {
            *o++ = ' ';
        }
        if (t)
        {
            memcpy(o, t + 1, right);
            o += right;
        }
    }
    *o = 0;
}

static void menus(void)
{
    char *b = malloc(ROOM);
    static MENUITEM *of[40];
    MENUITEM *m;
    GRECT r;
    int n = 1, ob, i, last = -1;
    if (!b)
    {
        return;
    }
    while (_menu_where(last + 1, &r, &m))
    {
        last++;
    }
    if (last < 0)
    {
        free(b);
        return;
    }
    n = last ? 1 : 0;
    for (;;)
    {
        ob = _menu_where(n, &r, &m);
        if (n)
        {
            entries(m, b, of);
        }
        else
        {
            strcpy(b, " About ");
            strncat(b, app_name, 20);
            strcat(b, "...");
        }
        _menu_title(ob, 1);
        _popup_ends = 1;
        i = _popup(&r, b, -1);
        _popup_ends = 0;
        _menu_title(ob, 0);
        if (i == -3 || i == -4)
        {
            n = i == -3 ? n - 1 : n + 1;
            n = n < 0 ? last : n > last ? 0 : n;
            continue;
        }
        break;
    }
    free(b);
    if (i < 0)
    {
        return;
    }
    if (n)
    {
        menu_run(of[i], 1);
    }
    else
    {
        _menu_about();
    }
}

/* ---- what form.c calls ---- */

int _keys_event(int what, FORM *f, int key, int ks, const GRECT *clip)
{
    int a = key & 255, k = key >> 8 & 255;
    CONTROL *c;
    if (what == KH_DRAW)
    {
        draw(f, clip);
        return 1;
    }
    if (what == KH_MENU)
    {
        if (k != F10_ || a || ks & 15)
        {
            return 0;
        }
        menus();
        return 1;
    }
    c = _form_focus(f);
    if (k == TAB && a == 9)
    {
        if (!(ks & K_CTRL) && ((f->doc && !c) || (c ? c : quiet(f)) && (c ? c : quiet(f))->type == CT_GRID && !f->edit))
        {
            return 0;                           /* a letter like any other */
        }
        go(f, ks & 3 ? -1 : 1);
        return 1;
    }
    if (ks & K_ALT && !a && by_letter(f, k))
    {
        return 1;
    }
    if (!c || c->type == CT_GRID)
    {
        return 0;
    }
    if (field(c))
    {
        if (c->type == CT_COMBO && k == DOWN && ks & K_CTRL)
        {
            drop_down(c);
            return 1;
        }
        return 0;
    }
    if (f->doc && a == 27)
    {
        nobody(f);
        return 1;
    }
    if (ks & K_CTRL || (ks & K_ALT && !(k >= 0x78 && k <= 0x80)))
    {
        return 0;
    }
    return object(c, key, ks);
}
