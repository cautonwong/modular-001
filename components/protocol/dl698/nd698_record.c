#include "components/protocol/dl698/nd698_record.h"
#include <string.h>
#include "components/protocol/dl698/nd698_axdr.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_wire.h"
#include "components/protocol/dl698/nd698_link_seams.h"


__attribute__((weak)) int nd698_link_record_captures(
    void *ctx, uint32_t oad, uint32_t *list, uint8_t capacity)
{ (void)ctx; (void)oad; (void)list; (void)capacity; return 0; }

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
/* The legacy decoder echoed the RCSD it had just read: the count byte then
 * the raw CSD entries. A count the decoder refused (over the request limit
 * or the 0x50020200 zero-count rule) was echoed as a single zero byte. The
 * span comes from the decoder's cursor so ROAD entries echo whole. */
static void echo_rcsd(nd_wire_w_t *w, const uint8_t *body, uint16_t body_len,
                      uint16_t rcsd_start, uint16_t rcsd_len)
{
    if ((uint32_t)rcsd_start + rcsd_len > body_len) {
        nd_w_u8(w, 0);
        return;
    }
    nd_w_bytes(w, body + rcsd_start, rcsd_len);
}
/* Expanded default captures: count byte, then CSD 0 and the OAD big-endian
 * for every capture. */
static void echo_expanded(nd_wire_w_t *w, const uint32_t *captures,
                          uint8_t count)
{
    uint8_t i;

    nd_w_u8(w, count);
    for (i = 0; i < count; i++) {
        nd_w_u8(w, 0);
        nd_w_u32_be(w, captures[i]);
    }
}

static int record_dar(nd_wire_w_t *w, uint16_t flag, uint8_t dar)
{
    w->ptr[flag] = 0;
    nd_w_u8(w, dar);
    return (w->err != 0u) ? -2 : 1;
#ifdef __arm__
#undef port_req
#endif
}

/* Failed selection: skip the rest of the field, then flag 0 and the DAR. */
static void append_record_fail(nd_wire_w_t *w, const uint8_t *body,
                               uint16_t body_len, nd698_axdr_cursor_t *cur,
                               int dar)
{
    cur->offset = nd698_skip_component(body, body_len, cur->offset);
    nd_w_u8(w, 0);
    nd_w_u8(w, (uint8_t)dar);
}

/* GET-Request-Record item.
 * Returns 0 handled, 1 stop the list, -1 malformed, -2 capacity. */
