#include "components/protocol/dl698/nd698_object.h"

#include <string.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_wire.h"

/* Wire choices for GET and SET/ACTION. */
enum {
    ND698_GET_NORMAL = 1,
    ND698_GET_NORMAL_LIST = 2,
    ND698_GET_NEXT = 5,
    ND698_SET_NORMAL = 1,
    ND698_SET_NORMAL_LIST = 2,
    ND698_SET_THEN_GET_LIST = 3
};

/* Capacity the legacy GET path needs before it accepts an item. */
enum {
    ND698_GET_ITEM_MIN_FREE = 6
};

/* One object method call, everything the three item encoders share. */
typedef struct {
    uint32_t oad;
    uint8_t access;       /* ND_DL698_ACCESS_{GET,SET,ACTION} */
    uint8_t cmd;          /* ND_SECURITY_CMD_* on the wire */
    uint8_t no_context;   /* then-GET omits the request context */
    uint8_t time_tag;     /* GET paths check the request time tag */
    const uint8_t *in_data;
    uint16_t in_len;
} nd698_obj_call_t;

/* A security denial is distinguished so the walkers can skip the component;
 * every other gate and port failure is a plain DAR answer. */
enum {
    ND698_CALL_FAIL = -1,
    ND698_CALL_DENY = -2
};

/* Object OI class to port method; GET alone may read energy and demand. */
static nd_dl698_object_fn object_method(const nd_dl698_object_port_t *port,
                                        uint8_t access, uint8_t oia1)
{
    if (port == NULL) {
        return NULL;
    }
    switch (oia1) {
    case 0x0:
        return (access == ND_DL698_ACCESS_GET) ? port->energy : NULL;
    case 0x1:
        return (access == ND_DL698_ACCESS_GET) ? port->demand : NULL;
    case 0x2:
    case 0x4:
        return port->parameter;
    case 0x3:
        return port->event;
    case 0x5:
        return port->freeze;
    case 0x6:
    case 0xE:
        return port->monitor;
    case 0x7:
    case 0xF:
        return port->other;
    case 0x8:
        return port->control;
    default:
        return NULL;
    }
}

static void fill_object_request(nd_dl698_object_req_t *dst,
                                const nd698_request_t *req, uint8_t channel,
                                uint32_t oad, uint8_t access,
                                const uint8_t *data, uint16_t data_len,
                                uint8_t no_context)
{
    memset(dst, 0, sizeof(*dst));
    dst->oad = oad;
    dst->oid = ND698_OAD_OI(oad);
    dst->access = access;
    dst->ca = 0xFF;
    dst->no_context = no_context;
    if (access != ND_DL698_ACCESS_GET) {
        dst->data = data;
        dst->data_len = data_len;
    }
    if (no_context == 0) {
        uint16_t n = req->time_tag.len;

        dst->channel = channel;
        dst->sa = req->header.sa;
        dst->ca = req->header.ca;
        dst->security_choice = req->security_choice;
        dst->verification_choice = req->verification_choice;
        dst->time_tag_valid = req->header.time_tag_valid;
        if (n > sizeof(dst->time_tag)) {
            n = (uint16_t)sizeof(dst->time_tag);
        }
        if ((n > 0) && (req->time_tag.ptr != NULL)) {
            memcpy(dst->time_tag, req->time_tag.ptr, n);
        }
    }
}

/* Security check, time-tag check and method lookup, in the order the legacy
 * walkers ran them. Returns ND698_CALL_DENY / ND698_CALL_FAIL with *dar set,
 * or ND698_CALL_OK with the selected method when the gates pass. */
static int object_prepare(const nd698_engine_bind_t *bind,
                          const nd698_request_t *req,
                          const nd698_obj_call_t *call,
                          nd_dl698_object_fn *method, uint8_t *dar)
{
    int code;

    code = nd698_access_check(bind, req, call->cmd, call->oad);
    if (code != DAR_SUCCESS) {
        *dar = (uint8_t)code;
        return ND698_CALL_DENY;
    }
    if ((call->time_tag != 0u) && (req->header.time_tag_valid == 2u)) {
        *dar = DAR_TIME_TAG_INVALID;
        return ND698_CALL_FAIL;
    }
    *method = object_method(bind->object_port, call->access,
                            ND698_OAD_OIA1(call->oad));
    if (*method == NULL) {
        *dar = (call->access == ND_DL698_ACCESS_GET) ? DAR_OBJECT_NOT_EXIST
                                                     : DAR_RW_REJECT;
        return ND698_CALL_FAIL;
    }
    return 0;
}

