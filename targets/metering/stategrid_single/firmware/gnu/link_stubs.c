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

/* Compact single-precision finite IEEE operations for the calibration/ADC
 * arithmetic. They replace libgcc's full rounding/NaN implementation with
 * the same round-to-nearest-even result for the finite normal range the
 * product uses. */
typedef union {
    uint32_t u;
    float f;
} nd_softfloat_bits_t;

static uint32_t nd_softfloat_pack(uint32_t sign, int32_t e2, uint64_t m)
{
    if (m == 0u) {
        return 0u;
    }
    int hb = 63;
    while ((m & ((uint64_t)1u << hb)) == 0u) {
        hb--;
    }
    int32_t exponent = e2 + hb;
    if (exponent >= 128) {
        return (sign << 31) | 0x7F800000u;
    }
    if (exponent < -126) {
        return 0u;
    }
    uint64_t sig;
    int shift = hb - 23;
    if (shift <= 0) {
        sig = m << (-shift);
    } else {
        sig = m >> shift;
        uint64_t rem = m & (((uint64_t)1u << shift) - 1u);
        uint64_t half = (uint64_t)1u << (shift - 1);
        if (rem > half || (rem == half && (sig & 1u) != 0u)) {
            sig++;
        }
        if (sig >= ((uint64_t)1u << 24)) {
            sig >>= 1;
            exponent++;
            if (exponent >= 128) {
                return (sign << 31) | 0x7F800000u;
            }
        }
    }
    return (sign << 31) | ((uint32_t)(exponent + 127) << 23)
           | ((uint32_t)sig & 0x7FFFFFu);
}

static uint32_t nd_softfloat_add(uint32_t a, uint32_t b)
{
    uint32_t sa = a >> 31, sb = b >> 31;
    uint32_t ea = (a >> 23) & 0xFFu, eb = (b >> 23) & 0xFFu;
    if (ea == 0u) {
        return ((b & 0x7FFFFFFFu) == 0u) ? 0u : b;
    }
    if (eb == 0u) {
        return a;
    }
    if (ea == 255u || eb == 255u) {
        return 0x7FC00000u;
    }
    uint64_t ma = (uint64_t)((a & 0x7FFFFFu) | 0x800000u) << 3;
    uint64_t mb = (uint64_t)((b & 0x7FFFFFu) | 0x800000u) << 3;
    if (ea < eb || (ea == eb && ma < mb)) {
        uint32_t t = ea; ea = eb; eb = t;
        t = sa; sa = sb; sb = t;
        uint64_t mt = ma; ma = mb; mb = mt;
    }
    int32_t diff = (int32_t)ea - (int32_t)eb;
    uint64_t small = mb;
    if (diff > 0) {
        if (diff >= 64) {
            small = 1u;
        } else {
            uint64_t lost = small & (((uint64_t)1u << diff) - 1u);
            small >>= diff;
            if (lost != 0u) {
                small |= 1u;
            }
        }
    }
    uint64_t result = (sa == sb) ? (ma + small) : (ma - small);
    return nd_softfloat_pack(sa, (int32_t)ea - 153, result);
}

__attribute__((noinline, used, externally_visible))
float __aeabi_fadd(float a, float b)
{
    nd_softfloat_bits_t x = {.f = a}, y = {.f = b}, z;
    z.u = nd_softfloat_add(x.u, y.u);
    return z.f;
}

__attribute__((noinline, used, externally_visible))
float __aeabi_fsub(float a, float b)
{
    nd_softfloat_bits_t x = {.f = a}, y = {.f = b}, z;
    z.u = nd_softfloat_add(x.u, y.u ^ 0x80000000u);
    return z.f;
}

