#include "components/protocol/dl698/nd698_wire.h"
#include "components/protocol/dl698/nd698_link_seams.h"

#include <string.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"
static inline __attribute__((always_inline)) uint8_t w_fit(nd_wire_w_t *w, uint16_t n)
{
    if (w->err != 0u) {
        return 0;
    }
    if ((uint32_t)w->len + n > w->cap) {
        w->err = 1;
        return 0;
    }
    return 1;
}

__attribute__((noinline))
void nd_w_init(nd_wire_w_t *w, nd_mut_span_t span)
{
    w->ptr = span.ptr;
    w->cap = span.cap;
    w->len = span.len;
    w->err = 0;
}

void nd_w_u8(nd_wire_w_t *w, uint8_t value)
{
    uint16_t at;

    if (w->err != 0u) {
        return;
    }
    at = w->len;
    if (at >= w->cap) {
        w->err = 1;
        return;
    }
    w->ptr[at] = value;
    w->len = (uint16_t)(at + 1u);
}

void nd_w_u16_be(nd_wire_w_t *w, uint16_t value)
{
    uint8_t b[2] = { (uint8_t)(value >> 8), (uint8_t)value };
    nd_w_bytes(w, b, 2u);
}

void nd_w_u32_be(nd_wire_w_t *w, uint32_t value)
{
    uint8_t b[4] = { (uint8_t)(value >> 24), (uint8_t)(value >> 16),
                     (uint8_t)(value >> 8), (uint8_t)value };
    nd_w_bytes(w, b, 4u);
}

void nd_w_u32_le(nd_wire_w_t *w, uint32_t value)
{
    uint8_t b[4] = { (uint8_t)value, (uint8_t)(value >> 8),
                     (uint8_t)(value >> 16), (uint8_t)(value >> 24) };
    nd_w_bytes(w, b, 4u);
}

void nd_w_bytes(nd_wire_w_t *w, const uint8_t *src, uint16_t n)
{
    if ((w_fit(w, n) != 0u) && (n != 0u)) {
        uint16_t len = w->len;
        memcpy(w->ptr + len, src, n);
        w->len = (uint16_t)(len + n);
    }
}

void nd_r_init(nd_wire_r_t *r, const uint8_t *ptr, uint16_t len)
{
    r->ptr = ptr;
    r->len = len;
    r->pos = 0;
    r->err = 0;
}

uint16_t nd_r_rem(const nd_wire_r_t *r)
{
    return ((r->err != 0u) || (r->pos >= r->len)) ? 0u : (uint16_t)(r->len - r->pos);
}

uint8_t nd_r_u8(nd_wire_r_t *r)
{
    uint16_t at;

    if (r->err != 0u) {
        return 0u;
    }
    at = r->pos;
    if (at >= r->len) {
        r->err = 1;
        return 0u;
    }
    r->pos = (uint16_t)(at + 1u);
    return r->ptr[at];
}

uint32_t nd_r_u32_le(nd_wire_r_t *r)
{
    uint32_t v = 0;
    for (uint8_t i = 0; i < 4u; i++) {
        v |= (uint32_t)nd_r_u8(r) << (8u * i);
    }
    return v;
}

uint32_t nd698_read_u32_be(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
           | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

/* Skip one A-XDR value the way the legacy handler did after a failed item.
 * A missing or invalid component leaves the cursor where it was. */
uint16_t nd698_skip_component(const uint8_t *data, uint16_t len,
                              uint16_t offset)
{
    if (offset < len) {
        uint16_t rem = (uint16_t)(len - offset);
        uint16_t skip = axdr_get_len(data + offset, rem);
        offset = (skip > rem) ? len : (uint16_t)(offset + skip);
    }
    return offset;
}

int nd698_decode_list(const uint8_t *body, uint16_t body_len,
                      uint16_t *cursor, uint8_t *count)
{
    uint16_t n;
    uint8_t form;

    form = axdr_decode(ND698_TYPE_OCTET_STRING, body, body_len, &n);
    if (form == 0u) {
        return 0;
    }
    *cursor = form;
    *count = (uint8_t)n;
    return 1;
}

/* The legacy security helper returned the DAR negated; the product port
 * returns the same numbers as an enum. Map to the positive wire DAR. */
int nd698_access_check(const nd698_engine_bind_t *bind,
                       const nd698_request_t *req, uint8_t cmd, uint32_t oad)
{
    nd_dl698_security_access_t access;
    int result;

    access.oad = oad;
    access.cmd = cmd;
    access.security_choice = req->security_choice;
    access.verification_choice = req->verification_choice;
    access.client_index = (uint8_t)ND698_CA_IS_TERMINAL(req->header.ca);
    access.channel_is_ir = (uint8_t)(bind->channel == ND698_CHL_IR);
    access.scratch = bind->scratch.ptr;
#ifdef __arm__
    result = nd698_link_security_mode_check(bind->security_ctx, &access);
#else
    result = ((bind->security_port != NULL)
              && (bind->security_port->mode_check != NULL))
                 ? bind->security_port->mode_check(bind->security_ctx, &access)
                 : nd698_link_security_mode_check(bind->security_ctx, &access);
#endif
    {
        static const uint8_t dar_map[4] = { DAR_RW_REJECT, DAR_SECURITY_AUTH_NOT_MATCH,
            DAR_SECURITY_AUTH_FAILED, DAR_UNAUTHORIZED };
        uint32_t m;
        if (result >= 0) {
            return DAR_SUCCESS;
        }
        m = 0u - (uint32_t)result;
        return (m - 1u < 4u) ? dar_map[m - 1u] : (int)m;
    }
}

__attribute__((weak)) int nd698_link_security_mode_check(
    void *ctx, const nd_dl698_security_access_t *access)
{
    (void)ctx; (void)access;
    return ND_DL698_SEC_DENY_AUTH;
}
