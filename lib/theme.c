/* see theme.h. The colours are those of EdWord's gemtheme.c. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <theme.h>
#include <easy.h>
#include <tos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define V app_vdi
enum { PEN = 250, MORE = 246, THEMES = 17, AGAIN = 0x5448 };         /* AGAIN: a message to the other programs, "TH" */
enum { FACE, LIGHT_, DARK_, INK, MARGIN, DESK, ROLES };
enum { SYSTEM, BEVEL, FLAT, ROUND };

static const char names[] = "Atari\nAubergine\nBlush\nClassic\nDamson\nDrizzle\nDune\nHarvest\nLagoon\nLavender\nNautical\nPine\nShale\nSquash\nSycamore\nTempest\nTerracotta";
static const unsigned char colours[THEMES][ROLES][3] =
{
    { { 255, 255, 255 }, { 255, 255, 255 }, { 128, 128, 128 }, { 0, 0, 0 }, { 192, 192, 192 }, { 128, 128, 128 } },
    { { 144, 176, 168 }, { 200, 216, 212 }, { 72, 104, 96 }, { 0, 0, 0 }, { 120, 152, 144 }, { 64, 128, 128 } },
    { { 207, 175, 183 }, { 231, 215, 219 }, { 140, 96, 108 }, { 0, 0, 0 }, { 186, 148, 158 }, { 128, 64, 64 } },
    { { 192, 192, 192 }, { 255, 255, 255 }, { 128, 128, 128 }, { 0, 0, 0 }, { 160, 160, 160 }, { 0, 128, 128 } },
    { { 168, 152, 144 }, { 212, 204, 200 }, { 96, 80, 72 }, { 0, 0, 0 }, { 144, 126, 118 }, { 64, 0, 64 } },
    { { 136, 144, 168 }, { 196, 200, 212 }, { 72, 80, 104 }, { 0, 0, 0 }, { 112, 120, 146 }, { 64, 64, 96 } },
    { { 213, 204, 187 }, { 234, 230, 221 }, { 162, 141, 104 }, { 0, 0, 0 }, { 190, 178, 156 }, { 162, 141, 104 } },
    { { 216, 216, 168 }, { 236, 236, 212 }, { 144, 144, 96 }, { 0, 0, 0 }, { 192, 192, 140 }, { 128, 128, 0 } },
    { { 176, 208, 208 }, { 224, 240, 240 }, { 64, 128, 128 }, { 0, 0, 0 }, { 144, 184, 184 }, { 0, 128, 128 } },
    { { 174, 168, 217 }, { 216, 213, 236 }, { 88, 80, 160 }, { 0, 0, 0 }, { 150, 143, 200 }, { 128, 128, 192 } },
    { { 136, 192, 184 }, { 196, 224, 220 }, { 64, 120, 112 }, { 0, 0, 0 }, { 110, 168, 160 }, { 0, 64, 64 } },
    { { 162, 200, 169 }, { 208, 228, 212 }, { 88, 128, 96 }, { 0, 0, 0 }, { 138, 178, 146 }, { 0, 64, 0 } },
    { { 145, 168, 169 }, { 200, 212, 212 }, { 80, 100, 100 }, { 0, 0, 0 }, { 122, 146, 148 }, { 64, 96, 96 } },
    { { 227, 186, 100 }, { 241, 220, 176 }, { 150, 110, 30 }, { 0, 0, 0 }, { 205, 160, 70 }, { 0, 0, 0 } },
    { { 227, 210, 170 }, { 241, 232, 212 }, { 160, 128, 64 }, { 0, 0, 0 }, { 205, 182, 130 }, { 128, 64, 0 } },
    { { 192, 192, 192 }, { 255, 255, 255 }, { 128, 128, 128 }, { 0, 0, 0 }, { 160, 160, 160 }, { 0, 0, 64 } },
    { { 194, 191, 165 }, { 225, 224, 210 }, { 130, 123, 99 }, { 0, 0, 0 }, { 166, 162, 136 }, { 128, 0, 0 } }
};

