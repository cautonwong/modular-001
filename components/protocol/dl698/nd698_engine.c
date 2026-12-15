#include "components/protocol/dl698/nd698_engine.h"

#include <stddef.h>
#include <string.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_esam.h"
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
    nd698_engine_bind_t bind;
    nd698_rx_frame_t rx;
    nd698_segment_rx_t segment;
    nd698_session_t session;
    nd698_request_t request;
    nd698_esam_fields_t esam_fields;
    uint8_t *apdu;
    uint16_t payload_len;
    uint16_t apdu_len;
    nd698_lease_t lease;
    uint32_t work_since;
    uint8_t response_ctrl;
    uint16_t response_len;
    uint16_t tx_len;
    uint16_t tx_offset;
    uint8_t tx_phase;
    uint16_t tx_segment_no;
    nd698_effect_t effects[8];
    uint8_t effect_count;
    uint32_t dropped;
    uint32_t now;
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
    return (engine->lease == ND698_LEASE_RX_SEG_CONFIRM)
        || (engine->lease == ND698_LEASE_RSP_SINGLE)
        || (engine->lease == ND698_LEASE_TX_SEG_READY);
}

static void sink_begin(nd698_engine_t *engine, nd698_effect_sink_t *sink)
{
    sink->items = engine->effects;
    sink->capacity = 8;
    sink->count = engine->effect_count;
    sink->dropped = &engine->dropped;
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
    engine->bind = *bind;
    nd698_frame_rx_reset(&engine->rx);
    nd698_segment_rx_init(&engine->segment);
    nd698_session_init(&engine->session);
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

/* Small fixed error answer: plain ERROR-Response or the 4-byte security one. */
static void error_out(nd698_engine_t *engine, uint8_t dar, uint8_t service)
{
    nd698_apdu_work_t *work = engine->bind.work;

    work->response[0] = service ? ND698_SVC_SECURITY_RESPONSE
                                : ND698_SVC_ERROR_RESPONSE;
    work->response[1] = service ? 0x02u : engine->request.piid;
    work->response[2] = dar;
    work->response[3] = 0x00;
    engine->response_len = service ? 4 : 3;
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
    uint8_t header[5]; /* service, choice, up to a 3-byte A-XDR length */
    int total;

    if ((fields->raw_security_choice != 0u)
        && (fields->raw_security_choice != 1u)) {
        return 0;
    }
    if (engine->bind.esam_port == NULL) {
        return 0;
    }
    total = nd698_esam_encode(engine->bind.esam_port, engine->bind.esam_ctx,
                              apdu, fields,
                              (nd_span_t){ engine->session.rn,
                                           engine->session.rn_len },
                              engine->bind.scratch.ptr,
                              engine->bind.scratch.cap, &protected_len);
    if (total < 0) {
        return 0;
    }
    header[0] = ND698_SVC_SECURITY_RESPONSE;
    header[1] = fields->raw_security_choice;
    header_len = (uint16_t)(2u + axdr_len_encode(header + 2, protected_len));
    if ((uint32_t)header_len + (uint32_t)total > work->response_cap) {
        return 0;
    }
    memmove(work->response + header_len, work->response, (size_t)total);
    memcpy(work->response, header, header_len);
    *len = (uint16_t)(header_len + (uint16_t)total);
    return 1;
}

/* An error raised while handling a secured request is still protected. */
static void inner_error(nd698_engine_t *engine, uint8_t dar,
                        uint8_t security_wrapped,
                        const nd698_esam_fields_t *fields)
{
    nd698_apdu_work_t *work = engine->bind.work;
    uint16_t len = 3;

    work->response[0] = ND698_SVC_ERROR_RESPONSE;
    work->response[1] = engine->request.piid;
    work->response[2] = dar;
    engine->response_len = 3;
    if (security_wrapped == 0u) {
        queue_response(engine);
        return;
    }
    if (security_wrap(engine, &len, fields)) {
        engine->response_len = len;
        queue_response(engine);
        return;
    }
    error_out(engine, DAR_OTHERS_ERROR, 1);
}

static void handle_inner(nd698_engine_t *engine, uint16_t offset,
                         uint8_t security_wrapped,
                         const nd698_esam_fields_t *esam_fields)
{
    nd698_apdu_work_t *work = engine->bind.work;
    nd698_request_t *request = &engine->request;
    nd_mut_span_t out;
    uint16_t body_len = 0;
    uint16_t prefix = 3;
    nd698_result_t result;
    uint8_t access;
    uint8_t no_reply = 0, zero_service = 0;
    uint8_t service = request->service;

    if (nd698_request_parse((nd_span_t){ work->apdu, engine->apdu_len },
                            offset, engine->now, request) != 0) {
        if (service != ND698_SVC_REPORT_RESPONSE)
            inner_error(engine, DAR_HARDWARE_INVALID, security_wrapped,
                        esam_fields);
        return;
    }
    switch (service) {
    case ND698_SVC_REPORT_RESPONSE:
        (void)nd698_report_response(&engine->bind, request);
        return;
    case ND698_SVC_GET_REQUEST:
        if ((request->choice == 2u) || (request->choice == 4u)) {
            prefix++;
        }
        out = (nd_mut_span_t){ work->response + prefix,
                               (uint16_t)(work->response_cap - prefix), 0 };
        result = ((request->choice == 3u) || (request->choice == 4u))
                     ? nd698_record_get(&engine->bind, request, out, &body_len)
                     : nd698_object_get(&engine->bind, request, out,
                                        &body_len);
        break;
    case ND698_SVC_SET_REQUEST:
    case ND698_SVC_ACTION_REQUEST:
        access = (uint8_t)((service == ND698_SVC_SET_REQUEST)
                               ? ND_DL698_ACCESS_SET
                               : ND_DL698_ACCESS_ACTION);
        out = (nd_mut_span_t){ work->response + prefix,
                               (uint16_t)(work->response_cap - prefix), 0 };
        result = nd698_object_set_action(&engine->bind, request, out,
                                         &body_len, access, &no_reply,
                                         &zero_service);
        break;
    default:
        inner_error(engine, DAR_TEMP_INVALID, security_wrapped, esam_fields);
        return;
    }
    if (result.status != ND698_STATUS_OK) {
        inner_error(engine, (uint8_t)result.dar, security_wrapped,
                    esam_fields);
        return;
    }
    if (body_len == 0u) {
        inner_error(engine, DAR_OTHERS_ERROR, security_wrapped, esam_fields);
        return;
    }
    if ((service == ND698_SVC_GET_REQUEST)
        && ((request->choice == 2u) || (request->choice == 4u))) {
        work->response[prefix - 1u] = (uint8_t)request->oad_count;
    }
    work->response[0] = (uint8_t)(service | 0x80u);
    work->response[1] = request->choice;
    work->response[2] = request->piid;
    if ((service != ND698_SVC_GET_REQUEST) && no_reply) {
        engine->response_len = 0;
        return;
    }
    if (zero_service) {
        work->response[0] = 0x00;
    }
    engine->response_len = (uint16_t)(prefix + body_len);
    append_tail(engine, &engine->response_len, service, request);
    if (security_wrapped
        && !security_wrap(engine, &engine->response_len, esam_fields)) {
        error_out(engine, DAR_OTHERS_ERROR, 1);
        return;
    }
    queue_response(engine);
}

/* CONNECT and RELEASE share the framing: the PIID sits right after the (inner)
 * service byte, the session call owns the body, and the response echoes the
 * service with its answer. A CONNECT/RELEASE delivered inside a SECURITY
 * request is answered inside the matching SECURITY response. */
static void handle_session(nd698_engine_t *engine, uint16_t offset,
                           uint8_t security_wrapped,
                           const nd698_esam_fields_t *fields)
{
    nd698_apdu_work_t *work = engine->bind.work;
    nd698_request_t *request = &engine->request;
    nd_mut_span_t out = { work->response + 2,
                          (uint16_t)(work->response_cap - 2), 0 };
    nd698_effect_sink_t sink;
    uint16_t body_len = 0;
    uint8_t service = request->service;
    int rc;

    if ((offset >= engine->apdu_len) || (engine->apdu_len - offset < 2)) {
        inner_error(engine, DAR_OTHERS_ERROR, security_wrapped, fields);
        return;
    }
    request->piid = work->apdu[offset];
    request->header.time_tag_valid = 0;
    request->time_tag = (nd_span_t){ work->apdu + offset + 1u, 0 };
    sink_begin(engine, &sink);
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
                                   request->client_index, request->channel,
                                   out, &body_len, &sink);
    }
    if (rc < 0) {
        inner_error(engine, DAR_OTHERS_ERROR, security_wrapped, fields);
        return;
    }
    engine->effect_count = sink.count;
    work->response[0] = (uint8_t)(service | 0x80u);
    work->response[1] = request->piid;
    engine->response_len = (uint16_t)(2 + body_len);
    append_tail(engine, &engine->response_len, service, request);
    if ((security_wrapped != 0u)
        && (security_wrap(engine, &engine->response_len, fields) == 0)) {
        error_out(engine, DAR_OTHERS_ERROR, 1);
        return;
    }
    queue_response(engine);
}

