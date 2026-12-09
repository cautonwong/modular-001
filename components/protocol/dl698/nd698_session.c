#include "components/protocol/dl698/nd698_session.h"

#include <string.h>

#include "components/core/utils/utils.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_wire.h"
#include "domains/common/secure_wipe.h"

/* CONNECT mechanism modes on the wire. */
enum {
    ND698_CONNECT_NULL = 0,
    ND698_CONNECT_PASSWORD,
    ND698_CONNECT_SYMMETRY,
    ND698_CONNECT_SIGNATURE,
    ND698_CONNECT_MODE_MAX
};

static const nd698_connect_t factory_connect = {
    .pro_ver = 0x0016,
    .protocal_conformance = { 0xFF, 0xFF, 0xFF, 0xff, 0xc0, 0x00, 0x00, 0x00 },
    .function_conformance = { 0xFF, 0xFE, 0xC4, 0x00, 0x00, 0x00, 0x00, 0x00,
                              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },
    .send_frm_size = 0x0200,
    .recv_frm_size = 0x0200,
    .client_win_size = 0x01,
    .client_apdu_size = 0x07d0,
    .connect_time = 0x00001C20,
    .connect_mode = 0x02,
};

nd698_connect_t nd698_session_default_config(uint8_t channel)
{
    nd698_connect_t config = factory_connect;

    if (channel == ND698_CHL_IR) {
        config.send_frm_size = 200;
        config.recv_frm_size = 200;
    } else if (channel == ND698_CHL_PLC) {
        config.send_frm_size = 255;
        config.recv_frm_size = 255;
    }
    return config;
}

void nd698_session_init(nd698_session_t *session)
{
    memset(session, 0, sizeof(*session));
    session->phase = ND698_SESSION_NONE;
    session->cfg = nd698_session_default_config(ND698_CHL_PLC);
}

static void push_effect(nd698_effect_sink_t *sink, nd698_effect_kind_t kind,
                        uint8_t client, uint8_t channel, uint32_t value)
{
    if (sink->count < sink->capacity) {
        sink->items[sink->count].kind = kind;
        sink->items[sink->count].client = client;
        sink->items[sink->count].channel = channel;
        sink->items[sink->count].value = value;
        sink->count++;
    } else if (sink->dropped != NULL) {
        (*sink->dropped)++;
    }
}

/* The session's RN is authentication state; release, timeout and forced
 * disconnect must not leave it for a later session. */
static void clear_session_rn(nd698_session_t *session)
{
    nd_secure_wipe(session->rn, sizeof(session->rn));
    session->rn_len = 0;
}