__attribute__((noinline))
static int record_item(const nd698_engine_bind_t *bind,
                       const nd698_request_t *req, nd_wire_w_t *w,
                       const uint8_t *body, uint16_t body_len,
                       uint16_t *cursor)
{
    nd698_axdr_cursor_t cur;
    nd698_rsd_info_t rsd;
    nd_dl698_record_rsp_t port_rsp;
#ifdef __arm__
    enum {
        RCSD_BYTES = (ND698_REQ_RCSD_MAX + 1u) * (uint32_t)sizeof(uint32_t),
        TAIL_BYTES = RCSD_BYTES + (uint32_t)sizeof(nd_dl698_record_req_t) + 8u
    };
    if ((bind->scratch.ptr == NULL) || (bind->scratch.cap < TAIL_BYTES)) {
        return -2;
    }
    uintptr_t tail_base = ((uintptr_t)(bind->scratch.ptr + bind->scratch.cap - TAIL_BYTES) + 3u) & ~(uintptr_t)3u;
    uint32_t *rcsd = (uint32_t *)tail_base;
    nd_dl698_record_req_t *port_req_p = (nd_dl698_record_req_t *)(tail_base + RCSD_BYTES);
#define port_req (*port_req_p)
#else
    nd_dl698_record_req_t port_req;
    uint32_t rcsd_stack[ND698_REQ_RCSD_MAX + 1u];
    uint32_t *rcsd = rcsd_stack;
#endif
    uint32_t oad;
    uint16_t rcsd_start;
    uint16_t capacity;
    uint16_t flag;
    uint8_t count;
    int rsd_ret;
    int rcsd_ret;
    int r;
    int dar;

    if ((uint16_t)(w->cap - w->len) <= ND698_RECORD_ITEM_MIN_FREE) {
        return 0;
    }
    if ((*cursor > body_len) || ((uint16_t)(body_len - *cursor) < 4)) {
        return -1;
    }
    oad = nd698_read_u32_be(body + *cursor);
    *cursor = (uint16_t)(*cursor + 4);
    nd_w_u32_be(w, oad);
    if (nd698_axdr_record_len_get(body + *cursor,
                                  (uint16_t)(body_len - *cursor),
                                  NULL, NULL) == 0) {
        return -1;
    }

    cur.data = body;
    cur.len = body_len;
    cur.offset = *cursor;
    rsd_ret = nd698_rsd_decode(&cur, oad, &rsd);
    if (rsd_ret < 0) {
        nd_w_u8(w, 0);
        append_record_fail(w, body, body_len, &cur, -rsd_ret);
        *cursor = cur.offset;
        return (w->err != 0u) ? -2 : 1;
    }

    rcsd_start = cur.offset;
    rcsd_ret = nd698_rcsd_decode(&cur, oad, rcsd);
    count = (uint8_t)rcsd[0];
    *cursor = cur.offset;
    if (count == 0u) {
        if (oad == 0x50020200u) {
            nd_w_u8(w, 0);
        } else {
            int captures = 0;

#ifdef __arm__
            captures = nd698_link_record_captures(
                bind->record_ctx, oad, &rcsd[1], ND698_REQ_RCSD_MAX);
#else
            captures = ((bind->record_port != NULL)
                        && (bind->record_port->captures != NULL))
                           ? bind->record_port->captures(
                                 bind->record_ctx, oad, &rcsd[1], ND698_REQ_RCSD_MAX)
                           : nd698_link_record_captures(
                                 bind->record_ctx, oad, &rcsd[1], ND698_REQ_RCSD_MAX);
#endif
            if (captures < 0) {
                captures = 0;
            }
            rcsd[0] = (uint32_t)captures;
            count = (uint8_t)captures;
            if (count > ND698_REQ_RCSD_MAX) {
                nd_w_u8(w, 0);
            } else {
                echo_expanded(w, &rcsd[1], count);
            }
        }
    } else if (count > ND698_REQ_RCSD_MAX) {
        nd_w_u8(w, 0);
    } else {
        echo_rcsd(w, body, body_len, rcsd_start,
                  (uint16_t)(cur.offset - rcsd_start));
    }

    if (rsd_ret == 0) {
        nd_w_u8(w, 0);
        nd_w_u8(w, DAR_TYPE_NOT_MATCH);
        return (w->err != 0u) ? -2 : 1;
    }
    if (rcsd_ret < 0) {
        dar = -rcsd_ret;
        goto fail;
    }
    dar = nd698_access_check(bind, req, 0, oad);
    if (dar != DAR_SUCCESS) {
        goto fail;
    }
    flag = w->len;
    nd_w_u8(w, 1);
    if (w->err != 0u) {
        return -2;
    }
    capacity = (uint16_t)(w->cap - w->len);
    if (capacity > ND698_RECORD_TAIL_RESERVE) {
        capacity = (uint16_t)(capacity - ND698_RECORD_TAIL_RESERVE);
    }
    if ((req->security_choice == 0u) || (req->security_choice == 1u)) {
        if (capacity > ND698_RECORD_ESAM_RESERVE) {
            capacity = (uint16_t)(capacity - ND698_RECORD_ESAM_RESERVE);
        }
    }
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
    port_req.out = w->ptr + w->len;
    port_req.capacity = capacity;
    port_rsp.length = 0;
    port_rsp.dar = 0;
#ifdef __arm__
    r = nd698_link_record_read(bind->record_ctx, &port_req, &port_rsp);
#else
    r = ((bind->record_port != NULL) && (bind->record_port->read != NULL))
            ? bind->record_port->read(bind->record_ctx, &port_req, &port_rsp)
            : nd698_link_record_read(bind->record_ctx, &port_req, &port_rsp);
#endif
    if (r < 0) {
        return record_dar(w, flag, (uint8_t)port_rsp.dar);
    }
    if (port_rsp.length > capacity) {
        return record_dar(w, flag, DAR_BUFFER_OVERFLOW);
    }
    w->len = (uint16_t)(w->len + port_rsp.length);
    return 0;
fail:
    append_record_fail(w, body, body_len, &cur, dar);
    return (w->err != 0u) ? -2 : 1;
}

__attribute__((noinline)) nd698_result_t nd698_record_get(const nd698_engine_bind_t *bind,
                                const nd698_request_t *req,
                                nd_mut_span_t out, uint16_t *out_len)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    const uint8_t *body = req->oads.ptr;
    uint16_t body_len = req->oads.len;
    nd_wire_w_t w;
    uint16_t cursor = 0;
    uint8_t count = 1;
    uint8_t ok;
    int r;

    *out_len = 0;
    if ((out.ptr == NULL) && (out.cap != 0)) {
        return result;
    }
    w = (nd_wire_w_t){ out.ptr, out.cap, 0, 0 };
    if (req->choice == ND698_RECORD_LIST) {
        ok = (uint8_t)nd698_decode_list(body, body_len, &cursor, &count);
    } else {
        ok = (uint8_t)(req->choice == ND698_RECORD);
    }
    while ((ok != 0u) && (count-- > 0u)) {
        r = record_item(bind, req, &w, body, body_len, &cursor);
        if (r < 0) {
            result.dar = (r == -2) ? DAR_BUFFER_OVERFLOW : DAR_OTHERS_ERROR;
            ok = 0;
        } else if (r > 0) {
            break;
        }
    }
    *out_len = w.len;
    if (ok != 0u) {
        result.status = ND698_STATUS_OK;
        result.dar = DAR_SUCCESS;
    }
    return result;
}
