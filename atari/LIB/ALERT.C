/* An alert in a window of its own: form_alert would stop every program on the screen.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <stdlib.h>
#include <string.h>
typedef struct { FORM f; CONTROL c[10]; char s[260]; } Alert;
static void icon(FORM *f, CONTROL *c) {         /* 1 !  2 ?  3 stop, as big as two lines of text */
    GRECT r; short p[18]; int k = c->low, x, y, w, h, i, n = 0; static const char sign[] = " !?X"; char b[2]; (void)f; ctl_rect(c, &r); x = r.x; y = r.y; w = r.w - 1; h = r.h - 1; vswr_mode(app_vdi, 1); vsl_color(app_vdi, k == 3 && app_colours >= 4 ? 2 : 1);
#define P(a, b) (p[n++] = x + (a), p[n++] = y + (b))
    for (i = 0; i < 2; i++) { n = 0; if (k == 1) { P(w / 2, i); P(w - i, h - i); P(i, h - i); P(w / 2, i); } else { int e = w / 4, g = h / 4; P(e, i); P(w - e, i); P(w - i, g); P(w - i, h - g); P(w - e, h - i); P(e, h - i); P(i, h - g); P(i, g); P(e, i); } v_pline(app_vdi, n / 2, p); }
    b[0] = sign[k]; b[1] = 0; vst_color(app_vdi, 1); app_text(x + (w - app_text_width(b, 1)) / 2 + 1, y + (h - app_ch) / 2 + (k == 1 ? app_ch / 4 : 0), b, w);
}
int alert_window(int def, const char *s) {
    Alert *a = calloc(1, sizeof(Alert)); CONTROL *c; char *p, *q; int i, y = 16, n = 0, nb = 0, wide = 0, first, bw = 0, x, res; if (!a) return def;
    strncpy(a->s, s, 259); a->f.name = "alert"; a->f.title = (char *)app_name; a->f.kind = FK_DIALOG; a->f.ctl = c = a->c; p = strchr(a->s, '['); if (!p) { free(a); return def; }
    i = p[1] - '0'; p = strchr(p + 1, '['); if (!p) { free(a); return def; } p++; if (i > 0 && i < 4) { c->type = CT_CANVAS; c->x = c->y = 16; c->w = c->h = 32; c->low = i; c->text = c->name = ""; c->draw = icon; c++; x = 64; } else x = 16;
    for (; p; p = q) { int end; q = p + strcspn(p, "|]"); end = *q != '|'; *q++ = 0; c->type = CT_LABEL; c->text = p; c->name = ""; c->x = x; c->y = y; c->h = 16; c->w = strlen(p) * 8; if (c->w > wide) wide = c->w; y += 16; c++; if (end || ++n == 5) { p = q; break; } }
    if (y < 48) y = 48; first = c - a->c; p = strchr(p, '['); if (p) for (p++; p; p = q) { int end; q = p + strcspn(p, "|]"); end = *q != '|'; *q++ = 0; while (*p == ' ') p++; { char *t = p + strlen(p); while (t > p && t[-1] == ' ') *--t = 0; } c->type = CT_BUTTON; c->text = p; c->name = nb ? nb == 1 ? "b2" : "b3" : "b1"; c->h = 16; c->w = strlen(p) * 8 + 16; if (c->w < 64) c->w = 64; if (c->w > bw) bw = c->w; c->flags = CF_CLOSE | (nb + 1 == def ? CF_DEFAULT : 0); c++; if (end || ++nb == 3) break; }
    nb = c - a->c - first; wide += x + 16; if (wide < nb * (bw + 16) + 16) wide = nb * (bw + 16) + 16; x = (wide - nb * (bw + 16) + 16) / 2; for (i = 0; i < nb; i++) { a->c[first+i].x = x + i * (bw + 16); a->c[first+i].w = bw; a->c[first+i].y = y + 16; }
    a->f.n = c - a->c; a->f.w = wide; a->f.h = y + 48; if (!form_add(&a->f)) { free(a); return def; }
    res = form_modal(&a->f) - first; form_drop(&a->f); free(a); return res < 1 || res > nb ? def : res;
}