static void parse_body(nd698_connect_t *connect, const uint8_t *p)
{
    connect->pro_ver = (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
    memcpy(connect->protocal_conformance, p + 2, 8);
    memcpy(connect->function_conformance, p + 10, 16);
    connect->send_frm_size = (uint16_t)(((uint16_t)p[26] << 8) | p[27]);
    connect->recv_frm_size = (uint16_t)(((uint16_t)p[28] << 8) | p[29]);
    connect->client_win_size = p[30];
    connect->client_apdu_size = (uint16_t)(((uint16_t)p[31] << 8) | p[32]);
    connect->connect_time = ((uint32_t)p[33] << 24) | ((uint32_t)p[34] << 16)
                            | ((uint32_t)p[35] << 8) | (uint32_t)p[36];
    connect->connect_mode = p[37];
}

static uint32_t consult_value(uint32_t value, uint32_t fallback)
{
    if ((value == 0) || (value > fallback)) {
        return fallback;
    }
    return value;
}

static void consistency_block(uint8_t *data, const uint8_t *cache,
                              const uint8_t *factory, uint8_t len)
{
    for (uint8_t i = 0; i < len; i++) {
        data[i] = (uint8_t)(cache[i] & factory[i]);
    }
}

static void consult(nd698_connect_t *connect, const nd698_connect_t *cache,
                    const nd698_connect_t *factory)
{
    consistency_block(connect->protocal_conformance,
                      cache->protocal_conformance,
                      factory->protocal_conformance, 8);
    consistency_block(connect->function_conformance,
                      cache->function_conformance,
                      factory->function_conformance, 16);
    connect->send_frm_size = consult_value(cache->recv_frm_size,
                                           factory->send_frm_size);
    connect->recv_frm_size = consult_value(cache->send_frm_size,
                                           factory->recv_frm_size);
    connect->client_win_size = (uint8_t)consult_value(cache->client_win_size,
                                                      factory->client_win_size);
    connect->client_apdu_size = (uint16_t)consult_value(cache->client_apdu_size,
                                                        factory->client_apdu_size);
    connect->connect_time = consult_value(cache->connect_time,
                                          factory->connect_time);
}

static int write_head(const nd698_connect_t *cfg, nd_mut_span_t out,
                      uint16_t *len, uint16_t *timeout_offset)
{
    nd_wire_w_t w;

    if (out.cap < 69) {
        return -1;
    }
    nd_w_init(&w, out);
    memset(w.ptr, 0x30, 32);
    w.len = 32;
    nd_w_u16_be(&w, cfg->pro_ver);
    nd_w_bytes(&w, cfg->protocal_conformance, 8);
    nd_w_bytes(&w, cfg->function_conformance, 16);
    nd_w_u16_be(&w, cfg->send_frm_size);
    nd_w_u16_be(&w, cfg->recv_frm_size);
    nd_w_u8(&w, cfg->client_win_size);
    nd_w_u16_be(&w, cfg->client_apdu_size);
    *timeout_offset = w.len;
    nd_w_u32_be(&w, cfg->connect_time);
    *len = w.len;
    return (w.err != 0u) ? -1 : 0;
}

static void write_result(nd_mut_span_t out, uint16_t *len, uint8_t result,
                         uint8_t attach)
{
    if ((uint32_t)*len + 2 <= out.cap) {
        out.ptr[*len] = result;
        out.ptr[*len + 1] = attach;
        *len = (uint16_t)(*len + 2);
    }
}

static uint32_t meter_connect_timeout(const nd698_engine_bind_t *bind,
                                      uint8_t client)
{
    if (bind->meter != NULL) {
        return (*nd_mb_connect_timeout_ptr(bind->meter))[client];
    }
    return 0;
}

/* Visible-string password after the 38-byte body. */
static int password_extract(nd_span_t request, const uint8_t **data,
                            uint16_t *data_len)
{
    const uint8_t *p;
    uint16_t available;
    uint16_t total;
    uint16_t payload = 0;
    uint16_t form;

    if (request.len <= 38) {
        return -1;
    }
    p = request.ptr + 38;
    available = (uint16_t)(request.len - 38);
    if ((available < 2) || (p[0] != ND698_TYPE_VISIBLE_STRING)) {
        return -1;
    }
    total = axdr_get_len(p, available);
    if ((total == 0) || (total > available)) {
        return -1;
    }
    form = axdr_decode(ND698_TYPE_VISIBLE_STRING, p + 1, (uint16_t)(available - 1u), &payload);
    if ((form == 0) || ((uint32_t)1 + form + payload > available)) {
        return -1;
    }
    *data = p + 1 + form;
    *data_len = payload;
    return 0;
}

static void session_start(nd698_session_t *session,
                          const nd698_engine_bind_t *bind,
                          uint8_t client, uint8_t channel,
                          uint8_t invalidate_term, const uint8_t *body,
                          uint32_t current, uint32_t now, nd_mut_span_t out,
                          uint16_t timeout_offset,
                          nd698_effect_sink_t *effects)
{
    uint8_t info[38];
    nd_dl698_connect_info_t info_req;
    nd_dl698_connect_status_t status = ND_DL698_CONNECT_ESAM_INFO_ERROR;
    uint32_t timeout = 0;
    uint32_t connect_timeout = current;

    memcpy(info, body, sizeof(info));
    info_req.client_index = client;
    info_req.channel = channel;
    info_req.info = info;
    info_req.info_capacity = (uint16_t)sizeof(info);
    if ((bind->connect_port != NULL)
        && (bind->connect_port->esam_session_info != NULL)) {
        status = bind->connect_port->esam_session_info(bind->connect_ctx,
                                                       &info_req, &timeout);
    }
    if (status != ND_DL698_CONNECT_OK) {
        timeout = 60 * (((uint32_t)info[0] << 24) | ((uint32_t)info[1] << 16)
                        | ((uint32_t)info[2] << 8) | (uint32_t)info[3]);
    }

    if (timeout == 0) {
        timeout = current;
    }
    if (current > timeout) {
        mem_swap_cpy(out.ptr + timeout_offset, (uint8_t *)&timeout, 4);
        connect_timeout = timeout;
    }
    push_effect(effects, ND698_EFFECT_CONNECT_DEADLINE, client, channel,
                connect_timeout);
    push_effect(effects, ND698_EFFECT_ESAM_DEADLINE, client, channel, timeout);
    push_effect(effects, ND698_EFFECT_CONNECT_SET, client, channel, 0);
    push_effect(effects, ND698_EFFECT_PROGRAM_LIST_CLEAR, client, channel, 0);
    if (invalidate_term) {
        push_effect(effects, ND698_EFFECT_TERM_AUTH_CLEAR, client, channel, 0);
    }

    session->phase = ND698_SESSION_CONNECTED;
    session->client_index = client;
    session->channel = channel;
    session->connect_deadline =
        (connect_timeout != 0) ? now + connect_timeout : 0;
    session->esam_deadline = (timeout != 0) ? now + timeout : 0;
}

/* Refused CONNECT before the body is consulted: current head plus the DAR. */
static int connect_refuse(nd698_session_t *session, nd_mut_span_t out,
                          uint16_t *out_len, uint8_t result)
{
    uint16_t timeout_offset = 0;

    if (write_head(&session->cfg, out, out_len, &timeout_offset) != 0) {
        return -1;
    }
    write_result(out, out_len, result, 0);
    return 1;
}

/* Refused CONNECT after the body was consulted: answer and drop the trial
 * configuration so the next session starts from the saved one. */
static int connect_reply(nd698_session_t *session,
                         const nd698_connect_t *saved, nd_mut_span_t out,
                         uint16_t *out_len, uint8_t result)
{
    write_result(out, out_len, result, 0);
    session->cfg = *saved;
    return 1;
}

int nd698_session_connect(nd698_session_t *session,
                          const nd698_engine_bind_t *bind,
                          uint8_t client_index, uint8_t channel, uint8_t ca,
                          uint8_t sa_type_raw, uint32_t now_seconds,
                          nd_span_t request,
                          nd_mut_span_t out, uint16_t *out_len,
                          nd698_effect_sink_t *effects)
{
    nd698_connect_t saved;
    nd698_connect_t body;
    uint16_t timeout_offset = 0;
    int status;

    *out_len = 0;
    if (sa_type_raw == ND698_SA_GENERAL) {
        return connect_refuse(session, out, out_len, DAR_OTHERS_ERROR);
    }
    if (request.len < 38) {
        return -1;
    }
    parse_body(&body, request.ptr);
    if (body.connect_mode >= ND698_CONNECT_MODE_MAX) {
        return connect_refuse(session, out, out_len, DAR_OTHERS_ERROR);
    }

    saved = session->cfg;
    session->cfg.connect_mode = body.connect_mode;
    nd698_connect_t factory = nd698_session_default_config(channel);
    consult(&session->cfg, &body, &factory);

    if (write_head(&session->cfg, out, out_len, &timeout_offset) != 0) {
        return -1;
    }
    switch (body.connect_mode) {
    case ND698_CONNECT_NULL:
        return connect_reply(session, &saved, out, out_len,
                             DAR_OTHERS_ERROR);
    case ND698_CONNECT_PASSWORD: {
        const uint8_t *password = NULL;
        uint16_t password_len = 0;
        nd_dl698_connect_password_t req;

        status = password_extract(request, &password, &password_len);
        if (status == 0) {
            req.password.ptr = password;
            req.password.len = password_len;
            req.client_index = client_index;
            req.channel = channel;
            status = (bind->connect_port != NULL
                      && bind->connect_port->password_check != NULL)
                     ? bind->connect_port->password_check(bind->connect_ctx,
                                                          &req)
                     : ND_DL698_CONNECT_BAD_PASSWORD;
        } else {
            status = ND_DL698_CONNECT_BAD_PASSWORD;
        }
        if (status == ND_DL698_CONNECT_OK) {
            write_result(out, out_len, 0, 0);
            session_start(session, bind, client_index, channel, 0,
                          request.ptr,
                          meter_connect_timeout(bind, client_index),
                          now_seconds, out, timeout_offset, effects);
            push_effect(effects, ND698_EFFECT_CLIENT_ADDR_SET,
                        client_index, channel, ca);
            return 1;
        }
        return connect_reply(session, &saved, out, out_len,
                             DL698_SEC_PASSWORD_ERR);
    }    case ND698_CONNECT_SYMMETRY: {
        nd_dl698_connect_symmetry_t req;
        uint8_t fixed_rn = (client_index == 1) ? 64 : 48;

        req.body = request.ptr + 1;
        req.body_len = 37;
        req.from_terminal = (uint8_t)(client_index == 1);
        req.client_index = client_index;
        req.channel = channel;
        req.rn_out = bind->scratch.ptr;
        req.rn_capacity = bind->scratch.cap;
        status = (bind->connect_port != NULL
                  && bind->connect_port->symmetry_consult != NULL
                  && bind->scratch.ptr != NULL
                  && bind->scratch.cap >= (uint16_t)(fixed_rn + 4))
                 ? bind->connect_port->symmetry_consult(bind->connect_ctx,
                                                        &req)
                 : ND_DL698_CONNECT_NO_KEY;
        if (status == ND_DL698_CONNECT_OK) {
            write_result(out, out_len, 0, 1);
            if ((uint32_t)*out_len + 1 + fixed_rn + 1 + 4 <= out.cap) {
                out.ptr[(*out_len)++] = fixed_rn;
                memcpy(out.ptr + *out_len, bind->scratch.ptr, fixed_rn);
                *out_len = (uint16_t)(*out_len + fixed_rn);
                out.ptr[(*out_len)++] = 4;
                memcpy(out.ptr + *out_len,
                       bind->scratch.ptr + fixed_rn, 4);
                *out_len = (uint16_t)(*out_len + 4);
            } else {
                return -1;
            }
            session_start(session, bind, client_index, channel,
                          (uint8_t)(client_index == 1), request.ptr,
                          session->cfg.connect_time, now_seconds, out,
                          timeout_offset, effects);
            push_effect(effects, ND698_EFFECT_CLIENT_ADDR_SET,
                        client_index, channel, ca);
            return 1;
        }
        push_effect(effects, ND698_EFFECT_CONNECT_REJECT,
                    client_index, channel, 0);
        return connect_reply(session, &saved, out, out_len,
                             DL698_SEC_SYMMETRIC_DECODE_ERR);
    }
    case ND698_CONNECT_SIGNATURE:
        return connect_reply(session, &saved, out, out_len,
                             DL698_SEC_SIGNATURE_ERR);
    default:
        return connect_reply(session, &saved, out, out_len,
                             DAR_OTHERS_ERROR);
    }
}

/* Release and forced disconnect share the legacy effect pair. */
static void clear_effects(const nd698_engine_bind_t *bind,
                          nd698_effect_sink_t *effects, uint8_t client,
                          uint8_t channel)
{
    uint8_t other_connected = 0;

    if (bind->meter != NULL) {
        other_connected =
            (*nd_mb_connect_status_ptr(bind->meter))[client ^ 1u];
    }
    push_effect(effects, ND698_EFFECT_CONNECT_CLEAR, client, channel, 0);
    if (!other_connected) {
        push_effect(effects, ND698_EFFECT_PROGRAM_LIST_CLEAR, client, channel,
                    0);
    }
}

int nd698_session_release(nd698_session_t *session,
                          const nd698_engine_bind_t *bind,
                          uint8_t client_index, uint8_t channel,
                          nd_mut_span_t out, uint16_t *out_len,
                          nd698_effect_sink_t *effects)
{
    if (out.cap < 1) {
        return -1;
    }
    out.ptr[0] = 0;
    *out_len = 1;

    clear_effects(bind, effects, client_index, channel);
    session->phase = ND698_SESSION_NONE;
    session->connect_deadline = 0;
    session->esam_deadline = 0;
    clear_session_rn(session);
    return 1;
}

void nd698_session_tick(nd698_session_t *session, uint32_t now_seconds,
                        nd698_effect_sink_t *effects)
{
    if (session->phase == ND698_SESSION_NONE) {
        return;
    }
    /* Deadline ticks wrap with the 32-bit second counter; compare by signed
     * difference so a deadline just past UINT32_MAX does not look expired
     * one second later. */
    if (((session->connect_deadline != 0)
         && ((int32_t)(now_seconds - session->connect_deadline) >= 0))
        || ((session->esam_deadline != 0)
            && ((int32_t)(now_seconds - session->esam_deadline) >= 0))) {
        push_effect(effects, ND698_EFFECT_SESSION_TIMEOUT,
                    session->client_index, session->channel, 0);
        push_effect(effects, ND698_EFFECT_CONNECT_CLEAR,
                    session->client_index, session->channel, 0);
        session->phase = ND698_SESSION_NONE;
        session->connect_deadline = 0;
        session->esam_deadline = 0;
        clear_session_rn(session);
    }
}

int nd698_session_disconnect(nd698_session_t *session,
                             const nd698_engine_bind_t *bind,
                             uint8_t client_index, uint8_t channel,
                             nd698_effect_sink_t *effects)
{
    if ((client_index > 1u) || (channel >= ND698_CHL_NUM)) {
        return -1;
    }
    clear_effects(bind, effects, client_index, channel);
    if ((session->phase != ND698_SESSION_NONE)
        && (session->client_index == client_index)
        && (session->channel == channel)) {
        session->phase = ND698_SESSION_NONE;
        session->connect_deadline = 0;
        session->esam_deadline = 0;
        clear_session_rn(session);
    }
    return 0;
}
