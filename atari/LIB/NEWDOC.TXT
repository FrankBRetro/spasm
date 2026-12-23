#include "FORMS.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Every open document has one of these: f->data.
   This one is a text that grows and shrinks at its end. */
typedef struct { char *text; long size; } Data;

#define MARGIN 8

static long lines(Data *d)
{
    long i, n = 1;
    for (i = 0; i < d->size; i++) if (d->text[i] == '\n') n++;
    return n;
}

/* after each change: tells the window how big the document is */
static void measure(FORM *f)
{
    draw_font(FIXED_FONT);
    doc_size(f, 80 * draw_text_width("M") + 2 * MARGIN, lines(f->data) * draw_text_height());
    doc_step(f, draw_text_width("M"), draw_text_height());      /* the arrows go by letters and lines */
}

void main_open(FORM *f, CONTROL *c)             /* a new, empty document */
{
    Data *d = f->data = calloc(1, sizeof(Data));
    d->text = calloc(1, 1);
    measure(f);
}

void main_load(FORM *f, CONTROL *c)
{
    Data *d = f->data; FILE *h = fopen(doc_path(f), "r"); char b[200]; char *p;
    if (!h) { doc_error(f, "The file can't be opened."); return; }
    while (fgets(b, sizeof b, h)) {
        int n = strlen(b);
        p = realloc(d->text, d->size + n + 1);
        if (!p) { doc_error(f, "The file is too big for the memory."); break; }
        d->text = p; strcpy(p + d->size, b); d->size += n;
    }
    fclose(h);
    measure(f);
}

void main_save(FORM *f, CONTROL *c)
{
    Data *d = f->data; FILE *h = fopen(doc_path(f), "w");
    if (!h) { doc_error(f, "The file can't be written."); return; }
    fputs(d->text, h);
    if (fclose(h)) doc_error(f, "The disk is full.");
}

void main_draw(FORM *f, CONTROL *c)             /* 0,0 is the top left of the document */
{
    Data *d = f->data; char *p = d->text; int x, y, w, h, line, high;
    draw_area(&x, &y, &w, &h);                  /* only this part is needed now */
    draw_font(FIXED_FONT); high = draw_text_height();
    for (line = 0; p && line * high < y + h; line++) {
        if ((line + 1) * high > y) draw_text(MARGIN, line * high, p);
        p = strchr(p, '\n'); if (p) p++;
    }
}

void main_key(FORM *f, CONTROL *c)
{
    Data *d = f->data; int k = f->keycode & 255; long n; char *p; int high;
    if (k == 13) k = '\n';
    if (k == 8) { if (d->size) d->text[--d->size] = 0; }
    else if (k >= ' ' && k != 127 || k == '\n') {
        p = realloc(d->text, d->size + 2); if (!p) return;
        d->text = p; p[d->size++] = k; p[d->size] = 0;
    }
    else return;                                /* the arrows scroll by themselves */
    f->keycode = 0; doc_changed(f); measure(f);
    draw_font(FIXED_FONT); high = draw_text_height(); n = lines(d);
    doc_redraw(f, 0, (n - 1) * high, 10000, 2 * high);
    doc_show(f, 0, (n - 1) * high, 1, high);
}

void main_close(FORM *f, CONTROL *c)
{
    Data *d = f->data;
    free(d->text); free(d);
}
