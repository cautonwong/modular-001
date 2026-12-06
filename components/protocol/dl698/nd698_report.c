#include "components/protocol/dl698/nd698_report.h"

#include <string.h>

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

static int put(nd_mut_span_t *out, uint16_t *at, const uint8_t *src,
               uint16_t len)
{
    if ((uint32_t)*at + len > out->cap) {
        return -1;
    }
    memcpy(out->ptr + *at, src, len);
    *at = (uint16_t)(*at + len);
    return 0;
}

static int put_byte(nd_mut_span_t *out, uint16_t *at, uint8_t value)
{
    return put(out, at, &value, 1);
}

static int put_u32_be(nd_mut_span_t *out, uint16_t *at, uint32_t value)
{
    uint8_t bytes[4];

    bytes[0] = (uint8_t)(value >> 24);
    bytes[1] = (uint8_t)(value >> 16);
    bytes[2] = (uint8_t)(value >> 8);
    bytes[3] = (uint8_t)value;
    return put(out, at, bytes, 4);
}

static uint32_t read_u32_msb(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
           | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

int nd698_report_list_parse(nd_dl698_report_list_t *list, nd_span_t wire)
{
    if ((list == NULL) || (wire.ptr == NULL) || (wire.len < 1u)
        || (wire.ptr[0] > ND_DL698_REPORT_LIST_MAX)
        || (wire.len < (uint16_t)(1u + (uint16_t)wire.ptr[0] * 4u))) {
        return -1;
    }
    list->count = wire.ptr[0];
    for (uint8_t i = 0; i < list->count; i++) {
        const uint8_t *p = wire.ptr + 1u + (uint16_t)i * 4u;

        list->oad[i] = (uint32_t)p[0] | ((uint32_t)p[1] << 8)
                       | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }
    return 0;
}

uint16_t nd698_report_list_encode(const nd_dl698_report_list_t *list,
                                  nd_mut_span_t wire)
{
    uint16_t needed;

    if ((list == NULL) || (wire.ptr == NULL)
        || (list->count > ND_DL698_REPORT_LIST_MAX)) {
        return 0;
    }
    needed = (uint16_t)(1u + (uint16_t)list->count * 4u);
    if (wire.cap < needed) {
        return 0;
    }
    wire.ptr[0] = list->count;
    for (uint8_t i = 0; i < list->count; i++) {
        uint8_t *p = wire.ptr + 1u + (uint16_t)i * 4u;
        uint32_t oad = list->oad[i];

        p[0] = (uint8_t)oad;
        p[1] = (uint8_t)(oad >> 8);
        p[2] = (uint8_t)(oad >> 16);
        p[3] = (uint8_t)(oad >> 24);
    }
    return needed;
}

static int read_list(const nd698_engine_bind_t *bind, uint16_t channel,
                     uint8_t *buffer, nd_dl698_report_list_t *list)
{
    if ((bind->report_port == NULL) || (bind->report_port->storage == NULL)
        || (bind->report_port->storage(bind->report_ctx,
                                       ND_DL698_REPORT_STORAGE_READ, channel,
                                       buffer, REPORT_LIST_BYTES) != 0)) {
        return -1;
    }
    return nd698_report_list_parse(
        list, (nd_span_t){ buffer, REPORT_LIST_BYTES });
}

static int write_list(const nd698_engine_bind_t *bind, uint16_t channel,
                      uint8_t *buffer)
{
    if ((bind->report_port == NULL) || (bind->report_port->storage == NULL)) {
        return -1;
    }
    return bind->report_port->storage(bind->report_ctx,
                                      ND_DL698_REPORT_STORAGE_WRITE, channel,
                                      buffer, REPORT_LIST_BYTES);
}

static void report_event_out(const nd698_engine_bind_t *bind)
{
    nd_dl698_report_list_t list;
    uint8_t buffer[REPORT_LIST_BYTES];
    const nd_dl698_report_list_t *list_ptr = NULL;

    if ((bind->report_port == NULL) || (bind->report_port->state == NULL)) {
        return;
    }
    if (read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list) == 0) {
        list_ptr = &list;
    }
    (void)bind->report_port->state(bind->report_ctx,
                                   ND_DL698_REPORT_STATE_EVENT_OUT, 0,
                                   list_ptr);
}

static int put_rcsd(nd_mut_span_t *apdu, uint16_t *at,
                    const nd_dl698_report_source_t *src)
{
    for (uint8_t i = 0; i < src->rcsd_n; i++) {
        if ((put_byte(apdu, at, 0x00) != 0)
            || (put_u32_be(apdu, at, src->rcsd[i + 1u]) != 0)) {
            return -1;
        }
    }
    return 0;
}

