#ifndef CPU_H
#define CPU_H
#include <stdint.h>
#include <stdbool.h>
extern uint8_t *mem; extern uint32_t memsize;
extern uint32_t R[16], pc, usp_, ssp_; extern bool fX, fN, fZ, fV, fC, fS, fT; extern uint64_t steps;
extern double F[8]; extern int cpu_model; extern bool has_fpu;      /* 0, 30 or 40 */
extern bool (*dev)(uint32_t a, uint32_t *v, int z, bool write); extern uint8_t blt[64]; extern void (*blt_wr)(void); extern uint32_t (*key_rd)(uint32_t a); extern uint32_t (*io_rd)(uint32_t a); extern void (*io_wr)(uint32_t a, uint8_t v); uint32_t rd(uint32_t a, int size); void wr(uint32_t a, uint32_t v, int size);
extern uint32_t (*nat_hook)(int call, uint32_t sp);
extern bool cycles_on; extern uint32_t cycles_more;
void step(void);                        /* one instruction */
void trap_hook(int n);                  /* TRAP #n, called with pc after the instruction */
void fault(int vector, const char *why);        /* an exception the program did not set a vector for ends the run */
void exception(int vector);             /* through the vector table */
uint16_t get_sr(void); void set_sr(uint16_t v);
#endif
