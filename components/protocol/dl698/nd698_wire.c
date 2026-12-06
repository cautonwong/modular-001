#include "components/protocol/dl698/nd698_wire.h"

#include <string.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"

static uint8_t w_fit(nd_wire_w_t *w, uint16_t n)
{
    if (w->err != 0u) {
        return 0;
    }
    if ((uint32_t)w->len + (uint32_t)n > w->cap) {
        w->err = 1;
        return 0;
    }
    return 1;
}

void nd_w_init(nd_wire_w_t *w, nd_mut_span_t span)
{
    w->ptr = span.ptr;
    w->cap = span.cap;
    w->len = span.len;
    w->err = 0;
}

void nd_w_u8(nd_wire_w_t *w, uint8_t value)
{
    if (w_fit(w, 1u) != 0u) {
        w->ptr[w->len++] = value;
    }
}

void nd_w_u16_be(nd_wire_w_t *w, uint16_t value)
{
    if (w_fit(w, 2u) != 0u) {
        w->ptr[w->len++] = (uint8_t)(value >> 8);
        w->ptr[w->len++] = (uint8_t)value;
    }
}

void nd_w_u32_be(nd_wire_w_t *w, uint32_t value)
{
    if (w_fit(w, 4u) != 0u) {
        w->ptr[w->len++] = (uint8_t)(value >> 24);
        w->ptr[w->len++] = (uint8_t)(value >> 16);
        w->ptr[w->len++] = (uint8_t)(value >> 8);
        w->ptr[w->len++] = (uint8_t)value;
    }
}

void nd_w_u32_le(nd_wire_w_t *w, uint32_t value)
{
    if (w_fit(w, 4u) != 0u) {
        w->ptr[w->len++] = (uint8_t)value;
        w->ptr[w->len++] = (uint8_t)(value >> 8);
        w->ptr[w->len++] = (uint8_t)(value >> 16);
        w->ptr[w->len++] = (uint8_t)(value >> 24);
    }
}

void nd_w_bytes(nd_wire_w_t *w, const uint8_t *src, uint16_t n)
{
    if ((w_fit(w, n) != 0u) && (n != 0u)) {
        memcpy(w->ptr + w->len, src, n);
        w->len = (uint16_t)(w->len + n);
    }
}

static uint8_t r_fit(nd_wire_r_t *r, uint16_t n)
{
    if (r->err != 0u) {
        return 0;
    }
    if ((uint32_t)r->pos + (uint32_t)n > r->len) {
        r->err = 1;
        return 0;
    }
    return 1;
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
    if ((r->err != 0u) || (r->pos >= r->len)) {
        return 0;
    }
    return (uint16_t)(r->len - r->pos);
}

uint8_t nd_r_u8(nd_wire_r_t *r)
{
    return (r_fit(r, 1u) != 0u) ? r->ptr[r->pos++] : 0u;
}

uint32_t nd_r_u32_le(nd_wire_r_t *r)
{
    if (r_fit(r, 4u) == 0u) {
        return 0;
    }
    r->pos = (uint16_t)(r->pos + 4u);
    return (uint32_t)r->ptr[r->pos - 4u]
           | ((uint32_t)r->ptr[r->pos - 3u] << 8)
           | ((uint32_t)r->ptr[r->pos - 2u] << 16)
           | ((uint32_t)r->ptr[r->pos - 1u] << 24);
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
    uint16_t skip;

    if (offset >= len) {
        return offset;
    }
    skip = axdr_get_len(data + offset, (uint16_t)(len - offset));
    if (skip > (uint16_t)(len - offset)) {
        return len;
    }
    return (uint16_t)(offset + skip);
}

int nd698_decode_list(const uint8_t *body, uint16_t body_len,
                      uint16_t *cursor, uint8_t *count)
{
    uint16_t n = 0;
    uint8_t form;

    if ((body == NULL) || (body_len == 0)) {
        return 0;
    }
    form = axdr_decode(ND698_TYPE_OCTET_STRING, body, body_len, &n);
    if ((form == 0) || (form > body_len)) {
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

    if ((bind->security_port == NULL)
        || (bind->security_port->mode_check == NULL)) {
        return DAR_SECURITY_AUTH_NOT_MATCH;
    }
    access.oad = oad;
    access.cmd = cmd;
    access.security_choice = req->security_choice;
    access.verification_choice = req->verification_choice;
    access.client_index = ND698_CA_IS_TERMINAL(req->header.ca) ? 1 : 0;
    access.channel_is_ir = (bind->channel == ND698_CHL_IR) ? 1 : 0;
    access.scratch = bind->scratch.ptr;
    result = bind->security_port->mode_check(bind->security_ctx, &access);
    if (result >= 0) {
        return DAR_SUCCESS;
    }
    switch (result) {
    case ND_DL698_SEC_DENY_RW:
        return DAR_RW_REJECT;
    case ND_DL698_SEC_DENY_AUTH:
        return DAR_SECURITY_AUTH_NOT_MATCH;
    case ND_DL698_SEC_DENY_AUTH_FAILED:
        return DAR_SECURITY_AUTH_FAILED;
    default:
        return (int)-result;
    }
}
