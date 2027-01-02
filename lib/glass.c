/* See-through windows on SpriNTtoMac: it puts windows together with what is below them, and shows through one colour of each window as far as
 * the program says (wind_set with WF_GLASS). So backgrounds, and what has the property "See-through", are painted in a colour of their own that
 * differs from the solid one by so little that nobody sees it. Elsewhere the call does nothing. Only in programs whose project has the
 * option "glass". How much is a preference of SpriNTtoMac, or the user's in the window of theme.c. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <stdlib.h>
#include <string.h>

#define V app_vdi
enum { WF_GLASS = 0x5753, WORKSPACES = 0x5753, SHW_WORKSPACE = 0x57, SETTING = 5, OF_WINDOWS = 8 };
enum { WF_GLASSES = 0x5754, MOST = 60 };        /* parts of a window with values of their own */     /* how solid, for the AES: see system_says() */
enum { PEN_GLASS = 245, PEN_PAPER = 244, BLUR = 1, APART = 4 };

static short usable, had[3], had_paper[3], kept, rgb[3];      /* rgb: the see-through colour, 0 to 255 */
static CONTROL *now;                            /* what is being drawn; NULL: the form itself */
static int (*real)(int part, int x, int y, int w, int h, int state);

int (*glass_own)(CONTROL *c, GRECT *r, short *rgb, int *blur);
static short mine;                              /* app_glass(): this program's own degree, or 0 */

static int solid(void)
{
    return mine ? mine : app_solid;
}

static int on(void)
{
    return usable && solid() < 100;
}

static int is_mac(void)
{
    short n = 0, a, b, c;
    return aes_version >= 0x400 && appl_getinfo(WORKSPACES, &n, &a, &b, &c) && n > 0;     /* n: how many there are */
}

/* SpriNTtoMac's own preference, 10 to 100 per cent, as it has one for menus and one for dialogs. 100 if it has none, and on any other system.
 * When it changes, the message 0x5448 to all programs makes them ask again; without it they do when one of their windows comes to the top */
static int system_says(void)
{
    int v;
    if (!is_mac())
    {
        return 100;
    }
    v = shel_write(SHW_WORKSPACE, SETTING, OF_WINDOWS << 8 | 0xff, NULL, NULL);
    v = (v & 0xff00) == 0x100 ? v & 0xff : 100;
    return v < 10 || v > 100 ? 100 : v;
}

static void fill(int x, int y, int w, int h, int color)
{
    GRECT r;
    if (w < 1 || h < 1)
    {
        return;
    }
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    vswr_mode(V, 1);
    vsf_perimeter(V, 0);
    vsf_interior(V, 1);
    vsf_color(V, color);
    vr_recfl(V, &r);
}

/* lists, tables and fields keep their white paper if they have a degree of their own: that is what one sees through then. It is not quite white,
 * so that white letters on a chosen line stay solid */
static int papery(CONTROL *c)
{
    switch (c->type)
    {
        case CT_EDIT:
        case CT_COMBO:
        case CT_LIST:
        case CT_CANVAS:
        case CT_TABLE:
        case CT_FILES:
        case CT_DATE:
        case CT_GRID:
            return 1;
    }
    return 0;
}

static int glassy(FORM *f)
{
    return on() && f && f->glass != GLASS_NO;
}

static int solid_of(FORM *f)
{
    return !glassy(f) ? 100 : f->glass >= 10 ? f->glass : solid();
}

/* fields to type in, whose paper the AES draws: white itself */
static int typed_in(CONTROL *c)
{
    return c->type == CT_EDIT || (c->type == CT_COMBO && c->max);
}

/* The controls with a degree of their own, all in one call. After everything that is drawn, as they may have moved, but only if it is another list */
static FORM *told;
static short part_of[MOST][8], many;

static void tell_parts(FORM *f)
{
    static short list[MOST][8];
    short white[3];
    GRECT w, r;
    CONTROL *c;
    int i, k, n = 0;
    if (!f->win || f->iconified || !usable)
    {
        return;
    }
    white[0] = -1;
    wind_rect(f->win, WF_WORKXYWH, &w);
    for (i = 0; (glassy(f) || glass_own) && i < f->n && n < MOST; i++)
    {
        int how;
        c = &f->ctl[i];
        if (glass_own && !_form_away(c))        /* the program says it */
        {
            short own[3];
            int soft = app_blur;
            ctl_rect(c, &r);
            how = glass_own(c, &r, own, &soft);
            if (how && rc_intersect(&w, &r))
            {
                list[n][0] = r.x - w.x;
                list[n][1] = r.y - w.y;
                list[n][2] = r.w;
                list[n][3] = r.h;
                list[n][4] = how;
                list[n][5] = soft ? BLUR : 0;
                list[n][6] = own[0];
                list[n][7] = own[1] << 8 | own[2];
                n++;
            }
            if (how)
            {
                continue;
            }
        }
        if (!glassy(f))
        {
            continue;
        }
        how = c->glass >= 10 ? c->glass : c->glass == GLASS_YES && typed_in(c) ? solid_of(f) : 0;
        if (!how || _form_away(c))
        {
            continue;
        }
        if (white[0] < 0)
        {
            vq_color(V, 0, 1, white);
            for (k = 0; k < 3; k++)
            {
                white[k] = (short)((white[k] * 255L + 500) / 1000);
            }
        }
        ctl_rect(c, &r);
        if (!rc_intersect(&w, &r))
        {
            continue;
        }
        list[n][0] = r.x - w.x;
        list[n][1] = r.y - w.y;
        list[n][2] = r.w;
        list[n][3] = r.h;
        list[n][4] = how;
        list[n][5] = app_blur ? BLUR : 0;
        k = papery(c);
        list[n][6] = k ? white[0] : rgb[0];
        list[n][7] = k ? white[1] << 8 | white[2] : rgb[1] << 8 | rgb[2];
        if (k && !typed_in(c))
        {
            list[n][6] = 255 - APART;
            list[n][7] = (255 - APART) << 8 | (255 - APART);
        }
        n++;
    }
    if (told == f ? n != many || memcmp(list, part_of, n * sizeof *list) : n || f->parts_told)
    {
#ifdef __LP64__
        {
            short in[6] = { f->win, WF_GLASSES, 0, 0, n, 0 };
            void *at = list;
            aes_call(105, in, 6, &at, 1, NULL, 1);
        }
#else
        wind_set(f->win, WF_GLASSES, (short)((long)list >> 16), (short)(long)list, n, 0);
#endif
        memcpy(part_of, list, n * sizeof *list);
        many = n;
        told = f;
        f->parts_told = n;
    }
}

