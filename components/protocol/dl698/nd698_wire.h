#ifndef ND_DL698_WIRE_H
#define ND_DL698_WIRE_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_request.h"

/* Sticky-error cursors for APDU bytes. A write or read past the span sets
 * err and further operations are no-ops, so a builder is straight-line code
 * with one error check at the end instead of a check per field. */
typedef struct {
    uint8_t *ptr;
    uint16_t cap;
    uint16_t len;
    uint8_t err;
} nd_wire_w_t;

typedef struct {
    const uint8_t *ptr;
    uint16_t len;
    uint16_t pos;
    uint8_t err;
} nd_wire_r_t;

void nd_w_init(nd_wire_w_t *w, nd_mut_span_t span);
void nd_w_u8(nd_wire_w_t *w, uint8_t value);
void nd_w_u16_be(nd_wire_w_t *w, uint16_t value);
void nd_w_u32_be(nd_wire_w_t *w, uint32_t value);
void nd_w_u32_le(nd_wire_w_t *w, uint32_t value);
void nd_w_bytes(nd_wire_w_t *w, const uint8_t *src, uint16_t n);

void nd_r_init(nd_wire_r_t *r, const uint8_t *ptr, uint16_t len);
uint16_t nd_r_rem(const nd_wire_r_t *r);
uint8_t nd_r_u8(nd_wire_r_t *r);
uint32_t nd_r_u32_le(nd_wire_r_t *r);

#ifdef __arm__
#include "components/core/utils/utils.h"
#define nd698_read_u32_be(p) buf_to_uint32_msb((uint8_t *)(uintptr_t)(p))
#else
uint32_t nd698_read_u32_be(const uint8_t *p);
#endif

/* Item helpers shared by the object and record walkers. */
uint16_t nd698_skip_component(const uint8_t *data, uint16_t len,
                              uint16_t offset);
int nd698_decode_list(const uint8_t *body, uint16_t body_len,
                      uint16_t *cursor, uint8_t *count);

/* Run the product security-mode check and map a denial to a wire DAR. */
int nd698_access_check(const nd698_engine_bind_t *bind,
                       const nd698_request_t *req, uint8_t cmd, uint32_t oad);

#endif
