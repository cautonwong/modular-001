#include "components/protocol/dl698/nd698_engine.h"
#include <stddef.h>
#include <string.h>
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_esam.h"
#include "components/protocol/dl698/nd698_link_seams.h"
#include "components/protocol/dl698/nd698_frame.h"
#include "components/protocol/dl698/nd698_object.h"
#include "components/protocol/dl698/nd698_record.h"
#include "components/protocol/dl698/nd698_report.h"
#include "components/protocol/dl698/nd698_request.h"
#include "components/protocol/dl698/nd698_security.h"
#include "components/protocol/dl698/nd698_segment.h"
#include "components/protocol/dl698/nd698_session.h"
#include "domains/common/secure_wipe.h"
/* Single-owner lease on the shared work area. A non-IDLE lease means this
 * link owns work->apdu and work->response; every path that takes work either
 * finishes the transaction, aborts it, or times out. */
typedef enum {
    ND698_LEASE_IDLE = 0,
    ND698_LEASE_RX_SEG,
    ND698_LEASE_RX_SEG_CONFIRM,
    ND698_LEASE_RSP_SINGLE,
    ND698_LEASE_TX_SEG_READY,
    ND698_LEASE_TX_SEG_WAIT
} nd698_lease_t;

/* A stalled segmented transfer holds the work area no longer than this. */
enum {
    ND698_WORK_LEASE_SECONDS = 30u
};

/* Per-link session and framing state. The request and response bytes live in
 * the caller-owned shared nd698_apdu_work_t, so three links cost one work
 * area instead of three full engine buffers. */
typedef struct {
    uint16_t payload_len;
    uint16_t apdu_len;
    uint16_t response_len;
    uint16_t tx_len;
    uint16_t tx_offset;
    uint16_t tx_segment_no;
    nd698_lease_t lease;
    uint8_t response_ctrl;
    uint8_t tx_phase;
#ifndef __arm__
    uint8_t effect_count;
#endif
    uint8_t rx_frame_ok;
    uint8_t last_ca;
    nd698_engine_bind_t bind;
    uint32_t work_since;
    uint32_t now;
#ifndef __arm__
    uint32_t dropped;
#endif
    uint8_t *apdu;
    nd698_rx_frame_t rx;
    nd698_segment_rx_t segment;
    nd698_session_t session;
    nd698_request_t request;
    nd698_esam_fields_t esam_fields;
#ifndef __arm__
    nd698_effect_t effects[8];
#endif
} nd698_engine_t;

_Static_assert(sizeof(nd698_engine_t) <= ND698_ENGINE_STORAGE_MAX,
               "engine storage stays within the declared bound");
_Static_assert(sizeof(((nd698_engine_t *)0)->rx.addr)
                   == sizeof(((nd698_request_t *)0)->header.addr),
               "rx address buffer matches the request header");

/* One link owns the work area for a whole transaction, including a segmented
 * transfer that outlives one poll pass. Another link's completed frame is
 * dropped instead of overwriting the owner's bytes. */
static int lease_enter(nd698_engine_t *engine, nd698_lease_t next)
{
    nd698_apdu_work_t *work = engine->bind.work;
    if (next == ND698_LEASE_IDLE) {
        if ((work != NULL) && (work->owner == engine)) {
            work->owner = NULL;
        }
        engine->lease = ND698_LEASE_IDLE;
        return 1;
    }
    if ((work == NULL) || (work->apdu == NULL) || (work->response == NULL)
        || ((work->owner != NULL) && (work->owner != engine))) {
        return 0;
    }
    work->owner = engine;
    engine->apdu = work->apdu;
    engine->work_since = engine->now;
    engine->lease = next;
    return 1;
}

/* A response is ready to take exactly in these three states. */
static int lease_has_response(const nd698_engine_t *engine)
{
    return (uint8_t)(engine->lease - ND698_LEASE_RX_SEG_CONFIRM)
           <= (uint8_t)(ND698_LEASE_TX_SEG_READY
                        - ND698_LEASE_RX_SEG_CONFIRM);
}