enum { WORKSPACES = 0x5753, SETTING = 5, OF_THEME = 7, WF_TAB = 0x5755, NOBODYS = 1000 };        /* SpriNTtoMac's AES: see its WINDOWS-AS-LAYERS.txt */
#ifdef __SPRINT__
static const char as_system[] = "As the panel says";      /* SpriNTtoDOS: THEMES.CPX */
#else
static const char as_system[] = "As SpriNTtoMac";
#endif
static int follow;                              /* the theme is the one the user has chosen there for the title bars */
static int theme, look, can, direct, ours, started;     /* can: there are enough pens; direct: no palette, so a pen is only good for what is drawn next; ours: the pens are changed */
static short saved[10][3], had_3d;
static short greys, tinted, grey[2][3];         /* 16 colours: there are no pens to spare, but the two greys 8 and 9 that windows are made of can have the theme's colours */
static const struct LOOK_ *own;                  /* the theme is the look of another system */
short _look_pen[10];
static short shapes;                             /* SpriNTtoMac draws with all pixels of its display: fine.c */
short app_solid = 100, app_blur = 1, app_as_system = 1;       /* for glass.c: how much one sees of the background itself, in per cent; is what is below blurred? Both as SpriNTtoMac says? */

/* the look number n behind the colours; NULL: there is none */
static const struct LOOK_ *look_at(int n)
{
    int i;
    for (i = 0; looks_list && looks_list[i]; i++)
    {
        if (i == n)
        {
            return looks_list[i];
        }
    }
    return NULL;
}

static const char *name_at(int n, char *b)
{
    const char *s = names;
    if (n == NOBODYS)
    {
        return strcpy(b, as_system);
    }
    if (n >= THEMES)
    {
        const struct LOOK_ *l = look_at(n - THEMES);
        strcpy(b, l ? l->name : "Atari");
        return b;
    }
    while (n--)
    {
        s = strchr(s, '\n') + 1;
    }
    sprintf(b, "%.*s", (int)strcspn(s, "\n"), s);
    return b;
}

#ifdef __LP64__
#define theme_name _sp_theme_name
#endif
const char *theme_name(void)
{
    static char b[20];
    return name_at(follow ? NOBODYS : theme, b);
}

/* ---- SpriNTtoMac ---- */

static int is_mac(void)
{
    static short asked, yes;
    short a, b, c;
    if (!asked)
    {
        asked = 1;
        if (aes_version < 0x400 || !appl_getinfo(WORKSPACES, &yes, &a, &b, &c))
        {
            yes = 0;
        }
    }
    return yes == 1;
}

static int number_of(const char *name);
/* its theme, as a number of ours: 0 is GEM, and the others are in the order of the looks. -1: it has none, or we have no looks */
static int system_theme(void)
{
    int v;
#if defined(__MSDOS__) && !defined(__SPRINT__)
    return looks_list ? number_of("PC GEM") : -1;               /* at home there */
#endif
#ifdef __SPRINT__
    if (!looks_list)
#else
    if (!looks_list || !is_mac())
#endif
    {
        return -1;
    }
    v = shel_write(0x57, SETTING, OF_THEME << 8 | 0xff, NULL, NULL);
    if ((v & 0xff00) != 0x100)
    {
        return -1;
    }
    v &= 0xff;
    return v && look_at(v - 1) ? THEMES + v - 1 : 0;
}

/* the title bar goes with what is in the window, if the user has chosen something else for our programs */
static void title_bar(FORM *f)
{
    int how = 0, red = 0, rest = 0;
    if (!f->win || !is_mac())
    {
        return;
    }
    if (!follow && theme > THEMES - 1 && look_at(theme - THEMES) && theme - THEMES < 9)
    {
        how = (theme - THEMES + 2) << 8;
    }
    else if (!follow && theme && theme < THEMES)
    {
        const unsigned char *c = colours[theme][MARGIN];
        red = 0x100 | c[0];
        rest = c[1] << 8 | c[2];
    }
    wind_set(f->win, WF_TAB, how, red, rest, 0);
}

/* ---- the pens ---- */

static void pens(void)
{
    short c[3];
    int i, k, n = own ? 10 : ROLES;
    for (i = 0; i < n; i++)
    {
        const unsigned char *rgb = own ? i < ROLES ? own->rgb[i] : own->more[i - ROLES] : colours[theme][i];
        for (k = 0; k < 3; k++)
        {
            c[k] = rgb[k] * 1000L / 255;
        }
        vs_color(V, i < ROLES ? PEN + i : MORE + i - ROLES, c);
    }
    ours = n;
}

static void tint(int on)                        /* only pens 8 and 9: the rest is the user's */
{
    int i, k;
    short c[3];
    if (!on && !tinted)
    {
        return;
    }
    for (i = 0; i < 2; i++)
    {
        for (k = 0; k < 3; k++)
        {
            c[k] = on ? (short)(colours[theme][i ? DARK_ : FACE][k] * 1000L / 255) : grey[i][k];
        }
        vs_color(V, 8 + i, c);
    }
    tinted = (short)on;
}

