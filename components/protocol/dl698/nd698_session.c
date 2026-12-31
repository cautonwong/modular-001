#include "components/protocol/dl698/nd698_session.h"

#include <stddef.h>
#include <string.h>

#include "components/core/utils/utils.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_wire.h"
#include "components/protocol/dl698/nd698_link_seams.h"

__attribute__((weak)) nd_dl698_connect_status_t nd698_link_connect_password_check(
    void *ctx, const nd_dl698_connect_password_t *req)
{ (void)ctx; (void)req; return ND_DL698_CONNECT_BAD_PASSWORD; }

__attribute__((weak)) nd_dl698_connect_status_t nd698_link_connect_symmetry_consult(
    void *ctx, const nd_dl698_connect_symmetry_t *req)
{ (void)ctx; (void)req; return ND_DL698_CONNECT_NO_KEY; }

__attribute__((weak)) nd_dl698_connect_status_t nd698_link_connect_esam_session_info(
    void *ctx, const nd_dl698_connect_info_t *req, uint32_t *timeout_seconds)
{ (void)ctx; (void)req; (void)timeout_seconds; return ND_DL698_CONNECT_ESAM_INFO_ERROR; }
#ifdef __arm__
__attribute__((weak)) int nd698_link_apply_effect(
    void *meter, uint8_t kind, uint8_t client, uint8_t channel, uint32_t value)
{ (void)meter; (void)kind; (void)client; (void)channel; (void)value; return 0; }
#endif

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

    if ((channel == ND698_CHL_IR) || (channel == ND698_CHL_PLC)) {
        uint16_t size = (channel == ND698_CHL_IR) ? 200u : 255u;

        config.send_frm_size = size;
        config.recv_frm_size = size;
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
#ifdef __arm__
    if (nd698_link_apply_effect(sink->meter, (uint8_t)kind, client, channel, value) != 0) {
        sink->status = -1;
    }
#else
    if (sink->count < sink->capacity) {
        sink->items[sink->count].kind = kind;
        sink->items[sink->count].client = client;
        sink->items[sink->count].channel = channel;
        sink->items[sink->count].value = value;
        sink->count++;
    } else if (sink->dropped != NULL) {
        (*sink->dropped)++;
    }
#endif
}

/* The session's RN is authentication state; release, timeout and forced
 * disconnect must not leave it for a later session. */
static void clear_session_rn(nd698_session_t *session)
{
    nd_secure_wipe(session->rn, sizeof(session->rn));
    session->rn_len = 0;
}

static __attribute__((noinline)) uint32_t consult_value(uint32_t value, uint32_t fallback)
{
    return ((value - 1u) < fallback) ? value : fallback;
}

__attribute__((noinline))
static void consult(nd698_connect_t *connect, const uint8_t *p,
                    uint16_t factory_size)
{
    uint16_t raw_send = (uint16_t)(((uint16_t)p[26] << 8) | p[27]);
    uint16_t raw_recv = (uint16_t)(((uint16_t)p[28] << 8) | p[29]);
    uint16_t apdu = (uint16_t)(((uint16_t)p[31] << 8) | p[32]);
    uint32_t ctime = nd698_read_u32_be(p + 33);
    uint8_t *dst = (uint8_t *)connect
                   + offsetof(nd698_connect_t, protocal_conformance);
    const uint8_t *mask = (const uint8_t *)&factory_connect
                          + offsetof(nd698_connect_t, protocal_conformance);
    uint8_t i;

    for (i = 0; i < 24; i++) {
        dst[i] = (uint8_t)(p[2 + i] & mask[i]);
    }
    connect->send_frm_size = (uint16_t)consult_value(raw_recv, factory_size);
    connect->recv_frm_size = (uint16_t)consult_value(raw_send, factory_size);
    connect->client_win_size = (uint8_t)consult_value(
        p[30], factory_connect.client_win_size);
    connect->client_apdu_size = (uint16_t)consult_value(
        apdu, factory_connect.client_apdu_size);
    connect->connect_time = consult_value(ctime,
                                          factory_connect.connect_time);
}