static void sink_begin(nd698_engine_t *engine, nd698_effect_sink_t *sink)
{
#ifdef __arm__
    sink->meter = engine->bind.meter;
    sink->status = 0;
#else
    sink->items = engine->effects;
    sink->capacity = 8;
    sink->count = engine->effect_count;
    sink->dropped = &engine->dropped;
#endif
}

size_t nd698_engine_size(void)
{
    return sizeof(nd698_engine_t);
}

void nd698_engine_init(void *storage, size_t size,
                       const nd698_engine_bind_t *bind)
{
    nd698_engine_t *engine = storage;
    if ((engine == NULL) || (size < sizeof(*engine)) || (bind == NULL)) {
        return;
    }
    memset(engine, 0, sizeof(*engine));
    memcpy(&engine->bind, bind, sizeof(*bind));
    engine->session.cfg = nd698_session_default_config(engine->bind.channel);
}

static void reset_frame(nd698_engine_t *engine)
{
    nd698_frame_rx_reset(&engine->rx);
    engine->payload_len = 0;
}

static uint16_t tx_max_len(const nd698_engine_t *engine)
{
    uint16_t max_len = engine->session.cfg.send_frm_size;
    return (max_len == 0u) ? 0x200u : max_len;
}

static void tx_reset(nd698_engine_t *engine)
{
    engine->tx_len = 0;
    engine->tx_offset = 0;
    engine->tx_phase = (uint8_t)ND698_TX_SINGLE;
    engine->tx_segment_no = 0;
}

/* Drop the whole transaction: segment reassembly, staged TX and ownership. */
static void lease_abort(nd698_engine_t *engine)
{
    tx_reset(engine);
    nd698_segment_rx_init(&engine->segment);
    engine->response_len = 0;
    engine->apdu_len = 0;
    (void)lease_enter(engine, ND698_LEASE_IDLE);
}

/* Responses carry DIR|PRM|FC=3. A response above the negotiated send size
 * stages the whole APDU and hands out one segment per confirmation. */
static void queue_response(nd698_engine_t *engine)
{
    engine->response_ctrl =
        (uint8_t)((engine->rx.ctrl & (uint8_t)~0x20u) | 0x80u);
    if (engine->response_len > tx_max_len(engine)) {
        engine->tx_len = engine->response_len;
        engine->tx_offset = 0;
        engine->tx_phase = (uint8_t)ND698_TX_SINGLE;
        engine->tx_segment_no = 0;
        (void)lease_enter(engine, ND698_LEASE_TX_SEG_READY);
    } else {
        (void)lease_enter(engine, ND698_LEASE_RSP_SINGLE);
    }
}

static void append_tail(nd698_engine_t *engine, uint16_t *len, uint8_t service,
                        const nd698_request_t *request)
{
    nd698_apdu_work_t *work = engine->bind.work;
    int follow_len;
    if ((service == ND698_SVC_SECURITY_RESPONSE)
        || (service == ND698_SVC_ERROR_RESPONSE)) {
        return;
    }
    follow_len = nd698_report_follow(
        &engine->bind, engine->bind.channel,
        (nd_mut_span_t){ work->response + *len,
                         (uint16_t)(work->response_cap - *len), 0 });
    if (follow_len <= 0) {
        if (*len < work->response_cap) {
            work->response[(*len)++] = 0x00;
        }
    } else {
        *len = (uint16_t)(*len + follow_len);
    }
    if ((request->header.time_tag_valid >= 1u)
        && ((uint32_t)*len + 11u < work->response_cap)) {
        memcpy(work->response + *len, request->time_tag.ptr, 11);
        *len = (uint16_t)(*len + 11);
    } else if (*len < work->response_cap) {
        work->response[(*len)++] = 0x00;
    }
}

/* Fixed 4-byte SECURITY-Response error answer. */
__attribute__((noinline))
static void error_out(nd698_engine_t *engine, uint8_t dar)
{
    uint8_t *resp = engine->bind.work->response;
    resp[0] = ND698_SVC_SECURITY_RESPONSE;
    resp[1] = 0x02u;
    resp[2] = dar;
    resp[3] = 0x00;
    engine->response_len = 4;
    queue_response(engine);
}