static void give_back(void)
{
    int i;
    tint(0);
    for (i = 0; i < ours; i++)
    {
        vs_color(V, i < ROLES ? PEN + i : MORE + i - ROLES, saved[i]);
    }
    ours = 0;
}

static int knob(int part, int x, int y, int w, int h, int state);

/* a part of the other system's look: fine if this screen has shapes, or with boxes */
static int own_part(int part, int x, int y, int w, int h, int state)
{
    int how = shapes ? own->fine(own, part, x, y, w, h, state) : 0;
    return how ? how : own->part(part, x, y, w, h, state);
}

/* the look of another system: 0 if there are too few colours for it */
static int apply_own(void)
{
    int i;
    own = theme >= THEMES ? look_at(theme - THEMES) : NULL;
    if (own && (own->least > app_colours || (own->least >= 256 && !can)))
    {
        own = NULL;
    }
    if (!own)
    {
        return 0;
    }
    for (i = 0; i < 10; i++)
    {
        _look_pen[i] = can ? i < ROLES ? PEN + i : MORE + i - ROLES : i < ROLES ? own->pen[i] : own->morepen[i - ROLES];
    }
    if (can)
    {
        give_back();
        pens();
    }
    if (app_colours < 16)                       /* no grey: the Macintosh does without it */
    {
        _look_pen[ROLES] = 1;
        _look_pen[DESK] = 1;
    }
    app_face = _look_pen[FACE];
    app_light = _look_pen[LIGHT_];
    app_dark = _look_pen[DARK_];
    app_ink = _look_pen[INK];
    app_desk = _look_pen[DESK];
    app_pick = own->pick < 0 ? _look_pen[-1 - own->pick] : own->pick;
    app_pickink = own->pickink;
    app_3d = app_colours >= 16;
    _theme_part = own_part;
    return 1;
}

static void apply_colours(void)
{
    int l;
    if (apply_own())
    {
        return;
    }
    app_pick = 1;
    app_pickink = 0;
    if (theme && theme < THEMES && greys)
    {
        tint(1);
        app_face = 8;
        app_light = 0;
        app_dark = app_desk = 9;
        app_ink = 1;
    }
    else if (theme && theme < THEMES && can)
    {
        give_back();
        pens();
        app_face = PEN + FACE;
        app_light = PEN + LIGHT_;
        app_dark = PEN + DARK_;
        app_ink = PEN + INK;
        app_desk = PEN + DESK;
    }
    else
    {
        give_back();
        app_face = app_colours >= 16 ? 8 : 0;
        app_light = 0;
        app_dark = app_colours >= 16 ? 9 : 1;
        app_ink = 1;
        app_desk = 9;
        if (!look && !had_3d)
        {
            app_face = 0;
            app_dark = 1;
        }
    }
    l = look ? look : theme && theme < THEMES && (can || greys) ? BEVEL : SYSTEM;
    app_3d = l == SYSTEM ? had_3d : l == FLAT ? 0 : app_colours >= 16;
    _theme_part = l == ROUND || l == FLAT ? knob : NULL;
}

static void apply(void)
{
    apply_colours();
    if (glass_hook)                             /* it paints the backgrounds, so we have to draw also if there is no theme */
    {
        if (glass_hook(GL_ON, NULL) && !app_face)
        {
            app_face = 8;
            app_dark = 9;
        }
        glass_hook(GL_THEME, NULL);
    }
}

/* are the forms drawn here, and not by the AES? */
static int painting(void)
{
    return own || look || (theme && theme < THEMES && (can || greys)) || (glass_hook && glass_hook(GL_ON, NULL));
}

/* ---- drawing ---- */

static void fill(int x, int y, int w, int h, int color)
{
    GRECT r;
    if (w <= 0 || h <= 0)
    {
        return;
    }
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    vswr_mode(V, 1);
    vsf_perimeter(V, 0);
    vsf_color(V, color);
    vsf_interior(V, 1);
    vr_recfl(V, &r);
}

static void frame(int x, int y, int w, int h, int light, int dark)
{
    fill(x, y, w, 1, light);
    fill(x, y, 1, h, light);
    fill(x, y + h - 1, w, 1, dark);
    fill(x + w - 1, y, 1, h, dark);
}