static void put_u16_be(uint8_t *p, uint16_t v)
{ p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put_u32_be(uint8_t *p, uint32_t v)
{ put_u16_be(p, (uint16_t)(v >> 16)); put_u16_be(p + 2, (uint16_t)v); }

static int write_head(const nd698_connect_t *cfg, nd_mut_span_t out,
                      uint16_t *len)
{
    uint8_t *p = out.ptr;

    if (out.cap < 69) {
        return -1;
    }
    memset(p, 0x30, 32);
    put_u16_be(p + 32, cfg->pro_ver);
    memcpy(p + 34, cfg->protocal_conformance, 8); memcpy(p + 42, cfg->function_conformance, 16);
    put_u16_be(p + 58, cfg->send_frm_size);
    put_u16_be(p + 60, cfg->recv_frm_size);
    p[62] = cfg->client_win_size;
    put_u16_be(p + 63, cfg->client_apdu_size);
    put_u32_be(p + 65, cfg->connect_time);
    *len = 69;
    return 0;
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
    form = axdr_decode(ND698_TYPE_VISIBLE_STRING, p + 1,
                       (uint16_t)(available - 1u), &payload);
    if ((form == 0) || ((uint32_t)1 + form + payload > available)) {
        return -1;
    }
    *data = p + 1 + form;
    *data_len = payload;
    return 0;
}

typedef struct {
    nd698_session_t *session;
    const nd698_engine_bind_t *bind;
    nd698_effect_sink_t *effects;
    const uint8_t *body;
    nd_mut_span_t out;
    uint32_t now;
    uint8_t client;
    uint8_t channel;
} session_start_args_t;

static void session_start(const session_start_args_t *args,
                          uint8_t invalidate_term, uint32_t current)
{
    nd698_session_t *session = args->session;
    const nd698_engine_bind_t *bind = args->bind;
    nd698_effect_sink_t *effects = args->effects;
    const uint8_t *body = args->body;
    nd_mut_span_t out = args->out;
    uint32_t now = args->now;
    uint8_t client = args->client;
    uint8_t channel = args->channel;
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
#ifdef __arm__
    status = nd698_link_connect_esam_session_info(bind->meter, &info_req, &timeout);
#else
    status = ((bind->connect_port != NULL)
              && (bind->connect_port->esam_session_info != NULL))
                 ? bind->connect_port->esam_session_info(bind->connect_ctx,
                                                         &info_req, &timeout)
                 : nd698_link_connect_esam_session_info(bind->connect_ctx,
                                                        &info_req, &timeout);
#endif
    if (status != ND_DL698_CONNECT_OK) {
        timeout = 60 * nd698_read_u32_be(info);
    }
    if (timeout == 0) {
        timeout = current;
    }
    if (current > timeout) {
        put_u32_be(out.ptr + 65, timeout);
        connect_timeout = timeout;
    }
    push_effect(effects, ND698_EFFECT_CONNECT_DEADLINE, client, channel,
                connect_timeout);
    push_effect(effects, ND698_EFFECT_ESAM_DEADLINE, client, channel, timeout);
    {
        static const uint8_t tail_kinds[] = { ND698_EFFECT_CONNECT_SET,
            ND698_EFFECT_PROGRAM_LIST_CLEAR, ND698_EFFECT_TERM_AUTH_CLEAR };
        for (uint8_t i = 0; i < (uint8_t)(2u + invalidate_term); i++)
            push_effect(effects, (nd698_effect_kind_t)tail_kinds[i], client, channel, 0);
    }
    session->phase = ND698_SESSION_CONNECTED;
    session->client_index = client;
    session->channel = channel;
    session->connect_deadline = (connect_timeout != 0) ? now + connect_timeout : 0;
    session->esam_deadline = (timeout != 0) ? now + timeout : 0;
}

/* Refused CONNECT before the body is consulted: current head plus the DAR. */
static int connect_refuse(nd698_session_t *session,
                                                    nd_mut_span_t out,
                                                    uint16_t *out_len,
                                                    uint8_t result)
{
    if (write_head(&session->cfg, out, out_len) != 0) {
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
    memcpy(&session->cfg, saved, sizeof(*saved));
    return 1;
}

__attribute__((noinline)) int nd698_session_connect(nd698_session_t *session,
                          const nd698_engine_bind_t *bind,
                          uint8_t client_index, uint8_t channel, uint8_t ca,
                          uint8_t sa_type_raw, uint32_t now_seconds,
                          nd_span_t request,
                          nd_mut_span_t out, uint16_t *out_len,
                          nd698_effect_sink_t *effects)
{
    nd698_connect_t saved;
    int status;
    int result;
    uint16_t factory_size;
    uint8_t mode;
    uint8_t accept_invalidate;
    uint32_t accept_current;

    *out_len = 0;
    if (sa_type_raw == ND698_SA_GENERAL) {
        return connect_refuse(session, out, out_len, DAR_OTHERS_ERROR);
    }
    if (request.len < 38) {
        return -1;
    }
    mode = request.ptr[37];
    if (mode >= ND698_CONNECT_MODE_MAX) {
        return connect_refuse(session, out, out_len, DAR_OTHERS_ERROR);
    }

    memcpy(&saved, &session->cfg, sizeof(saved));
    session->cfg.connect_mode = mode;
    factory_size = (channel == ND698_CHL_IR) ? 200u
                   : ((channel == ND698_CHL_PLC) ? 255u : 0x200u);
    consult(&session->cfg, request.ptr, factory_size);

    if (write_head(&session->cfg, out, out_len) != 0) {
        return -1;
    }
    result = DAR_OTHERS_ERROR;
    session_start_args_t start_args = {
        .session = session,
        .bind = bind,
        .effects = effects,
        .body = request.ptr,
        .out = out,
        .now = now_seconds,
        .client = client_index,
        .channel = channel
    };

    switch (mode) {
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
#ifdef __arm__
            status = nd698_link_connect_password_check(bind->meter, &req);
#else
            status = (bind->connect_port != NULL
                      && bind->connect_port->password_check != NULL)
                     ? bind->connect_port->password_check(bind->connect_ctx,
                                                          &req)
                     : nd698_link_connect_password_check(bind->connect_ctx,
                                                         &req);
#endif
        } else {
            status = ND_DL698_CONNECT_BAD_PASSWORD;
        }
        if (status == ND_DL698_CONNECT_OK) {
            write_result(out, out_len, 0, 0);
            accept_current = meter_connect_timeout(bind, client_index);
            accept_invalidate = 0;
            goto accept;
        }
        result = DL698_SEC_PASSWORD_ERR;
        break;
    }
    case ND698_CONNECT_SYMMETRY: {
        nd_dl698_connect_symmetry_t req;
        uint8_t from_term = (uint8_t)(client_index == 1);
        uint8_t fixed_rn = from_term ? 64u : 48u;

        req.body = request.ptr + 1;
        req.body_len = 37;
        req.from_terminal = from_term;
        req.client_index = client_index;
        req.channel = channel;
        req.rn_out = bind->scratch.ptr;
        req.rn_capacity = bind->scratch.cap;
#ifdef __arm__
        status = (bind->scratch.ptr != NULL
                  && bind->scratch.cap >= (uint16_t)(fixed_rn + 4))
                 ? nd698_link_connect_symmetry_consult(bind->meter, &req)
                 : ND_DL698_CONNECT_NO_KEY;
#else
        status = (bind->scratch.ptr != NULL
                  && bind->scratch.cap >= (uint16_t)(fixed_rn + 4))
                 ? ((bind->connect_port != NULL
                     && bind->connect_port->symmetry_consult != NULL)
                        ? bind->connect_port->symmetry_consult(bind->connect_ctx, &req)
                        : nd698_link_connect_symmetry_consult(bind->connect_ctx, &req))
                 : ND_DL698_CONNECT_NO_KEY;
#endif
        if (status != ND_DL698_CONNECT_OK) {
            push_effect(effects, ND698_EFFECT_CONNECT_REJECT,
                        client_index, channel, 0);
            result = DL698_SEC_SYMMETRIC_DECODE_ERR;
            break;
        }
        write_result(out, out_len, 0, 1);
        if ((uint32_t)*out_len + 1u + fixed_rn + 1u + 4u > out.cap) {
            return -1;
        }
        {
            uint8_t *p = out.ptr + *out_len;
            *p++ = fixed_rn;
            memcpy(p, bind->scratch.ptr, fixed_rn);
            p += fixed_rn;
            *p++ = 4;
            memcpy(p, bind->scratch.ptr + fixed_rn, 4);
            *out_len = (uint16_t)(p + 4 - out.ptr);
        }
        accept_current = session->cfg.connect_time;
        accept_invalidate = from_term;
        goto accept;
    }
    case ND698_CONNECT_SIGNATURE:
        result = DL698_SEC_SIGNATURE_ERR;
        break;
    default:
        break;
    }
    return connect_reply(session, &saved, out, out_len, (uint8_t)result);
accept:
    session_start(&start_args, accept_invalidate, accept_current);
    push_effect(effects, ND698_EFFECT_CLIENT_ADDR_SET,
                client_index, channel, ca);
    return 1;
}

