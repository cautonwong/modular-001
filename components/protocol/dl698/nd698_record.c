#include "components/protocol/dl698/nd698_record.h"

#include <string.h>

#include "components/protocol/dl698/nd698_axdr.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"

enum {
    ND698_RECORD = 3,
    ND698_RECORD_LIST = 4
};

/* The legacy capacity reserves: three bytes for the response tail and the
 * ESAM re-encode margin when a security layer is present. */
enum {
    ND698_RECORD_TAIL_RESERVE = 3,
    ND698_RECORD_ESAM_RESERVE = 64,
    ND698_RECORD_ITEM_MIN_FREE = 8
};

static uint16_t free_out(const nd_mut_span_t *out)
{
    return (uint16_t)(out->cap - out->len);
}

static uint32_t read_u32_msb(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
           | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint8_t put_u8(nd_mut_span_t *out, uint8_t value)
{
    if (out->len >= out->cap) {
        return 0;
    }
    out->ptr[out->len++] = value;
    return 1;
}

static uint8_t put_u32(nd_mut_span_t *out, uint32_t value)
{
    if (free_out(out) < 4) {
        return 0;
    }
    out->ptr[out->len++] = (uint8_t)(value >> 24);
    out->ptr[out->len++] = (uint8_t)(value >> 16);
    out->ptr[out->len++] = (uint8_t)(value >> 8);
    out->ptr[out->len++] = (uint8_t)value;
    return 1;
}

static uint16_t skip_component(const uint8_t *data, uint16_t len,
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

static int security_mode_check(const nd698_engine_bind_t *bind,
                               const nd698_request_t *req, uint32_t oad)
{
    nd_dl698_security_access_t access;
    int result;

    if ((bind->security_port == NULL)
        || (bind->security_port->mode_check == NULL)) {
        return DAR_SECURITY_AUTH_NOT_MATCH;
    }

    access.oad = oad;
    access.cmd = 0;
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

static int decode_list(const uint8_t *body, uint16_t body_len,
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

/* The legacy decoder echoed the RCSD it had just read: the count byte then
 * the raw CSD/OAD pairs. A count the decoder refused (over the request limit
 * or the 0x50020200 zero-count rule) was echoed as a single zero byte. */
static int echo_rcsd(nd_mut_span_t *out, const uint8_t *body,
                     uint16_t rcsd_start, uint8_t count)
{
    uint16_t n = (uint16_t)(1u + (5u * (uint16_t)count));

    if (free_out(out) < n) {
        return 0;
    }
    memcpy(out->ptr + out->len, body + rcsd_start, (size_t)n);
    out->len = (uint16_t)(out->len + n);
    return 1;
}

/* Expanded default captures: count byte, then CSD 0 and the OAD big-endian
 * for every capture. */
static int echo_expanded(nd_mut_span_t *out, const uint32_t *captures,
                         uint8_t count)
{
    uint8_t i;

    if (free_out(out) < (uint16_t)(1u + 5u * count)) {
        return 0;
    }
    if (!put_u8(out, count)) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (!put_u8(out, 0) || !put_u32(out, captures[i])) {
            return 0;
        }
    }
    return 1;
}

/* Failed selection: skip the rest of the field, then flag 0 and the DAR. */
static int append_record_fail(nd_mut_span_t *out, const uint8_t *body,
                              uint16_t body_len, nd698_axdr_cursor_t *cur,
                              int dar)
{
    cur->offset = skip_component(body, body_len, cur->offset);
    if (!put_u8(out, 0)) {
        return 0;
    }
    return put_u8(out, (uint8_t)dar);
}

/* GET-Request-Record item.
 * Returns 0 handled, 1 stop the list, -1 malformed, -2 capacity. */
static int record_item(const nd698_engine_bind_t *bind,
                       const nd698_request_t *req, nd_mut_span_t *out,
                       const uint8_t *body, uint16_t body_len,
                       uint16_t *cursor)
{
    nd698_axdr_cursor_t cur;
    nd698_rsd_info_t rsd;
    nd_dl698_record_req_t port_req;
    nd_dl698_record_rsp_t port_rsp;
    uint32_t rcsd[ND698_REQ_RCSD_MAX + 1];
    uint32_t oad;
    uint16_t rcsd_start;
    uint16_t capacity;
    uint16_t flag;
    uint8_t count;
    uint8_t expanded = 0;
    int rsd_ret;
    int rcsd_ret;
    int r;
    int dar;

    if (free_out(out) <= ND698_RECORD_ITEM_MIN_FREE) {
        return 0;
    }
    if ((*cursor > body_len) || ((uint16_t)(body_len - *cursor) < 4)) {
        return -1;
    }

    oad = read_u32_msb(body + *cursor);
    *cursor = (uint16_t)(*cursor + 4);
    if (!put_u32(out, oad)) {
        return -2;
    }

    /* The request prescan already bounded RSD+RCSD; keep the decoder inside
     * the same region so a malformed body cannot run off the span. */
    if (nd698_axdr_record_len_get(body + *cursor,
                                  (uint16_t)(body_len - *cursor),
                                  NULL, NULL) == 0) {
        return -1;
    }

    memset(&rsd, 0, sizeof(rsd));
    cur.data = body;
    cur.len = body_len;
    cur.offset = *cursor;

    rsd_ret = nd698_rsd_decode(&cur, oad, &rsd);
    if (rsd_ret < 0) {
        if (!put_u8(out, 0)) {
            return -2;
        }
        if (!append_record_fail(out, body, body_len, &cur, -rsd_ret)) {
            return -2;
        }
        *cursor = cur.offset;
        return 1;
    }

    rcsd_start = cur.offset;
    rcsd_ret = nd698_rcsd_decode(&cur, oad, rcsd);
    count = (uint8_t)rcsd[0];
    *cursor = cur.offset;

    if ((count == 0u) && (oad != 0x50020200u)) {
        int captures = 0;

        if ((bind->record_port != NULL)
            && (bind->record_port->captures != NULL)) {
            captures = bind->record_port->captures(
                bind->record_ctx, oad, &rcsd[1], ND698_REQ_RCSD_MAX);
        }
        if (captures < 0) {
            captures = 0;
        }
        rcsd[0] = (uint32_t)captures;
        count = (uint8_t)captures;
        expanded = 1;
    }

    if ((count > ND698_REQ_RCSD_MAX)
        || ((count == 0) && (oad == 0x50020200u))) {
        if (!put_u8(out, 0)) {
            return -2;
        }
    } else if (expanded) {
        if (!echo_expanded(out, &rcsd[1], count)) {
            return -2;
        }
    } else if (!echo_rcsd(out, body, rcsd_start, count)) {
        return -2;
    }

    if (rsd_ret == 0) {
        if (!put_u8(out, 0) || !put_u8(out, DAR_TYPE_NOT_MATCH)) {
            return -2;
        }
        return 1;
    }
    if (rcsd_ret < 0) {
        if (!append_record_fail(out, body, body_len, &cur, -rcsd_ret)) {
            return -2;
        }
        return 1;
    }

    dar = security_mode_check(bind, req, oad);
    if (dar != DAR_SUCCESS) {
        if (!append_record_fail(out, body, body_len, &cur, dar)) {
            return -2;
        }
        return 1;
    }

    flag = out->len;
    if (!put_u8(out, 1)) {
        return -2;
    }
    capacity = free_out(out);
    if (capacity > ND698_RECORD_TAIL_RESERVE) {
        capacity = (uint16_t)(capacity - ND698_RECORD_TAIL_RESERVE);
    }
    if ((req->security_choice == 0) || (req->security_choice == 1)) {
        if (capacity > ND698_RECORD_ESAM_RESERVE) {
            capacity = (uint16_t)(capacity - ND698_RECORD_ESAM_RESERVE);
        }
    }

    memset(&port_req, 0, sizeof(port_req));
    port_req.oad = oad;
    port_req.selector = rsd.select;
    port_req.mode = rsd.mode;
    port_req.last_no = rsd.last_no;
    port_req.start_mark = rsd.start_mark;
    port_req.end_mark = rsd.end_mark;
    port_req.interval = rsd.interval;
    port_req.interval_special = rsd.interval_special;
    port_req.rcsd = &rcsd[1];
    port_req.rcsd_n = count;
    port_req.out = out->ptr + out->len;
    port_req.capacity = capacity;
    port_rsp.length = 0;
    port_rsp.dar = 0;

    if ((bind->record_port == NULL) || (bind->record_port->read == NULL)) {
        out->ptr[flag] = 0;
        if (!put_u8(out, DAR_OTHERS_ERROR)) {
            return -2;
        }
        return 1;
    }
    r = bind->record_port->read(bind->record_ctx, &port_req, &port_rsp);
    if (r < 0) {
        out->ptr[flag] = 0;
        if (!put_u8(out, (uint8_t)port_rsp.dar)) {
            return -2;
        }
        return 1;
    }
    if (port_rsp.length > capacity) {
        out->ptr[flag] = 0;
        if (!put_u8(out, DAR_BUFFER_OVERFLOW)) {
            return -2;
        }
        return 1;
    }
    out->ptr[flag] = 1;
    out->len = (uint16_t)(out->len + port_rsp.length);
    return 0;
}

nd698_result_t nd698_record_get(const nd698_engine_bind_t *bind,
                                const nd698_request_t *req,
                                nd_mut_span_t out, uint16_t *out_len)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    const uint8_t *body = req->oads.ptr;
    uint16_t body_len = req->oads.len;
    uint16_t cursor = 0;
    uint8_t count = 1;
    uint8_t ok;
    int r;

    *out_len = 0;
    if ((out.ptr == NULL) && (out.cap != 0)) {
        return result;
    }
    out.len = 0;
    if (req->choice == ND698_RECORD_LIST) {
        ok = (uint8_t)decode_list(body, body_len, &cursor, &count);
    } else {
        ok = (uint8_t)(req->choice == ND698_RECORD);
    }
    while (ok && (count-- > 0)) {
        r = record_item(bind, req, &out, body, body_len, &cursor);
        if (r < 0) {
            result.dar = (r == -2) ? DAR_BUFFER_OVERFLOW : DAR_OTHERS_ERROR;
            ok = 0;
        } else if (r > 0) {
            break;
        }
    }

    *out_len = out.len;
    if (ok) {
        result.status = ND698_STATUS_OK;
        result.dar = DAR_SUCCESS;
    }
    return result;
}