/* Wrap the inner response in the security service header. Returns 1 on
 * success, 0 when the legacy adapter sends DAR_OTHERS_ERROR instead. */
static int security_wrap(nd698_engine_t *engine, uint16_t *len,
                         const nd698_esam_fields_t *fields)
{
    nd698_apdu_work_t *work = engine->bind.work;
    nd_mut_span_t apdu = { work->response, work->response_cap, *len };
    uint16_t protected_len = 0;
    uint16_t header_len;
    int total;
    if ((fields->raw_security_choice != 0u)
        && (fields->raw_security_choice != 1u)) {
        return 0;
    }
#if defined(__arm__)
    {
        nd_span_t rn = { engine->session.rn, engine->session.rn_len };
        total = nd698_arm_esam_encode(&apdu, fields, &rn, &protected_len);
    }
#else
    total = nd698_esam_encode(engine->bind.esam_port, engine->bind.esam_ctx,
                              apdu, fields,
                              (nd_span_t){ engine->session.rn,
                                           engine->session.rn_len },
                              engine->bind.scratch.ptr,
                              engine->bind.scratch.cap, &protected_len);
#endif
    if (total < 0) {
        return 0;
    }
    header_len = (uint16_t)(2u + axdr_len_encode(NULL, protected_len));
    if ((uint32_t)header_len + (uint32_t)total > work->response_cap) {
        return 0;
    }
    memmove(work->response + header_len, work->response, (size_t)total);
    work->response[0] = ND698_SVC_SECURITY_RESPONSE;
    work->response[1] = fields->raw_security_choice;
    (void)axdr_len_encode(work->response + 2, protected_len);
    *len = (uint16_t)(header_len + (uint16_t)total);
    return 1;
}

static void wrap_and_queue(nd698_engine_t *engine, uint8_t security_wrapped,
                           const nd698_esam_fields_t *fields)
{
    if ((security_wrapped != 0u)
        && (security_wrap(engine, &engine->response_len, fields) == 0)) {
        error_out(engine, DAR_OTHERS_ERROR);
        return;
    }
    queue_response(engine);
}

/* An error raised while handling a secured request is still protected. */
static void inner_error(nd698_engine_t *engine, uint8_t dar,
                        uint8_t security_wrapped,
                        const nd698_esam_fields_t *fields)
{
    uint8_t *resp = engine->bind.work->response;
    resp[0] = ND698_SVC_ERROR_RESPONSE;
    resp[1] = engine->request.piid;
    resp[2] = dar;
    engine->response_len = 3;
    wrap_and_queue(engine, security_wrapped, fields);
}

static void finish_reply(nd698_engine_t *engine, uint8_t service,
                         uint8_t security_wrapped,
                         const nd698_esam_fields_t *fields)
{
    append_tail(engine, &engine->response_len, service, &engine->request);
    wrap_and_queue(engine, security_wrapped, fields);
}

