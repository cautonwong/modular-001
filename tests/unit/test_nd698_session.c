#include "unity.h"

#include <string.h>

#include "components/core/ports/meter_base.h"
#include "components/protocol/dl698/nd698_session.h"

static uint8_t password_ok;
static uint8_t symmetry_ok;
static uint32_t info_timeout;
static uint32_t meter_timeout[2];
static uint8_t meter_status[2];
static uint8_t scratch[80];

void setUp(void)
{
    password_ok = 1;
    symmetry_ok = 1;
    info_timeout = 120;
    meter_timeout[0] = 300;
    meter_timeout[1] = 300;
    meter_status[0] = 0;
    meter_status[1] = 0;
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
    void *ctx, const nd_dl698_connect_symmetry_t *req, uint16_t *rn_len)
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
    *rn_len = 64;
    return ND_DL698_CONNECT_OK;
}

static nd_dl698_connect_status_t fake_info(
    void *ctx, const nd_dl698_connect_info_t *req, uint32_t *timeout_seconds)
{
    (void)ctx;
    (void)req;
    *timeout_seconds = info_timeout;
    return ND_DL698_CONNECT_OK;
}

static const nd_dl698_connect_security_port_t fake_port = {
    .password_check = fake_password,
    .symmetry_consult = fake_symmetry,
    .esam_session_info = fake_info,
};

static uint32_t (*fake_meter_connect_timeout(void *ctx))[2]
{
    (void)ctx;
    return &meter_timeout;
}

static uint8_t (*fake_meter_connect_status(void *ctx))[2]
{
    (void)ctx;
    return &meter_status;
}

static const nd_meter_base_port_t fake_meter = {
    .connect_status = fake_meter_connect_status,
    .connect_timeout = fake_meter_connect_timeout,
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
    bind.meter = &fake_meter;
    bind.scratch.ptr = scratch;
    bind.scratch.cap = sizeof(scratch);
    bind.channel = ND698_CHL_RS485_1;
    return bind;
}

static uint8_t has_effect(const nd698_effect_t *effects, uint8_t count,
                          nd698_effect_kind_t kind)
{
    for (uint8_t i = 0; i < count; i++) {
        if (effects[i].kind == kind) {
            return 1;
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
    uint8_t effect_count = 0;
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
                                 &out_len, effects, &effect_count));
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
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_CONNECT_SET));
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_CONNECT_DEADLINE));
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_ESAM_DEADLINE));
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_PROGRAM_LIST_CLEAR));
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_CLIENT_ADDR_SET));
}

static void test_password_failure_reports_and_restores_config(void)
{
    uint8_t request[38 + 10];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    uint8_t effect_count = 0;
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
                                 &out_len, effects, &effect_count));
    TEST_ASSERT_EQUAL_UINT16(71, out_len);
    TEST_ASSERT_EQUAL_UINT8(DL698_SEC_PASSWORD_ERR, out[69]);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[70]);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_EQUAL_UINT8(0x02, session.cfg.connect_mode);
    TEST_ASSERT_FALSE(has_effect(effects, effect_count,
                                 ND698_EFFECT_CONNECT_SET));
}

static void test_symmetry_connect_writes_rn_mac_tail(void)
{
    uint8_t request[38];
    uint8_t out[200];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    uint8_t effect_count = 0;
    uint16_t out_len = 0;

    make_body(request, 2, 0x0100, 0x0200, 0x0100);
    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 1, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, effects, &effect_count));
    TEST_ASSERT_EQUAL_UINT16(71 + 1 + 64 + 1 + 4, out_len);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[69]);
    TEST_ASSERT_EQUAL_UINT8(0x01, out[70]);
    TEST_ASSERT_EQUAL_UINT8(64, out[71]);
    TEST_ASSERT_EQUAL_UINT8(0xa0, out[72]);
    TEST_ASSERT_EQUAL_UINT8(4, out[72 + 64]);
    TEST_ASSERT_EQUAL_UINT8(0xa0 + 64, out[72 + 64 + 1]);
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_TERM_AUTH_CLEAR));
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_CLIENT_ADDR_SET));
}

static void test_symmetry_failure_clears_connection(void)
{
    uint8_t request[38];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    uint8_t effect_count = 0;
    uint16_t out_len = 0;

    make_body(request, 2, 0x0100, 0x0200, 0x0100);
    symmetry_ok = 0;
    nd698_session_init(&session);
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_connect(&session, &bind, 0, ND698_CHL_RS485_1, 0x10,
                                 0, 100, (nd_span_t){ request, sizeof(request) },
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, effects, &effect_count));
    TEST_ASSERT_EQUAL_UINT8(DL698_SEC_SYMMETRIC_DECODE_ERR, out[69]);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_CONNECT_CLEAR));
}

static void test_release_clears_and_requests_program_list_clear(void)
{
    uint8_t out[8];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    uint8_t effect_count = 0;
    uint16_t out_len = 0;

    nd698_session_init(&session);
    session.phase = ND698_SESSION_CONNECTED;
    TEST_ASSERT_EQUAL_INT(
        1, nd698_session_release(&session, &bind, 0, ND698_CHL_RS485_1,
                                 (nd_mut_span_t){ out, sizeof(out), 0 },
                                 &out_len, effects, &effect_count));
    TEST_ASSERT_EQUAL_UINT16(1, out_len);
    TEST_ASSERT_EQUAL_UINT8(0x00, out[0]);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_CONNECT_CLEAR));
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_PROGRAM_LIST_CLEAR));
}

static void test_tick_emits_session_timeout(void)
{
    uint8_t request[38 + 10];
    uint8_t out[160];
    nd698_session_t session;
    nd698_engine_bind_t bind = make_bind();
    nd698_effect_t effects[8];
    uint8_t effect_count = 0;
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
                                 &out_len, effects, &effect_count));
    effect_count = 0;
    nd698_session_tick(&session, 109, effects, &effect_count);
    TEST_ASSERT_EQUAL_UINT8(0, effect_count);
    nd698_session_tick(&session, 110, effects, &effect_count);
    TEST_ASSERT_EQUAL_INT(ND698_SESSION_NONE, session.phase);
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_SESSION_TIMEOUT));
    TEST_ASSERT_TRUE(has_effect(effects, effect_count,
                                ND698_EFFECT_CONNECT_CLEAR));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_password_connect_builds_head_and_effects);
    RUN_TEST(test_password_failure_reports_and_restores_config);
    RUN_TEST(test_symmetry_connect_writes_rn_mac_tail);
    RUN_TEST(test_symmetry_failure_clears_connection);
    RUN_TEST(test_release_clears_and_requests_program_list_clear);
    RUN_TEST(test_tick_emits_session_timeout);
    return UNITY_END();
}