/* One bounded port call. Returns the method result (>= 0), or -1 with *dar.
 * The port writes into out[0..capacity); encoding stays with the caller. */
static int object_run(const nd698_engine_bind_t *bind,
                      const nd698_request_t *req,
                      const nd698_obj_call_t *call,
                      nd_dl698_object_fn method,
                      uint8_t *out, uint16_t capacity,
                      uint8_t *dar, uint8_t *no_reply)
{
    nd_dl698_object_req_t port_req;
    nd_dl698_object_rsp_t port_rsp;
    int r;

    *no_reply = 0;
    fill_object_request(&port_req, req, bind->channel, call->oad, call->access,
                        call->in_data, call->in_len, call->no_context);
    port_rsp.req = &port_req;
    port_rsp.data = out;
    port_rsp.capacity = capacity;
    port_rsp.length = 0;
    port_rsp.dar = DAR_SUCCESS;
    port_rsp.no_reply = 0;
    r = method(bind->object_ctx, &port_req, &port_rsp);
    if (r < 0) {
        *dar = (uint8_t)((port_rsp.dar > 0) ? port_rsp.dar : DAR_OTHERS_ERROR);
        return -1;
    }
    if ((uint32_t)r > capacity) {
        *dar = DAR_BUFFER_OVERFLOW;
        return -1;
    }
    *no_reply = (uint8_t)(port_rsp.no_reply != 0u);
    return r;
}

/* GET-Request-Normal item or the synthesized then-GET: echo the OAD, run the
 * method and append a result flag with the payload or the DAR. The normal
 * path stages through the port scratch; the then-GET writes straight into the
 * response and stops the list on a security denial.
 * Returns 0 continue, 1 stop the list, -1 malformed, -2 capacity. */
static int get_item(const nd698_engine_bind_t *bind,
                    const nd698_request_t *req, nd_wire_w_t *w,
                    const uint8_t *body, uint16_t body_len,
                    uint16_t *cursor, uint8_t next, uint16_t *deny_offset,
                    uint8_t *zero_service)
{
    nd698_obj_call_t call = { 0 };
    nd_dl698_object_fn method = NULL;
    uint8_t dar = DAR_SUCCESS;
    uint8_t no_reply = 0;
    uint32_t oad;
    uint16_t flag;
    uint16_t room;
    uint8_t *data;
    int status;
    int r;

    if (next == 0u) {
        if ((uint16_t)(w->cap - w->len) <= ND698_GET_ITEM_MIN_FREE) {
            return 0;
        }
    } else if ((uint16_t)(w->cap - w->len) < 4u) {
        return -2;
    }
    if ((*cursor > body_len) || ((uint16_t)(body_len - *cursor) < 4)) {
        return -1;
    }
    oad = nd698_read_u32_be(body + *cursor);
    *cursor = (uint16_t)(*cursor + 4);
    nd_w_u32_be(w, oad);
    if (next != 0u) {
        if (*cursor >= body_len) {
            return -1;
        }
        *cursor = (uint16_t)(*cursor + 1); /* delay byte */
    }

    call.oad = oad;
    call.access = ND_DL698_ACCESS_GET;
    call.cmd = 0; /* get */
    call.no_context = next;
    call.time_tag = (uint8_t)(next == 0u);
    status = object_prepare(bind, req, &call, &method, &dar);
    if (status == ND698_CALL_DENY) {
        if (next != 0u) {
            /* A then-GET item still carries the SET value before the get OAD;
             * skip it so the next item starts on its OAD. A normal GET list
             * is a flat OAD array and the cursor already points at the next
             * OAD, so skipping there ate its first byte. */
            *cursor = nd698_skip_component(body, body_len, *cursor);
            /* Legacy zeroed p[offset] with offset still 0 before the first
             * successful then-GET, i.e. the response service byte. */
            if (*deny_offset == 0u) {
                if (zero_service != NULL) {
                    *zero_service = 1;
                }
            } else if (*deny_offset < w->cap) {
                w->ptr[*deny_offset] = 0;
            }
            nd_w_u8(w, dar);
            return (w->err != 0u) ? -2 : 1;
        }
        nd_w_u8(w, 0);
        nd_w_u8(w, dar);
        return (w->err != 0u) ? -1 : 0;
    }

    flag = w->len;
    nd_w_u8(w, 1);
    if (next != 0u) {
        *deny_offset = flag;
    }
    if (status == ND698_CALL_FAIL) {
        if (w->err == 0u) {
            w->ptr[flag] = 0;
        }
        nd_w_u8(w, dar);
        return (w->err != 0u) ? ((next != 0u) ? -2 : -1) : 0;
    }

    room = (uint16_t)(w->cap - w->len);
    if (next == 0u) {
        if (bind->scratch.ptr == NULL) {
            room = 0;
        } else if (room > bind->scratch.cap) {
            room = bind->scratch.cap;
        }
        data = bind->scratch.ptr;
    } else {
        data = w->ptr + w->len;
    }
    r = object_run(bind, req, &call, method, data, room, &dar, &no_reply);
    if (r < 0) {
        if (w->err == 0u) {
            w->ptr[flag] = 0;
        }
        nd_w_u8(w, dar);
        return (w->err != 0u) ? ((next != 0u) ? -2 : -1) : 0;
    }
    if (next == 0u) {
        if (r > 0) {
            nd_w_bytes(w, bind->scratch.ptr, (uint16_t)r);
        }
        return (w->err != 0u) ? -1 : 0;
    }
    if (r > 0) {
        w->len = (uint16_t)(w->len + (uint16_t)r);
    }
    return (w->err != 0u) ? -2 : 0;
}