static int security_unwrap(nd698_engine_t *engine, uint16_t *inner_offset)
{
    nd698_apdu_work_t *work = engine->bind.work;
    nd_span_t apdu = { work->apdu, engine->apdu_len };
    nd698_security_wire_t wire;
    nd698_result_t checked;
    nd698_result_t verified;
    uint16_t data_offset = 0, response_len = 0, stored_rn = 0;
    uint16_t mechanism_len = 0;
    uint16_t inner_len;
    uint8_t channel_is_ir;
    nd698_request_t *request = &engine->request;

    if (nd698_security_parse(apdu, 1, &wire) != 0) {
        error_out(engine, DAR_HARDWARE_INVALID, 1);
        return 0;
    }
    request->security_choice = wire.raw_choice;
    request->verification_choice = wire.raw_verification;
    request->security_data = wire.data;
    data_offset = (uint16_t)(wire.data.ptr - apdu.ptr);
    channel_is_ir = (uint8_t)(request->channel == ND698_CHL_IR);
    checked = nd698_security_request_check(
        engine->bind.security_port, engine->bind.security_ctx, &wire,
        request->service, (uint8_t)((request->header.sa >> 6) & 3u),
        request->client_index, channel_is_ir);
    if (checked.status == ND698_STATUS_SILENT) {
        return 0;
    }
    if (checked.status == ND698_STATUS_ERROR) {
        error_out(engine, (uint8_t)checked.dar, 1);
        return 0;
    }
    if (nd698_esam_parse(
            apdu, (uint16_t)(1 + wire.encoded_len), wire.raw_choice,
            wire.raw_verification, request->client_index,
            (uint8_t)((request->service == ND698_SVC_SECURITY_RESPONSE)
                      && (wire.data.len > 0u)
                      && (wire.data.ptr[0] == ND698_SVC_REPORT_RESPONSE)),
            &engine->esam_fields) != 0) {
        error_out(engine, DAR_HARDWARE_INVALID, 1);
        return 0;
    }
    verified = nd698_esam_verify(
        engine->bind.esam_port, engine->bind.esam_ctx, &engine->esam_fields,
        (nd_mut_span_t){ work->apdu + data_offset,
                         (uint16_t)(work->apdu_cap - data_offset),
                         wire.data.len },
        engine->bind.scratch.ptr, engine->bind.scratch.cap,
        engine->session.rn, (uint16_t)sizeof(engine->session.rn),
        &response_len, &stored_rn, &mechanism_len);
    if (verified.status == ND698_STATUS_SILENT) {
        return 0;
    }
    if (verified.status == ND698_STATUS_ERROR) {
        error_out(engine, DAR_UNAUTHORIZED, 1);
        return 0;
    }
    /* Only the mechanism bytes the port consumed follow the data unit. */
    if ((uint32_t)1u + (uint32_t)wire.encoded_len + (uint32_t)mechanism_len
        != apdu.len) {
        nd_secure_wipe(engine->session.rn, sizeof(engine->session.rn));
        engine->session.rn_len = 0;
        error_out(engine, DAR_HARDWARE_INVALID, 1);
        return 0;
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
    request->client_index = ND698_CA_IS_TERMINAL(engine->rx.ca) ? 1u : 0u;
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
    if ((request->service == ND698_SVC_CONNECT_REQUEST)
        || (request->service == ND698_SVC_RELEASE_REQUEST)) {
        handle_session(engine, offset, security_wrapped, &engine->esam_fields);
        return;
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
    uint8_t confirm[2] = { 0, 0 };
    uint16_t confirm_len = 0, field;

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
    engine->effect_count = sink.count;
}

int nd698_engine_take_response(void *storage, nd_mut_span_t out)
{
    nd698_engine_t *engine = storage;
    nd698_apdu_work_t *work;
    uint16_t chunk, need;
    uint8_t ctrl, final;

    if ((engine == NULL) || (engine->lease == ND698_LEASE_IDLE)) {
        return 0;
    }
    if ((engine->lease == ND698_LEASE_RX_SEG)
        || (engine->lease == ND698_LEASE_TX_SEG_WAIT)) {
        return 0;
    }
    work = engine->bind.work;
    if (work == NULL) {
        return -1;
    }
    if (engine->lease == ND698_LEASE_TX_SEG_READY) {
        nd698_tx_segment_t phase = (nd698_tx_segment_t)engine->tx_phase;
        uint16_t segment_no = engine->tx_segment_no;

        ctrl = engine->response_ctrl;
        chunk = nd698_segment_tx_step(&ctrl, &segment_no, &phase,
                                      (uint16_t)(engine->tx_len
                                                 - engine->tx_offset),
                                      tx_max_len(engine));
        final = (phase == ND698_TX_LAST) ? 1u : 0u;
        need = ((ctrl & 0x20u) != 0u) ? (uint16_t)(chunk + 2u) : chunk;
        if (need > out.cap) {
            return -1;
        }
        if ((ctrl & 0x20u) != 0u) {
            out.ptr[0] = (uint8_t)(segment_no & 0xffu);
            out.ptr[1] = (uint8_t)(segment_no >> 8);
            memcpy(out.ptr + 2, work->response + engine->tx_offset, chunk);
        } else {
            memcpy(out.ptr, work->response + engine->tx_offset, chunk);
        }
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
    if (engine->lease == ND698_LEASE_RX_SEG_CONFIRM) {
        (void)lease_enter(engine, ND698_LEASE_RX_SEG);
    } else {
        (void)lease_enter(engine, ND698_LEASE_IDLE);
    }
    return need;
}

uint8_t nd698_engine_response_ctrl(void *storage)
{
    const nd698_engine_t *engine = storage;

    return (engine == NULL) ? 0 : engine->response_ctrl;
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
    engine->effect_count = sink.count;
    return 0;
}

uint8_t nd698_engine_take_effects(void *storage, nd698_effect_t *effects,
                                  uint8_t capacity)
{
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
}

uint32_t nd698_engine_effects_dropped(void *storage)
{
    const nd698_engine_t *engine = storage;

    return (engine == NULL) ? 0 : engine->dropped;
}