/* a button or knob: flat, or with its corners cut */
static int knob(int part, int x, int y, int w, int h, int state)
{
    int on = state & PS_ON, few = app_colours < 16, back = on ? few ? 1 : app_dark : app_face;
    if ((part != PT_BUTTON && part != PT_KNOB && part != PT_TOOL) || (part == PT_TOOL && state & PS_FLAT))
    {
        return 0;
    }
    if (look != ROUND)
    {
        fill(x, y, w, h, back);
        frame(x, y, w, h, few ? 1 : app_dark, few ? 1 : app_dark);
        return 1;
    }
    fill(x, y, w, h, app_face);
    fill(x + 1, y + 1, w - 2, h - 2, back);
    if (!on && !few)
    {
        fill(x + 2, y + 1, w - 4, 1, app_light);
        fill(x + 1, y + 2, 1, h - 4, app_light);
        fill(x + 2, y + h - 2, w - 4, 1, app_dark);
    }
    fill(x + 2, y, w - 4, 1, 1);
    fill(x + 2, y + h - 1, w - 4, 1, 1);
    fill(x, y + 2, 1, h - 4, 1);
    fill(x + w - 1, y + 2, 1, h - 4, 1);
    fill(x + 1, y + 1, 1, 1, 1);
    fill(x + w - 2, y + 1, 1, 1, 1);
    fill(x + 1, y + h - 2, 1, 1, 1);
    fill(x + w - 2, y + h - 2, 1, 1, 1);
    return 1;
}

static void button(int x, int y, int w, int h, int on)
{
    if (PART(PT_BUTTON, x, y, w, h, on ? PS_ON : 0))
    {
        return;
    }
    fill(x, y, w, h, on ? app_dark : app_face);
    frame(x, y, w, h, 1, 1);
    if (app_3d)
    {
        frame(x + 1, y + 1, w - 2, h - 2, on ? app_dark : app_light, on ? app_light : app_dark);
    }
}

static void words(int x, int y, const char *s, int off, int ink)
{
    vswr_mode(V, 2);
    if (off && own && own->off)                 /* pressed into the face */
    {
        vst_color(V, app_light);
        v_gtextn(V, x + 1, y + 1, s, strlen(s));
        ink = app_dark;
        off = 0;
    }
    vst_color(V, ink);
    vst_effects(V, off ? 2 : 0);
    v_gtextn(V, x, y, s, strlen(s));
    vst_effects(V, 0);
    vst_color(V, 1);
}

static void well(const GRECT *r, int out)       /* white, with a frame around it */
{
    if (PART(PT_FIELD, r->x - out, r->y - out, r->w + 2 * out, r->h + 2 * out, 0))
    {
        return;
    }
    fill(r->x - out, r->y - out, r->w + 2 * out, r->h + 2 * out, app_paper);
    frame(r->x - out, r->y - out, r->w + 2 * out, r->h + 2 * out, app_3d ? app_dark : 1, app_3d ? app_light : 1);
}

