/* Pexec(0): another program, until it ends. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE. */
#include <tos.h>
#include <string.h>
#include "dospc.h"
long Pexec(int mode, const char *name, const char *tail, const char *env)
{
    unsigned short block[11];
    unsigned char line[130];
    int n = tail ? (unsigned char)*tail : 0;
    (void)env;
    if (mode)
    {
        return -32;
    }
    n = n > 126 ? 126 : n;
    line[0] = n;
    if (n)
    {
        memcpy(line + 1, tail + 1, n);
    }
    line[n + 1] = 13;
    memset(block, 0, sizeof block);
    block[1] = 300;                             /* the command line, and two file control blocks that nobody uses */
    block[2] = _dos_seg;
    block[3] = block[5] = 440;
    block[4] = block[6] = _dos_seg;
    _dos_put(_dos_at, name, strlen(name) + 1);
    _dos_put(_dos_at + 256, block, 14);
    _dos_put(_dos_at + 300, line, n + 2);
    memset(line, 0, 40);
    _dos_put(_dos_at + 440, line, 40);
    memset(&_dos_r, 0, sizeof _dos_r);
    _dos_r.ax = 0x4b00;
    _dos_r.bx = 256;
    _dos_r.ds = _dos_r.es = _dos_seg;
    _dos_int(0x21, &_dos_r);
    if (_dos_r.flags & 1)
    {
        return -31 - (long)(_dos_r.ax & 0xffff);
    }
    _dos_call(0x4d00, 0, 0, 0, 0);
    return _dos_r.ax & 255;
}