__attribute__((noinline))
static void handle_inner(nd698_engine_t *engine, uint16_t offset,
                         uint8_t security_wrapped,
                         const nd698_esam_fields_t *esam_fields)
{
    nd698_apdu_work_t *work = engine->bind.work;
    uint8_t *resp = work->response;
    nd698_request_t *request = &engine->request;
    nd_mut_span_t out;
    uint16_t body_len = 0;
    uint16_t prefix = 3;
    nd698_result_t result;
    uint8_t access;
    uint8_t no_reply = 0, zero_service = 0;
    uint8_t service = request->service;
    uint8_t is_get = (uint8_t)(service == ND698_SVC_GET_REQUEST);
    uint8_t choice;
    uint8_t is_list;
    uint8_t fail_dar;

    if ((service == ND698_SVC_CONNECT_REQUEST)
        || (service == ND698_SVC_RELEASE_REQUEST)) {
        nd698_effect_sink_t sink;
        int rc;
        if ((offset >= engine->apdu_len)
            || (engine->apdu_len - offset < 2)) {
            fail_dar = DAR_OTHERS_ERROR;
            goto fail;
        }
        request->piid = work->apdu[offset];
        request->header.time_tag_valid = 0;
        request->time_tag = (nd_span_t){ work->apdu + offset + 1u, 0 };
        sink_begin(engine, &sink);
        out = (nd_mut_span_t){ resp + 2,
                               (uint16_t)(work->response_cap - 2), 0 };
        if (service == ND698_SVC_CONNECT_REQUEST) {
            rc = nd698_session_connect(
                &engine->session, &engine->bind, request->client_index,
                request->channel, request->header.ca,
                (uint8_t)((request->header.sa >> 6) & 3u), engine->now,
                (nd_span_t){ work->apdu + offset + 1u,
                             (uint16_t)(engine->apdu_len - offset - 1u) },
                out, &body_len, &sink);
        } else {
            rc = nd698_session_release(&engine->session, &engine->bind,
                                       request->client_index,
                                       request->channel, out, &body_len,
                                       &sink);
        }
        if (rc < 0) {
            fail_dar = DAR_OTHERS_ERROR;
            goto fail;
        }
#ifndef __arm__
        engine->effect_count = sink.count;
#endif
        resp[0] = (uint8_t)(service | 0x80u);
        resp[1] = request->piid;
        engine->response_len = (uint16_t)(2 + body_len);
        goto reply;
    }
    if (nd698_request_parse((nd_span_t){ work->apdu, engine->apdu_len },
                            offset, engine->now, request) != 0) {
        if (service == ND698_SVC_REPORT_RESPONSE) {
            return;
        }
        fail_dar = DAR_HARDWARE_INVALID;
        goto fail;
    }
    if (service == ND698_SVC_REPORT_RESPONSE) {
        (void)nd698_report_response(&engine->bind, request);
        return;
    }
    choice = request->choice;
    is_list = (uint8_t)((is_get != 0u)
                        && ((choice == 2u) || (choice == 4u)));
    if (is_list != 0u) {
        prefix++;
    }
    out = (nd_mut_span_t){ resp + prefix,
                           (uint16_t)(work->response_cap - prefix), 0 };
    if (is_get == 0u) {
        if ((service != ND698_SVC_SET_REQUEST)
            && (service != ND698_SVC_ACTION_REQUEST)) {
            fail_dar = DAR_TEMP_INVALID;
            goto fail;
        }
        access = (uint8_t)((service == ND698_SVC_SET_REQUEST)
                               ? ND_DL698_ACCESS_SET
                               : ND_DL698_ACCESS_ACTION);
        result = nd698_object_set_action(&engine->bind, request, out,
                                         &body_len, access, &no_reply,
                                         &zero_service);
    } else if ((choice == 3u) || (choice == 4u)) {
        result = nd698_record_get(&engine->bind, request, out, &body_len);
    } else {
        result = nd698_object_get(&engine->bind, request, out, &body_len);
    }
    if (result.status != ND698_STATUS_OK) {
        fail_dar = (uint8_t)result.dar;
        goto fail;
    }
    if (body_len == 0u) {
        fail_dar = DAR_OTHERS_ERROR;
        goto fail;
    }
    if (is_list != 0u) {
        resp[prefix - 1u] = (uint8_t)request->oad_count;
    }
    resp[0] = (uint8_t)(service | 0x80u);
    resp[1] = choice;
    resp[2] = request->piid;
    if ((is_get == 0u) && no_reply) {
        engine->response_len = 0;
        return;
    }
    if (zero_service) {
        resp[0] = 0x00;
    }
    engine->response_len = (uint16_t)(prefix + body_len);
reply:
    finish_reply(engine, service, security_wrapped, esam_fields);
    return;
fail:
    inner_error(engine, fail_dar, security_wrapped, esam_fields);
}

