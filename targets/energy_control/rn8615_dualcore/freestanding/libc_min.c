#include <stddef.h>

/* Freestanding replacements for the compiler-emitted C library calls. Both
 * images link this file; the kernel uses memcpy/memset/strlen, the domain
 * code uses memset. */
void *memcpy(void *dst, const void *src, size_t length)
{
    unsigned char *out = dst;
    const unsigned char *in = src;
    size_t index;

    for (index = 0u; index < length; index++) {
        out[index] = in[index];
    }
    return dst;
}

void *memmove(void *dst, const void *src, size_t length)
{
    unsigned char *out = dst;
    const unsigned char *in = src;

    if (out < in) {
        size_t index;
        for (index = 0u; index < length; index++) {
            out[index] = in[index];
        }
    } else if (out > in) {
        while (length > 0u) {
            length--;
            out[length] = in[length];
        }
    }
    return dst;
}

void *memset(void *dst, int value, size_t length)
{
    unsigned char *out = dst;
    size_t index;

    for (index = 0u; index < length; index++) {
        out[index] = (unsigned char)value;
    }
    return dst;
}

int memcmp(const void *left, const void *right, size_t length)
{
    const unsigned char *a = left;
    const unsigned char *b = right;
    size_t index;

    for (index = 0u; index < length; index++) {
        if (a[index] != b[index]) {
            return a[index] < b[index] ? -1 : 1;
        }
    }
    return 0;
}

size_t strlen(const char *text)
{
    size_t length = 0u;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}