__attribute__((noinline, used, externally_visible))
float __aeabi_fmul(float a, float b)
{
    nd_softfloat_bits_t x = {.f = a}, y = {.f = b}, z;
    uint32_t sa = x.u >> 31, sb = y.u >> 31;
    uint32_t ea = (x.u >> 23) & 0xFFu, eb = (y.u >> 23) & 0xFFu;
    if ((ea == 0u && eb == 255u) || (eb == 0u && ea == 255u)) {
        z.u = 0x7FC00000u;
    } else if (ea == 0u || eb == 0u) {
        z.u = (sa ^ sb) << 31;
    } else if (ea == 255u || eb == 255u) {
        z.u = 0x7FC00000u;
    } else {
        uint64_t ma = (uint64_t)((x.u & 0x7FFFFFu) | 0x800000u);
        uint64_t mb = (uint64_t)((y.u & 0x7FFFFFu) | 0x800000u);
        z.u = nd_softfloat_pack(sa ^ sb, (int32_t)ea + (int32_t)eb - 300,
                                ma * mb);
    }
    return z.f;
}

__attribute__((noinline, used, externally_visible))
float __aeabi_fdiv(float a, float b)
{
    nd_softfloat_bits_t x = {.f = a}, y = {.f = b}, z;
    uint32_t sa = x.u >> 31, sb = y.u >> 31;
    uint32_t ea = (x.u >> 23) & 0xFFu, eb = (y.u >> 23) & 0xFFu;
    if (ea == 0u && eb == 0u) {
        z.u = 0x7FC00000u;
    } else if (ea == 0u) {
        z.u = (sa ^ sb) << 31;
    } else if (eb == 0u) {
        z.u = ((sa ^ sb) << 31) | 0x7F800000u;
    } else if (ea == 255u || eb == 255u) {
        z.u = 0x7FC00000u;
    } else {
        uint32_t rem = (x.u & 0x7FFFFFu) | 0x800000u;
        uint32_t divisor = (y.u & 0x7FFFFFu) | 0x800000u;
        uint32_t q = 0;
        for (int i = 0; i < 27; i++) {
            q <<= 1;
            if (rem >= divisor) {
                rem -= divisor;
                q |= 1u;
            }
            rem <<= 1;
        }
        if (rem != 0u) {
            q |= 1u;
        }
        z.u = nd_softfloat_pack(sa ^ sb, (int32_t)ea - (int32_t)eb - 26,
                                (uint64_t)q);
    }
    return z.f;
}

__attribute__((noinline, used, externally_visible))
float __aeabi_ui2f(uint32_t value)
{
    nd_softfloat_bits_t z;
    z.u = nd_softfloat_pack(0u, 0, value);
    return z.f;
}

__attribute__((noinline, used, externally_visible))
float __aeabi_i2f(int32_t value)
{
    nd_softfloat_bits_t z;
    uint32_t sign = value < 0 ? 1u : 0u;
    uint32_t magnitude = value < 0 ? (uint32_t)(-(int64_t)value)
                                   : (uint32_t)value;
    z.u = nd_softfloat_pack(sign, 0, magnitude);
    return z.f;
}

__attribute__((noinline, used, externally_visible))
int32_t __aeabi_f2iz(float a)
{
    nd_softfloat_bits_t x = {.f = a};
    uint32_t exp = (x.u >> 23) & 0xFFu;
    uint32_t mant = (x.u & 0x7FFFFFu) | 0x800000u;
    int32_t shift = (int32_t)exp - 150;
    uint64_t value;
    if (exp < 127u) {
        return 0;
    }
    if (exp >= 158u) {
        return (x.u >> 31) != 0u ? (int32_t)0x80000000u : 0x7FFFFFFF;
    }
    value = shift >= 0 ? ((uint64_t)mant << shift)
                       : ((uint64_t)mant >> (-shift));
    if ((x.u >> 31) != 0u) {
        return value >= 0x80000000u ? (int32_t)0x80000000u
                                    : -(int32_t)value;
    }
    return value > 0x7FFFFFFFu ? 0x7FFFFFFF : (int32_t)value;
}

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
