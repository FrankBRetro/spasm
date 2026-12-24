/* Dates, and the Date object: a month to click in, or a field that opens one. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * A day is a plain number, 0 for 1 January 1970: tomorrow is date_today() + 1, and the days between two dates are their difference.
 * ctl_value(c) is the day that is chosen in a Date object, ctl_set(c, day) chooses another; ctl_text(c) is "2026-12-24", and
 * ctl_set_text(c, "2026-12-24") works too, "" is today. Change: another day was chosen, or another month is shown. Click: a double click. */
#ifndef DATE_H
#define DATE_H
#include <form.h>
#define DATE_NONE ((long)0x80000000)
long date_today(void); long time_now(void);     /* the seconds since midnight */
long date_make(int year, int month, int day);   /* months from 1. Month 13 is January of the next year, day 0 the last one of the month before */
void date_split(long day, int *year, int *month, int *mday);
int date_weekday(long day);                     /* 0 is Monday, 6 Sunday */
int date_week(long day);                        /* the number of the week, as in ISO 8601 */
int date_month_length(int year, int month);
long date_add_months(long day, int months);     /* 31 January and one month is the last day of February */
long date_parse(const char *text);              /* "2026-12-24", or the day first: "24.12.2026", "24/12/2026". DATE_NONE: it is not a date */
char *date_format(long day, const char *how, char *buf, int size);     /* %d day, %D day with two digits, %m month, %y year, %b Dec, %B December, %a Thu, %A Thursday, %W week */
void date_names(const char *months, const char *days, int first);      /* another language: "Januar;Februar...", "Montag;Dienstag..."; first: the day that weeks begin with, 0 is Monday */

/* the Date object, as a month */
long calendar_shown(CONTROL *c); void calendar_show(CONTROL *c, long day);           /* the first day of the month that is shown; shows the month of that day */
int calendar_note(CONTROL *c, long day, const char *text, int color);           /* writes something on a day: the text shows if there is room, otherwise a mark. 0: no memory */
void calendar_clear(CONTROL *c, long day);      /* takes the notes of a day away; DATE_NONE: all */
char *calendar_notes(CONTROL *c, long day, char *buf, int size);       /* the notes of a day, a line for each */
long calendar_at(CONTROL *c);                   /* in a Click or Drop routine: the day below the mouse, or DATE_NONE */
#endif
