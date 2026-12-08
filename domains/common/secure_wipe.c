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
