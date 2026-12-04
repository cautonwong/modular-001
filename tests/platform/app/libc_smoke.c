#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* -nostdlib image: the kernels reference memcpy/memset. Compile this file
 * with -fno-builtin so the loops are not rewritten into calls to themselves. */
void *memcpy(void *destination, const void *source, size_t bytes)
{
    unsigned char *out = destination;
    const unsigned char *in = source;

    while (bytes-- != 0u) {
        *out++ = *in++;
    }
    return destination;
}

void *memset(void *destination, int value, size_t bytes)
{
    unsigned char *out = destination;

    while (bytes-- != 0u) {
        *out++ = (unsigned char)value;
    }
    return destination;
}

/* The ThreadX M33 port references the secure-stack allocator even when
 * TrustZone is disabled. The smoke image has no heap: allocation returns
 * NULL and the path is never taken. */
void *malloc(size_t bytes)
{
    (void)bytes;
    return NULL;
}

void free(void *pointer)
{
    (void)pointer;
}
