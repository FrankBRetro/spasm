/* see drag.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <drag.h>
#include <stdlib.h>
#include <string.h>
static char *what, kind[6]; static CONTROL *from; static int keys;
int (*hook_out)(int win, int x, int y, int keys, const char *text);            /* share.c: to other programs */
static int land(FORM *f, CONTROL *c, int x, int y, int w);
const char *drop_kind(void) { return kind; }
const char *drop_text(void) { return what ? what : ""; }
CONTROL *drop_from(void) { return from; }
int drop_keys(void) { return keys; }
int drag_start(CONTROL *c, const char *text, const GRECT *box) {
    short x0, y0, x, y, b, k, ex, ey; GRECT d; int w; FORM *f; x0 = _click_x; y0 = _click_y;
    do { graf_mkstate(&x, &y, &b, &k); if (!(b & 1)) return -1; evnt_timer(10); } while (abs(x - x0) < 5 && abs(y - y0) < 5);
    wind_rect(0, WF_WORKXYWH, &d); wind_update(BEG_MCTRL); graf_mouse(FLAT_HAND, NULL); graf_dragbox(box->w, box->h, box->x + x - x0, box->y + y - y0, &d, &ex, &ey); graf_mouse(ARROW, NULL); wind_update(END_MCTRL); graf_mkstate(&x, &y, &b, &k);
    free(what); what = malloc(strlen(text) + 1); if (!what) return 0; strcpy(what, text); *kind = 0; from = c; keys = k; w = wind_find(x, y); f = w ? _form_window(w) : _desk_form; if (w && !f && hook_out) return hook_out(w, x, y, k, text); if (!f || (form_waiting() && f != form_waiting())) return 0;
    return land(f, c, x, y, w);
}
static int land(FORM *f, CONTROL *c, int x, int y, int w)
{
    int r = 0; CONTROL *t = NULL; HANDLER h = NULL; GRECT d;
    if (w) t = _form_at(f, x, y); else desk_hook(DESK_LOOK, f, NULL, &t);
    if (t == c && t && c->type != CT_FILES && !(c->type == CT_TABLE && c->drop)) return 0;
    if (t) { GRECT r_; ctl_rect(t, &r_); f->x = x - r_.x; f->y = y - r_.y; h = t->drop; } if (t && !h && t->type == CT_FILES) { r = object_hook[CT_FILES - CT_IMAGE](t, O_DROP, NULL); return r; }
    if (!h) { h = f->drop; wind_rect(w, WF_WORKXYWH, &d); f->x = x - d.x; f->y = y - d.y; t = NULL; } if (h) { h(f, t); r = 1; } return r;
}
/* from another program, through share.c */
int _drop_here(const char *text, const char *k, int win, int x, int y, int ks)
{
    FORM *f = win ? _form_window(win) : _desk_form;
    char *t = malloc(strlen(text) + 1);
    if (!f || !t || (form_waiting() && f != form_waiting())) { free(t); return 0; }
    strcpy(t, text); free(what); what = t; from = NULL; keys = ks; strncpy(kind, k, 4); kind[4] = 0;
    return land(f, NULL, x, y, win);
}
