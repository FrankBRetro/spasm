/* see theme.h. The colours are those of EdWord's gemtheme.c. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <theme.h>
#include <easy.h>
#include <tos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define V app_vdi
enum { PEN = 250, THEMES = 17, AGAIN = 0x5448 };         /* AGAIN: a message to the other programs, "TH" */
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

static int theme, look, can, direct, ours, started;     /* can: there are enough pens; direct: no palette, so a pen is only good for what is drawn next; ours: the pens are changed */
static short saved[ROLES][3], had_3d;

static const char *name_at(int n, char *b)
{
    const char *s = names;
    while (n--)
    {
        s = strchr(s, '\n') + 1;
    }
    sprintf(b, "%.*s", (int)strcspn(s, "\n"), s);
    return b;
}

const char *theme_name(void)
{
    static char b[16];
    return name_at(theme, b);
}

/* ---- the pens ---- */

static void pens(void)
{
    short c[3];
    int i, k;
    for (i = 0; i < ROLES; i++)
    {
        for (k = 0; k < 3; k++)
        {
            c[k] = colours[theme][i][k] * 1000L / 255;
        }
        vs_color(V, PEN + i, c);
    }
    ours = 1;
}

static void give_back(void)
{
    int i;
    for (i = 0; ours && i < ROLES; i++)
    {
        vs_color(V, PEN + i, saved[i]);
    }
    ours = 0;
}

static void knob(int x, int y, int w, int h, int on);

