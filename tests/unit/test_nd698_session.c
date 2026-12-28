#include "unity.h"

#include <string.h>

#include "components/core/ports/meter_base_queries.h"
#include "support/fake_mb.h"
#include "components/protocol/dl698/nd698_session.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_connect_security_port.h"

static uint8_t password_ok;
static uint8_t symmetry_ok;
static uint32_t info_timeout;
static nd_dl698_connect_status_t info_status;
static uint32_t dropped;
static uint32_t *meter_timeout;
static uint8_t *meter_status;
static uint8_t fake_meter_ctx;
static uint8_t scratch[80];
static const uint8_t port_password[8] = {
    0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88
};
static int port_parameter_result;
static unsigned port_parameter_calls;
static int port_stored_all_ff;

int dl698_parameter_read(void *ctx, dl698_parameter_t parameter,
                         uint8_t *buffer, size_t length)
{
    (void)ctx;
    port_parameter_calls++;
    if (parameter != DL698_PARAM_CONNECT_PASSWORD
        || length != sizeof(port_password)
        || port_parameter_result != 0) {
        return -1;
    }
    memcpy(buffer, port_password, sizeof(port_password));
    if (port_stored_all_ff) {
        memset(buffer, 0xFF, sizeof(port_password));
    }
    return 0;
}

int esam_consult_key(void *instance, uint8_t cmd, uint8_t *p)
{
    (void)instance;
    (void)cmd;
    (void)p;
    return 0;
}

int read_esam_info(void *instance, uint8_t *esam_info, uint16_t capacity,
                   uint8_t index)
{
    (void)instance;
    (void)esam_info;
    (void)capacity;
    (void)index;
    return 0;
}

void setUp(void)
{
    password_ok = 1;
    symmetry_ok = 1;
    info_timeout = 120;
    info_status = ND_DL698_CONNECT_OK;
    dropped = 0;
    port_parameter_result = 0;
    port_parameter_calls = 0;
    port_stored_all_ff = 0;
    test_meter_base_reset();
    meter_timeout = test_meter_base_connect_timeout();
    meter_status = test_meter_base_connect_status();
    meter_timeout[0] = 300;
    meter_timeout[1] = 300;
    memset(scratch, 0, sizeof(scratch));
}

void tearDown(void)
{
}

static nd_dl698_connect_status_t fake_password(
    void *ctx, const nd_dl698_connect_password_t *req)
{
    (void)ctx;
    if (!password_ok) {
        return ND_DL698_CONNECT_BAD_PASSWORD;
    }
    return (req->password.len == 8) ? ND_DL698_CONNECT_OK
                                    : ND_DL698_CONNECT_BAD_PASSWORD;
}

static nd_dl698_connect_status_t fake_symmetry(
    void *ctx, const nd_dl698_connect_symmetry_t *req)
{
    (void)ctx;
    if (!symmetry_ok) {
        return ND_DL698_CONNECT_NO_KEY;
    }
    for (uint16_t i = 0; i < 64; i++) {
        req->rn_out[i] = (uint8_t)(0xa0 + i);
    }
    for (uint16_t i = 0; i < 4; i++) {
        req->rn_out[64 + i] = (uint8_t)(0xe0 + i);
    }
    return ND_DL698_CONNECT_OK;
}

static nd_dl698_connect_status_t fake_info(
    void *ctx, const nd_dl698_connect_info_t *req, uint32_t *timeout_seconds)
{
    (void)ctx;
    (void)req;
    if (info_status == ND_DL698_CONNECT_OK) {
        *timeout_seconds = info_timeout;
    }
    return info_status;
}

static const nd_dl698_connect_security_port_t fake_port = {
    .password_check = fake_password,
    .symmetry_consult = fake_symmetry,
    .esam_session_info = fake_info,
};

static void make_body(uint8_t body[38], uint8_t mode, uint16_t send,
                      uint16_t recv, uint32_t connect_time)
{
    memset(body, 0, 38);
    body[0] = 0x00;
    body[1] = 0x16;
    body[26] = (uint8_t)(send >> 8);
    body[27] = (uint8_t)send;
    body[28] = (uint8_t)(recv >> 8);
    body[29] = (uint8_t)recv;
    body[30] = 1;
    body[31] = 0x07;
    body[32] = 0xd0;
    body[33] = (uint8_t)(connect_time >> 24);
    body[34] = (uint8_t)(connect_time >> 16);
    body[35] = (uint8_t)(connect_time >> 8);
    body[36] = (uint8_t)connect_time;
    body[37] = mode;
}

