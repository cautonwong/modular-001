#include "components/protocol/dl698/nd698_report.h"

#include <string.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_wire.h"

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

static const uint8_t head_3320[] = {
    0x33, 0x20, 0x02, 0x00, 0x01, ND698_TYPE_ARRAY
};
static const uint8_t head_2015[] = {
    0x20, 0x15, 0x02, 0x00, 0x01, ND698_TYPE_BIT_STRING, 0x20
};
static const uint8_t head_follow_oad[] = {
    0x33, 0x20, 0x02, 0x01, 0x01, ND698_TYPE_OAD
};
static const uint8_t zeros[] = { 0, 0, 0 };
static const uint8_t normal_head[] = { 0x10, 0x00, 0x00, 0x88, 0x01 };
static const uint8_t follow_head[] = { 0x01, 0x01 };

/* Replace the one-byte length placeholder at apdu.ptr[at] with the A-XDR
 * form of the body that starts at at+1, moving the body when the form grows.
 * Returns the new total length, or 0 when the span cannot hold the form. */
static inline __attribute__((always_inline)) uint16_t put_body_length(nd_mut_span_t apdu, uint16_t at,
                                uint16_t total)
{
    uint16_t body_len = (uint16_t)(total - at - 1u);
    uint16_t extra = (body_len < 128u) ? 0u
                     : ((body_len < 256u) ? 1u : 2u);
    if ((uint32_t)total + extra > apdu.cap) {
        return 0;
    }
    if (extra != 0u) {
        memmove(apdu.ptr + at + 1u + extra, apdu.ptr + at + 1u, body_len);
    }
    (void)axdr_len_encode(apdu.ptr + at, body_len);
    return (uint16_t)(total + extra);
}

int nd698_report_list_parse(nd_dl698_report_list_t *list, nd_span_t wire)
{
    const uint8_t *p;
    uint8_t i;
    if ((list == NULL) || (wire.ptr == NULL) || (wire.len < 1u)) {
        return -1;
    }
    list->count = wire.ptr[0];
    if ((list->count > ND_DL698_REPORT_LIST_MAX)
        || (wire.len < (uint16_t)(1u + (uint16_t)list->count * 4u))) {
        return -1;
    }
    p = wire.ptr + 1;
    for (i = 0; i < list->count; i++) {
        list->oad[i] = (uint32_t)p[0] | ((uint32_t)p[1] << 8)
                       | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
        p += 4;
    }
    return 0;
}

uint16_t nd698_report_list_encode(const nd_dl698_report_list_t *list,
                                  nd_mut_span_t wire)
{
    uint8_t *p;
    uint8_t i;
    uint16_t total;
    if ((list == NULL) || (wire.ptr == NULL)
        || (list->count > ND_DL698_REPORT_LIST_MAX)) {
        return 0;
    }
    total = (uint16_t)(1u + (uint16_t)list->count * 4u);
    if (wire.cap < total) {
        return 0;
    }
    wire.ptr[0] = list->count;
    p = wire.ptr + 1;
    for (i = 0; i < list->count; i++) {
        uint32_t v = list->oad[i];
        p[0] = (uint8_t)v;
        p[1] = (uint8_t)(v >> 8);
        p[2] = (uint8_t)(v >> 16);
        p[3] = (uint8_t)(v >> 24);
        p += 4;
    }
    return total;
}

static __attribute__((noinline)) int list_io(const nd698_engine_bind_t *bind,
                                             uint16_t channel,
                                             nd_dl698_report_storage_action_t action,
                                             uint8_t *buffer)
{
    const nd_dl698_report_port_t *port = bind->report_port;
    if ((port == NULL) || (port->storage == NULL)) {
        return -1;
    }
    return port->storage(bind->report_ctx, action, channel, buffer,
                         REPORT_LIST_BYTES);
}

