#ifndef CTYPE_H
#define CTYPE_H
extern const unsigned char _ctab[257]; int toupper(int c); int tolower(int c);
#define isupper(c) (_ctab[(c)+1] & 1)
#define islower(c) (_ctab[(c)+1] & 2)
#define isalpha(c) (_ctab[(c)+1] & 3)
#define isdigit(c) (_ctab[(c)+1] & 4)
#define isalnum(c) (_ctab[(c)+1] & 7)
#define isspace(c) (_ctab[(c)+1] & 8)
#define isxdigit(c) (_ctab[(c)+1] & 16)
#define ispunct(c) (_ctab[(c)+1] & 32)
#define isprint(c) (_ctab[(c)+1] & 64)
#endif
