/* see hint.h. form.c calls _hint_over ten times a second. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <hint.h>
#include <string.h>

#define V app_vdi
enum { REST = 7, LONG = 60, WIDE = 40, LINES = 5 };     /* tenths of a second until it comes and goes; letters in a line */

static CONTROL *was;
static int part, ticks, shown, asked, off, began, last_x, last_y, soon;
static GRECT at;

int hints_shown(void)
{
    return !off;
}

static void hide(void)
{
    if (shown)
    {
        shown = 0;
        soon = 5;
        _form_again(&at);
    }
}

void hints_show(int on)
{
    off = !on;
    hide();
}

void ctl_hint(CONTROL *c, const char *text)
{
    c->hint = text;
}

/* the hint of an object, or of a part of it like a button of a tool bar. 0: there is none */
static int find(CONTROL *c, int x, int y, int keys, struct PARTOF *p)
{
    OBJECT_HOOK h = c->type == CT_TOOLBAR ? object_hook[CT_TOOLBAR - CT_IMAGE] : NULL;
    memset(p, 0, sizeof *p);
    p->n = -1;
    p->keys = keys;
    p->r.x = x;
    p->r.y = y;
    if (h && h(c, O_PART, p) && p->hint)
    {
        return 1;
    }
    ctl_rect(c, &p->r);
    p->hint = c->hint;
    p->len = p->hint ? strlen(p->hint) : 0;
    return p->len > 0;
}

/* how much of the text goes into one line */
static int fold(const char *s, int n, int room)
{
    int m = 0, space = 0;
    while (m < n && s[m] != '\n')
    {
        if (m == room)
        {
            return space ? space : m;
        }
        m++;
        if (s[m] == ' ')
        {
            space = m;
        }
    }
    return m;
}

static void show(const struct PARTOF *p)
{
    GRECT d;
    const char *s, *line[LINES];
    int len[LINES], n = 0, left = p->len, room, i, k, wide = 0;
    wind_rect(0, WF_WORKXYWH, &d);
    room = (d.w - 12) / app_tw;
    room = room < WIDE ? room : WIDE;
    for (s = p->hint; left > 0 && n < LINES; n++)
    {
        k = fold(s, left, room);
        line[n] = s;
        len[n] = k;
        wide = k > wide ? k : wide;
        while (k < left && (s[k] == ' ' || s[k] == '\n'))
        {
            k++;
        }
        s += k;
        left -= k;
    }
    at.w = wide * app_tw + 10;
    at.h = n * app_th + 6;
    at.x = p->r.x;
    at.y = p->r.y + p->r.h + 3;
    if (at.y + at.h > d.y + d.h)
    {
        at.y = p->r.y - at.h - 3;
    }
    at.y = at.y < d.y ? d.y : at.y;
    at.x = at.x + at.w > d.x + d.w ? d.x + d.w - at.w : at.x;
    at.x = at.x < d.x ? d.x : at.x;
    wind_update(BEG_UPDATE);
    graf_mouse(M_OFF, NULL);
    vs_clip(V, 1, &at);
    vswr_mode(V, 1);
    vsf_perimeter(V, 0);
    vsf_interior(V, 1);
    vsf_color(V, 1);
    vr_recfl(V, &at);
    d = at;
    d.x++;
    d.y++;
    d.w -= 2;
    d.h -= 2;
    vsf_color(V, app_colours >= 16 ? 6 : 0);
    vr_recfl(V, &d);
    vswr_mode(V, 2);
    vst_color(V, 1);
    vst_effects(V, 0);
    for (i = 0; i < n; i++)
    {
        v_gtextn(V, at.x + 5, at.y + 3 + i * app_th, line[i], len[i]);
    }
    vs_clip(V, 0, &at);
    graf_mouse(M_ON, NULL);
    wind_update(END_UPDATE);
    shown = 1;
}

int _hint_over(CONTROL *c, int x, int y)
{
    struct PARTOF p;
    int now = x == -1 && y == -1, there;
    if (!began)
    {
        began = 1;
        off = hint_keep && !hint_keep(-1);
    }
    if (now)                                    /* the Help key */
    {
        short mx, my, b, k;
        graf_mkstate(&mx, &my, &b, &k);
        there = c && (find(c, mx, my, 1, &p) || find(c, mx, my, 0, &p));
        if (there)
        {
            hide();
            show(&p);
            asked = 1;
            ticks = 0;
            last_x = mx;
            last_y = my;
        }
        return there;
    }
    soon -= soon > 0;
    if (asked)                                  /* it stays until the mouse moves or something else happens */
    {
        ticks++;
        if (c && ticks < LONG && x == last_x && y == last_y)
        {
            return 1;
        }
        if (!c && ticks < LONG && x == last_x && y == last_y && (x || y))
        {
            return 1;
        }
        asked = 0;
        hide();
        was = NULL;
        return 0;
    }
    there = c && !off && find(c, x, y, 0, &p);
    if (!there || c != was || p.n != part)
    {
        was = there ? c : NULL;
        part = there ? p.n : -1;
        ticks = there && (shown || soon) ? REST - 2 : 0;        /* from one to the next it does not take so long */
        hide();
        return 0;
    }
    ticks += ticks < 1000;
    if (shown && ticks > LONG)                  /* long enough to read it */
    {
        hide();
        soon = 0;
    }
    if (ticks == REST)
    {
        show(&p);
    }
    return shown;
}
