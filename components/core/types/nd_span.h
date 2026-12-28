#ifndef ND_CORE_TYPES_ND_SPAN_H
#define ND_CORE_TYPES_ND_SPAN_H

#include <stddef.h>
#include <stdint.h>

/* Neutral buffer views shared by the protocol engines and ports.
 *
 * nd_span_t is read-only (request bodies, security payloads, lists).
 * nd_mut_span_t is writable: `ptr`/`cap` describe the buffer and `len` the
 * bytes written so far. Writers must check `len < cap` before every byte. */
typedef struct {
    const uint8_t *ptr;
    uint16_t len;
} nd_span_t;

typedef struct {
    uint8_t *ptr;
    uint16_t cap;
    uint16_t len;
} nd_mut_span_t;

/* Bounded read/write slices for protocol write/action entry points. Every
 * consume/reserve checks the remaining length before advancing, so the
 * pointer+length arithmetic cannot underflow. */
typedef struct {
    const uint8_t *ptr;
    uint16_t len;
} nd_rslice_t;

typedef struct {
    uint8_t *ptr;
    uint16_t cap;
    uint16_t len;
} nd_wslice_t;

static inline nd_rslice_t nd_rslice_make(const uint8_t *ptr, uint16_t len)
{
    nd_rslice_t slice = { ptr, len };
    return slice;
}

static inline int nd_rslice_consume(nd_rslice_t *slice, uint16_t length)
{
    if (slice == NULL || length > slice->len) {
        return -1;
    }
    slice->ptr += length;
    slice->len = (uint16_t)(slice->len - length);
    return 0;
}

static inline nd_wslice_t nd_wslice_make(uint8_t *ptr, uint16_t cap)
{
    nd_wslice_t slice = { ptr, cap, 0u };
    return slice;
}

static inline int nd_wslice_reserve(const nd_wslice_t *slice, uint16_t length)
{
    if (slice == NULL || slice->len > slice->cap
        || length > (uint16_t)(slice->cap - slice->len)) {
        return -1;
    }
    return 0;
}

static inline int nd_wslice_commit(nd_wslice_t *slice, uint16_t length)
{
    if (nd_wslice_reserve(slice, length) != 0) {
        return -1;
    }
    slice->len = (uint16_t)(slice->len + length);
    return 0;
}

#endif
