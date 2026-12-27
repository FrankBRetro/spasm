#ifndef EMU68_H
#define EMU68_H
#include <stdint.h>
#include <stdbool.h>
void sound_time(int ms);                         /* so much has gone by for U:\DEV\AUDIO */
bool drop_paths(const char *t);                 /* they come through U:\PIPE\DRAGDROP.ZZ */
extern uint64_t maxsteps; extern int async_code; extern uint32_t brk_, basepage;
uint32_t stk(int off, int size); char *gstr(uint32_t a); int32_t pexec(int mode, const char *name, const char *cmd, uint32_t bp);
void fs_workspace(int mode); void emu_call(uint32_t a); void gem_init(const char *script); void gem_done(void); void gem_trap(void); uint32_t emu_alloc(uint32_t n);
bool th_alive(void); extern bool gem_later;      /* another thread can go on; the AES call is to be made again after it has */
#endif
