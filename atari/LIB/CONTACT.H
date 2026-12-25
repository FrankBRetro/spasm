/* Addresses from FContact, the address book, for other programs. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 *     char *a = contact_address();             for example for a menu entry "Address..."
 *     if (a) { insert(a); free(a); }
 *
 * It asks whose address, lets the user choose if several people fit, and starts FContact if it does not run. This goes through
 * STREX: it needs MultiTOS or the like, and REXXD. If something is missing it says so itself, and gives NULL. */
#ifndef CONTACT_H
#define CONTACT_H
char *contact_address(void);                    /* the name, the street... a line each, with \n between them. free it */
char *contact_ask(const char *question, const char *what);         /* the same for something else: what is "PHONE", "MAIL", "NAME", "FIELD Birthday"... */
#endif
