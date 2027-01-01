/* The processor of the AP30's main core, as far as compiled carts need it:
 * the Cortex-M3's Thumb-2 instructions, without exceptions or system registers.
 * Memory goes through cpu_read, cpu_write and cpu_fetch, which the owner of
 * the processor supplies and which set c->fault when an address isn't allowed.
 * tests/test_cpu.py compares every instruction with the Unicorn emulator. */
#ifndef THUMB_H
#define THUMB_H
#include <stdint.h>
typedef uint32_t u32; typedef int32_t s32; typedef uint16_t u16; typedef uint8_t u8; typedef uint64_t u64;
typedef struct { u32 r[16]; u32 n,z,c,v,it; u32 fault, at; } cpu_t;
enum { F_NONE, F_READ, F_WRITE, F_FETCH, F_ALIGN, F_UNDEFINED, F_SLOW, F_STACK, F_POINTER, F_DIVIDE, F_VALUE };
u32 cpu_read(cpu_t *c, u32 a, int n);
void cpu_write(cpu_t *c, u32 a, u32 v, int n);
u32 cpu_fetch(cpu_t *c, u32 a);
void cpu_step(cpu_t *c);
#endif
