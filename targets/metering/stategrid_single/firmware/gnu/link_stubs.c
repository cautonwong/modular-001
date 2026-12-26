/*
 * Link-only stubs for symbols normally supplied by the IAR runtime, plus the
 * compact freestanding memory primitives selected for the GNU link-check
 * image.
 */
void __CALL(int value)
{
    (void)value;
}

#include <stdint.h>

#if defined(__arm__) && defined(__GNUC__) && !defined(__clang__)

#include <stddef.h>
#include <string.h>
/*
 * Freestanding runtime primitives for the GNU link-check image.  The newlib
 * implementations carry alignment and word-copy fast paths that cost more
 * flash than the product needs; these keep the exact C semantics in a small
 * byte loop and are never inlined (LTO would otherwise duplicate them).
 */
__attribute__((noinline, used, externally_visible,
               optimize("no-tree-loop-distribute-patterns")))
void *memcpy(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;

    while (n-- != 0u) {
        *d++ = *s++;
    }
    return dst;
}

__attribute__((noinline, used, externally_visible,
               optimize("no-tree-loop-distribute-patterns")))
void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;

    if (d < s) {
        while (n-- != 0u) {
            *d++ = *s++;
        }
    } else if (d > s) {
        d += n;
        s += n;
        while (n-- != 0u) {
            *--d = *--s;
        }
    }
    return dst;
}

__attribute__((noinline, used, externally_visible,
               optimize("no-tree-loop-distribute-patterns")))
void *memset(void *dst, int value, size_t n)
{
    unsigned char *d = (unsigned char *)dst;

    while (n-- != 0u) {
        *d++ = (unsigned char)value;
    }
    return dst;
}

__attribute__((noinline, used, externally_visible,
               optimize("no-tree-loop-distribute-patterns")))
int memcmp(const void *lhs, const void *rhs, size_t n)
{
    const unsigned char *a = (const unsigned char *)lhs;
    const unsigned char *b = (const unsigned char *)rhs;

    while (n-- != 0u) {
        if (*a != *b) {
            return (int)*a - (int)*b;
        }
        a++;
        b++;
    }
    return 0;
}
#endif
