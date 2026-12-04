#include "components/protocol/dl698/nd698_object.h"

#include <string.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"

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

/* Skip one A-XDR value the way the legacy handler did after a failed item.
 * A missing or invalid component leaves the cursor where it was. */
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

/* The legacy security helper returned the DAR negated; the product port
 * returns the same numbers as an enum. Map to the positive wire DAR. */
static int security_mode_check(const nd698_engine_bind_t *bind,
                               const nd698_request_t *req,
                               uint8_t cmd, uint32_t oad)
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
        /* The legacy mapper returned the raw value for anything else. */
        return (int)-result;
    }
}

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

/* Product output goes through the caller scratch; the product must not write
 * past the smaller of the response room and the scratch capacity. */
static uint16_t scratch_capacity(const nd698_engine_bind_t *bind,
                                 uint16_t wanted)
{
    return (bind->scratch.cap < wanted) ? bind->scratch.cap : wanted;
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

/* GET-Request-Normal item: echo OAD, result flag, product answer or DAR.
 * A full response skips the item without consuming it, as the legacy walker
 * did. Returns 0 handled, -1 malformed request. */
static int get_normal_item(const nd698_engine_bind_t *bind,
                           const nd698_request_t *req, nd_mut_span_t *out,
                           const uint8_t *body, uint16_t body_len,
                           uint16_t *cursor)
{
    nd_dl698_object_req_t port_req;
    nd_dl698_object_rsp_t port_rsp;
    nd_dl698_object_fn method;
    uint32_t oad;
    uint16_t flag;
    uint16_t capacity;
    int r;
    int dar;

    if (free_out(out) <= ND698_GET_ITEM_MIN_FREE) {
        return 0;
    }
    if ((*cursor > body_len) || ((uint16_t)(body_len - *cursor) < 4)) {
        return -1;
    }

    oad = read_u32_msb(body + *cursor);
    *cursor = (uint16_t)(*cursor + 4);
    if (!put_u32(out, oad)) {
        return -1;
    }
    flag = out->len;
    if (!put_u8(out, 1)) {
        return -1;
    }

    dar = security_mode_check(bind, req, 0, oad);
    if (dar != DAR_SUCCESS) {
        /* Legacy skipped one component on a denied OAD. */
        *cursor = skip_component(body, body_len, *cursor);
        out->ptr[flag] = 0;
        if (!put_u8(out, (uint8_t)dar)) {
            return -1;
        }
        return 0;
    }
    if (req->header.time_tag_valid == 2) {
        out->ptr[flag] = 0;
        if (!put_u8(out, DAR_TIME_TAG_INVALID)) {
            return -1;
        }
        return 0;
    }

    method = object_method(bind->object_port, ND_DL698_ACCESS_GET,
                           ND698_OAD_OIA1(oad));
    if (method == NULL) {
        out->ptr[flag] = 0;
        if (!put_u8(out, DAR_OBJECT_NOT_EXIST)) {
            return -1;
        }
        return 0;
    }

    fill_object_request(&port_req, req, bind->channel, oad, ND_DL698_ACCESS_GET,
                        NULL, 0, 0);
    port_rsp.req = &port_req;
    port_rsp.data = bind->scratch.ptr;
    port_rsp.capacity = scratch_capacity(bind, free_out(out));
    port_rsp.length = 0;
    port_rsp.dar = DAR_SUCCESS;
    port_rsp.no_reply = 0;

    r = method(bind->object_ctx, &port_req, &port_rsp);
    if (r < 0) {
        dar = (port_rsp.dar > 0) ? port_rsp.dar : DAR_OTHERS_ERROR;
        out->ptr[flag] = 0;
        if (!put_u8(out, (uint8_t)dar)) {
            return -1;
        }
        return 0;
    }
    capacity = free_out(out);
    if ((uint32_t)r > capacity
        || (uint32_t)r > bind->scratch.cap
        || ((r > 0) && (bind->scratch.ptr == NULL))) {
        out->ptr[flag] = 0;
        if (!put_u8(out, DAR_BUFFER_OVERFLOW)) {
            return -1;
        }
        return 0;
    }
    if (r > 0) {
        memcpy(out->ptr + out->len, bind->scratch.ptr, (size_t)r);
        out->len = (uint16_t)(out->len + (uint16_t)r);
    }
    return 0;
}

/* Encode one SET/ACTION item result: DAR, plus the ACTION result byte. */
static int put_set_result(nd_mut_span_t *out, uint8_t dar, uint8_t is_action)
{
    if (!put_u8(out, dar)) {
        return 0;
    }
    if ((is_action != 0) && !put_u8(out, 0)) {
        return 0;
    }
    return 1;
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

/* ACTION-then-GET (choice 3) item synthesized after a SET/ACTION item. */
static int then_get_item(const nd698_engine_bind_t *bind,
                         const nd698_request_t *req, nd_mut_span_t *out,
                         const uint8_t *body, uint16_t body_len,
                         uint16_t *cursor, uint16_t *deny_offset,
                         uint8_t *zero_service)
{
    nd_dl698_object_req_t port_req;
    nd_dl698_object_rsp_t port_rsp;
    nd_dl698_object_fn method;
    uint32_t get_oad;
    uint16_t capacity;
    int r;
    int dar;

    if (free_out(out) < 4) {
        return -2;
    }
    if ((*cursor > body_len) || ((uint16_t)(body_len - *cursor) < 4)) {
        return -1;
    }
    get_oad = read_u32_msb(body + *cursor);
    *cursor = (uint16_t)(*cursor + 4);
    if (!put_u32(out, get_oad)) {
        return -2;
    }
    if (*cursor >= body_len) {
        return -1;
    }
    *cursor = (uint16_t)(*cursor + 1); /* delay byte */

    dar = security_mode_check(bind, req, 0, get_oad);
    if (dar != DAR_SUCCESS) {
        *cursor = skip_component(body, body_len, *cursor);
        /* Legacy zeroed p[offset] with offset still 0 before the first
         * successful then-GET, i.e. the response service byte. */
        if (*deny_offset == 0) {
            if (zero_service != NULL) {
                *zero_service = 1;
            }
        } else if (*deny_offset < out->cap) {
            out->ptr[*deny_offset] = 0;
        }
        if (!put_u8(out, (uint8_t)dar)) {
            return -2;
        }
        return 1; /* stop the list */
    }

    *deny_offset = out->len;
    if (!put_u8(out, 1)) {
        return -2;
    }

    method = object_method(bind->object_port, ND_DL698_ACCESS_GET,
                           ND698_OAD_OIA1(get_oad));
    if (method == NULL) {
        out->ptr[*deny_offset] = 0;
        if (!put_u8(out, DAR_OBJECT_NOT_EXIST)) {
            return -2;
        }
        return 0;
    }

    fill_object_request(&port_req, req, bind->channel, get_oad,
                        ND_DL698_ACCESS_GET, NULL, 0, 1);
    port_rsp.req = &port_req;
    port_rsp.data = out->ptr + out->len;
    port_rsp.capacity = free_out(out);
    port_rsp.length = 0;
    port_rsp.dar = DAR_SUCCESS;
    port_rsp.no_reply = 0;

    r = method(bind->object_ctx, &port_req, &port_rsp);
    capacity = free_out(out);
    if (r < 0) {
        out->ptr[*deny_offset] = 0;
        dar = (port_rsp.dar > 0) ? port_rsp.dar : DAR_OTHERS_ERROR;
        if (!put_u8(out, (uint8_t)dar)) {
            return -2;
        }
        return 0;
    }
    if ((uint32_t)r > capacity) {
        out->ptr[*deny_offset] = 0;
        if (!put_u8(out, DAR_BUFFER_OVERFLOW)) {
            return -2;
        }
        return 0;
    }
    out->len = (uint16_t)(out->len + (uint16_t)r);
    return 0;
}

/* SET/ACTION item plus its optional then-GET.
 * Returns 0 continue, 1 stop the list, -1 malformed, -2 capacity. */
static int set_action_item(const nd698_engine_bind_t *bind,
                           const nd698_request_t *req, nd_mut_span_t *out,
                           const uint8_t *body, uint16_t body_len,
                           uint8_t access, uint8_t choice, uint16_t *cursor,
                           uint16_t *deny_offset, uint8_t *no_reply,
                           uint8_t *zero_service)
{
    nd_dl698_object_req_t port_req;
    nd_dl698_object_rsp_t port_rsp;
    nd_dl698_object_fn method;
    uint32_t oad;
    uint16_t item_offset;
    uint16_t item_next;
    uint16_t capacity;
    uint8_t is_action;
    int r;
    int dar;

    is_action = (access == ND_DL698_ACCESS_ACTION) ? 1 : 0;

    if (free_out(out) < 4) {
        return -2;
    }
    if ((*cursor > body_len) || ((uint16_t)(body_len - *cursor) < 4)) {
        return -1;
    }

    oad = read_u32_msb(body + *cursor);
    *cursor = (uint16_t)(*cursor + 4);
    if (!put_u32(out, oad)) {
        return -2;
    }

    if (ND698_SA_TYPE(req->header.sa) == ND698_SA_BROADCAST) {
        /* The legacy whitelist only admits ACTION, and only three OADs. */
        if ((is_action == 0) || (broadcast_action_allowed(oad) == 0)) {
            return 1; /* legacy sent the partial body it had written */
        }
    }

    item_next = skip_component(body, body_len, *cursor);
    item_offset = out->len;

    dar = security_mode_check(bind, req, is_action ? 2 : 1, oad);
    if (dar != DAR_SUCCESS) {
        if (!put_set_result(out, (uint8_t)dar, is_action)) {
            return -2;
        }
    } else if (req->header.time_tag_valid == 2) {
        if (!put_set_result(out, DAR_TIME_TAG_INVALID, is_action)) {
            return -2;
        }
    } else {
        method = object_method(bind->object_port, access, ND698_OAD_OIA1(oad));
        if (method == NULL) {
            if (!put_set_result(out, DAR_RW_REJECT, is_action)) {
                return -2;
            }
        } else {
            fill_object_request(&port_req, req, bind->channel, oad, access,
                                body + *cursor,
                                (uint16_t)(body_len - *cursor), 0);
            port_rsp.req = &port_req;
            port_rsp.data = out->ptr + out->len;
            port_rsp.capacity = free_out(out);
            port_rsp.length = 0;
            port_rsp.dar = DAR_SUCCESS;
            port_rsp.no_reply = 0;

            r = method(bind->object_ctx, &port_req, &port_rsp);
            capacity = free_out(out);
            if (r < 0) {
                dar = (port_rsp.dar > 0) ? port_rsp.dar : DAR_OTHERS_ERROR;
                if (!put_set_result(out, (uint8_t)dar, is_action)) {
                    return -2;
                }
            } else if ((uint32_t)r > capacity) {
                if (!put_set_result(out, DAR_BUFFER_OVERFLOW, is_action)) {
                    return -2;
                }
            } else if (r > 0) {
                out->len = (uint16_t)(out->len + (uint16_t)r);
                out->ptr[item_offset] = 0;
                if ((is_action != 0) && ((uint16_t)(item_offset + 1) < out->len)) {
                    out->ptr[item_offset + 1] = 1;
                }
                if ((port_rsp.no_reply != 0) && (no_reply != NULL)) {
                    *no_reply = 1;
                }
            } else {
                if (!put_set_result(out, DAR_SUCCESS, is_action)) {
                    return -2;
                }
                if ((port_rsp.no_reply != 0) && (no_reply != NULL)) {
                    *no_reply = 1;
                }
            }
        }
    }

    *cursor = item_next;
    if (choice == ND698_SET_THEN_GET_LIST) {
        return then_get_item(bind, req, out, body, body_len, cursor,
                             deny_offset, zero_service);
    }
    return 0;
}

nd698_result_t nd698_object_get(const nd698_engine_bind_t *bind,
                                const nd698_request_t *req,
                                nd_mut_span_t out, uint16_t *out_len)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    const uint8_t *body = req->oads.ptr;
    uint16_t body_len = req->oads.len;
    uint16_t cursor = 0;
    uint8_t count = 1;
    uint8_t ok = 0;

    *out_len = 0;
    if ((out.ptr == NULL) && (out.cap != 0)) {
        return result;
    }
    out.len = 0;
    switch (req->choice) {
    case ND698_GET_NORMAL:
        ok = (uint8_t)(get_normal_item(bind, req, &out, body, body_len,
                                       &cursor) >= 0);
        break;
    case ND698_GET_NORMAL_LIST:
        if (decode_list(body, body_len, &cursor, &count)) {
            ok = 1;
            while (count-- > 0) {
                if (get_normal_item(bind, req, &out, body, body_len,
                                    &cursor) < 0) {
                    ok = 0;
                    break;
                }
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
    *out_len = out.len;
    if (ok) {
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
    out.len = 0;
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
        ok = (uint8_t)decode_list(body, body_len, &cursor, &count);
        break;
    default:
        break;
    }

    while (ok && (count-- > 0)) {
        r = set_action_item(bind, req, &out, body, body_len, access,
                            req->choice, &cursor, &deny_offset, no_reply,
                            zero_service);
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