static void one(FORM *f, CONTROL *c, const GRECT *clip)
{
    OBJECT *o = &f->tree[c->ob];
    GRECT r, q;
    int off = (c->flags & CF_DISABLED) != 0, w, on = o->ob_state & OS_SELECTED;
    ctl_rect(c, &r);
    q = r;
    q.x -= 4;
    q.y -= 4 + (c->type == CT_BOX ? app_ch : 0);
    q.w += 8;
    q.h += 8 + (c->type == CT_BOX ? app_ch : 0);
    if (!rc_intersect(clip, &q))
    {
        return;
    }
    vs_clip(V, 1, &q);
    _form_font(1);
    switch (c->type)
    {
        case CT_BUTTON:
            if (own)
            {
                own_part(PT_BUTTON, r.x, r.y, r.w, r.h, (on ? PS_ON : 0) | (c->flags & CF_DEFAULT ? PS_DEFAULT : 0) | (off ? PS_OFF : 0));
            }
            else if (c->flags & CF_DEFAULT)
            {
                frame(r.x - 1, r.y - 1, r.w + 2, r.h + 2, 1, 1);
                if (look != ROUND)
                {
                    frame(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 1, 1);
                }
            }
            if (!own)
            {
                button(r.x, r.y, r.w, r.h, on != 0);
            }
            if (*c->text != '=')
            {
                w = _form_measure(c->text, strlen(c->text));
                words(r.x + (r.w - w) / 2 + (on && app_3d), r.y + (r.h - app_ch) / 2 + (on && app_3d), c->text, off, !on ? app_ink : own ? own->on : 0);
            }
            break;
        case CT_CHECK:
        case CT_RADIO:
            objc_offset(f->tree, c->ob + 1, &q.x, &q.y);
            q.w = 2 * app_cw;
            q.h = app_ch;
            if (PART(c->type == CT_RADIO ? PT_RADIO : PT_CHECK, q.x, q.y, q.w, q.h, (c->value ? PS_ON : 0) | (off ? PS_OFF : 0)))
            {
            }
            else if (c->type == CT_RADIO && look == ROUND)
            {
                int k = app_ch / 2 - 1, m = app_ch > 8 ? k : 2 * k;             /* ST medium: dots are twice as high as wide */
                vswr_mode(V, 1);
                vsf_interior(V, 1);
                vsf_perimeter(V, 0);
                vsf_color(V, 1);
                v_ellipse(V, q.x + app_cw, q.y + k, m, k);
                vsf_color(V, 0);
                v_ellipse(V, q.x + app_cw, q.y + k, m - 1, k - 1);
                if (c->value)
                {
                    vsf_color(V, 1);
                    v_ellipse(V, q.x + app_cw, q.y + k, m / 2, k / 2);
                }
            }
            else
            {
                fill(q.x, q.y, q.w, q.h, 0);
                frame(q.x, q.y, q.w, q.h, 1, 1);
                if (c->type == CT_RADIO && c->value)
                {
                    fill(q.x + 3, q.y + 3, q.w - 6, q.h - 6, 1);
                }
            }
            words(q.x + 3 * app_cw, q.y, c->text, off, app_ink);
            break;
        case CT_LABEL:
            words(r.x, r.y, c->text, off, app_ink);
            break;
        case CT_EDIT:
        case CT_COMBO:
            if (c->type == CT_COMBO)
            {
                if (!c->max)
                {
                    break;                      /* widget.c draws all of it */
                }
                r.w -= 2 * app_cw + 1;
            }
            well(&r, 2);
            _form_font(0);
            vs_clip(V, 0, &q);
            objc_draw(f->tree, c->type == CT_COMBO ? c->ob + 1 : c->ob, 0, &q);
            return;
        case CT_BOX:
            if (PART(PT_FRAME, r.x, r.y, r.w, r.h, 0))
            {
            }
            else if (app_3d)
            {
                frame(r.x + 1, r.y + 1, r.w - 1, r.h - 1, app_light, app_light);
            }
            if (!own)
            {
                frame(r.x, r.y, r.w - 1, r.h - 1, app_3d ? app_dark : 1, app_3d ? app_dark : 1);
            }
            if (*c->text)
            {
                w = _form_measure(c->text, strlen(c->text));
                if (!PART(PT_PANEL, r.x + app_cw - 2, r.y - app_ch / 2, w + 4, app_ch, 0))
                {
                    fill(r.x + app_cw - 2, r.y - app_ch / 2, w + 4, app_ch, app_face);
                }
                words(r.x + app_cw, r.y - app_ch / 2, c->text, 0, app_ink);
            }
            break;
        case CT_LIST:
            if (own)                            /* form.c draws the scroll bar */
            {
                well(&r, 0);
                break;
            }
            fill(r.x, r.y, r.w, r.h, app_paper);
            fill(r.x + r.w - 2 * app_cw, r.y, 2 * app_cw, r.h, app_face);
            frame(r.x, r.y, r.w, r.h, 1, 1);
            frame(r.x + r.w - 2 * app_cw, r.y, 2 * app_cw, r.h, 1, 1);
            button(r.x + r.w - 2 * app_cw, r.y, 2 * app_cw, app_ch, 0);
            button(r.x + r.w - 2 * app_cw, r.y + r.h - app_ch, 2 * app_cw, app_ch, 0);
            break;
        case CT_CANVAS:
            if (c->flags & CF_SMALL && c->draw)         /* it has no frame, and draws all of itself */
            {
                break;
            }
            fill(r.x, r.y, r.w, r.h, app_paper);
            frame(r.x, r.y, r.w, r.h, 1, 1);
            break;
    }
    _form_font(0);
    vs_clip(V, 0, &q);
}

