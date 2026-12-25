/* The Inspector: a window beside the form with the properties and events of whatever is chosen there. A property is changed in the line
 * below the list, or by a double click if there is only a choice; a double click on an event goes to its routine. */
#include "ide.h"
#include <table.h>
#include <easy.h>
static Win *of; static char last_rows[3000], last_items[1400]; static int busy;
static int alive(void) { Win *w; for (w = wins; w; w = w->next) if (w == of && w->kind == W_FORM) return 1; of = NULL; return 0; }
Win *insp_window(void) { short h, d; if (!frm_insp.win || !alive()) return NULL; wind_get(0, WF_TOP, &h, &d, &d, &d); return h == frm_insp.win ? of : NULL; }       /* the inspector is in front: commands are meant for the form */
static int row(void) { int i = ctl_value(&insp_props); return i < 0 ? -1 : (int)table_tag(&insp_props, i); }
/* what the line below shows, and what one can do with it */
static void show_value(void) {
    char b[100]; int r = row(), kind; const char *hint = ""; *b = 0; kind = !of || r < 0 ? 0 : design_get(of, ctl_value(&insp_pages), r, b, NULL); ctl_set_text(&insp_value, b); ctl_enable(&insp_value, kind != 0 && kind != IP_YES && kind != IP_CHOICE); ctl_enable(&insp_more, kind == IP_YES || kind == IP_CHOICE || kind == IP_EVENT || kind == IP_FILE);
    if (kind == IP_YES || kind == IP_CHOICE) hint = "Double-click changes it"; else if (kind == IP_EVENT) hint = "Double-click: its routine"; else if (kind) hint = "Type, then Return"; ctl_set_text(&insp_hint, hint);
}
/* called whenever a form has changed or another object is chosen; does nothing if it shows that already */
void insp_refresh(Win *w) {
    char *b, *o, v[100]; const char *n; int i, k, keep, page; if (busy || !frm_insp.win) return; if (w) of = w; busy = 1;
    if (!alive()) { if (*last_rows || *last_items) { table_clear(&insp_props); ctl_redraw(&insp_props); ctl_set_text(&insp_item, "No form"); *last_rows = *last_items = 0; show_value(); } busy = 0; return; }
    b = malloc(5000); if (!b) { busy = 0; return; } design_items(of, b, sizeof last_items); if (strcmp(b, last_items)) { strcpy(last_items, b); ctl_set_text(&insp_item, b); *last_rows = 0; } i = ((Design *)of->d)->sel + 1; if (ctl_value(&insp_item) != i) { ctl_set(&insp_item, i); *last_rows = 0; }
    page = ctl_value(&insp_pages); for (i = 0, o = b; o - b < sizeof last_rows - 150 && (k = design_get(of, page, i, v, &n)) >= 0; i++) if (k) { char *z; for (z = v; *z; z++) if (*z == '\t') *z = ' '; o += sprintf(o, "%s\t%s\n", n, v); } *o = 0;
    if (strcmp(b, last_rows)) {
        keep = row(); strcpy(last_rows, b); table_clear(&insp_props); for (i = 0; (k = design_get(of, page, i, v, &n)) >= 0; i++) if (k) { char l[140]; int r; sprintf(l, "%s\t%s", n, v); r = table_add(&insp_props, l, 0, i); if (i == keep) table_pick(&insp_props, r, 1); }
        ctl_redraw(&insp_props); show_value();
    }
    free(b); busy = 0;
}
static void apply(const char *s) { int r = row(); if (!of || r < 0) return; design_set(of, ctl_value(&insp_pages), r, s); insp_refresh(of); show_value(); }

void insp_open(FORM *f, CONTROL *c) { GRECT r; (void)c; *last_rows = *last_items = 0; if (!setting_text("window insp", NULL)) { form_where(f, &r); form_place(f, desk.x + desk.w - r.w - 2, desk.y + 2, r.w, r.h); } set_setting_number("insp.open", 1); }
void insp_done(FORM *f, CONTROL *c) { (void)f; (void)c; set_setting_number("insp.open", 0); menus(); }
void insp_choose(FORM *f, CONTROL *c) { int i = ctl_value(c); Design *d; (void)f; if (!alive()) return; d = of->d; if (i - 1 != d->sel && i - 1 < d->f.n) { d->sel = i - 1; win_redraw(of); menus(); } }
void insp_front(FORM *f, CONTROL *c) { (void)f; (void)c; menus(); }          /* they are for the form that it shows */
void insp_page(FORM *f, CONTROL *c) { (void)f; (void)c; *last_rows = 0; insp_refresh(NULL); }
void insp_row(FORM *f, CONTROL *c) { (void)f; (void)c; show_value(); form_front(&frm_insp); ctl_focus(&insp_value); }
void insp_act(FORM *f, CONTROL *c) {
    char v[100], list[200], *q; int r = row(), kind, k, n = 0, page = ctl_value(&insp_pages); GRECT at; (void)f; (void)c; if (!alive() || r < 0) return; kind = design_get(of, page, r, v, NULL);
    if (kind == IP_EVENT) { design_go(of, r); return; } if (kind == IP_YES) { apply(!strcmp(v, "yes") ? "no" : "yes"); return; } if (kind == IP_FILE) { char p[140]; *p = 0; if (*v) { ctl_rect(&insp_value, &at); k = _popup(&at, "Choose...\nChange the picture...", -1); if (k < 0) return; if (k) { v[strcspn(v, "|/")] = 0; path_of(p, v); picture_open(p); return; } } if (pick_image(p)) apply(p); return; } if (kind != IP_CHOICE) return;
    design_choices(of, r, list); for (q = list, k = 0; *q; k++) { int l = strcspn(q, "\n"); if (l == strlen(v) && !strncmp(q, v, l)) n = k; q += l; if (*q) q++; } ctl_rect(&insp_value, &at); k = _popup(&at, list, n); if (k < 0) return; for (q = list; k--; q += strcspn(q, "\n") + 1) ; q[strcspn(q, "\n")] = 0; apply(q);
}
void insp_twice(FORM *f, CONTROL *c) { insp_act(f, c); }
void insp_key(FORM *f, CONTROL *c) { int k = f->keycode & 255; (void)c; if (k == 13) { f->keycode = 0; if (insp_value.flags & CF_DISABLED) insp_act(f, NULL); else apply(ctl_text(&insp_value)); } else if (k == 27) show_value(); }
void insp_show(void) { Win *w = win_top(); if (w && w->kind == W_FORM) of = w; if (!alive()) for (w = wins; w; w = w->next) if (w->kind == W_FORM) { of = w; break; } if (form_show(&frm_insp)) insp_refresh(NULL); }