static nd698_engine_bind_t make_bind(void)
{
    nd698_engine_bind_t bind;

    memset(&bind, 0, sizeof(bind));
    bind.connect_port = &fake_port;
    bind.meter = &fake_meter_ctx;
    bind.scratch.ptr = scratch;
    bind.scratch.cap = sizeof(scratch);
    bind.channel = ND698_CHL_RS485_1;
    return bind;
}

static uint8_t has_effect(const nd698_effect_sink_t *sink,
                          nd698_effect_kind_t kind)
{
    for (uint8_t i = 0; i < sink->count; i++) {
        if (sink->items[i].kind == kind) {
            return 1;
        }
    }
    return 0;
}

static uint32_t effect_value(const nd698_effect_sink_t *sink,
                             nd698_effect_kind_t kind)
{
    for (uint8_t i = 0; i < sink->count; i++) {
        if (sink->items[i].kind == kind) {
            return sink->items[i].value;
        }
    }
    return 0;
}

static void test_password_connect_builds_head_and_effects(void)
{
    uint8_t request[38 + 10];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };
    uint16_t out_len = 0;

    make_body(request, 1, 0x0100, 0x0200, 0x0100);
    request[38] = ND698_TYPE_VISIBLE_STRING;
    request[39] = 8;
    memset(request + 40, 0x11, 8);

    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 0, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    TEST_ASSERT_EQUAL_UINT16(71, out_len);
    for (uint8_t i = 0; i < 32; i++) {
        TEST_ASSERT_EQUAL_UINT8(0x30, out[i]);
    }
    TEST_ASSERT_EQUAL_UINT8(0x00, out[32]);
    TEST_ASSERT_EQUAL_UINT8(0x16, out[33]);
    TEST_ASSERT_EQUAL_UINT8(0x02, out[58]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[59]);
    TEST_ASSERT_EQUAL_UINT8(0x01, out[60]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[61]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[65]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[66]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[67]);
    TEST_ASSERT_EQUAL_UINT8(0x78, out[68]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[69]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[70]);

    TEST_ASSERT_EQUAL_INT(ND698_SESSION_CONNECTED, session.phase);
    TEST_ASSERT_EQUAL_UINT32(220, session.connect_deadline);
    TEST_ASSERT_EQUAL_UINT32(220, session.esam_deadline);
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_CONNECT_SET));
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_CONNECT_DEADLINE));
    TEST_ASSERT_EQUAL_UINT32(120, effect_value(&sink,
                                               ND698_EFFECT_CONNECT_DEADLINE));
    TEST_ASSERT_EQUAL_UINT32(120, effect_value(&sink,
                                               ND698_EFFECT_ESAM_DEADLINE));
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_ESAM_DEADLINE));
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_PROGRAM_LIST_CLEAR));
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_CLIENT_ADDR_SET));
}

static void test_password_failure_reports_and_restores_config(void)
{
    uint8_t request[38 + 10];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };
    uint16_t out_len = 0;

    make_body(request, 1, 0x0100, 0x0200, 0x0100);
    request[38] = ND698_TYPE_VISIBLE_STRING;
    request[39] = 8;
    memset(request + 40, 0x11, 8);
    password_ok = 0;

    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 0, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    TEST_ASSERT_EQUAL_UINT16(71, out_len);
    TEST_ASSERT_EQUAL_UINT8(DL698_SEC_PASSWORD_ERR, out[69]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[70]);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_EQUAL_UINT8(0x02, session.cfg.connect_mode);
    TEST_ASSERT_FALSE(has_effect(&sink,
                                 ND698_EFFECT_CONNECT_SET));
}

static void test_symmetry_connect_writes_rn_mac_tail(void)
{
    uint8_t request[38];
    uint8_t out[200];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };
    uint16_t out_len = 0;

    make_body(request, 2, 0x0100, 0x0200, 0x0100);
    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 1, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    TEST_ASSERT_EQUAL_UINT16(71 + 1 + 64 + 1 + 4, out_len);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[69]);
    TEST_ASSERT_EQUAL_UINT8(0x01, out[70]);
    TEST_ASSERT_EQUAL_UINT8(64, out[71]);
    TEST_ASSERT_EQUAL_UINT8(0xa0, out[72]);
    TEST_ASSERT_EQUAL_UINT8(4, out[72 + 64]);
    TEST_ASSERT_EQUAL_UINT8(0xa0 + 64, out[72 + 64 + 1]);
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_TERM_AUTH_CLEAR));
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_CLIENT_ADDR_SET));
}