/* instead of the AES */
static int paint(FORM *f, const GRECT *clip)
{
    GRECT r;
    int i;
    if (direct && ours)                         /* another program may have used the pens */
    {
        pens();
    }
    if (!painting())
    {
        return 0;
    }
    if (f->color || f->pattern)
    {
        objc_draw(f->tree, 0, 0, clip);
    }
    else
    {
        r.x = f->tree->ob_x;
        r.y = f->tree->ob_y;
        r.w = f->tree->ob_width;
        r.h = f->tree->ob_height;
        vs_clip(V, 1, clip);
        _panel_y = r.y;
        if (!PART(PT_PANEL, r.x, r.y, r.w, r.h, 0))
        {
            fill(r.x, r.y, r.w, r.h, app_face);
        }
        vs_clip(V, 0, &r);
    }
    for (i = 0; i < f->n; i++)
    {
        if (!(f->tree[f->ctl[i].ob].ob_flags & OF_HIDETREE))
        {
            if (glass_hook)
            {
                vs_clip(V, 1, clip);
                glass_hook(GL_BACK, &f->ctl[i]);
                vs_clip(V, 0, clip);
                glass_hook(GL_BEGIN, &f->ctl[i]);
            }
            one(f, &f->ctl[i], clip);
            if (glass_hook)
            {
                glass_hook(GL_END, NULL);
            }
        }
    }
    return 1;
}

/* ---- the file for all programs ---- */

static char path[140];

static void find_file(void)                     /* at the start: later the program may be in another folder */
{
    char *p;
    path[0] = 'A' + Dgetdrv();
    path[1] = ':';
    Dgetpath(path + 2, 0);
    p = strrchr(path, '\\');                    /* C:\APPS\FSHEET: one folder up */
    strcpy(p ? p : path + strlen(path), "\\THEME.INF");
}

static int number_of(const char *name)
{
    char b[20];
    int i;
    if (!stricmp(name, as_system))
    {
        return NOBODYS;
    }
    for (i = 0; i < THEMES || look_at(i - THEMES); i++)
    {
        if (!stricmp(name_at(i, b), name))
        {
            return i;
        }
    }
    return -1;
}

static char second[32];                         /* a line that is not for us: it is kept */

/* n: a number of ours, or NOBODYS */
static void take(int n)
{
    int t = n == NOBODYS ? system_theme() : n;
    follow = n == NOBODYS && t >= 0;
    theme = t < 0 ? 0 : t;
}

static void load(void)
{
    char *s = file_read(path, NULL), *p;
    int n;
    app_as_system = 1;
    app_blur = 1;
    if (glass_hook)
    {
        app_solid = (short)glass_hook(GL_SYSTEM, NULL);
    }
    if (!s)                                     /* nobody has chosen yet */
    {
        take(NOBODYS);
        return;
    }
    p = strchr(s, '\n');                        /* the second line, for glass.c: glass 80 1 */
    if (glass_hook)
    {
        if (p && !strncmp(p + 1, "glass ", 6))  /* without it: as SpriNTtoMac says */
        {
            p += 7;
            n = atoi(p);
            app_solid = n < 30 || n > 100 ? 100 : n;
            p += strcspn(p, " ");
            app_blur = *p && atoi(p);
            app_as_system = 0;
        }
    }
    else
    {
        sprintf(second, "%.30s", p && !strncmp(p + 1, "glass ", 6) ? p + 1 : "");
        second[strcspn(second, "\r\n")] = 0;
    }
    s[strcspn(s, "\r\n")] = 0;                  /* Dune 1 */
    p = strrchr(s, ' ');                      /* a name can have a space: Windows 95 0 */
    if (p)
    {
        *p++ = 0;
        look = atoi(p) & 3;
    }
    n = number_of(s);
    take(n < 0 ? 0 : n);
    free(s);
}

static void all_again(void)
{
    FORM *f;
    apply();
    for (f = form_next(NULL); f; f = form_next(f))
    {
        if (f->win)
        {
            title_bar(f);
            form_redraw(f);
        }
    }
}

static void keep(void)
{
    char t[70], n[20];
    short m[8];
    if (glass_hook)
    {
        sprintf(second, !app_as_system ? "glass %d %d" : "", app_solid, app_blur);
    }
    sprintf(t, *second ? "%s %d\r\n%s\r\n" : "%s %d\r\n", name_at(follow ? NOBODYS : theme, n), look, second);
    file_write(path, t, strlen(t));
    if (aes_count != 1 && aes_version >= 0x400)
    {
        memset(m, 0, sizeof m);
        m[0] = AGAIN;
        m[1] = aes_info(2);
        shel_write(7, 0, 0, (char *)m, NULL);   /* to everybody */
    }
}

