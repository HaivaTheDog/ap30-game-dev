/* The memory functions the compiler calls by name, for every cart. Weak, so a
 * cart may have its own; the linker leaves out what isn't used. */
#include <stddef.h>
__attribute__((weak)) void *memset(void *d, int c, size_t n);
__attribute__((weak)) void *memcpy(void *d, const void *s, size_t n);
__attribute__((weak)) void __aeabi_memclr(void *d, size_t n);
__attribute__((weak)) void __aeabi_memclr4(void *d, size_t n);
__attribute__((weak)) void __aeabi_memclr8(void *d, size_t n);
__attribute__((weak)) void __aeabi_memcpy(void *d, const void *s, size_t n);
__attribute__((weak)) void __aeabi_memcpy4(void *d, const void *s, size_t n);
__attribute__((weak)) void __aeabi_memcpy8(void *d, const void *s, size_t n);
#include "../common/mem.h"