static void apply(void)
{
    int l;
    if (theme && can)
    {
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
    l = look ? look : theme && can ? BEVEL : SYSTEM;
    app_3d = l == SYSTEM ? had_3d : l == FLAT ? 0 : app_colours >= 16;
    _theme_knob = l == ROUND || l == FLAT ? knob : NULL;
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
static void knob(int x, int y, int w, int h, int on)
{
    int few = app_colours < 16, back = on ? few ? 1 : app_dark : app_face;
    if (look != ROUND)
    {
        fill(x, y, w, h, back);
        frame(x, y, w, h, few ? 1 : app_dark, few ? 1 : app_dark);
        return;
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
}

static void button(int x, int y, int w, int h, int on)
{
    if (_theme_knob)
    {
        knob(x, y, w, h, on);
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
    vst_color(V, ink);
    vst_effects(V, off ? 2 : 0);
    v_gtextn(V, x, y, s, strlen(s));
    vst_effects(V, 0);
    vst_color(V, 1);
}

static void well(const GRECT *r, int out)       /* white, with a frame around it */
{
    fill(r->x - out, r->y - out, r->w + 2 * out, r->h + 2 * out, 0);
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
            if (c->flags & CF_DEFAULT)
            {
                frame(r.x - 1, r.y - 1, r.w + 2, r.h + 2, 1, 1);
                if (look != ROUND)
                {
                    frame(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 1, 1);
                }
            }
            button(r.x, r.y, r.w, r.h, on != 0);
            if (*c->text != '=')
            {
                w = _form_measure(c->text, strlen(c->text));
                words(r.x + (r.w - w) / 2 + (on && app_3d), r.y + (r.h - app_ch) / 2 + (on && app_3d), c->text, off, on ? 0 : app_ink);
            }
            break;
        case CT_CHECK:
        case CT_RADIO:
            objc_offset(f->tree, c->ob + 1, &q.x, &q.y);
            q.w = 2 * app_cw;
            q.h = app_ch;
            if (c->type == CT_RADIO && look == ROUND)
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
            if (app_3d)
            {
                frame(r.x + 1, r.y + 1, r.w - 1, r.h - 1, app_light, app_light);
            }
            frame(r.x, r.y, r.w - 1, r.h - 1, app_3d ? app_dark : 1, app_3d ? app_dark : 1);
            if (*c->text)
            {
                w = _form_measure(c->text, strlen(c->text));
                fill(r.x + app_cw - 2, r.y - app_ch / 2, w + 4, app_ch, app_face);
                words(r.x + app_cw, r.y - app_ch / 2, c->text, 0, app_ink);
            }
            break;
        case CT_LIST:
            fill(r.x, r.y, r.w, r.h, 0);
            fill(r.x + r.w - 2 * app_cw, r.y, 2 * app_cw, r.h, app_face);
            frame(r.x, r.y, r.w, r.h, 1, 1);
            frame(r.x + r.w - 2 * app_cw, r.y, 2 * app_cw, r.h, 1, 1);
            button(r.x + r.w - 2 * app_cw, r.y, 2 * app_cw, app_ch, 0);
            button(r.x + r.w - 2 * app_cw, r.y + r.h - app_ch, 2 * app_cw, app_ch, 0);
            break;
        case CT_CANVAS:
            fill(r.x, r.y, r.w, r.h, 0);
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
    if (!look && !(theme && can))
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
        fill(r.x, r.y, r.w, r.h, app_face);
        vs_clip(V, 0, &r);
    }
    for (i = 0; i < f->n; i++)
    {
        if (!(f->tree[f->ctl[i].ob].ob_flags & OF_HIDETREE))
        {
            one(f, &f->ctl[i], clip);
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
    char b[16];
    int i;
    for (i = 0; i < THEMES; i++)
    {
        if (!stricmp(name_at(i, b), name))
        {
            return i;
        }
    }
    return -1;
}

static void load(void)
{
    char *s = file_read(path, NULL), *p;
    int n;
    if (!s)
    {
        return;
    }
    s[strcspn(s, "\r\n")] = 0;                  /* Dune 1 */
    p = strchr(s, ' ');
    if (p)
    {
        *p++ = 0;
        look = atoi(p) & 3;
    }
    n = number_of(s);
    theme = n < 0 ? 0 : n;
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
            form_redraw(f);
        }
    }
}

static void keep(void)
{
    char t[30], n[16];
    short m[8];
    sprintf(t, "%s %d\r\n", name_at(theme, n), look);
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
    theme = n;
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
            for (i = 0; can && i < ROLES; i++)
            {
                vq_color(V, PEN + i, 1, saved[i]);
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
            else if (ours && (m[0] == WM_TOPPED || m[0] == 31 || m[0] == 33))       /* ours again: the pens too. 31, 33: WM_ONTOP, WM_NEWTOP as systems have them */
            {
                pens();
            }
            break;
        }
        case TH_SET:                            /* from a script: "Dune", "Dune 2"; gives the name if it is empty */
        {
            char *s = p, *n = strchr(s, ' ');
            if (n)
            {
                *n++ = 0;
            }
            return theme_set(s, n ? atoi(n) : -1);
        }
        case TH_NAME:
            return (long)theme_name();
    }
    return 0;
}

/* ---- choosing ---- */

static void pick(FORM *f, CONTROL *c);

#define CONTROL_(type, x, y, w, h, flags, text, click, change, name) { type, x, y, w, h, flags, 0, text, click, change, NULL, name }
static CONTROL ctl[] =
{
    CONTROL_(CT_LABEL, 16, 18, 80, 16, 0, "Colours:", NULL, NULL, "l1"),
    CONTROL_(CT_COMBO, 104, 16, 152, 20, 0, (char *)names, NULL, pick, "colours"),
    CONTROL_(CT_LABEL, 16, 46, 80, 16, 0, "Buttons:", NULL, NULL, "l2"),
    CONTROL_(CT_COMBO, 104, 44, 152, 20, 0, "As the system\nBevelled\nFlat\nRound", NULL, pick, "look"),
    CONTROL_(CT_LABEL, 16, 74, 240, 16, 0, "", NULL, NULL, "note"),
    CONTROL_(CT_BUTTON, 40, 104, 88, 16, CF_DEFAULT | CF_CLOSE, "OK", NULL, NULL, "ok"),
    CONTROL_(CT_BUTTON, 144, 104, 88, 16, CF_CANCEL | CF_CLOSE, "Cancel", NULL, NULL, "cancel")
};
static FORM form = { "theme", "Theme", FK_DIALOG, 272, 136, sizeof ctl / sizeof *ctl, ctl };

/* the whole program shows it at once */
static void pick(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    theme = (int)ctl[1].value;
    look = (int)ctl[3].value;
    all_again();
}

void theme_choose(FORM *f, CONTROL *c)
{
    int t = theme, l = look, r;
    (void)f;
    (void)c;
    if (!form_add(&form))
    {
        return;
    }
    ctl_set(&ctl[1], theme);
    ctl_set(&ctl[3], look);
    ctl_set_text(&ctl[4], can ? "For all programs with themes." : "The colours need 256 of them.");
    ctl_enable(&ctl[1], can);
    r = form_modal(&form);
    if (r && (t != theme || l != look))
    {
        keep();
    }
    else if (!r && (t != theme || l != look))
    {
        theme = t;
        look = l;
        all_again();
    }
}
