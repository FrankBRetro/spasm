/* Combo boxes, spin boxes, sliders, progress bars and tabs for forms. Drawn with the VDI, already clipped, with the
 * system's font set. Only in programs that use them. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define V app_vdi
static void fill(int x, int y, int w, int h, int color, int style) { GRECT r; r.x = x; r.y = y; r.w = w; r.h = h; vswr_mode(V, 1); vsf_perimeter(V, 0); vsf_color(V, color); vsf_interior(V, style ? 2 : 1); if (style) vsf_style(V, style); vr_recfl(V, &r); }
static void line(int x0, int y0, int x1, int y1, int color) { short p[4]; p[0] = x0; p[1] = y0; p[2] = x1; p[3] = y1; vswr_mode(V, 1); vsl_color(V, color); v_pline(V, 2, p); }
static void frame(int x, int y, int w, int h, int light, int dark) { line(x, y, x + w - 1, y, light); line(x, y, x, y + h - 1, light); line(x, y + h - 1, x + w - 1, y + h - 1, dark); line(x + w - 1, y, x + w - 1, y + h - 1, dark); }
static int grey(void) { return app_face; }
static void panel(int x, int y, int w, int h) { if (!PART(PT_PANEL, x, y, w, h, 0)) fill(x, y, w, h, grey(), 0); }
static void knob(int x, int y, int w, int h) { if (PART(PT_KNOB, x, y, w, h, 0)) return; fill(x, y, w, h, grey(), 0); frame(x, y, w, h, 1, 1); if (app_3d) frame(x + 1, y + 1, w - 2, h - 2, app_light, app_dark); }
static void well(int x, int y, int w, int h) { if (PART(PT_FIELD, x, y, w, h, 0)) return; fill(x, y, w, h, app_paper, 0); frame(x, y, w, h, 1, 1); }
static void arrow(int x, int y, int w, int h, int up, int on) {     /* a triangle in the middle of the button */
    if (PART(PT_ARROW, x, y, w, h, (up ? PS_UP : 0) | (on ? 0 : PS_OFF))) return;
    int n = (h < w ? h : w) / 4 + 1, i, cx = x + w / 2, cy = y + (h - n) / 2; for (i = 0; i < n; i++) line(cx - i, up ? cy + i : cy + n - 1 - i, cx + i, up ? cy + i : cy + n - 1 - i, on ? app_ink : app_dark);
}
static int ink = 1;
static void text(int x, int y, const char *s, int n, int w, int on) { vswr_mode(V, 2); vst_color(V, ink); vst_effects(V, on ? 0 : 2); while (n > 0 && vqt_width(V, s, n) > w) n--; v_gtextn(V, x, y, s, n); vst_effects(V, 0); }
static char *nth(char *s, int n) { while (n > 0 && s) { s = strchr(s, '\n'); if (s) s++; n--; } return s; }
static int lines(CONTROL *c) { int n = 0; char *s = c->text; if (!*s) return 0; while (s) { n++; s = nth(s, 1); } return n; }
static int part(long v, CONTROL *c, int room) { long all = c->high - c->low; v -= c->low; while (all > 60000) { all >>= 1; v >>= 1; } return v * room / all; }
static int tab_h(void) { return app_ch + 4; }