static int read_list(const nd698_engine_bind_t *bind, uint16_t channel,
                     uint8_t *buffer, nd_dl698_report_list_t *list)
{
    if (list_io(bind, channel, ND_DL698_REPORT_STORAGE_READ, buffer) != 0) {
        return -1;
    }
    return nd698_report_list_parse(
        list, (nd_span_t){ buffer, REPORT_LIST_BYTES });
}
static inline __attribute__((always_inline)) int write_list(const nd698_engine_bind_t *bind, uint16_t channel,
                      uint8_t *buffer)
{
    return list_io(bind, channel, ND_DL698_REPORT_STORAGE_WRITE, buffer);
}

static int report_tail(nd_wire_w_t *w, nd_mut_span_t apdu, uint8_t prefixed)
{
    nd_w_bytes(w, zeros, 2);
    if (w->err != 0u) {
        return 0;
    }
    if (prefixed != 0u) {
        uint16_t total;
        apdu.ptr[0] = 0x10;
        apdu.ptr[1] = 0x00;
        total = put_body_length(apdu, 2, w->len);
        if (total == 0u) {
            return 0;
        }
        w->len = total;
    }
    return (int)w->len;
}

static inline __attribute__((always_inline)) void put_rcsd(nd_wire_w_t *w, const nd_dl698_report_source_t *src)
{
    uint8_t i;
    for (i = 0; i < src->rcsd_n; i++) {
        nd_w_u8(w, 0x00);
        nd_w_u32_be(w, src->rcsd[i + 1u]);
    }
}

int nd698_report_3011_body(const nd698_engine_bind_t *bind, uint8_t event_type,
                           uint8_t piid,
                           const nd_dl698_report_source_t *src,
                           nd_mut_span_t apdu)
{
    nd_dl698_record_req_t req;
    nd_dl698_record_rsp_t rsp;
    nd_wire_w_t w;
    uint16_t capacity;
    if ((bind == NULL) || (src == NULL) || (src->rcsd == NULL)
        || (src->rcsd_n > ND698_REQ_RCSD_MAX) || (apdu.ptr == NULL)
        || (bind->record_port == NULL) || (bind->record_port->read == NULL)) {
        return 0;
    }
    nd_w_init(&w, apdu);
    if (event_type != 0u) {
        nd_w_bytes(&w, zeros, 3);
    }
    nd_w_u32_be(&w, 0x88020001u | ((uint32_t)(piid & 0x3Fu) << 8));
    nd_w_u32_be(&w, REPORT_3011_FRAME_OAD);
    nd_w_u8(&w, src->rcsd_n);
    put_rcsd(&w, src);
    nd_w_u8(&w, 0x01);
    if (w.err != 0u) {
        return 0;
    }
    capacity = (uint16_t)(apdu.cap - w.len);
    if (capacity > REPORT_3011_CAPACITY) {
        capacity = REPORT_3011_CAPACITY;
    }
    req.oad = REPORT_3011_OAD;
    req.selector = REPORT_3011_SELECTOR;
    req.mode = 0;
    req.last_no = 1;
    req.start_mark = 0;
    req.end_mark = 0xffffffffu;
    req.interval = 0;
    req.interval_special = 0;
    req.rcsd = &src->rcsd[1];
    req.rcsd_n = src->rcsd_n;
    req.out = apdu.ptr + w.len;
    req.capacity = capacity;
    rsp = (nd_dl698_record_rsp_t){ 0, 0 };
    if (bind->record_port->read(bind->record_ctx, &req, &rsp) < 0) {
        return 0;
    }
    if ((uint32_t)w.len + rsp.length > apdu.cap) {
        return 0;
    }
    w.len = (uint16_t)(w.len + rsp.length);
    return report_tail(&w, apdu, (uint8_t)(event_type != 0u));
}