int nd698_report_3011_body(const nd698_engine_bind_t *bind, uint8_t event_type,
                           uint8_t piid,
                           const nd_dl698_report_source_t *src,
                           nd_mut_span_t apdu)
{
    nd_dl698_record_req_t req;
    nd_dl698_record_rsp_t rsp;
    uint8_t head[9] = {
        0x88, 0x02, (uint8_t)(piid & 0x3Fu), 0x01, 0x00, 0x00, 0x00, 0x00, 0
    };
    uint16_t at = 0;
    uint16_t start;
    uint16_t capacity;

    if ((bind == NULL) || (src == NULL) || (src->rcsd == NULL)
        || (src->rcsd_n > ND698_REQ_RCSD_MAX) || (apdu.ptr == NULL)
        || (bind->record_port == NULL) || (bind->record_port->read == NULL)) {
        return 0;
    }
    if (event_type != 0u) {
        if (put(&apdu, &at, (const uint8_t[]){ 0x00, 0x00, 0x00 }, 3) != 0) {
            return 0;
        }
    }
    start = at;
    head[4] = (uint8_t)(REPORT_3011_FRAME_OAD >> 24);
    head[5] = (uint8_t)(REPORT_3011_FRAME_OAD >> 16);
    head[6] = (uint8_t)(REPORT_3011_FRAME_OAD >> 8);
    head[7] = (uint8_t)REPORT_3011_FRAME_OAD;
    head[8] = src->rcsd_n;
    if ((put(&apdu, &at, head, sizeof(head)) != 0)
        || (put_rcsd(&apdu, &at, src) != 0)
        || (put_byte(&apdu, &at, 0x01) != 0)) {
        return 0;
    }

    capacity = (uint16_t)(apdu.cap - at);
    if (capacity > REPORT_3011_CAPACITY) {
        capacity = REPORT_3011_CAPACITY;
    }
    memset(&req, 0, sizeof(req));
    req.oad = REPORT_3011_OAD;
    req.selector = REPORT_3011_SELECTOR;
    req.last_no = 1;
    req.end_mark = 0xffffffffu;
    req.rcsd = &src->rcsd[1];
    req.rcsd_n = src->rcsd_n;
    req.out = apdu.ptr + at;
    req.capacity = capacity;
    rsp.length = 0;
    rsp.dar = 0;
    if (bind->record_port->read(bind->record_ctx, &req, &rsp) < 0) {
        return 0;
    }
    if ((uint32_t)at + rsp.length > apdu.cap) {
        return 0;
    }
    at = (uint16_t)(at + rsp.length);
    if (put(&apdu, &at, (const uint8_t[]){ 0x00, 0x00 }, 2) != 0) {
        return 0;
    }
    if (event_type != 0u) {
        apdu.ptr[0] = 0x10;
        apdu.ptr[1] = 0x00;
        apdu.ptr[2] = (uint8_t)(at - start);
    }
    return (int)at;
}

int nd698_report_normal_body(const nd698_engine_bind_t *bind, uint8_t piid,
                             const nd_dl698_report_source_t *src,
                             nd_mut_span_t apdu)
{
    uint8_t head[4] = { 0x88, 0x01, (uint8_t)(piid & 0x3Fu), 0 };
    uint16_t at = 0;
    uint16_t start;
    uint8_t num;

    if ((bind == NULL) || (src == NULL) || (apdu.ptr == NULL)) {
        return 0;
    }
    num = (uint8_t)(src->include_3320 + src->include_2015);
    if ((num == 0u) || (apdu.cap < 3u)) {
        return 0;
    }
    if (put(&apdu, &at, (const uint8_t[]){ 0x10, 0x00, 0x00 }, 3) != 0) {
        return 0;
    }
    start = at;
    head[3] = num;
    if (put(&apdu, &at, head, sizeof(head)) != 0) {
        return 0;
    }
    if (src->include_3320 != 0u) {
        if (((src->item_count > 0u) && (src->items == NULL))
            || (put(&apdu, &at, head_3320, sizeof(head_3320)) != 0)
            || (put_byte(&apdu, &at, src->item_count) != 0)) {
            return 0;
        }
        for (uint8_t i = 0; i < src->item_count; i++) {
            if ((put_byte(&apdu, &at, ND698_TYPE_OAD) != 0)
                || (put_u32_be(&apdu, &at, src->items[i]) != 0)) {
                return 0;
            }
        }
    }
    if (src->include_2015 != 0u) {
        if ((put(&apdu, &at, head_2015, sizeof(head_2015)) != 0)
            || (put_u32_be(&apdu, &at, src->mask_2015) != 0)) {
            return 0;
        }
    }
    if (put(&apdu, &at, (const uint8_t[]){ 0x00, 0x00 }, 2) != 0) {
        return 0;
    }
    apdu.ptr[2] = (uint8_t)(at - start);
    return (int)at;
}