__attribute__((noinline))
static int security_unwrap(nd698_engine_t *engine, uint16_t *inner_offset)
{
    nd698_apdu_work_t *work = engine->bind.work;
    nd_span_t apdu = { work->apdu, engine->apdu_len };
    nd698_security_wire_t wire;
#ifndef __arm__
    nd698_result_t checked;
    nd698_result_t verified;
    uint8_t channel_is_ir;
#endif
    uint16_t data_offset = 0, response_len = 0, stored_rn = 0;
    uint16_t mechanism_len = 0;
    uint16_t inner_len;
    uint8_t fail_dar;
    nd698_request_t *request = &engine->request;
    if (nd698_security_parse(apdu, 1, &wire) != 0) {
        fail_dar = DAR_HARDWARE_INVALID;
        goto fail;
    }
    request->security_choice = wire.raw_choice;
    request->verification_choice = wire.raw_verification;
    request->security_data = wire.data;
    data_offset = (uint16_t)(wire.data.ptr - apdu.ptr);
#if defined(__arm__)
    {
        int rc = nd698_arm_security_request_check(request, &wire);
        if (rc != 0) {
            if (rc < 0) {
                return 0;
            }
            fail_dar = (uint8_t)rc;
            goto fail;
        }
    }
#else
    channel_is_ir = (uint8_t)(request->channel == ND698_CHL_IR);
    checked = nd698_security_request_check(
        engine->bind.security_port, engine->bind.security_ctx, &wire,
        request->service, (uint8_t)((request->header.sa >> 6) & 3u),
        request->client_index, channel_is_ir);
    if (checked.status != ND698_STATUS_OK) {
        if (checked.status == ND698_STATUS_SILENT) {
            return 0;
        }
        fail_dar = (uint8_t)checked.dar;
        goto fail;
    }
#endif
    if (nd698_esam_parse(
            apdu, (uint16_t)(1 + wire.encoded_len), wire.raw_choice,
            wire.raw_verification, request->client_index,
            (uint8_t)((request->service == ND698_SVC_SECURITY_RESPONSE)
                      && (wire.data.ptr[0] == ND698_SVC_REPORT_RESPONSE)),
            &engine->esam_fields) != 0) {
        fail_dar = DAR_HARDWARE_INVALID;
        goto fail;
    }
#if defined(__arm__)
    {
        nd_mut_span_t data = { work->apdu + data_offset,
                               (uint16_t)(work->apdu_cap - data_offset),
                               wire.data.len };
        uint16_t out_lens[3];
        int vrc = nd698_arm_esam_verify(&engine->esam_fields, &data,
                                        engine->session.rn, out_lens);
        if (vrc != 0) {
            if (vrc < 0) {
                return 0;
            }
            fail_dar = DAR_UNAUTHORIZED;
            goto fail;
        }
        response_len = out_lens[0];
        stored_rn = out_lens[1];
        mechanism_len = out_lens[2];
    }
#else
    verified = nd698_esam_verify(
        engine->bind.esam_port, engine->bind.esam_ctx, &engine->esam_fields,
        (nd_mut_span_t){ work->apdu + data_offset,
                         (uint16_t)(work->apdu_cap - data_offset),
                         wire.data.len },
        engine->bind.scratch.ptr, engine->bind.scratch.cap,
        engine->session.rn, (uint16_t)sizeof(engine->session.rn),
        &response_len, &stored_rn, &mechanism_len);
    if (verified.status != ND698_STATUS_OK) {
        if (verified.status == ND698_STATUS_SILENT) {
            return 0;
        }
        fail_dar = DAR_UNAUTHORIZED;
        goto fail;
    }
#endif
    /* Only the mechanism bytes the port consumed follow the data unit. */
    if ((uint32_t)1u + (uint32_t)wire.encoded_len + (uint32_t)mechanism_len
        != apdu.len) {
        nd_secure_wipe(engine->session.rn, sizeof(engine->session.rn));
        engine->session.rn_len = 0;
        fail_dar = DAR_HARDWARE_INVALID;
        goto fail;
    }
    if ((engine->esam_fields.choice == ND_DL698_ESAM_RN)
        || (engine->esam_fields.choice == ND_DL698_ESAM_RN_MAC)) {
        engine->session.rn_len =
            (stored_rn > (uint16_t)sizeof(engine->session.rn))
                ? (uint8_t)sizeof(engine->session.rn)
                : (uint8_t)stored_rn;
    }
    request->service = work->apdu[data_offset];
    *inner_offset = (uint16_t)(data_offset + 1u);
    inner_len = (response_len != 0u) ? response_len
                                     : (uint16_t)wire.data.len;
    if ((inner_len != 0u)
        && ((uint32_t)data_offset + inner_len <= engine->apdu_len)) {
        engine->apdu_len = (uint16_t)(data_offset + inner_len);
    }
    return 1;
fail:
    error_out(engine, fail_dar);
    return 0;
}