void _widget_draw(CONTROL *c, const GRECT *clip) {
    GRECT r; char b[24]; int on = !(c->flags & CF_DISABLED), aw = 2 * app_cw, ty, i, k; char *s; (void)clip; ctl_rect(c, &r); ty = r.y + (r.h - app_ch) / 2;
    switch (c->type) {
    case CT_COMBO:
        if (!c->max) { well(r.x, r.y, r.w - aw, r.h); s = c->value < 0 ? NULL : nth(c->text, c->value); while (s && *s == ' ') s++; if (s) text(r.x + app_cw / 2, ty, s, strcspn(s, "\n"), r.w - aw - app_cw, on); }
        knob(r.x + r.w - aw - 1, r.y, aw + 1, r.h); arrow(r.x + r.w - aw - 1, r.y, aw + 1, r.h, 0, on); return;
    case CT_SPIN:
        well(r.x, r.y, r.w - 2 * aw, r.h); k = sprintf(b, "%ld", c->value); text(r.x + r.w - 2 * aw - app_cw / 2 - vqt_width(V, b, k), ty, b, k, r.w - 2 * aw, on);
        for (i = 0; i < 2; i++) { knob(r.x + r.w - (2 - i) * aw - 1, r.y, aw + 1, r.h); arrow(r.x + r.w - (2 - i) * aw - 1, r.y, aw + 1, r.h, i, on); } return;
    case CT_SLIDER:
        if (r.w >= r.h) { panel(r.x, r.y, r.w, r.h); if (!PART(PT_GROOVE, r.x, r.y + r.h / 2 - 2, r.w, 4, 0)) well(r.x, r.y + r.h / 2 - 2, r.w, 4); if (on) knob(r.x + part(c->value, c, r.w - aw), r.y, aw, r.h); }
        else { panel(r.x, r.y, r.w, r.h); if (!PART(PT_GROOVE, r.x + r.w / 2 - 2, r.y, 4, r.h, 0)) well(r.x + r.w / 2 - 2, r.y, 4, r.h); if (on) knob(r.x, r.y + r.h - app_ch - part(c->value, c, r.h - app_ch), r.w, app_ch); }
        return;
    case CT_PROGRESS: {
        int w = part(c->value, c, r.w - 2), how = 0; well(r.x, r.y, r.w, r.h); if (w) how = _theme_part ? _theme_part(PT_FILL, r.x + 1, r.y + 1, w, r.h - 2, 0) : 0; if (w && !how) fill(r.x + 1, r.y + 1, w, r.h - 2, app_colours >= 16 ? 4 : 1, app_colours >= 16 ? 0 : 4);
        k = sprintf(b, "%d%%", part(c->value, c, 100)); w = vqt_width(V, b, k); if (how == 2) return; if (r.h >= app_ch && how && app_colours >= 16) { int at = part(c->value, c, r.w - 2) + r.x + 1, i; for (i = 0; i < 2; i++) { GRECT q = r; if (i) { q.x = at; q.w = r.x + r.w - at; } else q.w = at - r.x; if (!rc_intersect(clip, &q)) continue; vs_clip(V, 1, &q); ink = i ? 1 : how == 3 ? 0 : app_pickink; text(r.x + (r.w - w) / 2, ty, b, k, w, on); } ink = 1; vs_clip(V, 1, clip); return; } if (r.h >= app_ch) { fill(r.x + (r.w - w) / 2 - 2, ty + 1, w + 4, app_ch - 2, 0, 0); text(r.x + (r.w - w) / 2, ty, b, k, w, on); } return; }
    case CT_TABS: {
        int x = r.x + 2, h = tab_h(), w, sel, low; if (PART(PT_TAB, r.x, r.y + h, r.w, r.h - h, PS_FLAT)) { panel(r.x, r.y, r.w, h); ink = app_ink; for (i = 0, s = c->text; s && *s; i++, s = nth(s, 1)) { k = strcspn(s, "\n"); w = vqt_width(V, s, k) + 2 * app_cw; sel = i == c->value; PART(PT_TAB, x, r.y, w + 1, h + 1, (sel ? PS_ON : 0) | (i ? 0 : PS_FIRST)); text(x + app_cw, r.y + (h - app_ch) / 2 + (sel ? 0 : 1), s, k, w, on); x += w + 2; } ink = 1; return; }
        line(r.x, r.y + h, r.x, r.y + r.h - 1, 1); line(r.x, r.y + r.h - 1, r.x + r.w - 1, r.y + r.h - 1, 1); line(r.x + r.w - 1, r.y + h, r.x + r.w - 1, r.y + r.h - 1, 1); panel(r.x, r.y, r.w, h); line(r.x, r.y + h, r.x + r.w - 1, r.y + h, 1);
        low = app_ch > 8 ? 3 : 2;               /* the others are that much lower than the one in front, and their letters are below their line */
        for (i = 0, s = c->text; s && *s; i++, s = nth(s, 1)) { k = strcspn(s, "\n"); w = vqt_width(V, s, k) + 2 * app_cw; sel = i == c->value; if (!sel) fill(x + 1, r.y + low, w - 1, h - low, app_face ? app_face : 1, app_face ? 0 : 1); line(x, r.y + (sel ? 0 : low), x + w, r.y + (sel ? 0 : low), 1); line(x, r.y + (sel ? 0 : low), x, r.y + h, 1); line(x + w, r.y + (sel ? 0 : low), x + w, r.y + h, 1); if (sel) line(x + 1, r.y + h, x + w - 1, r.y + h, grey()); ink = app_ink; if (!sel && !app_face) fill(x + app_cw / 2, r.y + low + 1, w - app_cw + 1, h - low - 2, 0, 0); text(x + app_cw, r.y + (h - app_ch) / 2 + (sel ? 0 : 1), s, k, w, on); ink = 1; x += w + 2; }
        return; }
    }
}