static void test_symmetry_failure_rejects_without_clearing_esam(void)
{
    uint8_t request[38];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };
    uint16_t out_len = 0;

    make_body(request, 2, 0x0100, 0x0200, 0x0100);
    symmetry_ok = 0;
    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 0, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    TEST_ASSERT_EQUAL_UINT8(DL698_SEC_SYMMETRIC_DECODE_ERR, out[69]);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_TRUE(has_effect(&sink, ND698_EFFECT_CONNECT_REJECT));
    TEST_ASSERT_FALSE(has_effect(&sink, ND698_EFFECT_CONNECT_CLEAR));
}

static void test_release_clears_and_requests_program_list_clear(void)
{
    uint8_t out[8];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };
    uint16_t out_len = 0;

    nd698_session_init(&session);
    session.phase = ND698_SESSION_CONNECTED;
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_release(&session, &bind, 0, ND698_CHL_RS485_1,
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    TEST_ASSERT_EQUAL_UINT16(1, out_len);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[0]);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_CONNECT_CLEAR));
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_PROGRAM_LIST_CLEAR));
}

static void test_tick_emits_session_timeout(void)
{
    uint8_t request[38 + 10];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };
    uint16_t out_len = 0;

    info_timeout = 10;
    make_body(request, 1, 0x0100, 0x0200, 0x0100);
    request[38] = ND698_TYPE_VISIBLE_STRING;
    request[39] = 8;
    memset(request + 40, 0x11, 8);
    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 0, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    sink.count = 0;
    nd698_session_tick(&session, 109, &sink);
    TEST_ASSERT_EQUAL_UINT8(0, sink.count);
    nd698_session_tick(&session, 110, &sink);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_SESSION_TIMEOUT));
    TEST_ASSERT_TRUE(has_effect(&sink,
                                ND698_EFFECT_CONNECT_CLEAR));
}

static void assert_rn_wiped(const nd698_session_t *session)
{
    unsigned i;

    for (i = 0; i < sizeof(session->rn); i++) {
        TEST_ASSERT_EQUAL_UINT8(0x00, session->rn[i]);
    }
    TEST_ASSERT_EQUAL_UINT8(0, session->rn_len);
}

static void test_release_timeout_and_disconnect_wipe_the_rn(void)
{
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };
    uint16_t out_len = 0;
    uint8_t out[8] = { 0 };

    nd698_session_init(&session);
    session.phase = ND698_SESSION_CONNECTED;
    memset(session.rn, 0xA5, sizeof(session.rn));
    session.rn_len = 16;
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_release(&session, &bind, 0, ND698_CHL_RS485_1,
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    assert_rn_wiped(&session);

    nd698_session_init(&session);
    session.phase = ND698_SESSION_CONNECTED;
    session.esam_deadline = 5;
    memset(session.rn, 0xA5, sizeof(session.rn));
    session.rn_len = 16;
    nd698_session_tick(&session, 5, &sink);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    assert_rn_wiped(&session);

    nd698_session_init(&session);
    session.phase = ND698_SESSION_CONNECTED;
    session.client_index = 0;
    session.channel = ND698_CHL_RS485_1;
    memset(session.rn, 0xA5, sizeof(session.rn));
    session.rn_len = 16;
    TEST_ASSERT_EQUAL_INT(
        0, nd698_session_disconnect(&session, &bind, 0, ND698_CHL_RS485_1,
                                    &sink));
    assert_rn_wiped(&session);
}

static void test_esam_info_error_falls_back_to_body_seconds(void)
{
    uint8_t request[38 + 10];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };
    uint16_t out_len = 0;

    info_status = ND_DL698_CONNECT_ESAM_INFO_ERROR;
    make_body(request, 1, 0x0100, 0x0200, 0x0100);
    request[0] = 0;
    request[1] = 0;
    request[2] = 0;
    request[3] = 2;
    request[38] = ND698_TYPE_VISIBLE_STRING;
    request[39] = 8;
    memset(request + 40, 0x11, 8);
    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 0, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    TEST_ASSERT_EQUAL_UINT32(220, session.esam_deadline);
    TEST_ASSERT_EQUAL_UINT32(120,
                             effect_value(&sink, ND698_EFFECT_ESAM_DEADLINE));
}

