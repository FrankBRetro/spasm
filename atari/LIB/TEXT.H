/* Text that grows by itself. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 *     Text name = NULL;                        always start with NULL: it is empty
 *     text_set(&name, "Atari"); text_add(&name, " ST"); text_format(&line, "%s has %d letters", name, text_length(name));
 *     text_free(&name);                        when it is no longer needed
 *
 * A Text is a char *, so that every function that takes a string takes it too (text_c(t) if it may still be NULL). Only these
 * functions may make it longer. Positions count from 0. Those that change a text return 1, or 0 if there is no memory: then it
 * is as it was. */
#ifndef TEXT_H
#define TEXT_H
#include <stddef.h>
typedef char *Text;
int text_set(Text *t, const char *s); int text_add(Text *t, const char *s); int text_add_part(Text *t, const char *s, int n);           /* at most n letters */
int text_format(Text *t, const char *fmt, ...); int text_add_format(Text *t, const char *fmt, ...);      /* like printf, however long */
int text_insert(Text *t, int at, const char *s); void text_delete(Text *t, int at, int n);
int text_part(Text *t, const char *s, int from, int n);        /* t becomes n letters of s */
int text_piece(Text *t, const char *s, int which, char between);          /* t becomes piece 0, 1, 2... of "a,b,c"; 0 if there are not so many */
int text_replace(Text *t, const char *what, const char *with);           /* everywhere; how often, or -1: no memory */
void text_upper(Text *t); void text_lower(Text *t); void text_trim(Text *t);         /* trim: no spaces, tabs and line ends at both ends */
void text_free(Text *t);
/* these take any string, NULL too */
const char *text_c(const char *s); int text_length(const char *s); int text_find(const char *s, const char *what, int from);              /* where, or -1 */
int text_same(const char *a, const char *b); int text_starts(const char *s, const char *with); int text_ends(const char *s, const char *with);      /* large and small letters count as the same */
#endif
