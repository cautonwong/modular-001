#ifndef ND_CORE_TYPES_ND_SPAN_H
#define ND_CORE_TYPES_ND_SPAN_H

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

#endif