static void test_stored_timeout_below_esam_is_kept(void)
{
    uint8_t request[38 + 10];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };
    uint16_t out_len = 0;

    info_timeout = 600;
    meter_timeout[0] = 100;
    make_body(request, 1, 0x0100, 0x0200, 0x0100);
    request[38] = ND698_TYPE_VISIBLE_STRING;
    request[39] = 8;
    memset(request + 40, 0x11, 8);
    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 0, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    TEST_ASSERT_EQUAL_UINT32(200, session.connect_deadline);
    TEST_ASSERT_EQUAL_UINT32(700, session.esam_deadline);
    TEST_ASSERT_EQUAL_UINT32(100,
                             effect_value(&sink, ND698_EFFECT_CONNECT_DEADLINE));
    TEST_ASSERT_EQUAL_UINT32(600,
                             effect_value(&sink, ND698_EFFECT_ESAM_DEADLINE));
    TEST_ASSERT_EQUAL_UINT8(0x00, out[65]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[66]);
    TEST_ASSERT_EQUAL_UINT8(0x01, out[67]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[68]);
}

static void test_effect_sink_counts_overflow(void)
{
    uint8_t request[38 + 10];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[1];
    nd698_effect_sink_t sink = { effects, 1, 0, &dropped };
    uint16_t out_len = 0;

    make_body(request, 1, 0x0100, 0x0200, 0x0100);
    request[38] = ND698_TYPE_VISIBLE_STRING;
    request[39] = 8;
    memset(request + 40, 0x11, 8);
    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 0, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, &sink));
    TEST_ASSERT_EQUAL_UINT8(1, sink.count);
    TEST_ASSERT_EQUAL_UINT32(4, dropped);
}

static void test_disconnect_clears_and_lists_when_other_idle(void)
{
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };

    nd698_session_init(&session);
    session.phase = ND698_SESSION_CONNECTED;
    session.client_index = 0;
    session.channel = ND698_CHL_RS485_1;
    session.connect_deadline = 500;
    session.esam_deadline = 600;
    meter_status[1] = 0;

    TEST_ASSERT_EQUAL_INT(0, nd698_session_disconnect(&session, &bind, 0,
                                                      ND698_CHL_RS485_1,
                                                      &sink));
    TEST_ASSERT_TRUE(has_effect(&sink, ND698_EFFECT_CONNECT_CLEAR));
    TEST_ASSERT_TRUE(has_effect(&sink, ND698_EFFECT_PROGRAM_LIST_CLEAR));
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_EQUAL_UINT32(0, session.connect_deadline);
    TEST_ASSERT_EQUAL_UINT32(0, session.esam_deadline);
}

static void test_disconnect_keeps_program_list_when_other_connected(void)
{
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };

    nd698_session_init(&session);
    session.phase = ND698_SESSION_CONNECTED;
    session.client_index = 0;
    session.channel = ND698_CHL_RS485_1;
    meter_status[1] = 1;

    TEST_ASSERT_EQUAL_INT(0, nd698_session_disconnect(&session, &bind, 0,
                                                      ND698_CHL_RS485_1,
                                                      &sink));
    TEST_ASSERT_TRUE(has_effect(&sink, ND698_EFFECT_CONNECT_CLEAR));
    TEST_ASSERT_FALSE(has_effect(&sink, ND698_EFFECT_PROGRAM_LIST_CLEAR));
}

static void test_disconnect_rejects_bad_client_and_channel(void)
{
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };

    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(-1, nd698_session_disconnect(&session, &bind, 2,
                                                       ND698_CHL_RS485_1,
                                                       &sink));
    TEST_ASSERT_EQUAL_INT(-1, nd698_session_disconnect(&session, &bind, 0,
                                                       ND698_CHL_NUM, &sink));
    TEST_ASSERT_EQUAL_UINT8(0, sink.count);
}

static void test_disconnect_keeps_other_client_session(void)
{
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };

    nd698_session_init(&session);
    session.phase = ND698_SESSION_CONNECTED;
    session.client_index = 0;
    session.channel = ND698_CHL_RS485_1;
    meter_status[0] = 1;

    TEST_ASSERT_EQUAL_INT(0, nd698_session_disconnect(&session, &bind, 1,
                                                      ND698_CHL_RS485_1,
                                                      &sink));
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_CONNECTED, session.phase);
}

/* Deadline arithmetic wraps with the 32-bit second counter; one second past
 * UINT32_MAX must not look like an expired deadline. */
