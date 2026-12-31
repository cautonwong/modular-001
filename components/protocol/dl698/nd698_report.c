#include "components/protocol/dl698/nd698_report.h"

#include <string.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_wire.h"
#include "components/protocol/dl698/nd698_link_seams.h"

#define REPORT_LIST_BYTES (1u + ND_DL698_REPORT_LIST_MAX * 4u)

#define REPORT_3011_OAD 0x30110200u
#define REPORT_3011_FRAME_OAD 0x30110201u
#define REPORT_3320_ACTIVE_A 0x33200200u
#define REPORT_3320_ACTIVE_B 0x33200201u
#define REPORT_2015_OAD 0x20150200u
#define REPORT_3011_SELECTOR 9u
#define REPORT_3011_CAPACITY 300u
#define REPORT_POWER_ON 1
#define REPORT_STATUS_SET 1
static const uint8_t head_3320[] =  { 0x33, 0x20, 0x02, 0x00, 0x01, ND698_TYPE_ARRAY };
static const uint8_t head_2015[] =  { 0x20, 0x15, 0x02, 0x00, 0x01, ND698_TYPE_BIT_STRING, 0x20 };
static const uint8_t head_follow_oad[] =  { 0x33, 0x20, 0x02, 0x01, 0x01, ND698_TYPE_OAD };
static const uint8_t abnormal_mac[4] = { 0xff, 0xff, 0xff, 0xff };
static uint8_t *put_u32_be(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
    return p + 4;
}
static uint8_t *put_head_u32(uint8_t *p, const uint8_t *hdr, uint8_t hlen,
                             uint32_t v)
{
    memcpy(p, hdr, hlen);
    return put_u32_be(p + hlen, v);
}
int nd698_report_list_parse(nd_dl698_report_list_t *list, nd_span_t wire)
{
    if ((list == NULL) || (wire.ptr == NULL) || (wire.len < 1u)) {
        return -1;
    }
    list->count = wire.ptr[0];
    if ((list->count > ND_DL698_REPORT_LIST_MAX) || (wire.len < (uint16_t)(1u + (uint16_t)list->count * 4u))) {
        return -1;
    }
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
    memcpy(list->oad, wire.ptr + 1, (size_t)list->count * 4u);
#else
    const uint8_t *p = wire.ptr + 1;
    for (uint8_t i = 0; i < list->count; i++, p += 4) {
        list->oad[i] = (uint32_t)p[0] | ((uint32_t)p[1] << 8)
                       | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }
#endif
    return 0;
}
uint16_t nd698_report_list_encode(const nd_dl698_report_list_t *list, nd_mut_span_t wire)
{
    uint16_t total;
    if ((list == NULL) || (wire.ptr == NULL) || (list->count > ND_DL698_REPORT_LIST_MAX)) {
        return 0;
    }
    total = (uint16_t)(1u + (uint16_t)list->count * 4u);
    if (wire.cap < total) {
        return 0;
    }
    wire.ptr[0] = list->count;
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
    memcpy(wire.ptr + 1, list->oad, (size_t)list->count * 4u);
#else
    uint8_t *p = wire.ptr + 1;
    for (uint8_t i = 0; i < list->count; i++, p += 4) {
        uint32_t v = list->oad[i];
        p[0] = (uint8_t)v;
        p[1] = (uint8_t)(v >> 8);
        p[2] = (uint8_t)(v >> 16);
        p[3] = (uint8_t)(v >> 24);
    }
#endif
    return total;
}
#ifndef __arm__
static __attribute__((noinline)) int list_io(const nd698_engine_bind_t *bind, uint16_t channel, nd_dl698_report_storage_action_t action, uint8_t *buffer)
{
    const nd_dl698_report_port_t *port = bind->report_port;
    if ((port == NULL) || (port->storage == NULL)) {
        return -1;
    }
    return port->storage(bind->report_ctx, action, channel, buffer, REPORT_LIST_BYTES);
}
static int read_list(const nd698_engine_bind_t *bind, uint16_t channel, uint8_t *buffer, nd_dl698_report_list_t *list)
{
    if (list_io(bind, channel, ND_DL698_REPORT_STORAGE_READ, buffer) != 0) {
        return -1;
    }
    return nd698_report_list_parse( list, (nd_span_t){ buffer, REPORT_LIST_BYTES });
}
static inline __attribute__((always_inline)) int write_list(const nd698_engine_bind_t *bind, uint16_t channel, uint8_t *buffer)
{
    return list_io(bind, channel, ND_DL698_REPORT_STORAGE_WRITE, buffer);
}
#endif
static uint16_t report_tail(uint8_t *ptr, uint16_t cap, uint16_t total, uint8_t prefixed)
{
    if ((uint32_t)total + 2u > cap) {
        return 0;
    }
    ptr[total] = 0;
    ptr[total + 1u] = 0;
    total = (uint16_t)(total + 2u);
    if (prefixed == 0u) {
        return total;
    }
    uint16_t body_len = (uint16_t)(total - 3u);
    uint16_t extra = (body_len < 128u) ? 0u
                     : ((body_len < 256u) ? 1u : 2u);
    if ((uint32_t)total + extra > cap) {
        return 0;
    }
    if (extra != 0u) {
        memmove(ptr + 3u + extra, ptr + 3u, body_len);
    }
    ptr[0] = 0x10;
    ptr[1] = 0x00;
    (void)axdr_len_encode(ptr + 2u, body_len);
    return (uint16_t)(total + extra);
}
int nd698_report_3011_body(const nd698_engine_bind_t *bind, uint8_t event_type, uint8_t piid,
                           const nd_dl698_report_source_t *src, nd_mut_span_t apdu)
{
    if ((bind == NULL) || (src == NULL) || (src->rcsd == NULL) || (src->rcsd_n > ND698_REQ_RCSD_MAX) || (apdu.ptr == NULL)) {
        return 0;
    }
    uint16_t len = (uint16_t)((event_type != 0u ? 3u : 0u) + 10u + (uint16_t)src->rcsd_n * 5u);
    if (len > apdu.cap) {
        return 0;
    }
    uint8_t *p = apdu.ptr;
    if (event_type != 0u) {
        p[0] = 0;
        p[1] = 0;
        p[2] = 0;
        p += 3;
    }
    p[0] = 0x88;
    p[1] = 0x02;
    p[2] = (uint8_t)(piid & 0x3Fu);
    p[3] = 0x01;
    p[4] = 0x30;
    p[5] = 0x11;
    p[6] = 0x02;
    p[7] = 0x01;
    p[8] = src->rcsd_n;
    p += 9;
    for (uint8_t i = 0; i < src->rcsd_n; i++) {
        p[0] = 0;
        p = put_u32_be(p + 1, src->rcsd[i + 1u]);
    }
    p[0] = 0x01;
    p += 1;
    uint16_t capacity = (uint16_t)(apdu.cap - len);
    if (capacity > REPORT_3011_CAPACITY) {
        capacity = REPORT_3011_CAPACITY;
    }
    nd_dl698_record_req_t req = {
        .oad = REPORT_3011_OAD, .selector = REPORT_3011_SELECTOR,
        .mode = 0, .last_no = 1,
        .start_mark = 0, .end_mark = 0xffffffffu,
        .interval = 0, .interval_special = 0,
        .rcsd = &src->rcsd[1], .rcsd_n = src->rcsd_n,
        .out = p, .capacity = capacity,
    };
    nd_dl698_record_rsp_t rsp = { 0, 0 };
#ifdef __arm__
#if defined(__arm__)
    int rrc = nd698_link_record_read(bind->record_ctx, &req, &rsp);
#else
    int rrc = nd698_link_record_read(bind->record_ctx, &req, &rsp);
#endif
#else
    int rrc = ((bind->record_port != NULL) && (bind->record_port->read != NULL))
                  ? bind->record_port->read(bind->record_ctx, &req, &rsp)
                  : nd698_link_record_read(bind->record_ctx, &req, &rsp);
#endif
    if (rrc < 0) {
        return 0;
    }
    if ((uint32_t)len + rsp.length > apdu.cap) {
        return 0;
    }
    uint16_t total = (uint16_t)(len + rsp.length);
    return report_tail(apdu.ptr, apdu.cap, total, (uint8_t)(event_type != 0u));
}
int nd698_report_normal_body(const nd698_engine_bind_t *bind, uint8_t piid, const nd_dl698_report_source_t *src,
                             nd_mut_span_t apdu)
{
    if ((bind == NULL) || (src == NULL) || (apdu.ptr == NULL)) {
        return 0;
    }
    uint8_t num = (uint8_t)(src->include_3320 + src->include_2015);
    if ((num == 0u) || (apdu.cap < 3u)) {
        return 0;
    }
    if ((src->include_3320 != 0u) && (src->item_count > 0u) && (src->items == NULL)) {
        return 0;
    }
    uint16_t len = 7u;
    if (src->include_3320 != 0u) {
        len = (uint16_t)(len + 7u + (uint16_t)src->item_count * 5u);
    }
    if (src->include_2015 != 0u) {
        len = (uint16_t)(len + 11u);
    }
    if ((uint32_t)len + 2u > apdu.cap) {
        return 0;
    }
    uint8_t *p = apdu.ptr;
    p[0] = 0x10;
    p[1] = 0x00;
    p[2] = 0x00;
    p[3] = 0x88;
    p[4] = 0x01;
    p[5] = (uint8_t)(piid & 0x3Fu);
    p[6] = num;
    p += 7;
    if (src->include_3320 != 0u) {
        memcpy(p, head_3320, sizeof(head_3320));
        p += sizeof(head_3320);
        *p++ = src->item_count;
        for (uint8_t i = 0; i < src->item_count; i++) {
            *p++ = ND698_TYPE_OAD;
            p = put_u32_be(p, src->items[i]);
        }
    }
    if (src->include_2015 != 0u) {
        p = put_head_u32(p, head_2015, sizeof(head_2015), src->mask_2015);
    }
    return report_tail(apdu.ptr, apdu.cap, (uint16_t)(p - apdu.ptr), 1u);
}
int nd698_report_append_tail(nd_mut_span_t apdu, uint16_t *length, uint8_t abnormal, const uint8_t random[12],
                             const uint8_t *mac)
{
    if ((apdu.ptr == NULL) || (length == NULL) || (random == NULL) || ((abnormal == 0u) && (mac == NULL))) {
        return -1;
    }
    uint16_t at = *length;
    if ((uint32_t)at + 19u > apdu.cap) {
        return -1;
    }
    uint8_t *p = apdu.ptr + at;
    p[0] = 0x02;
    p[1] = 0x0c;
    memcpy(p + 2, random, 12);
    p[14] = 0x04;
    memcpy(p + 15, (abnormal != 0u) ? abnormal_mac : mac, 4);
    *length = (uint16_t)(at + 19u);
    return 0;
}
#ifndef __arm__
static __attribute__((noinline)) int call_follow(
    const nd698_engine_bind_t *bind, nd_dl698_report_follow_action_t action,
    uint16_t channel, const nd_dl698_report_list_t *list,
    nd_dl698_report_value_t *value)
{
    return bind->report_port->follow(bind->report_ctx, action, channel, list, value);
}