int nd698_report_append_tail(nd_mut_span_t apdu, uint16_t *length,
                             uint8_t abnormal, const uint8_t random[12],
                             const uint8_t *mac)
{
    uint8_t tail[19] = { 0x02, 0x0c };

    if ((apdu.ptr == NULL) || (length == NULL) || (random == NULL)
        || ((abnormal == 0u) && (mac == NULL))) {
        return -1;
    }
    memcpy(tail + 2, random, 12);
    tail[14] = 0x04;
    for (uint8_t i = 0; i < 4u; i++) {
        tail[15 + i] = (abnormal != 0u) ? 0xffu : mac[i];
    }
    if ((uint32_t)*length + sizeof(tail) > apdu.cap) {
        return -1;
    }
    memcpy(apdu.ptr + *length, tail, sizeof(tail));
    *length = (uint16_t)(*length + sizeof(tail));
    return 0;
}

int nd698_report_follow(const nd698_engine_bind_t *bind, uint8_t channel,
                        nd_mut_span_t out)
{
    nd_dl698_report_list_t list;
    nd_dl698_report_value_t value;
    uint8_t buffer[REPORT_LIST_BYTES];
    uint16_t at = 0;
    uint8_t num = 0;
    uint8_t flag = 0;

    if ((bind == NULL) || (bind->report_port == NULL)
        || (bind->report_port->follow == NULL) || (out.ptr == NULL)
        || ((bind->meter != NULL) && (nd_mb_get_valid(bind->meter) == 0))
        || (bind->report_port->follow(bind->report_ctx,
                                      ND_DL698_REPORT_CHANNEL_ENABLED, channel,
                                      NULL, NULL) == 0)
        || (bind->report_port->follow(bind->report_ctx,
                                      ND_DL698_REPORT_FOLLOW_ENABLED, 0, NULL,
                                      NULL) == 0)) {
        return 0;
    }
    memset(&value, 0, sizeof(value));
    if ((read_list(bind, channel, buffer, &list) == 0)
        && (bind->report_port->follow(bind->report_ctx,
                                      ND_DL698_REPORT_LATEST_OAD, 0, &list,
                                      &value) != 0)
        && (value.oad != 0u)) {
        num++;
        flag |= 0x01u;
    }
    (void)bind->report_port->follow(bind->report_ctx,
                                    ND_DL698_REPORT_MASK_2015, channel, NULL,
                                    &value);
    if (value.mask != 0u) {
        num++;
        flag |= 0x02u;
    }
    if (num == 0u) {
        return 0;
    }
    if ((put(&out, &at, (const uint8_t[]){ 0x01, 0x01, 0 }, 3) != 0)) {
        return 0;
    }
    out.ptr[2] = num;
    if (((flag & 0x01u) != 0u)
        && ((put(&out, &at, head_follow_oad, sizeof(head_follow_oad)) != 0)
            || (put_u32_be(&out, &at, value.oad) != 0))) {
        return 0;
    }
    if (((flag & 0x02u) != 0u)
        && ((put(&out, &at, head_2015, sizeof(head_2015)) != 0)
            || (put_u32_be(&out, &at, value.mask) != 0))) {
        return 0;
    }
    return (int)at;
}