int theme_set(const char *name, int l)
{
    int n = number_of(name);
    if (n < 0)
    {
        return 0;
    }
    take(n);
    look = l < 0 ? look : l & 3;
    all_again();
    keep();
    return 1;
}

/* ---- what form.c calls ---- */

long _theme_event(int what, void *p, const GRECT *clip)
{
    int i;
    switch (what)
    {
        case TH_START:
            had_3d = app_3d;
            {
                short x[57];
                x[4] = 0;
                vq_extnd(V, 1, x);
                can = app_colours >= 256 || x[4] >= 8;
                direct = x[4] > 8;
            }
            greys = app_colours == 16 && !can;
            if (greys)
            {
                vq_color(V, 8, 1, grey[0]);
                vq_color(V, 9, 1, grey[1]);
            }
            shapes = looks_list && can && looks_list[0]->fine(NULL, 0, 0, 0, 0, 0, 0);
            for (i = 0; can && i < (looks_list ? 10 : ROLES); i++)
            {
                vq_color(V, i < ROLES ? PEN + i : MORE + i - ROLES, 1, saved[i]);
            }
            if (glass_hook)
            {
                glass_hook(GL_START, &can);
            }
            if (!started)
            {
                started = 1;
                find_file();
                load();
            }
            apply();
            break;
        case TH_LEAVE:
            give_back();
            if (glass_hook)
            {
                glass_hook(GL_LEAVE, NULL);
            }
            app_3d = had_3d;
            break;
        case TH_PAINT:
            return paint(p, clip);
        case TH_MESSAGE:
        {
            short *m = p;
            if (m[0] == AGAIN && m[1] != aes_info(2))
            {
                load();
                all_again();
            }
            else if (follow && m[0] == WM_TOPPED && (i = system_theme()) != theme)
            {
                take(i < 0 ? 0 : NOBODYS);
                all_again();
            }
            else if (glass_hook && app_as_system && m[0] == WM_TOPPED && (i = (int)glass_hook(GL_SYSTEM, NULL)) != app_solid)
            {
                app_solid = i;
                all_again();
            }
            else if (tinted && (m[0] == WM_TOPPED || m[0] == 31 || m[0] == 33))         /* another program may have other ones */
            {
                tint(1);
            }
            else if (ours && (m[0] == WM_TOPPED || m[0] == 31 || m[0] == 33))       /* ours again: the pens too. 31, 33: WM_ONTOP, WM_NEWTOP as systems have them */
            {
                pens();
            }
            break;
        }
        case TH_WINDOW:
            title_bar(p);
            break;
        case TH_SET:                            /* from a script: "Dune", "Dune 2"; gives the name if it is empty */
        {
            char *s = p, *n = strrchr(s, ' ');
            if (n && number_of(s) < 0)
            {
                *n++ = 0;
            }
            else
            {
                n = NULL;
            }
            return theme_set(s, n ? atoi(n) : -1);
        }
        case TH_AGAIN:
            all_again();
            break;
        case TH_NAME:
            return (long)theme_name();
        case TH_FILES:                          /* where the parts of the file window go; 0: as usual */
            return own ? (long)own->files : 0;
    }
    return 0;
}

/* ---- choosing ---- */

static void pick(FORM *f, CONTROL *c);
static int how_many;                            /* themes in the list; behind them: as SpriNTtoMac */
enum { L3_ = 4, SOLID_, BLUR_, SYSTEM_, NOTE_, OK_, CANCEL_ };

#define CONTROL_(type, x, y, w, h, flags, text, click, change, name) { type, x, y, w, h, flags, 0, text, click, change, NULL, name }
static CONTROL ctl[] =
{
    CONTROL_(CT_LABEL, 16, 18, 80, 16, 0, "Colours:", NULL, NULL, "l1"),
    CONTROL_(CT_COMBO, 104, 16, 152, 20, 0, "", NULL, pick, "colours"),
    CONTROL_(CT_LABEL, 16, 46, 80, 16, 0, "Buttons:", NULL, NULL, "l2"),
    CONTROL_(CT_COMBO, 104, 44, 152, 20, 0, "As the theme\nBevelled\nFlat\nRound", NULL, pick, "look"),
    CONTROL_(CT_LABEL, 16, 74, 88, 16, CF_HIDDEN, "Solid:", NULL, NULL, "l3"),
    CONTROL_(CT_SLIDER, 104, 74, 152, 16, CF_HIDDEN, "30 100 5", NULL, pick, "solid"),
    CONTROL_(CT_CHECK, 104, 98, 152, 16, CF_HIDDEN, "Blurred below", pick, NULL, "blur"),
    CONTROL_(CT_CHECK, 104, 122, 152, 16, CF_HIDDEN, "As SpriNTtoMac", pick, NULL, "system"),
    CONTROL_(CT_LABEL, 16, 74, 240, 16, 0, "", NULL, NULL, "note"),
    CONTROL_(CT_BUTTON, 40, 104, 88, 16, CF_DEFAULT | CF_CLOSE, "OK", NULL, NULL, "ok"),
    CONTROL_(CT_BUTTON, 144, 104, 88, 16, CF_CANCEL | CF_CLOSE, "Cancel", NULL, NULL, "cancel")
};
static FORM form = { "theme", "Theme", FK_DIALOG, 272, 136, sizeof ctl / sizeof *ctl, ctl };