int nd698_report_normal_body(const nd698_engine_bind_t *bind, uint8_t piid,
                             const nd_dl698_report_source_t *src,
                             nd_mut_span_t apdu)
{
    nd_wire_w_t w;
    uint8_t num;
    uint8_t i;
    if ((bind == NULL) || (src == NULL) || (apdu.ptr == NULL)) {
        return 0;
    }
    num = (uint8_t)(src->include_3320 + src->include_2015);    if ((num == 0u) || (apdu.cap < 3u)) {
        return 0;
    }
    nd_w_init(&w, apdu);
    nd_w_bytes(&w, normal_head, 5);
    nd_w_u8(&w, (uint8_t)(piid & 0x3Fu));
    nd_w_u8(&w, num);
    if (src->include_3320 != 0u) {
        if ((src->item_count > 0u) && (src->items == NULL)) {
            return 0;
        }
        nd_w_bytes(&w, head_3320, sizeof(head_3320));
        nd_w_u8(&w, src->item_count);
        for (i = 0; i < src->item_count; i++) {
            nd_w_u8(&w, ND698_TYPE_OAD);
            nd_w_u32_be(&w, src->items[i]);
        }
    }
    if (src->include_2015 != 0u) {
        nd_w_bytes(&w, head_2015, sizeof(head_2015));
        nd_w_u32_be(&w, src->mask_2015);
    }
    return report_tail(&w, apdu, 1u);
}

int nd698_report_append_tail(nd_mut_span_t apdu, uint16_t *length,
                             uint8_t abnormal, const uint8_t random[12],
                             const uint8_t *mac)
{
    static const uint8_t abnormal_mac[4] = { 0xff, 0xff, 0xff, 0xff };
    nd_wire_w_t w;
    if ((apdu.ptr == NULL) || (length == NULL) || (random == NULL)
        || ((abnormal == 0u) && (mac == NULL))) {
        return -1;
    }
    nd_w_init(&w, apdu);
    w.len = *length;
    nd_w_u8(&w, 0x02);
    nd_w_u8(&w, 0x0c);
    nd_w_bytes(&w, random, 12);
    nd_w_u8(&w, 0x04);
    nd_w_bytes(&w, (abnormal != 0u) ? abnormal_mac : mac, 4);
    if (w.err != 0u) {
        return -1;
    }
    *length = w.len;
    return 0;
}

__attribute__((noinline)) int nd698_report_follow(const nd698_engine_bind_t *bind, uint8_t channel,
                        nd_mut_span_t out)
{
    nd_dl698_report_list_t list;
    nd_dl698_report_value_t value;
    uint8_t buffer[REPORT_LIST_BYTES];
    nd_wire_w_t w;
    const nd_dl698_report_port_t *port;
    int (*follow)(void *, nd_dl698_report_follow_action_t, uint16_t,
                  const nd_dl698_report_list_t *, nd_dl698_report_value_t *);
    void *ctx;
    uint8_t num = 0;
    uint8_t has_oad = 0;
    if ((bind == NULL) || (bind->report_port == NULL)) {
        return 0;
    }
    port = bind->report_port;
    follow = port->follow;
    ctx = bind->report_ctx;
    if ((follow == NULL) || (out.ptr == NULL)
        || ((bind->meter != NULL) && (nd_mb_get_valid(bind->meter) == 0))
        || (follow(ctx, ND_DL698_REPORT_CHANNEL_ENABLED, channel,
                   NULL, NULL) == 0)
        || (follow(ctx, ND_DL698_REPORT_FOLLOW_ENABLED, 0, NULL,
                   NULL) == 0)) {
        return 0;
    }
    value = (nd_dl698_report_value_t){ 0, 0, 0 };
    if ((read_list(bind, channel, buffer, &list) == 0)
        && (follow(ctx, ND_DL698_REPORT_LATEST_OAD, 0, &list,
                   &value) != 0)
        && (value.oad != 0u)) { num++; has_oad = 1u; }
    (void)follow(ctx, ND_DL698_REPORT_MASK_2015, channel, NULL, &value);
    if (value.mask != 0u) {
        num++;
    }
    if (num == 0u) {
        return 0;
    }
    nd_w_init(&w, out);
    nd_w_bytes(&w, follow_head, 2);
    nd_w_u8(&w, num);
    if (has_oad != 0u) {
        nd_w_bytes(&w, head_follow_oad, sizeof(head_follow_oad));
        nd_w_u32_be(&w, value.oad);
    }
    if (value.mask != 0u) {
        nd_w_bytes(&w, head_2015, sizeof(head_2015));
        nd_w_u32_be(&w, value.mask);
    }
    return (w.err != 0u) ? 0 : (int)w.len;
}

