#include <stddef.h>
#include <stdint.h>

/* Freestanding runtime for the RISC-V images. GCC emits these four names for
 * struct copies and clears; there is no libc on either core. */
void *memcpy(void *destination, const void *source, size_t count)
{
    uint8_t *dst = (uint8_t *)destination;
    const uint8_t *src = (const uint8_t *)source;

    for (size_t i = 0u; i < count; i++) {
        dst[i] = src[i];
    }
    return destination;
}

void *memmove(void *destination, const void *source, size_t count)
{
    uint8_t *dst = (uint8_t *)destination;
    const uint8_t *src = (const uint8_t *)source;

    if (dst < src) {
        for (size_t i = 0u; i < count; i++) {
            dst[i] = src[i];
        }
    } else if (dst > src) {
        for (size_t i = count; i > 0u; i--) {
            dst[i - 1u] = src[i - 1u];
        }
    }
    return destination;
}

void *memset(void *destination, int value, size_t count)
{
    uint8_t *dst = (uint8_t *)destination;

    for (size_t i = 0u; i < count; i++) {
        dst[i] = (uint8_t)value;
    }
    return destination;
}

int memcmp(const void *left, const void *right, size_t count)
{
    const uint8_t *a = (const uint8_t *)left;
    const uint8_t *b = (const uint8_t *)right;

    for (size_t i = 0u; i < count; i++) {
        if (a[i] != b[i]) {
            return (int)a[i] - (int)b[i];
        }
    }
    return 0;
}