static __attribute__((noinline)) int call_next(
    const nd698_engine_bind_t *bind, const nd_dl698_report_query_t *query,
    nd_dl698_report_job_t *job)
{
    return bind->report_port->next(bind->report_ctx, query, job);
}

static __attribute__((noinline)) int call_state(
    const nd698_engine_bind_t *bind, nd_dl698_report_state_action_t action,
    const nd_dl698_report_list_t *list)
{
    if (bind->report_port->state == NULL) return 0;
    return bind->report_port->state(bind->report_ctx, action, 0, list);
}

static __attribute__((noinline)) int call_list(
    const nd698_engine_bind_t *bind, nd_dl698_report_list_action_t action,
    uint16_t channel, uint32_t oad, uint8_t flag, nd_dl698_report_list_t *list)
{
    if (bind->report_port->list == NULL) return 0;
    return bind->report_port->list(bind->report_ctx, action, channel, oad, flag, list);
}

__attribute__((weak, noinline)) int nd698_report_follow(const nd698_engine_bind_t *bind, uint8_t channel, nd_mut_span_t out)
{
    nd_dl698_report_list_t list;
    nd_dl698_report_value_t value = { 0, 0, 0 };
    uint8_t buffer[REPORT_LIST_BYTES];
    uint8_t num = 0, has_oad = 0;
    if ((bind == NULL) || (bind->report_port == NULL) || (bind->report_port->follow == NULL)
        || (out.ptr == NULL) || ((bind->meter != NULL) && (nd_mb_get_valid(bind->meter) == 0))
        || (call_follow(bind, ND_DL698_REPORT_CHANNEL_ENABLED, channel, NULL, NULL) == 0)
        || (call_follow(bind, ND_DL698_REPORT_FOLLOW_ENABLED, 0, NULL, NULL) == 0)) {
        return 0;
    }
    if ((read_list(bind, channel, buffer, &list) == 0)
        && (call_follow(bind, ND_DL698_REPORT_LATEST_OAD, 0, &list, &value) != 0)
        && (value.oad != 0u)) { num++; has_oad = 1u; }
    (void)call_follow(bind, ND_DL698_REPORT_MASK_2015, channel, NULL, &value);
    if (value.mask != 0u) num++;
    if (num == 0u) return 0;
    uint16_t len = (uint16_t)(3u + (has_oad ? (sizeof(head_follow_oad) + 4u) : 0u)
                              + (value.mask != 0u ? (sizeof(head_2015) + 4u) : 0u));
    if ((uint32_t)out.len + len > out.cap) return 0;
    uint8_t *p = out.ptr + out.len;
    p[0] = 0x01; p[1] = 0x01; p[2] = num; p += 3;
    if (has_oad != 0u) {
        p = put_head_u32(p, head_follow_oad, sizeof(head_follow_oad), value.oad);
    }
    if (value.mask != 0u) {
        (void)put_head_u32(p, head_2015, sizeof(head_2015), value.mask);
    }
    return (int)(out.len + len);
}
static inline __attribute__((always_inline)) void meter_values(const nd698_engine_bind_t *bind, uint8_t *piid, uint8_t *abnormal, uint8_t random[12])
{
    *piid = 0;
    *abnormal = 0;
    memset(random, 0, 12);
    if (bind->meter == NULL) {
        return;
    }
    *piid = (uint8_t)nd_mb_get_report_piid(bind->meter);
    *abnormal = (uint8_t)(nd_mb_get_esam_chip_abnormal(bind->meter) == REPORT_STATUS_SET);
    nd_mb_get_report_random_data(bind->meter, random, 12);
}
static int report_build_job(const nd698_engine_bind_t *bind, const nd_dl698_report_job_t *job,
                            const nd_dl698_report_query_t *query, nd_mut_span_t apdu)
{
    const nd_dl698_report_port_t *port = bind->report_port;
    nd_dl698_report_source_t src;
    nd_dl698_report_list_t list;
    uint8_t *list_buffer = bind->scratch.ptr;
    uint32_t *source_values = (uint32_t *)bind->scratch.ptr;
    const nd_dl698_report_list_t *list_ptr = NULL;
    uint8_t random[12];
    uint8_t mac[4] = { 0 };
    uint8_t abnormal;
    uint8_t piid;
    int len = 0;
    if ((list_buffer == NULL) || (bind->scratch.cap < REPORT_LIST_BYTES)) {
        goto done;
    }
    if (read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, list_buffer, &list) == 0) {
        list_ptr = &list;
    }
    src = (nd_dl698_report_source_t){ 0 };
    src.items = source_values;
    src.rcsd = source_values;
    src.items_capacity = ND_DL698_REPORT_LIST_MAX;
    src.rcsd_capacity = (uint8_t)(ND_DL698_REPORT_MAX_RCSD + 1u);
    if (port->source(bind->report_ctx, job, query, list_ptr, &src) <= 0) {
        goto done;
    }
    meter_values(bind, &piid, &abnormal, random);
    if (job->kind == ND_DL698_REPORT_NORMAL) {
        len = nd698_report_normal_body(bind, piid, &src, apdu);
    } else if ((job->kind == ND_DL698_REPORT_3011_START) || (job->kind == ND_DL698_REPORT_3011_END)) {
        len = nd698_report_3011_body(bind, (uint8_t)(job->kind
                                               == ND_DL698_REPORT_3011_END), piid, &src, apdu);
    }
    if (len > 0) {
        uint16_t total = (uint16_t)len;
        if (job->kind != ND_DL698_REPORT_3011_START) {
            if ((abnormal == 0u) && (bind->esam_port != NULL) && (bind->esam_port->report_sign != NULL)) {
                nd_dl698_esam_sign_req_t req;
                nd_dl698_esam_sign_rsp_t rsp;
                /* 0x10 0x00 then the A-XDR length form; the inner APDU
                 * starts after both and must be what the ESAM signs. */
                uint8_t first_len = apdu.ptr[2];
                uint16_t inner = (first_len & 0x80u) != 0u
                                     ? (uint16_t)(3u + (uint16_t)(first_len & 0x7Fu))
                                     : 3u;
                if (inner < total) {
                    req.data = apdu.ptr + inner;
                    req.data_len = (uint16_t)(total - inner);
                    req.mac_out = mac;
                    req.mac_capacity = (uint16_t)sizeof(mac);
                    rsp = (nd_dl698_esam_sign_rsp_t){ 0, 0 };
                    (void)bind->esam_port->report_sign(bind->esam_ctx, &req, &rsp);
                }
            }
            if (nd698_report_append_tail(apdu, &total, abnormal, random, mac) != 0) {
                len = 0;
            } else {
                len = (int)total;
            }
        }
    }