/* Encode one SET/ACTION item result: DAR, plus the ACTION result byte. */
static void put_set_result(nd_wire_w_t *w, uint8_t dar, uint8_t is_action)
{
    nd_w_u8(w, dar);
    if (is_action != 0u) {
        nd_w_u8(w, 0);
    }
}

/* The legacy broadcast whitelist for ACTION-Request on broadcast SA. */
static uint8_t broadcast_action_allowed(uint32_t oad)
{
    switch (oad) {
    case 0x40007f00: /* broadcast time sync */
    case 0xf2077f00: /* terminal switching */
    case 0x50000300: /* instant freeze trigger */
        return 1;
    default:
        return 0;
    }
}

/* SET/ACTION item plus its optional then-GET.
 * Returns 0 continue, 1 stop the list, -1 malformed, -2 capacity. */
static int set_action_item(const nd698_engine_bind_t *bind,
                           const nd698_request_t *req, nd_wire_w_t *w,
                           const uint8_t *body, uint16_t body_len,
                           uint8_t access, uint8_t choice, uint16_t *cursor,
                           uint16_t *deny_offset, uint8_t *no_reply,
                           uint8_t *zero_service)
{
    nd698_obj_call_t call = { 0 };
    nd_dl698_object_fn method = NULL;
    uint32_t oad;
    uint16_t item_offset;
    uint16_t item_next;
    uint8_t dar = DAR_SUCCESS;
    uint8_t no_reply_out = 0;
    uint8_t is_action;
    int status;
    int r;

    is_action = (uint8_t)((access == ND_DL698_ACCESS_ACTION) ? 1 : 0);
    if ((uint16_t)(w->cap - w->len) < 4u) {
        return -2;
    }
    if ((*cursor > body_len) || ((uint16_t)(body_len - *cursor) < 4)) {
        return -1;
    }
    oad = nd698_read_u32_be(body + *cursor);
    *cursor = (uint16_t)(*cursor + 4);
    nd_w_u32_be(w, oad);
    if (ND698_SA_TYPE(req->header.sa) == ND698_SA_BROADCAST) {
        /* The legacy whitelist only admits ACTION, and only three OADs. */
        if ((is_action == 0u) || (broadcast_action_allowed(oad) == 0u)) {
            return (w->err != 0u) ? -2 : 1;
        }
    }

    item_next = nd698_skip_component(body, body_len, *cursor);
    item_offset = w->len;
    call.oad = oad;
    call.access = access;
    call.cmd = (uint8_t)(is_action != 0u ? 2 : 1); /* action : set */
    call.no_context = 0;
    call.time_tag = 1;
    call.in_data = body + *cursor;
    call.in_len = (uint16_t)(body_len - *cursor);
    status = object_prepare(bind, req, &call, &method, &dar);
    if (status == 0) {
        r = object_run(bind, req, &call, method, w->ptr + w->len,
                       (uint16_t)(w->cap - w->len), &dar, &no_reply_out);
    } else {
        r = -1;
    }
    *cursor = item_next;

    if (r < 0) {
        put_set_result(w, dar, is_action);
    } else if (r > 0) {
        w->len = (uint16_t)(w->len + (uint16_t)r);
        w->ptr[item_offset] = 0;
        if ((is_action != 0u)
            && ((uint16_t)(item_offset + 1u) < w->len)) {
            w->ptr[item_offset + 1u] = 1;
        }
        if ((no_reply_out != 0u) && (no_reply != NULL)) {
            *no_reply = 1;
        }
    } else {
        put_set_result(w, DAR_SUCCESS, is_action);
        if ((no_reply_out != 0u) && (no_reply != NULL)) {
            *no_reply = 1;
        }
    }

    if (choice == ND698_SET_THEN_GET_LIST) {
        return get_item(bind, req, w, body, body_len, cursor, 1, deny_offset,
                        zero_service);
    }
    return (w->err != 0u) ? -2 : 0;
}