static void tell(FORM *f)
{
    if (f->win)
    {
        wind_set(f->win, WF_GLASS, solid_of(f), app_blur ? BLUR : 0, rgb[0], rgb[1] << 8 | rgb[2]);
    }
}

/* the parts of a theme pass by here: backgrounds get the other colour */
static int part(int what, int x, int y, int w, int h, int state)
{
    int back = what == PT_PANEL || what == PT_BAR, clear = now && (now->glass == GLASS_YES || (now->glass >= 10 && !papery(now))), done;
    short face, *pens = _look_pen;
    if (now && now->form && now->form->glass == GLASS_NO)
    {
        return real ? real(what, x, y, w, h, state) : 0;
    }
    if (back && (!now || now->glass != GLASS_NO))
    {
        fill(x, y, w, h, PEN_GLASS);
        if (what == PT_BAR && !(state & PS_FLAT))
        {
            fill(x, y + h - 1, w, 1, app_dark);
        }
        return 1;
    }
    if (!clear)
    {
        return real ? real(what, x, y, w, h, state) : 0;
    }
    face = pens[0];
    pens[0] = app_face = PEN_GLASS;
    done = real ? real(what, x, y, w, h, state) : 0;
    pens[0] = face;
    return done;
}

static void begin(CONTROL *c)
{
    now = c;
    if (!c || !on() || !c->form || c->form->glass == GLASS_NO)
    {
        return;
    }
    if (c->glass == GLASS_YES || (c->glass >= 10 && !papery(c)))
    {
        app_paper = app_face = PEN_GLASS;
    }
    else if (c->glass >= 10)
    {
        app_paper = PEN_PAPER;
    }
}

/* what is to be solid but has no background of its own gets one, before it is drawn */
static void back_of(CONTROL *c)
{
    GRECT r;
    if (on() && c->form && c->form->glass != GLASS_NO && c->glass == GLASS_NO && c->type <= CT_BOX && c->type != CT_EDIT && c->type != CT_BUTTON)
    {
        ctl_rect(c, &r);
        fill(r.x, r.y, r.w, r.h, app_face);
    }
}

long _glass_event(int what, void *p)
{
    static short face;
    FORM *f;
    int i;
    switch (what)
    {
        case GL_START:                          /* can: there are pens. The theme has set its colours */
            usable = *(int *)p;
            if (usable && !kept)
            {
                vq_color(V, PEN_GLASS, 1, had);
                vq_color(V, PEN_PAPER, 1, had_paper);
                kept = 1;
            }
            break;
        case GL_THEME:                          /* the colours or how much one sees through have changed */
            real = NULL;
            app_paper = 0;
            if (!usable)
            {
                break;
            }
            if (on())
            {
                short c[3], v;
                vq_color(V, app_face, 1, c);
                for (i = 0; i < 3; i++)
                {
                    v = (short)((c[i] * 255L + 500) / 1000);
                    rgb[i] = v < 128 ? v + APART : v - APART;
                    c[i] = (short)((rgb[i] * 1000L + 127) / 255);
                }
                vs_color(V, PEN_GLASS, c);
                c[0] = c[1] = c[2] = (short)(((255 - APART) * 1000L + 127) / 255);
                vs_color(V, PEN_PAPER, c);
                real = _theme_part;
                _theme_part = part;
            }
            for (f = form_next(NULL); f; f = form_next(f))
            {
                tell(f);
            }
            told = NULL;                        /* the colours are others: all parts again with the next drawing */
            break;
        case GL_WINDOW:
            ((FORM *)p)->parts_told = 0;
            told = told == p ? NULL : told;
            tell(p);
            break;
        case GL_PARTS:
            tell_parts(p);
            break;
        case GL_BEGIN:
            face = app_face;
            begin(p);
            break;
        case GL_BACK:
            back_of(p);
            break;
        case GL_END:
            now = NULL;
            app_paper = 0;
            app_face = face;
            break;
        case GL_SYSTEM:
            return system_says();
        case GL_SOLID:
            return usable ? solid() : 100;
        case GL_ON:
            return on();
        case GL_LEAVE:
            if (kept)
            {
                vs_color(V, PEN_GLASS, had);
                vs_color(V, PEN_PAPER, had_paper);
                kept = 0;
            }
            break;
    }
    return 0;
}

void ctl_glass(CONTROL *c, int how)
{
    c->glass = how;
    ctl_redraw(c);
}

int app_glass(int percent)
{
    if (!glass_hook)
    {
        return 0;
    }
    if (percent >= 0 && percent != mine)
    {
        mine = percent && percent < 10 ? 10 : percent > 100 ? 100 : percent;
        if (usable && theme_hook)
        {
            theme_hook(TH_AGAIN, NULL, NULL);
        }
    }
    return usable && is_mac();
}
