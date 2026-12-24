/* form_new: windows made from a pattern. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <stdlib.h>
#include <string.h>
static void bury(void) {                        /* those that have been closed; between the events, when no routine of theirs runs */
    FORM *f, *n; for (f = form_next(NULL); f; f = n) { n = form_next(f); if (f->copy == 2 && !f->win && !f->modal) { CONTROL *c = f->ctl; form_drop(f); free(c); free(f); } }
}
FORM *form_new(FORM *like) {
    FORM *f = malloc(sizeof(FORM)); int i; if (!f) return NULL; *f = *like; f->ctl = malloc(like->n * sizeof(CONTROL) + 1); if (!f->ctl) { free(f); return NULL; } memcpy(f->ctl, like->ctl, like->n * sizeof(CONTROL)); f->win = f->iconified = f->modal = f->edit = 0; f->tree = NULL; f->ted = NULL; f->owner = NULL; f->tmpl = NULL; f->data = NULL; f->copy = 1;
    for (i = 0; i < f->n; i++) { CONTROL *c = &f->ctl[i]; c->flags &= 0x3fff; c->data = NULL; c->image = NULL; c->str = NULL; c->value = 0; c->top = 0; c->ob = 0; } _bury = bury; if (!form_add(f)) { free(f->ctl); free(f); return NULL; } return f;
}
