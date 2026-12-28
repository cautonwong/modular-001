#include "domains/common/secure_wipe.h"

#include <stdint.h>

void nd_secure_wipe(void *ptr, size_t len)
{
    volatile uint8_t *p = (volatile uint8_t *)ptr;

    if (p == NULL) {
        return;
    }
    while (len > 0u) {
        *p = 0u;
        p++;
        len--;
    }
    /* Keep the compiler from moving subsequent stores across the wipe. */
    __asm__ __volatile__("" : : "r"(ptr) : "memory");
}

int nd_consttime_eq(const void *a, const void *b, size_t len)
{
    const volatile uint8_t *pa = (const volatile uint8_t *)a;
    const volatile uint8_t *pb = (const volatile uint8_t *)b;
    volatile uint8_t diff = 0u;
    size_t i;

    if (len == 0u) {
        return 1;
    }
    if ((pa == NULL) || (pb == NULL)) {
        return 0;
    }
    for (i = 0u; i < len; i++) {
        diff = (uint8_t)(diff ^ (uint8_t)(pa[i] ^ pb[i]));
    }
    return (int)(((uint32_t)diff - 1u) >> 31);
}