done:
    (void)port->commit(bind->report_ctx, job, query, len > 0);
    return len;
}
__attribute__((weak)) int nd698_report_poll(const nd698_engine_bind_t *bind, uint32_t now_seconds, nd_mut_span_t out)
{
    const nd_dl698_report_port_t *port;
    nd_dl698_report_query_t query;
    nd_dl698_report_job_t job;
    int len;
    int status;
    (void)now_seconds;
    if ((bind == NULL) || (bind->report_port == NULL) || (out.ptr == NULL)) {
        return -1;
    }
    port = bind->report_port;
    if ((port->next == NULL) || (port->source == NULL) || (port->commit == NULL)) {
        return -1;
    }
    query = (nd_dl698_report_query_t){ 1, 0 };
    status = call_next(bind, &query, &job);
    if (status <= 0) return (status < 0) ? -1 : 0;
    len = report_build_job(bind, &job, &query, out);
    if ((len <= 0) && (bind->meter != NULL) && (nd_mb_get_power_state(bind->meter) == REPORT_POWER_ON)
        && (job.kind != ND_DL698_REPORT_NORMAL)) {
        query.skip_3011_start = 1;
        status = call_next(bind, &query, &job);
        len = ((status > 0) && (job.kind == ND_DL698_REPORT_NORMAL))
                  ? report_build_job(bind, &job, &query, out) : 0;
    }
    return (len > 0) ? len : 0;
}
static int report_save_list(const nd698_engine_bind_t *bind, nd_dl698_report_list_t *list, uint8_t *buffer)
{
    return (nd698_report_list_encode(list, (nd_mut_span_t){ buffer, REPORT_LIST_BYTES, 0 }) != 0u)
           && (write_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer) == 0);
}
__attribute__((weak, noinline)) nd698_result_t nd698_report_response(const nd698_engine_bind_t *bind, const nd698_request_t *request)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    nd_dl698_report_list_t list;
    uint8_t buffer[REPORT_LIST_BYTES];
    const nd_dl698_report_list_t *list_ptr = NULL;
    if ((bind == NULL) || (bind->report_port == NULL) || (request == NULL)) return result;
    if ((ND698_SA_TYPE(request->header.sa) == ND698_SA_GENERAL) || (request->channel != ND698_CHL_PLC)) {
        return (nd698_result_t){ ND698_STATUS_SILENT, 0 };
    }
    if ((request->oads.ptr == NULL) || (request->oads.len < 1u)) return result;
    uint8_t count = request->oads.ptr[0];
    if (request->oads.len < (uint16_t)(1u + (uint16_t)count * 4u)) return result;
    const uint8_t *p = request->oads.ptr + 1u;
    for (uint8_t i = 0; i < count; i++, p += 4) {
        uint32_t oad = nd698_read_u32_be(p);
        if (oad == REPORT_2015_OAD) {
            if (call_state(bind, ND_DL698_REPORT_STATE_CONFIRM_2015, NULL) == 0) {
                return (nd698_result_t){ ND698_STATUS_SILENT, 0 };
            }
        } else if ((oad | 1u) == REPORT_3320_ACTIVE_B) {
            if ((read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list) == 0)
                && (call_list(bind, ND_DL698_REPORT_LIST_ACTIVE_CONFIRM, 0, 0, 0, &list) != 0)) {
                (void)report_save_list(bind, &list, buffer);
            }
        } else if (oad == REPORT_3011_FRAME_OAD) {
            uint32_t frame_oad = oad & 0xffffff00u;
            if ((bind->report_port->list != NULL)
                && (read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list) == 0)
                && ((call_list(bind, ND_DL698_REPORT_LIST_REMOVE, 0, frame_oad, 1, &list) == 0)
                    || report_save_list(bind, &list, buffer))) {
                (void)call_list(bind, ND_DL698_REPORT_LIST_CONFIRM_DONE,
                                ND_DL698_REPORT_CHANNEL_PLC, frame_oad, 0, NULL);
            }
        }
    }
    if (bind->report_port->state != NULL) {
        if (read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list) == 0) list_ptr = &list;
        (void)call_state(bind, ND_DL698_REPORT_STATE_EVENT_OUT, list_ptr);
    }
    return (nd698_result_t){ ND698_STATUS_SILENT, 0 };
}

#endif /* !__arm__ */