static void test_tick_keeps_a_deadline_across_uint32_wrap(void)
{
    nd698_session_t session;
    nd698_effect_t effects[8];
    nd698_effect_sink_t sink = { effects, 8, 0, &dropped };

    nd698_session_init(&session);
    session.phase = ND698_SESSION_CONNECTED;
    session.connect_deadline = (uint32_t)(0xFFFFFF00u + 3600u);
    session.esam_deadline = session.connect_deadline;
    nd698_session_tick(&session, 0xFFFFFF01u, &sink);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_CONNECTED, session.phase);
    TEST_ASSERT_EQUAL_UINT8(0, sink.count);
    nd698_session_tick(&session, (uint32_t)(0xFFFFFF00u + 3600u), &sink);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_TRUE(has_effect(&sink, ND698_EFFECT_SESSION_TIMEOUT));
}

static void test_connect_port_password_compare_boundaries(void)
{
    const nd_dl698_connect_security_port_t *port =
        dl698_connect_security_port();
    uint8_t parameter;
    nd_dl698_connect_ctx_t connect = { &fake_meter_ctx, &parameter };
    uint8_t same[8];
    uint8_t first[8];
    uint8_t last[8];
    uint8_t short_password[7];
    uint8_t long_password[9];
    nd_dl698_connect_password_t req;

    memcpy(same, port_password, sizeof(same));
    memcpy(first, port_password, sizeof(first));
    memcpy(last, port_password, sizeof(last));
    memcpy(short_password, port_password, sizeof(short_password));
    memcpy(long_password, port_password, sizeof(port_password));
    long_password[8] = 0x99;
    first[0] ^= 0xFFu;
    last[7] ^= 0xFFu;

    req.password = (nd_span_t){ same, sizeof(same) };
    TEST_ASSERT_EQUAL_INT(ND_DL698_CONNECT_OK,
                          port->password_check(&connect, &req));

    req.password = (nd_span_t){ first, sizeof(first) };
    TEST_ASSERT_EQUAL_INT(ND_DL698_CONNECT_BAD_PASSWORD,
                          port->password_check(&connect, &req));

    req.password = (nd_span_t){ last, sizeof(last) };
    TEST_ASSERT_EQUAL_INT(ND_DL698_CONNECT_BAD_PASSWORD,
                          port->password_check(&connect, &req));

    req.password = (nd_span_t){ short_password, sizeof(short_password) };
    TEST_ASSERT_EQUAL_INT(ND_DL698_CONNECT_BAD_PASSWORD,
                          port->password_check(&connect, &req));

    req.password = (nd_span_t){ long_password, sizeof(long_password) };
    TEST_ASSERT_EQUAL_INT(ND_DL698_CONNECT_BAD_PASSWORD,
                          port->password_check(&connect, &req));

    uint8_t all_ff[8];
    memset(all_ff, 0xFF, sizeof(all_ff));
    port_stored_all_ff = 1;
    req.password = (nd_span_t){ all_ff, sizeof(all_ff) };
    TEST_ASSERT_EQUAL_INT(ND_DL698_CONNECT_BAD_PASSWORD,
                          port->password_check(&connect, &req));
    port_stored_all_ff = 0;

    req.password = (nd_span_t){ same, sizeof(same) };
    port_parameter_result = -1;
    TEST_ASSERT_EQUAL_INT(ND_DL698_CONNECT_BAD_PASSWORD,
                          port->password_check(&connect, &req));
    TEST_ASSERT_EQUAL_UINT(5u, port_parameter_calls);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_password_connect_builds_head_and_effects);
    RUN_TEST(test_password_failure_reports_and_restores_config);
    RUN_TEST(test_symmetry_connect_writes_rn_mac_tail);
    RUN_TEST(test_symmetry_failure_rejects_without_clearing_esam);
    RUN_TEST(test_esam_info_error_falls_back_to_body_seconds);
    RUN_TEST(test_stored_timeout_below_esam_is_kept);
    RUN_TEST(test_effect_sink_counts_overflow);
    RUN_TEST(test_release_clears_and_requests_program_list_clear);
    RUN_TEST(test_tick_emits_session_timeout);
    RUN_TEST(test_tick_keeps_a_deadline_across_uint32_wrap);
    RUN_TEST(test_release_timeout_and_disconnect_wipe_the_rn);
    RUN_TEST(test_disconnect_clears_and_lists_when_other_idle);
    RUN_TEST(test_disconnect_keeps_program_list_when_other_connected);
    RUN_TEST(test_disconnect_rejects_bad_client_and_channel);
    RUN_TEST(test_disconnect_keeps_other_client_session);
    RUN_TEST(test_connect_port_password_compare_boundaries);
    return UNITY_END();
}
