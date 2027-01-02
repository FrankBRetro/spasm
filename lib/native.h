/* For native programs only: every file of such a program reads this first (scripts/native.sh, docs/NATIVE.md). The computer's own compiler and
 * C library are used, and our headers for all the rest. Copyright (c) 2027 Francis C Bullen. MIT licence. */
#ifndef NATIVE_H
#define NATIVE_H
#include <stdint.h>
#include <string.h>
#include <strings.h>
#if !defined(__LITTLE_ENDIAN__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define __LITTLE_ENDIAN__ 1
#endif
#define stricmp strcasecmp
#define strnicmp strncasecmp
extern void (*_lib_lock)(int on);               /* stdlib.h has these elsewhere */
extern short _debugged;
/* SpriNTtoMac's library has functions with these names, too, but with gemlib's arguments */
#include "nativenm.h"
#endif