static inline __attribute__((always_inline)) void meter_values(const nd698_engine_bind_t *bind, uint8_t *piid,
                         uint8_t *abnormal, uint8_t random[12])
{
    *piid = 0;
    *abnormal = 0;
    memset(random, 0, 12);
    if (bind->meter == NULL) {
        return;
    }
    *piid = (uint8_t)nd_mb_get_report_piid(bind->meter);
    if (nd_mb_get_esam_chip_abnormal(bind->meter) == REPORT_STATUS_SET) {
        *abnormal = 1;
    }
    nd_mb_get_report_random_data(bind->meter, random, 12);
}

static int report_build_job(const nd698_engine_bind_t *bind,
                            const nd_dl698_report_job_t *job,
                            const nd_dl698_report_query_t *query,
                            nd_mut_span_t apdu)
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
    if (read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, list_buffer, &list)
        == 0) {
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
    } else if ((job->kind == ND_DL698_REPORT_3011_START)
               || (job->kind == ND_DL698_REPORT_3011_END)) {
        len = nd698_report_3011_body(bind,
                                     (uint8_t)(job->kind
                                               == ND_DL698_REPORT_3011_END),
                                     piid, &src, apdu);
    }
    if (len > 0) {
        uint16_t total = (uint16_t)len;
        if (job->kind != ND_DL698_REPORT_3011_START) {
            if ((abnormal == 0u) && (bind->esam_port != NULL)
                && (bind->esam_port->report_sign != NULL)) {
                nd_dl698_esam_sign_req_t req;
                nd_dl698_esam_sign_rsp_t rsp;
                /* 0x10 0x00 then the A-XDR length form; the inner APDU
                 * starts after both and must be what the ESAM signs. */
                uint8_t first_len = apdu.ptr[2];
                uint16_t form = (first_len & 0x80u) != 0u
                                    ? (uint16_t)(first_len & 0x7Fu) + 1u
                                    : 1u;
                uint16_t inner = (uint16_t)(2u + form);
                if (inner < total) {
                    req.data = apdu.ptr + inner;
                    req.data_len = (uint16_t)(total - inner);
                    req.mac_out = mac;
                    req.mac_capacity = (uint16_t)sizeof(mac);
                    rsp = (nd_dl698_esam_sign_rsp_t){ 0, 0 };
                    (void)bind->esam_port->report_sign(bind->esam_ctx, &req,
                                                       &rsp);
                }
            }
            if (nd698_report_append_tail(apdu, &total, abnormal, random, mac)
                != 0) {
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

int nd698_report_poll(const nd698_engine_bind_t *bind, uint32_t now_seconds,
                      nd_mut_span_t out)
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
    if ((port->next == NULL) || (port->source == NULL)
        || (port->commit == NULL)) {
        return -1;
    }
    query = (nd_dl698_report_query_t){ 1, 0 };
    status = port->next(bind->report_ctx, &query, &job);
    if (status < 0) {
        return -1;
    }
    if (status == 0) {
        return 0;
    }
    len = report_build_job(bind, &job, &query, out);
    if ((len <= 0) && (bind->meter != NULL)
        && (nd_mb_get_power_state(bind->meter) == REPORT_POWER_ON)
        && (job.kind != ND_DL698_REPORT_NORMAL)) {
        query.skip_3011_start = 1;
        status = port->next(bind->report_ctx, &query, &job);
        len = ((status > 0) && (job.kind == ND_DL698_REPORT_NORMAL))
                  ? report_build_job(bind, &job, &query, out)
                  : 0;
    }
    return (len > 0) ? len : 0;
}

static int report_save_list(const nd698_engine_bind_t *bind,
                            nd_dl698_report_list_t *list, uint8_t *buffer)
{
    return (nd698_report_list_encode(list,
                                     (nd_mut_span_t){ buffer,
                                                      REPORT_LIST_BYTES,
                                                      0 }) != 0u)
           && (write_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer) == 0);
}

__attribute__((noinline)) nd698_result_t nd698_report_response(const nd698_engine_bind_t *bind,
                                     const nd698_request_t *request)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    const nd_dl698_report_port_t *port;
    nd_dl698_report_list_t list;
    uint8_t buffer[REPORT_LIST_BYTES];
    const nd_dl698_report_list_t *list_ptr = NULL;
    uint8_t count;
    uint8_t i;
    if ((bind == NULL) || (bind->report_port == NULL) || (request == NULL)) {
        return result;
    }
    port = bind->report_port;
    if ((ND698_SA_TYPE(request->header.sa) == ND698_SA_GENERAL)
        || (request->channel != ND698_CHL_PLC)) {
        result.status = ND698_STATUS_SILENT;
        result.dar = 0;
        return result;
    }
    if ((request->oads.ptr == NULL) || (request->oads.len < 1u)) {
        return result;
    }
    count = request->oads.ptr[0];
    if (request->oads.len < (uint16_t)(1u + (uint16_t)count * 4u)) {
        return result;
    }
    {
        const uint8_t *p = request->oads.ptr + 1u;
        for (i = 0; i < count; i++) {
            uint32_t oad = nd698_read_u32_be(p);
            p += 4;
            if (oad == REPORT_2015_OAD) {
                if ((port->state == NULL)
                    || (port->state(bind->report_ctx,
                                    ND_DL698_REPORT_STATE_CONFIRM_2015, 0,
                                    NULL) == 0)) {
                    result.status = ND698_STATUS_SILENT;
                    result.dar = 0;
                    return result;
                }
            } else if ((oad == REPORT_3320_ACTIVE_A)
                       || (oad == REPORT_3320_ACTIVE_B)) {
                if ((read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer,
                               &list) == 0)
                    && (port->list != NULL)
                    && (port->list(bind->report_ctx,
                                   ND_DL698_REPORT_LIST_ACTIVE_CONFIRM, 0, 0,
                                   0, &list) != 0)) {
                    (void)report_save_list(bind, &list, buffer);
                }
            } else if (oad == REPORT_3011_FRAME_OAD) {
                uint32_t frame_oad = oad & 0xffffff00u;
                if ((port->list != NULL)
                    && (read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer,
                                  &list) == 0)
                    && ((port->list(bind->report_ctx,
                                    ND_DL698_REPORT_LIST_REMOVE, 0,
                                    frame_oad, 1, &list) == 0)
                        || report_save_list(bind, &list, buffer))) {
                    (void)port->list(bind->report_ctx,
                                     ND_DL698_REPORT_LIST_CONFIRM_DONE,
                                     ND_DL698_REPORT_CHANNEL_PLC, frame_oad, 0,
                                     NULL);
                }
            }
        }
    }
    if (port->state != NULL) {
        if (read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list) == 0) {
            list_ptr = &list;
        }
        (void)port->state(bind->report_ctx,
                          ND_DL698_REPORT_STATE_EVENT_OUT, 0, list_ptr);
    }
    result.status = ND698_STATUS_SILENT;
    result.dar = 0;
    return result;
}