static void handle_request(nd698_engine_t *engine)
{
    nd698_apdu_work_t *work = engine->bind.work;
    nd698_request_t *request = &engine->request;
    uint8_t security_wrapped = 0;
    uint16_t offset = 1;
    engine->response_len = 0;
    memset(request, 0, sizeof(*request));
    request->header.ctrl = engine->rx.ctrl;
    request->header.sa = engine->rx.sa;
    request->header.ca = engine->rx.ca;
    request->header.la = engine->rx.la;
    request->header.addr_len = engine->rx.addr_len;
    memcpy(request->header.addr, engine->rx.addr,
           sizeof(request->header.addr));
    request->client_index = (uint8_t)ND698_CA_IS_TERMINAL(engine->rx.ca);
    request->channel = engine->bind.channel;
    request->security_choice = 0xFF;
    request->verification_choice = 0xFF;
    request->service = work->apdu[0];
    if ((request->service == ND698_SVC_SECURITY_REQUEST)
        || (request->service == ND698_SVC_SECURITY_RESPONSE)) {
        if (!security_unwrap(engine, &offset)) {
            return;
        }
        security_wrapped = 1;
    }
    handle_inner(engine, offset, security_wrapped, &engine->esam_fields);
}

/* Run the request and release the lease when it produced no answer. */
static nd698_engine_rx_t finish_request(nd698_engine_t *engine)
{
    handle_request(engine);
    if (engine->response_len == 0u) {
        lease_abort(engine);
        return ND698_RX_NEED_MORE;
    }
    return lease_has_response(engine) ? ND698_RX_FRAME_READY
                                      : ND698_RX_NEED_MORE;
}

/* A completed frame is processed from the shared work area. The per-link RX
 * ring is only a staging area, so a partial frame on another link never
 * shares bytes with it. */
static nd698_engine_rx_t process_frame(nd698_engine_t *engine)
{
    nd698_apdu_work_t *work = engine->bind.work;
    nd698_seg_result_t seg;
    uint8_t confirm[2];
    uint16_t confirm_len;
    uint16_t field;
    if (!ND698_IS_SEGMENT(engine->rx.ctrl)) {
        if (engine->lease != ND698_LEASE_IDLE) {
            lease_abort(engine);
        }
        if (!lease_enter(engine, ND698_LEASE_RSP_SINGLE)
            || (engine->payload_len > work->apdu_cap)) {
            reset_frame(engine);
            lease_abort(engine);
            return ND698_RX_NEED_MORE;
        }
        memcpy(work->apdu, engine->bind.rx.ptr, engine->payload_len);
        engine->apdu_len = engine->payload_len;
        reset_frame(engine);
        return finish_request(engine);
    }
    if (engine->payload_len >= 2u) {
        field = (uint16_t)(engine->bind.rx.ptr[0]
                           | ((uint16_t)engine->bind.rx.ptr[1] << 8));
        if (ND698_SEGMENT_TYPE(field) == ND698_SEGMENT_CONFIRM) {
            if ((engine->lease == ND698_LEASE_TX_SEG_WAIT)
                && (ND698_SEGMENT_NO(field)
                    == (uint16_t)(engine->tx_segment_no & 0x0fffu))) {
                engine->tx_segment_no++;
                (void)lease_enter(engine, ND698_LEASE_TX_SEG_READY);
            }
            reset_frame(engine);
            return lease_has_response(engine) ? ND698_RX_FRAME_READY
                                              : ND698_RX_NEED_MORE;
        }
    }
    if ((engine->lease != ND698_LEASE_IDLE)
        && (engine->lease != ND698_LEASE_RX_SEG)) {
        lease_abort(engine);
    }
    if (!lease_enter(engine, ND698_LEASE_RX_SEG)) {
        reset_frame(engine);
        return ND698_RX_NEED_MORE;
    }
    seg = nd698_segment_rx_step(
        &engine->segment, work->apdu, work->apdu_cap, engine->bind.rx.ptr,
        engine->payload_len, confirm, &confirm_len);
    reset_frame(engine);
    if (seg == ND698_SEG_CONFIRM) {
        engine->response_ctrl = (uint8_t)(engine->rx.ctrl | 0x80u);
        memcpy(work->response, confirm, confirm_len);
        engine->response_len = confirm_len;
        (void)lease_enter(engine, ND698_LEASE_RX_SEG_CONFIRM);
        return ND698_RX_FRAME_READY;
    }
    if (seg == ND698_SEG_COMPLETE) {
        engine->apdu_len = engine->segment.apdu_len;
        /* The reassembly belonged to this request; never let a later rogue
         * segment splice onto its block. */
        nd698_segment_rx_init(&engine->segment);
        return finish_request(engine);
    }
    lease_abort(engine);
    return ND698_RX_NEED_MORE;
}