/* the whole program shows it at once */
static void pick(FORM *f, CONTROL *c)
{
    (void)f;
    take(ctl[1].value >= how_many ? NOBODYS : (int)ctl[1].value);
    look = (int)ctl[3].value;
    if (glass_hook)
    {
        if (c == &ctl[SOLID_] || c == &ctl[BLUR_])
        {
            ctl_set(&ctl[SYSTEM_], 0);
        }
        app_as_system = (short)ctl[SYSTEM_].value;
        if (c == &ctl[SYSTEM_] && app_as_system)
        {
            app_solid = (short)glass_hook(GL_SYSTEM, NULL);
            ctl_set(&ctl[SOLID_], app_solid);
            ctl_set(&ctl[BLUR_], 1);
        }
        if (!app_as_system)                     /* the slider has steps, the system need not */
        {
            app_solid = (short)ctl[SOLID_].value;
        }
        app_blur = (short)ctl[BLUR_].value;
        ctl_enable(&ctl[BLUR_], app_solid < 100);
    }
    ctl_enable(&ctl[3], theme < THEMES);
    all_again();
}

static int app_solid_(void)
{
    return glass_hook ? app_solid : 100;
}

void theme_choose(FORM *f, CONTROL *c)
{
    int t = follow ? NOBODYS : theme, l = look, g = app_solid_(), b = app_blur, y = app_as_system, r;
    (void)f;
    (void)c;
    if (glass_hook && form.h < 200)             /* a slider for how much one sees through, on SpriNTtoMac */
    {
        form.h += 76;
        ctl[NOTE_].y += 76;
        ctl[OK_].y += 76;
        ctl[CANCEL_].y += 76;
        for (r = L3_; r <= SYSTEM_; r++)
        {
            ctl[r].flags &= ~CF_HIDDEN;
        }
    }
    if (!form_add(&form))
    {
        return;
    }
    {
        char list[400];
        int i;
        strcpy(list, names);
        for (i = 0; look_at(i); i++)
        {
            strcat(list, "\n");
            strcat(list, look_at(i)->name);
        }
        how_many = THEMES + i;
        if (system_theme() >= 0)
        {
            strcat(list, "\n");
            strcat(list, as_system);
        }
        ctl_set_text(&ctl[1], list);
    }
    ctl_set(&ctl[1], follow ? how_many : theme);
    ctl_set(&ctl[3], look);
    if (glass_hook)
    {
        ctl_set(&ctl[SOLID_], app_solid);
        ctl_set(&ctl[BLUR_], app_blur);
        ctl_set(&ctl[SYSTEM_], app_as_system);
        ctl_enable(&ctl[SYSTEM_], can);
        ctl_enable(&ctl[SOLID_], can);
        ctl_enable(&ctl[BLUR_], can && app_solid < 100);
    }
    ctl_set_text(&ctl[NOTE_], can || greys ? "For all programs with themes." : "The colours need 16 of them.");
    ctl_enable(&ctl[1], can || greys || looks_list);
    ctl_enable(&ctl[3], theme < THEMES);
    r = form_modal(&form);
    if (r && (t != (follow ? NOBODYS : theme) || l != look || g != app_solid_() || (glass_hook && (b != app_blur || y != app_as_system))))
    {
        keep();
    }
    else if (!r && (t != (follow ? NOBODYS : theme) || l != look || g != app_solid_() || (glass_hook && (b != app_blur || y != app_as_system))))
    {
        take(t);
        look = l;
        if (glass_hook)
        {
            app_solid = g;
            app_blur = b;
            app_as_system = y;
        }
        all_again();
    }
}
