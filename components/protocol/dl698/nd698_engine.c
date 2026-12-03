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

typedef struct {
    nd698_engine_bind_t bind;
    nd698_rx_frame_t rx;
    nd698_segment_rx_t segment;
    nd698_session_t session;
    nd698_request_t request;
    nd698_esam_fields_t esam_fields;
    uint16_t payload_len;
    uint8_t apdu[ND698_MAX_APDU_RX];
    uint16_t apdu_len;
    uint8_t response[ND698_MAX_APDU_RX];
    uint16_t response_len;
    uint8_t pending;
    uint8_t response_ctrl;
    uint16_t tx_len;
    uint16_t tx_offset;
    uint8_t tx_phase;
    uint16_t tx_segment_no;
    uint8_t tx_active;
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

static void append_tail(nd698_engine_t *engine, uint16_t *len, uint8_t service,
                        const nd698_request_t *request)
{
    int follow_len;

    if ((service == ND698_SVC_SECURITY_RESPONSE)
        || (service == ND698_SVC_ERROR_RESPONSE)) {
        return;
    }
    follow_len = nd698_report_follow(
        &engine->bind, engine->bind.channel,
        (nd_mut_span_t){ engine->response + *len,
                         (uint16_t)(sizeof(engine->response) - *len), 0 });
    if (follow_len <= 0) {
        if (*len < sizeof(engine->response)) {
            engine->response[(*len)++] = 0x00;
        }
    } else {
        *len = (uint16_t)(*len + follow_len);
    }
    if ((request->header.time_tag_valid >= 1u)
        && ((uint32_t)*len + 11u < sizeof(engine->response))) {
        memcpy(engine->response + *len, request->time_tag.ptr, 11);
        *len = (uint16_t)(*len + 11);
    } else if (*len < sizeof(engine->response)) {
        engine->response[(*len)++] = 0x00;
    }
}

static uint16_t tx_max_len(const nd698_engine_t *engine)
{
    uint16_t max_len = engine->session.cfg.send_frm_size;

    return (max_len == 0u) ? 0x200u : max_len;
}

static void tx_reset(nd698_engine_t *engine)
{
    engine->tx_active = 0;
    engine->tx_len = 0;
    engine->tx_offset = 0;
    engine->tx_phase = (uint8_t)ND698_TX_SINGLE;
    engine->tx_segment_no = 0;
}

static void tx_build_next(nd698_engine_t *engine)
{
    nd698_tx_segment_t phase = (nd698_tx_segment_t)engine->tx_phase;
    uint16_t chunk = nd698_segment_tx_step(
        &engine->response_ctrl, &engine->tx_segment_no, &phase,
        (uint16_t)(engine->tx_len - engine->tx_offset), tx_max_len(engine));

    engine->tx_phase = (uint8_t)phase;
    if ((engine->response_ctrl & 0x20u) != 0u) {
        engine->response[0] = (uint8_t)(engine->tx_segment_no & 0xffu);
        engine->response[1] = (uint8_t)(engine->tx_segment_no >> 8);
        memcpy(engine->response + 2, engine->apdu + engine->tx_offset,
               chunk);
        engine->response_len = (uint16_t)(chunk + 2u);
    } else {
        memcpy(engine->response, engine->apdu + engine->tx_offset, chunk);
        engine->response_len = chunk;
    }
    engine->tx_offset = (uint16_t)(engine->tx_offset + chunk);
    engine->pending = 1;
}

/* A response at or below the negotiated send size goes out as one frame; a
 * longer one is held and handed out one segment per confirmation. */
static void queue_response(nd698_engine_t *engine, uint8_t ctrl)
{
    (void)ctrl;
    /* Responses carry DIR|PRM|FC=3; the service lives in the APDU. A
     * segmented *request* does not make the response segmented. */
    engine->response_ctrl =
        (uint8_t)((engine->rx.ctrl & (uint8_t)~0x20u) | 0x80u);
    if (engine->response_len <= tx_max_len(engine)) {
        engine->pending = 1;
        return;
    }
    memcpy(engine->apdu, engine->response, engine->response_len);
    engine->tx_len = engine->response_len;
    engine->tx_offset = 0;
    engine->tx_phase = (uint8_t)ND698_TX_SINGLE;
    engine->tx_segment_no = 0;
    engine->tx_active = 1;
    tx_build_next(engine);
}

static void build_error(nd698_engine_t *engine, uint8_t dar)
{
    engine->response[0] = ND698_SVC_ERROR_RESPONSE;
    engine->response[1] = engine->request.piid;
    engine->response[2] = dar;
    engine->response_len = 3;
    queue_response(engine, ND698_SVC_ERROR_RESPONSE);
}

static void build_service_error(nd698_engine_t *engine, uint8_t dar)
{
    engine->response[0] = ND698_SVC_SECURITY_RESPONSE;
    engine->response[1] = 0x02;
    engine->response[2] = dar;
    engine->response[3] = 0x00;
    engine->response_len = 4;
    queue_response(engine, ND698_SVC_SECURITY_RESPONSE);
}

/* Append the verification tail and wrap the inner response in the security
 * service header. Returns 1 on success, 0 when the legacy adapter would send
 * the plain DAR_OTHERS_ERROR security response. */
static int security_wrap(nd698_engine_t *engine, uint16_t *len,
                         const nd698_esam_fields_t *fields)
{
    nd_mut_span_t apdu = { engine->response, sizeof(engine->response), *len };
    uint16_t protected_len = 0;
    uint8_t header[2 + 3]; /* service, choice, up to a 3-byte A-XDR length */
    uint16_t header_len;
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
    if ((uint32_t)header_len + (uint32_t)total > sizeof(engine->response)) {
        return 0;
    }
    memmove(engine->response + header_len, engine->response,
            (size_t)total);
    memcpy(engine->response, header, header_len);
    *len = (uint16_t)(header_len + (uint16_t)total);
    return 1;
}

/* An error raised while handling a secured request is still protected: the
 * legacy gatekeeper encoded the error APDU through the same security path. */
static void build_inner_error(nd698_engine_t *engine, uint8_t dar,
                              uint8_t security_wrapped,
                              const nd698_esam_fields_t *fields)
{
    uint16_t len;

    engine->response[0] = ND698_SVC_ERROR_RESPONSE;
    engine->response[1] = engine->request.piid;
    engine->response[2] = dar;
    engine->response_len = 3;
    len = engine->response_len;
    if (security_wrapped) {
        if (security_wrap(engine, &len, fields)) {
            engine->response_len = len;
            queue_response(engine, ND698_SVC_SECURITY_RESPONSE);
            return;
        }
        build_service_error(engine, DAR_OTHERS_ERROR);
        return;
    }
    queue_response(engine, ND698_SVC_ERROR_RESPONSE);
}

static void handle_inner(nd698_engine_t *engine, uint16_t offset,
                         uint8_t security_wrapped,
                         const nd698_esam_fields_t *esam_fields)
{
    nd698_request_t *request = &engine->request;
    nd_mut_span_t out;
    uint16_t body_len = 0;
    uint16_t prefix = 3;
    nd698_result_t result;
    uint8_t access;
    uint8_t no_reply = 0;
    uint8_t zero_service = 0;
    uint8_t service = request->service;

    if (nd698_request_parse((nd_span_t){ engine->apdu, engine->apdu_len },
                            offset, engine->now, request) != 0) {
        build_inner_error(engine, DAR_HARDWARE_INVALID, security_wrapped,
                          esam_fields);
        return;
    }

    switch (service) {
    case ND698_SVC_GET_REQUEST:
        if ((request->choice == 2u) || (request->choice == 4u)) {
            prefix++;
        }
        out = (nd_mut_span_t){ engine->response + prefix,
                               (uint16_t)(sizeof(engine->response) - prefix),
                               0 };
        if ((request->choice == 3u) || (request->choice == 4u)) {
            result = nd698_record_get(&engine->bind, request, out, &body_len);
        } else {
            result = nd698_object_get(&engine->bind, request, out, &body_len);
        }
        break;
    case ND698_SVC_SET_REQUEST:
    case ND698_SVC_ACTION_REQUEST:
        access = (uint8_t)((service == ND698_SVC_SET_REQUEST)
                               ? ND_DL698_ACCESS_SET
                               : ND_DL698_ACCESS_ACTION);
        out = (nd_mut_span_t){ engine->response + prefix,
                               (uint16_t)(sizeof(engine->response) - prefix),
                               0 };
        result = nd698_object_set_action(&engine->bind, request, out,
                                         &body_len, access, &no_reply,
                                         &zero_service);
        break;
    default:
        build_inner_error(engine, DAR_TEMP_INVALID, security_wrapped,
                          esam_fields);
        return;
    }

    if (result.status != ND698_STATUS_OK) {
        build_inner_error(engine, (uint8_t)result.dar, security_wrapped,
                          esam_fields);
        return;
    }
    if (body_len == 0u) {
        build_inner_error(engine, DAR_OTHERS_ERROR, security_wrapped,
                          esam_fields);
        return;
    }
    if ((service == ND698_SVC_GET_REQUEST)
        && ((request->choice == 2u) || (request->choice == 4u))) {
        engine->response[prefix - 1u] = (uint8_t)request->oad_count;
    }
    engine->response[0] = (uint8_t)(service | 0x80u);
    engine->response[1] = request->choice;
    engine->response[2] = request->piid;
    if ((service != ND698_SVC_GET_REQUEST) && no_reply) {
        engine->response_len = 0;
        engine->pending = 0;
        return;
    }
    if (zero_service) {
        engine->response[0] = 0x00;
    }
    engine->response_len = (uint16_t)(prefix + body_len);
    append_tail(engine, &engine->response_len, service, request);
    if (security_wrapped) {
        if (!security_wrap(engine, &engine->response_len, esam_fields)) {
            build_service_error(engine, DAR_OTHERS_ERROR);
            return;
        }
    }
    queue_response(engine, (uint8_t)(service | 0x80u));
}

static void handle_connect(nd698_engine_t *engine)
{
    nd698_request_t *request = &engine->request;
    nd_mut_span_t out = { engine->response + 2,
                          (uint16_t)(sizeof(engine->response) - 2), 0 };
    uint16_t body_len = 0;
    nd698_effect_sink_t sink = { engine->effects, 8, engine->effect_count,
                                 &engine->dropped };

    request->piid = engine->apdu[1];
    request->header.time_tag_valid = 0;
    request->time_tag = (nd_span_t){ engine->apdu + 2, 0 };
    if (nd698_session_connect(&engine->session, &engine->bind,
                              request->client_index, request->channel,
                              request->header.ca,
                              (uint8_t)((request->header.sa >> 6) & 3u),
                              engine->now,
                              (nd_span_t){ engine->apdu + 2,
                                           (uint16_t)(engine->apdu_len - 2u) },
                              out, &body_len, &sink) < 0) {
        build_error(engine, DAR_OTHERS_ERROR);
        return;
    }
    engine->effect_count = sink.count;
    engine->response[0] = (uint8_t)(ND698_SVC_CONNECT_REQUEST | 0x80u);
    engine->response[1] = request->piid;
    engine->response_len = (uint16_t)(2 + body_len);
    append_tail(engine, &engine->response_len, ND698_SVC_CONNECT_REQUEST,
                request);
    queue_response(engine, (uint8_t)(ND698_SVC_CONNECT_REQUEST | 0x80u));
}

static void handle_release(nd698_engine_t *engine)
{
    nd698_request_t *request = &engine->request;
    nd_mut_span_t out = { engine->response + 2,
                          (uint16_t)(sizeof(engine->response) - 2), 0 };
    uint16_t body_len = 0;
    nd698_effect_sink_t sink = { engine->effects, 8, engine->effect_count,
                                 &engine->dropped };

    request->piid = engine->apdu[1];
    request->header.time_tag_valid = 0;
    request->time_tag = (nd_span_t){ engine->apdu + 2, 0 };
    if (nd698_session_release(&engine->session, &engine->bind,
                              request->client_index, request->channel, out,
                              &body_len, &sink) < 0) {
        build_error(engine, DAR_OTHERS_ERROR);
        return;
    }
    engine->effect_count = sink.count;
    engine->response[0] = (uint8_t)(ND698_SVC_RELEASE_REQUEST | 0x80u);
    engine->response[1] = request->piid;
    engine->response_len = (uint16_t)(2 + body_len);
    append_tail(engine, &engine->response_len, ND698_SVC_RELEASE_REQUEST,
                request);
    queue_response(engine, (uint8_t)(ND698_SVC_RELEASE_REQUEST | 0x80u));
}

static int security_unwrap(nd698_engine_t *engine, nd_span_t apdu,
                           uint16_t *inner_offset)
{
    nd698_security_wire_t wire;
    nd698_result_t checked;
    nd698_result_t verified;
    uint16_t data_offset = 0;
    uint16_t response_len = 0;
    uint16_t stored_rn = 0;
    uint16_t mechanism_len = 0;
    uint16_t inner_len;
    uint8_t sa_type;
    uint8_t channel_is_ir;
    nd698_request_t *request = &engine->request;

    if (nd698_security_parse(apdu, 1, &wire) != 0) {
        build_service_error(engine, DAR_HARDWARE_INVALID);
        return 0;
    }
    request->security_choice = wire.raw_choice;
    request->verification_choice = wire.raw_verification;
    request->security_data = wire.data;
    data_offset = (uint16_t)(wire.data.ptr - apdu.ptr);
    sa_type = (uint8_t)((request->header.sa >> 6) & 3u);
    channel_is_ir = (uint8_t)(request->channel == ND698_CHL_IR);
    checked = nd698_security_request_check(
        engine->bind.security_port, engine->bind.security_ctx, &wire,
        request->service, sa_type, request->client_index, channel_is_ir);
    if (checked.status == ND698_STATUS_SILENT) {
        return 0;
    }
    if (checked.status == ND698_STATUS_ERROR) {
        build_service_error(engine, (uint8_t)checked.dar);
        return 0;
    }
    if (nd698_esam_parse(
            apdu, (uint16_t)(1 + wire.encoded_len),
            wire.raw_choice, wire.raw_verification, request->client_index,
            (uint8_t)((request->service == ND698_SVC_SECURITY_RESPONSE)
                      && (wire.data.len > 0u)
                      && (wire.data.ptr[0] == ND698_SVC_REPORT_RESPONSE)),
            &engine->esam_fields) != 0) {
        build_service_error(engine, DAR_HARDWARE_INVALID);
        return 0;
    }
    verified = nd698_esam_verify(
        engine->bind.esam_port, engine->bind.esam_ctx, &engine->esam_fields,
        (nd_mut_span_t){ engine->apdu + data_offset,
                         (uint16_t)(sizeof(engine->apdu) - data_offset),
                         wire.data.len },
        engine->bind.scratch.ptr, engine->bind.scratch.cap,
        engine->session.rn, (uint16_t)sizeof(engine->session.rn),
        &response_len, &stored_rn, &mechanism_len);
    if (verified.status == ND698_STATUS_SILENT) {
        return 0;
    }
    if (verified.status == ND698_STATUS_ERROR) {
        build_service_error(engine, DAR_UNAUTHORIZED);
        return 0;
    }
    /* The verification octet is followed only by the mechanism fields the
     * port consumed; trailing bytes are not part of the frame contract. */
    if ((uint32_t)1u + (uint32_t)wire.encoded_len + (uint32_t)mechanism_len
        != apdu.len) {
        build_service_error(engine, DAR_HARDWARE_INVALID);
        return 0;
    }
    if ((engine->esam_fields.choice == ND_DL698_ESAM_RN)
        || (engine->esam_fields.choice == ND_DL698_ESAM_RN_MAC)) {
        engine->session.rn_len =
            (stored_rn > (uint16_t)sizeof(engine->session.rn))
                ? (uint8_t)sizeof(engine->session.rn)
                : (uint8_t)stored_rn;
    }
    request->service = engine->apdu[data_offset];
    *inner_offset = (uint16_t)(data_offset + 1u);
    /* The verification byte and the SID/attach/MAC fields follow the data
     * unit inside the same APDU. Bound the inner parse to the protected data
     * so those mechanism bytes are not read as part of the inner request. */
    inner_len = (response_len != 0u) ? response_len
                                     : (uint16_t)wire.data.len;
    if ((inner_len != 0u)
        && ((uint32_t)data_offset + inner_len <= engine->apdu_len)) {
        engine->apdu_len = (uint16_t)(data_offset + inner_len);
    }
    return 1;
}

static void handle_request(nd698_engine_t *engine, nd_span_t apdu)
{
    nd698_request_t *request = &engine->request;
    uint8_t security_wrapped = 0;
    uint16_t offset = 1;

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
    request->service = engine->apdu[0];

    if ((request->service == ND698_SVC_SECURITY_REQUEST)
        || (request->service == ND698_SVC_SECURITY_RESPONSE)) {
        if (!security_unwrap(engine, apdu, &offset)) {
            return;
        }
        security_wrapped = 1;
    }

    if (request->service == ND698_SVC_CONNECT_REQUEST) {
        handle_connect(engine);
        return;
    }
    if (request->service == ND698_SVC_RELEASE_REQUEST) {
        handle_release(engine);
        return;
    }
    if (request->service == ND698_SVC_REPORT_RESPONSE) {
        /* Report ack: the legacy gatekeeper consumed it and sent nothing.
         * Confirming the reported record is the report policy path. */
        return;
    }
    handle_inner(engine, offset, security_wrapped, &engine->esam_fields);
}

nd698_engine_rx_t nd698_engine_feed(void *storage, uint8_t byte)
{
    nd698_engine_t *engine = storage;
    nd698_rx_event_t event;

    if ((engine == NULL) || engine->pending) {
        return ND698_RX_NEED_MORE;
    }
    if (engine->rx.phase == ND698_RX_PAYLOAD) {
        if (engine->payload_len < sizeof(engine->response)) {
            engine->response[engine->payload_len++] = byte;
        } else {
            reset_frame(engine);
            return ND698_RX_NEED_MORE;
        }
    }
    event = nd698_frame_rx_step(&engine->rx, byte);
    if (event == ND698_RX_EV_FRAME_OK) {
        uint8_t confirm[2] = { 0, 0 };
        uint16_t confirm_len = 0;
        nd698_seg_result_t seg;
        uint8_t segmented = ND698_IS_SEGMENT(engine->rx.ctrl) ? 1u : 0u;

        if (!segmented) {
            if (engine->payload_len > sizeof(engine->apdu)) {
                reset_frame(engine);
                return ND698_RX_NEED_MORE;
            }
            memcpy(engine->apdu, engine->response, engine->payload_len);
            engine->apdu_len = engine->payload_len;
            reset_frame(engine);
            handle_request(engine, (nd_span_t){ engine->apdu,
                                               engine->apdu_len });
            return engine->pending ? ND698_RX_FRAME_READY
                                   : ND698_RX_NEED_MORE;
        }
        if (engine->payload_len >= 2u) {
            uint16_t field = (uint16_t)(engine->response[0]
                                        | ((uint16_t)engine->response[1] << 8));
            if (ND698_SEGMENT_TYPE(field) == ND698_SEGMENT_CONFIRM) {
                if (engine->tx_active
                    && (ND698_SEGMENT_NO(field)
                        == (uint16_t)(engine->tx_segment_no & 0x0fffu))) {
                    engine->tx_segment_no++;
                    tx_build_next(engine);
                }
                reset_frame(engine);
                return engine->pending ? ND698_RX_FRAME_READY
                                       : ND698_RX_NEED_MORE;
            }
            if (engine->tx_active) {
                tx_reset(engine);
            }
        }
        seg = nd698_segment_rx_step(
            &engine->segment, engine->apdu, sizeof(engine->apdu),
            engine->response, engine->payload_len, confirm, &confirm_len);
        reset_frame(engine);
        if (seg == ND698_SEG_CONFIRM) {
            engine->response_ctrl = (uint8_t)(engine->rx.ctrl | 0x80u);
            engine->response[0] = confirm[0];
            engine->response[1] = confirm[1];
            engine->response_len = confirm_len;
            engine->pending = 1;
            return ND698_RX_FRAME_READY;
        }
        if (seg == ND698_SEG_COMPLETE) {
            engine->apdu_len = engine->segment.apdu_len;
            handle_request(engine, (nd_span_t){ engine->apdu,
                                               engine->apdu_len });
            return engine->pending ? ND698_RX_FRAME_READY
                                   : ND698_RX_NEED_MORE;
        }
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
    sink.items = engine->effects;
    sink.capacity = 8;
    sink.count = engine->effect_count;
    sink.dropped = &engine->dropped;
    nd698_session_tick(&engine->session, now_seconds, &sink);
    engine->effect_count = sink.count;
}

int nd698_engine_take_response(void *storage, nd_mut_span_t out)
{
    nd698_engine_t *engine = storage;
    int length;

    if ((engine == NULL) || !engine->pending) {
        return 0;
    }
    if (engine->response_len > out.cap) {
        return -1;
    }
    memcpy(out.ptr, engine->response, engine->response_len);
    length = (int)engine->response_len;
    engine->pending = 0;
    if (engine->tx_active
        && ((engine->response_ctrl & 0x20u) != 0u)
        && (engine->tx_phase == (uint8_t)ND698_TX_LAST)) {
        tx_reset(engine);
    }
    return length;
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
    sink.items = engine->effects;
    sink.capacity = 8;
    sink.count = engine->effect_count;
    sink.dropped = &engine->dropped;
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