__attribute__((noinline))
nd698_engine_rx_t nd698_engine_feed(void *storage, uint8_t byte)
{
    nd698_engine_t *engine = storage;
    nd698_rx_event_t event;
    if ((engine == NULL) || (lease_has_response(engine) != 0)) {
        return ND698_RX_NEED_MORE;
    }
    if (engine->rx.phase == ND698_RX_PAYLOAD) {
        if (engine->payload_len < engine->bind.rx.cap) {
            engine->bind.rx.ptr[engine->payload_len++] = byte;
        } else {
            reset_frame(engine);
            return ND698_RX_NEED_MORE;
        }
    }
    event = nd698_frame_rx_step(&engine->rx, byte);
    if (event == ND698_RX_EV_FRAME_OK) {
        engine->rx_frame_ok = 1u;
        engine->last_ca = engine->rx.ca;
        return process_frame(engine);
    }
    if (event == ND698_RX_EV_REJECT) {
        /* A rejected frame must not leave its payload staged: the next valid
         * frame would otherwise append to unauthenticated bytes. */
        reset_frame(engine);
    }
    return ND698_RX_NEED_MORE;
}

void nd698_engine_tick(void *storage, uint32_t now_seconds)
{
    nd698_engine_t *engine = storage;
    nd698_effect_sink_t sink;
    if (engine == NULL) {
        return;
    }
    engine->now = now_seconds;
    if ((engine->lease != ND698_LEASE_IDLE)
        && ((uint32_t)(now_seconds - engine->work_since)
            >= ND698_WORK_LEASE_SECONDS)) {
        lease_abort(engine);
    }
    sink_begin(engine, &sink);
    nd698_session_tick(&engine->session, now_seconds, &sink);
#ifndef __arm__
    engine->effect_count = sink.count;
#endif
}