static void meter_values(const nd698_engine_bind_t *bind, uint8_t *piid,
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
    uint8_t list_buffer[REPORT_LIST_BYTES];
    uint32_t *source_values = (uint32_t *)bind->scratch.ptr;
    const nd_dl698_report_list_t *list_ptr = NULL;
    uint8_t random[12];
    uint8_t mac[4] = { 0 };
    uint8_t abnormal;
    uint8_t piid;
    int len;

    if (read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, list_buffer, &list)
        == 0) {
        list_ptr = &list;
    }
    if ((source_values == NULL)
        || (bind->scratch.cap
            < ND_DL698_REPORT_LIST_MAX * sizeof(uint32_t))) {
        (void)port->commit(bind->report_ctx, job, query, 0);
        return 0;
    }
    memset(&src, 0, sizeof(src));
    src.items = source_values;
    src.rcsd = source_values;
    src.items_capacity = ND_DL698_REPORT_LIST_MAX;
    src.rcsd_capacity = (uint8_t)(ND_DL698_REPORT_MAX_RCSD + 1u);
    if (port->source(bind->report_ctx, job, query, list_ptr, &src) <= 0) {
        (void)port->commit(bind->report_ctx, job, query, 0);
        return 0;
    }
    meter_values(bind, &piid, &abnormal, random);
    switch (job->kind) {
    case ND_DL698_REPORT_NORMAL:
        len = nd698_report_normal_body(bind, piid, &src, apdu);
        break;
    case ND_DL698_REPORT_3011_START:
        len = nd698_report_3011_body(bind, 0, piid, &src, apdu);
        break;
    case ND_DL698_REPORT_3011_END:
        len = nd698_report_3011_body(bind, 1, piid, &src, apdu);
        break;
    default:
        len = 0;
        break;
    }
    if (len > 0) {
        uint16_t total = (uint16_t)len;

        if (job->kind != ND_DL698_REPORT_3011_START) {
            if ((abnormal == 0u) && (bind->esam_port != NULL)
                && (bind->esam_port->report_sign != NULL)) {
                nd_dl698_esam_sign_req_t req;
                nd_dl698_esam_sign_rsp_t rsp;

                req.data = apdu.ptr + 3u;
                req.data_len = (uint16_t)(total - 3u);
                req.mac_out = mac;
                req.mac_capacity = (uint16_t)sizeof(mac);
                memset(&rsp, 0, sizeof(rsp));
                (void)bind->esam_port->report_sign(bind->esam_ctx, &req,
                                                   &rsp);
            }
            if (nd698_report_append_tail(apdu, &total, abnormal, random, mac)
                != 0) {
                len = 0;
            } else {
                len = (int)total;
            }
        }
    }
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
    query.get_data = 1;
    query.skip_3011_start = 0;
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

static int report_active_confirm(const nd698_engine_bind_t *bind)
{
    nd_dl698_report_list_t list;
    uint8_t buffer[REPORT_LIST_BYTES];

    if ((read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list) != 0)
        || (bind->report_port->list == NULL)
        || (bind->report_port->list(bind->report_ctx,
                                    ND_DL698_REPORT_LIST_ACTIVE_CONFIRM, 0, 0,
                                    0, &list) == 0)
        || (nd698_report_list_encode(&list,
                                     (nd_mut_span_t){ buffer,
                                                      REPORT_LIST_BYTES,
                                                      0 }) == 0u)) {
        return 0;
    }
    return write_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer) == 0;
}

static int report_confirm_3011(const nd698_engine_bind_t *bind, uint32_t oad)
{
    nd_dl698_report_list_t list;
    uint8_t buffer[REPORT_LIST_BYTES];

    if ((bind->report_port->list == NULL)
        || (read_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list)
            != 0)) {
        return 0;
    }
    if (bind->report_port->list(bind->report_ctx,
                                ND_DL698_REPORT_LIST_REMOVE, 0, oad, 1,
                                &list) != 0) {
        if ((nd698_report_list_encode(&list,
                                      (nd_mut_span_t){ buffer,
                                                       REPORT_LIST_BYTES,
                                                       0 }) == 0u)
            || (write_list(bind, ND_DL698_REPORT_CHANNEL_PLC, buffer) != 0)) {
            return 0;
        }
    }
    (void)bind->report_port->list(bind->report_ctx,
                                  ND_DL698_REPORT_LIST_CONFIRM_DONE,
                                  ND_DL698_REPORT_CHANNEL_PLC, oad, 0, NULL);
    report_event_out(bind);
    return 1;
}

nd698_result_t nd698_report_response(const nd698_engine_bind_t *bind,
                                     const nd698_request_t *request)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    uint8_t count;

    if ((bind == NULL) || (bind->report_port == NULL) || (request == NULL)) {
        return result;
    }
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
    for (uint8_t i = 0; i < count; i++) {
        uint32_t oad = read_u32_msb(request->oads.ptr + 1u
                                    + (uint16_t)i * 4u);

        switch (oad) {
        case REPORT_3320_ACTIVE_A:
        case REPORT_3320_ACTIVE_B:
            (void)report_active_confirm(bind);
            break;
        case REPORT_3011_FRAME_OAD:
            (void)report_confirm_3011(bind, oad & 0xffffff00u);
            break;
        case REPORT_2015_OAD:
            if ((bind->report_port->state == NULL)
                || (bind->report_port->state(
                        bind->report_ctx,
                        ND_DL698_REPORT_STATE_CONFIRM_2015, 0, NULL) == 0)) {
                result.status = ND698_STATUS_SILENT;
                result.dar = 0;
                return result;
            }
            break;
        default:
            break;
        }
    }
    report_event_out(bind);
    result.status = ND698_STATUS_SILENT;
    result.dar = 0;
    return result;
}