nd698_result_t nd698_object_get(const nd698_engine_bind_t *bind,
                                const nd698_request_t *req,
                                nd_mut_span_t out, uint16_t *out_len)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    const uint8_t *body = req->oads.ptr;
    uint16_t body_len = req->oads.len;
    nd_wire_w_t w;
    uint16_t cursor = 0;
    uint16_t deny_offset = 0;
    uint8_t count = 1;
    uint8_t ok = 0;

    *out_len = 0;
    if ((out.ptr == NULL) && (out.cap != 0)) {
        return result;
    }
    nd_w_init(&w, out);
    w.len = 0;
    switch (req->choice) {
    case ND698_GET_NORMAL:
        ok = (uint8_t)(get_item(bind, req, &w, body, body_len, &cursor, 0,
                                &deny_offset, NULL) >= 0);
        break;
    case ND698_GET_NORMAL_LIST:
        if (nd698_decode_list(body, body_len, &cursor, &count)) {
            ok = 1;
            while ((count-- > 0u) && (ok != 0u)) {
                ok = (uint8_t)(get_item(bind, req, &w, body, body_len, &cursor,
                                        0, &deny_offset, NULL) >= 0);
            }
        }
        break;
    case ND698_GET_NEXT:
        /* The legacy handler wrote nothing; the engine turns the empty body
         * into ERROR-S-Response/DAR_OTHERS_ERROR. */
        ok = 1;
        break;
    default:
        /* Record choices belong to nd698_record_get; 6 and 23 never reach a
         * handler because request dispatch rejects them. */
        break;
    }
    *out_len = w.len;
    if (ok != 0u) {
        result.status = ND698_STATUS_OK;
        result.dar = DAR_SUCCESS;
    }
    return result;
}

nd698_result_t nd698_object_set_action(const nd698_engine_bind_t *bind,
                                       const nd698_request_t *req,
                                       nd_mut_span_t out, uint16_t *out_len,
                                       uint8_t access, uint8_t *no_reply,
                                       uint8_t *zero_service)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    const uint8_t *body = req->oads.ptr;
    uint16_t body_len = req->oads.len;
    nd_wire_w_t w;
    uint16_t cursor = 0;
    uint16_t deny_offset = 0;
    uint8_t count = 1;
    uint8_t ok = 0;
    int r;

    *out_len = 0;
    if (no_reply != NULL) {
        *no_reply = 0;
    }
    if (zero_service != NULL) {
        *zero_service = 0;
    }
    if ((out.ptr == NULL) && (out.cap != 0)) {
        return result;
    }
    nd_w_init(&w, out);
    w.len = 0;
    if ((access != ND_DL698_ACCESS_SET)
        && (access != ND_DL698_ACCESS_ACTION)) {
        result.dar = DAR_RW_REJECT;
        return result;
    }

    switch (req->choice) {
    case ND698_SET_NORMAL:
        ok = 1;
        break;
    case ND698_SET_NORMAL_LIST:
    case ND698_SET_THEN_GET_LIST:
        ok = (uint8_t)nd698_decode_list(body, body_len, &cursor, &count);
        break;
    default:
        break;
    }

    while ((ok != 0u) && (count-- > 0u)) {
        r = set_action_item(bind, req, &w, body, body_len, access, req->choice,
                            &cursor, &deny_offset, no_reply, zero_service);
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