/* ---- the list of a combo box: like a menu it has the screen for itself while it is down, no longer ---- */
#define MAXVIS 16
int _popup_ends;                            /* 1: left and right end it too, with -3 and -4: menus */
static int first_of(const char *s) { while (*s == ' ' || *s == 8) s++; return *s >= 'a' && *s <= 'z' ? *s - 32 : *s; }
/* a line that begins with \1 is greyed: it cannot be chosen */
int _popup(const GRECT *at, char *text, int cur) {
    static OBJECT t[MAXVIS + 1]; static char item[MAXVIS][84]; GRECT r, d; short mx, my, mb, ks, key, br, msg[8]; int all, vis, top, i, o, held, away = 0, res = -2, e, again = 1, tick = 0;
    for (all = 0, e = 0; text[e]; ) { all++; e += strcspn(text + e, "\n"); if (text[e]) e++; } if (!all) return -1; wind_rect(0, WF_WORKXYWH, &d); vis = d.h / app_ch - 2; if (vis > (_popup_ends ? MAXVIS : 10)) vis = _popup_ends ? MAXVIS : 10; if (vis > all) vis = all; if (_popup_ends) cur = -1; r = *at; for (i = 0; i < all; i++) { char *s = nth(text, i); int w = app_text_width(s, strcspn(s, "\n")) + 3 * app_cw; if (w > r.w) r.w = w; } r.y += r.h; r.h = vis * app_ch; if (r.y + r.h > d.y + d.h - 2) r.y = at->y - r.h - 1; if (r.y < 0) r.y = 0;
    memset(t, 0, sizeof t); t[0].ob_next = -1; t[0].ob_head = 1; t[0].ob_tail = vis; t[0].ob_type = G_BOX; t[0].ob_state = OS_SHADOWED; t[0].ob_spec = 0xFF1100; t[0].ob_x = r.x; t[0].ob_y = r.y; t[0].ob_width = r.w; t[0].ob_height = r.h;
    for (i = 1; i <= vis; i++) { t[i].ob_next = i == vis ? 0 : i + 1; t[i].ob_head = t[i].ob_tail = -1; t[i].ob_type = G_STRING; t[i].ob_spec = (long)item[i-1]; t[i].ob_y = (i - 1) * app_ch; t[i].ob_width = r.w; t[i].ob_height = app_ch; } t[vis].ob_flags = OF_LASTOB;
    top = cur >= vis ? cur - vis + 1 : 0; d = r; d.x -= 2; d.y -= 2; d.w += 6; d.h += 6;
    wind_update(BEG_UPDATE); wind_update(BEG_MCTRL); form_dial(FMD_START, &d); graf_mkstate(&mx, &my, &mb, &ks); held = mb & 1;
    while (res == -2) {
        if (again) { for (i = 0; i < vis; i++) { char *s = nth(text, top + i); int n = strcspn(s, "\n"); if (n > 80) n = 80; int g = *s == 1; if (g) s++, n--; item[i][0] = ' '; memcpy(item[i] + 1, s, n); item[i][n+1] = 0; t[i+1].ob_state = g ? OS_DISABLED : top + i == cur ? OS_SELECTED : 0; } graf_mouse(M_OFF, NULL); objc_draw(t, 0, 1, &d); graf_mouse(M_ON, NULL); again = 0; }
        if (held) { evnt_timer(20); graf_mkstate(&mx, &my, &mb, &ks); e = MU_TIMER; if (!(mb & 1)) { held = 0; o = objc_find(t, 0, 1, mx, my); if (o > 0 && *nth(text, top + o - 1) != 1) { res = top + o - 1; break; } if (away) { res = -1; break; } } }
        else e = evnt_multi(MU_KEYBD | MU_BUTTON | MU_TIMER, 1, 1, 1, 0, NULL, 0, NULL, msg, 30, &mx, &my, &mb, &ks, &key, &br);
        if (e & MU_KEYBD) { int k = key >> 8 & 255, a = key & 255; int was = cur; if (k == 0x48) { do cur--; while (cur >= 0 && *nth(text, cur) == 1); if (cur < 0) cur = was; } else if (k == 0x50) { do cur++; while (cur < all && *nth(text, cur) == 1); if (cur >= all) cur = was; } else if ((k == 0x4b || k == 0x4d) && _popup_ends) res = k == 0x4b ? -3 : -4; else if (a == 13 || a == 32) res = cur; else if (a > 32 && a < 127) { int j, u = a >= 'a' && a <= 'z' ? a - 32 : a; for (j = 1; j <= all; j++) { char *s = nth(text, (cur + j + all) % all); if (*s != 1 && first_of(s) == u) { cur = (cur + j + all) % all; break; } } } else if (a == 27 || k == 0x61) res = -1; if (cur >= 0 && cur < top) top = cur; if (cur >= top + vis) top = cur - vis + 1; again = 1; continue; }
        o = objc_find(t, 0, 1, mx, my); if (o <= 0) away = 1;
        if (e & MU_BUTTON) { evnt_button(1, 1, 0, &mx, &my, &mb, &ks); o = objc_find(t, 0, 1, mx, my); res = o > 0 ? top + o - 1 : -1; if (res >= 0 && *nth(text, res) == 1) { res = -2; continue; } break; }
        if (o > 0) { if (++tick % 4 == 0) { if (o == 1 && top) { top--; again = 1; } if (o == vis && top + vis < all) { top++; again = 1; } } if (top + o - 1 != cur) { i = cur - top + 1; cur = top + o - 1; if (!again) { graf_mouse(M_OFF, NULL); if (i > 0 && i <= vis && t[i].ob_state != OS_DISABLED) objc_change(t, i, &d, 0, 1); if (t[o].ob_state != OS_DISABLED) objc_change(t, o, &d, OS_SELECTED, 1); graf_mouse(M_ON, NULL); } } }
    }
    form_dial(FMD_FINISH, &d); wind_update(END_MCTRL); wind_update(END_UPDATE); return res;
}
static void changed(CONTROL *c, long v) { long old = c->value; ctl_set(c, v); if (c->value != old && c->change) c->change(c->form, c); }
void _widget_click(CONTROL *c, int x, int y) {
    GRECT r; short mx = x, my = y, mb, ks; int aw = 2 * app_cw, i, w; char *s; ctl_rect(c, &r);
    switch (c->type) {
    case CT_COMBO: i = _popup(&r, c->text, c->value); if (i >= 0) { long old = c->value; ctl_set(c, i); if ((i != old || c->max) && c->change) c->change(c->form, c); } return;
    case CT_SPIN: {
        int wait = 300, up = x >= r.x + r.w - aw; if (x < r.x + r.w - 2 * aw) return; wind_update(BEG_MCTRL);
        do { changed(c, c->value + (up ? c->step : -c->step)); evnt_timer(wait); wait = 70; graf_mkstate(&mx, &my, &mb, &ks); } while (mb & 1);
        wind_update(END_MCTRL); return; }
    case CT_SLIDER: {
        int flat = r.w >= r.h, room = flat ? r.w - aw : r.h - app_ch, at = part(c->value, c, room), p = flat ? x - r.x : r.y + r.h - y, size = flat ? aw : app_ch, grip = p - at;
        if (grip < 0 || grip >= size) { long k = (c->high - c->low) / 10; k -= k % c->step; if (k < c->step) k = c->step; changed(c, c->value + (grip < 0 ? -k : k)); return; }
        wind_update(BEG_MCTRL); for (;;) { long v; graf_mkstate(&mx, &my, &mb, &ks); p = (flat ? mx - r.x : r.y + r.h - my) - grip; if (p < 0) p = 0; if (p > room) p = room; v = c->low + ((c->high - c->low) * p / c->step + room / 2) / room * c->step; if (v != c->value) changed(c, v); if (!(mb & 1)) break; evnt_timer(20); }
        wind_update(END_MCTRL); return; }
    case CT_TABS: if (y >= r.y + tab_h()) return; x -= r.x + 2; for (i = 0, s = c->text; s && *s; i++, s = nth(s, 1)) { w = app_text_width(s, strcspn(s, "\n")) + 2 * app_cw + 2; if (x < w) { changed(c, i); return; } x -= w; } return;
    }
}