__attribute__((noinline))
static void session_stop(nd698_session_t *session)
{
    session->phase = ND698_SESSION_NONE;
    session->connect_deadline = 0;
    session->esam_deadline = 0;
    clear_session_rn(session);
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

__attribute__((noinline)) int nd698_session_release(nd698_session_t *session,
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
    session_stop(session);
    return 1;
}

void nd698_session_tick(nd698_session_t *session, uint32_t now, nd698_effect_sink_t *effects)
{
    uint32_t now_seconds = now;
    if (session->phase == ND698_SESSION_NONE) {
        return;
    }
    /* Deadline ticks wrap with the 32-bit second counter; compare by signed
     * difference so a deadline just past UINT32_MAX does not look expired
     * one second later. */
    if (((session->connect_deadline != 0)
         && ((int32_t)(now_seconds - session->connect_deadline) >= 0))
        || ((session->esam_deadline != 0) && ((int32_t)(now_seconds - session->esam_deadline) >= 0))) {
        push_effect(effects, ND698_EFFECT_SESSION_TIMEOUT, session->client_index, session->channel, 0);
        push_effect(effects, ND698_EFFECT_CONNECT_CLEAR, session->client_index, session->channel, 0);
        session_stop(session);
    }
}

int nd698_session_disconnect(nd698_session_t *session, const nd698_engine_bind_t *bind,
                             uint8_t client_index, uint8_t channel, nd698_effect_sink_t *effects)
{
    if ((client_index > 1u) || (channel >= ND698_CHL_NUM)) {
        return -1;
    }
    clear_effects(bind, effects, client_index, channel);
    if ((session->phase != ND698_SESSION_NONE) && (session->client_index == client_index)
        && (session->channel == channel)) session_stop(session);
    return 0;
}