__attribute__((noinline))
int nd698_engine_take_response(void *storage, nd_mut_span_t out)
{
    nd698_engine_t *engine = storage;
    nd698_apdu_work_t *work;
    uint16_t chunk, need;
    uint8_t ctrl, final;
    if ((engine == NULL) || (lease_has_response(engine) == 0)) {
        return 0;
    }
    work = engine->bind.work;
    if (work == NULL) {
        return -1;
    }
    if (engine->lease == ND698_LEASE_TX_SEG_READY) {
        nd698_tx_segment_t phase = (nd698_tx_segment_t)engine->tx_phase;
        uint16_t segment_no = engine->tx_segment_no;
        uint8_t add;
        ctrl = engine->response_ctrl;
        chunk = nd698_segment_tx_step(&ctrl, &segment_no, &phase,
                                      (uint16_t)(engine->tx_len
                                                 - engine->tx_offset),
                                      tx_max_len(engine));
        final = (phase == ND698_TX_LAST) ? 1u : 0u;
        add = (uint8_t)(((ctrl & 0x20u) != 0u) ? 2u : 0u);
        need = (uint16_t)(chunk + add);
        if (need > out.cap) {
            return -1;
        }
        if (add != 0u) {
            out.ptr[0] = (uint8_t)(segment_no & 0xffu);
            out.ptr[1] = (uint8_t)(segment_no >> 8);
        }
        memcpy(out.ptr + add, work->response + engine->tx_offset, chunk);
        engine->response_ctrl = ctrl;
        engine->tx_phase = (uint8_t)phase;
        engine->tx_segment_no = segment_no;
        engine->tx_offset = (uint16_t)(engine->tx_offset + chunk);
        if (final != 0u) {
            lease_abort(engine);
        } else {
            (void)lease_enter(engine, ND698_LEASE_TX_SEG_WAIT);
        }
        return need;
    }
    if (engine->response_len > out.cap) {
        return -1;
    }
    memcpy(out.ptr, work->response, engine->response_len);
    need = engine->response_len;
    (void)lease_enter(engine, (engine->lease == ND698_LEASE_RX_SEG_CONFIRM)
                                 ? ND698_LEASE_RX_SEG : ND698_LEASE_IDLE);
    return need;
}

uint8_t nd698_engine_response_ctrl(void *storage)
{
    const nd698_engine_t *engine = storage;
    return (engine == NULL) ? 0 : engine->response_ctrl;
}

uint8_t nd698_engine_take_rx_ok(void *storage)
{
    nd698_engine_t *engine = storage;
    uint8_t ok = engine->rx_frame_ok;
    engine->rx_frame_ok = 0u;
    return ok;
}

uint8_t nd698_engine_last_ca(void *storage)
{
    const nd698_engine_t *engine = storage;
    return engine->last_ca;
}

int nd698_engine_report_poll(void *storage, uint32_t now_seconds,
                             nd_mut_span_t out)
{
    nd698_engine_t *engine = storage;
    if (engine == NULL) {
        return -1;
    }
    engine->now = now_seconds;
    return nd698_report_poll(&engine->bind, now_seconds, out);
}

int nd698_engine_disconnect(void *storage, uint8_t client, uint8_t channel)
{
    nd698_engine_t *engine = storage;
    nd698_effect_sink_t sink;
    if ((engine == NULL) || (client > 1u) || (channel >= ND698_CHL_NUM)) {
        return -1;
    }
    lease_abort(engine);
    sink_begin(engine, &sink);
    nd698_session_disconnect(&engine->session, &engine->bind, client, channel,
                             &sink);
#ifdef __arm__
    return sink.status;
#else
#ifndef __arm__
    engine->effect_count = sink.count;
#endif
    return 0;
#endif
}

uint8_t nd698_engine_take_effects(void *storage, nd698_effect_t *effects,
                                  uint8_t capacity)
{
#ifdef __arm__
    (void)storage;
    (void)effects;
    (void)capacity;
    return 0;
#else
    nd698_engine_t *engine = storage;
    uint8_t count;
    if ((engine == NULL) || (effects == NULL) || (capacity == 0u)) {
        return 0;
    }
    count = (engine->effect_count < capacity) ? engine->effect_count
                                              : capacity;
    memcpy(effects, engine->effects, (size_t)count * sizeof(*effects));
    if (count < engine->effect_count) {
        memmove(engine->effects, engine->effects + count,
                (size_t)(engine->effect_count - count) * sizeof(*effects));
    }
    engine->effect_count = (uint8_t)(engine->effect_count - count);
    return count;
#endif
}

uint32_t nd698_engine_effects_dropped(void *storage)
{
#ifdef __arm__
    (void)storage;
    return 0;
#else
    const nd698_engine_t *engine = storage;
    return (engine == NULL) ? 0 : engine->dropped;
#endif
}
