#include "unity.h"

#include <string.h>

#include "components/protocol/dl645/nd645_engine.h"
#include "components/protocol/dl645/nd645_frame.h"

static const uint8_t tsa[ND645_ADDR_LEN] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 };
static uint8_t scratch[1200];
static uint8_t wire[ND645_TX_FRAME_MAX];
static uint8_t engine_storage[ND645_ENGINE_STORAGE_MAX];

static int8_t fake_result;
static uint8_t fake_payload[300];
static uint16_t fake_payload_len;
static uint8_t fake_first_max;
static int fake_calls;
static nd_dl645_action_t seen_action;
static uint8_t seen_channel;
static const uint8_t *seen_rx;
static uint16_t seen_rx_len;
static uint8_t seen_password[4];

static int8_t fake_action(void *ctx, struct context_645_t *link,
                          const nd_dl645_request_t *req)
{
    (void)ctx;
    fake_calls++;
    seen_action = req->action;
    seen_channel = req->channel;
    seen_rx = req->rx;
    seen_rx_len = req->rx_len;
    memcpy(seen_password, link->password, sizeof(seen_password));
    if (fake_first_max != 0u) {
        link->first_segment_MaxLen = fake_first_max;
    }
    if ((fake_result == 0) && (req->tx != NULL) && (req->tx_len != NULL)) {
        memcpy(req->tx, fake_payload, fake_payload_len);
        *req->tx_len = (uint8_t)fake_payload_len;
    }
    return fake_result;
}

static const nd_dl645_object_port_t fake_port = {
    .read_di = fake_action,
    .write_di = fake_action,
    .control = fake_action,
    .freeze = fake_action,
    .clear = fake_action,
    .upgrade = fake_action,
    .security = fake_action,
    .other = fake_action,
};

static uint8_t follow_payload[4] = { 0xF1, 0xF2, 0xF3, 0 };
static uint16_t follow_len;
static int follow_calls;

static int fake_follow_report(void *ctx, nd_mut_span_t out)
{
    (void)ctx;
    follow_calls++;
    if (follow_len > out.cap) {
        return -1;
    }
    memcpy(out.ptr, follow_payload, follow_len);
    return (int)follow_len;
}

static void init_engine(void)
{
    nd645_engine_bind_t bind;

    memset(&bind, 0, sizeof(bind));
    bind.scratch = (nd_mut_span_t){ scratch, sizeof(scratch), 0 };
    bind.object_port = &fake_port;
    bind.tsa = tsa;
    bind.channel = ND645_CHL_RS485_1;
    nd645_engine_init(engine_storage, sizeof(engine_storage), &bind);
}

static void reset_fakes(void)
{
    fake_result = 0;
    fake_payload_len = 0;
    fake_first_max = 0;
    fake_calls = 0;
    seen_action = (nd_dl645_action_t)0;
    seen_channel = 0xFF;
    seen_rx = NULL;
    seen_rx_len = 0;
    memset(seen_password, 0, sizeof(seen_password));
    follow_len = 0;
    follow_calls = 0;
    memset(engine_storage, 0, sizeof(engine_storage));
    memset(scratch, 0, sizeof(scratch));
}

static nd645_engine_rx_t feed(uint8_t ctrl, const uint8_t addr[6],
                              const uint8_t *data, uint16_t data_len)
{
    nd_mut_span_t out = { wire, sizeof(wire), 0 };
    nd645_engine_rx_t event = ND645_RX_NEED_MORE;
    int length = nd645_frame_tx(out, addr, ctrl, data, data_len, 0);

    for (int i = 0; i < length; i++) {
        event = nd645_engine_feed(engine_storage, wire[i]);
    }
    return event;
}

static int take(nd645_frame_t *frame)
{
    nd_mut_span_t out = { wire, sizeof(wire), 0 };
    int length = nd645_engine_take_response(engine_storage, out);

    if (length <= 0) {
        return length;
    }
    TEST_ASSERT_EQUAL_INT(ND645_FRAME_OK,
                          nd645_frame_parse(wire + ND645_PREAMBLE_LEN,
                                            (uint16_t)(length
                                                       - ND645_PREAMBLE_LEN),
                                            frame));
    return length;
}

void setUp(void)
{
    reset_fakes();
    init_engine();
}

void tearDown(void)
{
}

static void test_read_answers_with_the_meter_address(void)
{
    const uint8_t request[4] = { 0x00, 0x01, 0x00, 0x00 };
    const uint8_t response[6] = { 0x00, 0x01, 0x00, 0x00, 0xAA, 0xBB };
    nd645_frame_t frame;
    nd645_effect_t effects[4];
    uint8_t count;

    memcpy(fake_payload, response, sizeof(response));
    fake_payload_len = sizeof(response);
    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x11, tsa, request, 4));
    TEST_ASSERT_EQUAL_INT(ND_DL645_READ_DI, seen_action);
    TEST_ASSERT_EQUAL_UINT8(1, seen_channel);
    TEST_ASSERT_EQUAL_UINT16(4, seen_rx_len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(request, seen_rx, 4);

    TEST_ASSERT_TRUE(take(&frame) > 0);
    TEST_ASSERT_EQUAL_UINT8(0x91, frame.ctrl);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(tsa, frame.addr, ND645_ADDR_LEN);
    TEST_ASSERT_EQUAL_UINT16(6, frame.data_len);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(0xAA + ND645_OFFSET), frame.data[4]);

    count = nd645_engine_take_effects(engine_storage, effects, 4);
    TEST_ASSERT_EQUAL_UINT8(1, count);
    TEST_ASSERT_EQUAL_INT(ND645_EFFECT_COMM_DISPLAY, effects[0].kind);
    TEST_ASSERT_EQUAL_UINT8(1, effects[0].channel);
}

static void test_silent_port_result_sends_nothing(void)
{
    const uint8_t request[4] = { 0x00, 0x01, 0x00, 0x00 };

    fake_result = -1;
    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x11, tsa, request, 4));
    TEST_ASSERT_EQUAL_INT(0, take(&(nd645_frame_t){ 0 }));
}

static void test_error_result_sends_one_error_byte(void)
{
    const uint8_t request[4] = { 0x00, 0x01, 0x00, 0x00 };
    nd645_frame_t frame;

    fake_result = (int8_t)RS_ERR_ID;
    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x11, tsa, request, 4));
    TEST_ASSERT_TRUE(take(&frame) > 0);
    TEST_ASSERT_EQUAL_UINT8(0xD1, frame.ctrl);
    TEST_ASSERT_EQUAL_UINT16(1, frame.data_len);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(RS_ERR_ID + ND645_OFFSET), frame.data[0]);
}

static void test_write_stores_the_handler_and_discards_the_payload(void)
{
    const uint8_t request[12] = {
        0x00, 0x01, 0x00, 0x04,             /* DI */
        0x02, 0x11, 0x22, 0x33,             /* password */
        0xDE, 0xAD, 0xBE, 0xEF              /* handler */
    };
    const uint8_t password[4] = { 0x02, 0x11, 0x22, 0x33 };
    const uint8_t handler[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
    nd645_frame_t frame;
    nd645_effect_t effects[4];
    uint8_t count;

    memcpy(fake_payload, "\xAA\xBB", 2);
    fake_payload_len = 2;
    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x14, tsa, request, 12));
    TEST_ASSERT_EQUAL_INT(ND_DL645_WRITE_DI, seen_action);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(password, seen_password, 4);
    TEST_ASSERT_TRUE(take(&frame) > 0);
    TEST_ASSERT_EQUAL_UINT8(0x94, frame.ctrl);
    TEST_ASSERT_EQUAL_UINT16(0, frame.data_len);

    count = nd645_engine_take_effects(engine_storage, effects, 4);
    TEST_ASSERT_EQUAL_UINT8(2, count);
    TEST_ASSERT_EQUAL_INT(ND645_EFFECT_COMM_DISPLAY, effects[0].kind);
    TEST_ASSERT_EQUAL_INT(ND645_EFFECT_HANDLER_STORE, effects[1].kind);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(handler, effects[1].bytes, 4);
}

static void test_read_address_is_answered_by_the_engine(void)
{
    static const uint8_t broadcast[6] = { 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA };
    nd645_frame_t frame;

    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x13, broadcast, NULL, 0));
    TEST_ASSERT_EQUAL_INT(0, fake_calls);
    TEST_ASSERT_TRUE(take(&frame) > 0);
    TEST_ASSERT_EQUAL_UINT8(0x93, frame.ctrl);
    TEST_ASSERT_EQUAL_UINT16(6, frame.data_len);
    for (uint16_t i = 0; i < 6; i++) {
        TEST_ASSERT_EQUAL_UINT8((uint8_t)(tsa[i] + ND645_OFFSET),
                                frame.data[i]);
    }
}

static void test_unknown_control_is_rejected_without_a_port_call(void)
{
    const uint8_t request[4] = { 0x00, 0x01, 0x00, 0x00 };
    nd645_frame_t frame;

    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x99, tsa, request, 4));
    TEST_ASSERT_EQUAL_INT(0, fake_calls);
    TEST_ASSERT_TRUE(take(&frame) > 0);
    TEST_ASSERT_EQUAL_UINT8(0xD9, frame.ctrl);
    TEST_ASSERT_EQUAL_UINT16(1, frame.data_len);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(RS_ERR_ID + ND645_OFFSET), frame.data[0]);
}

static void test_a_foreign_address_is_ignored(void)
{
    const uint8_t request[4] = { 0x00, 0x01, 0x00, 0x00 };
    static const uint8_t other[6] = { 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F };

    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x11, other, request, 4));
    TEST_ASSERT_EQUAL_INT(0, fake_calls);
    TEST_ASSERT_EQUAL_INT(0, take(&(nd645_frame_t){ 0 }));
}

static void test_a_long_read_is_segmented_and_pulled(void)
{
    const uint8_t request[4] = { 0x00, 0x01, 0x00, 0x00 };
    const uint8_t pull[5] = { 0xAA, 0xBB, 0xCC, 0xDD, 0x01 };
    nd645_frame_t frame;

    for (uint16_t i = 0; i < 250; i++) {
        fake_payload[i] = (uint8_t)i;
    }
    fake_payload_len = 250;
    fake_first_max = 100;
    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x11, tsa, request, 4));
    TEST_ASSERT_TRUE(take(&frame) > 0);
    TEST_ASSERT_EQUAL_UINT8(0x91 | FOLLOW_FRAM_FLAG, frame.ctrl);
    TEST_ASSERT_EQUAL_UINT16(100, frame.data_len);

    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x12, tsa, pull, 5));
    TEST_ASSERT_TRUE(take(&frame) > 0);
    TEST_ASSERT_EQUAL_UINT8(0x92, frame.ctrl);
    TEST_ASSERT_EQUAL_UINT16(155, frame.data_len);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(0xAA + ND645_OFFSET), frame.data[0]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(0xDD + ND645_OFFSET), frame.data[3]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(100 + ND645_OFFSET), frame.data[4]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(1 + ND645_OFFSET),
                            frame.data[frame.data_len - 1]);
}

static void test_a_report_block_becomes_a_follow_frame(void)
{
    const uint8_t request[4] = { 0x00, 0x01, 0x00, 0x00 };
    const uint8_t pull[5] = { 0x00, 0x00, 0x00, 0x00, 0x01 };
    nd645_frame_t frame;
    nd645_engine_bind_t bind;

    reset_fakes();
    memset(&bind, 0, sizeof(bind));
    bind.scratch = (nd_mut_span_t){ scratch, sizeof(scratch), 0 };
    bind.object_port = &fake_port;
    bind.tsa = tsa;
    bind.channel = ND645_CHL_RS485_1;
    bind.follow_report = fake_follow_report;
    nd645_engine_init(engine_storage, sizeof(engine_storage), &bind);

    memcpy(fake_payload, "\x01\x02\x03\x04\x05\x06\x07\x08", 8);
    fake_payload_len = 8;
    follow_len = 3;
    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x11, tsa, request, 4));
    TEST_ASSERT_EQUAL_INT(1, follow_calls);
    TEST_ASSERT_TRUE(take(&frame) > 0);
    TEST_ASSERT_EQUAL_UINT8(0x91 | FOLLOW_FRAM_FLAG, frame.ctrl);
    TEST_ASSERT_EQUAL_UINT16(8, frame.data_len);

    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x12, tsa, pull, 5));
    TEST_ASSERT_TRUE(take(&frame) > 0);
    TEST_ASSERT_EQUAL_UINT8(0x92, frame.ctrl);
    TEST_ASSERT_EQUAL_UINT16(8, frame.data_len);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(0x01 + ND645_OFFSET), frame.data[0]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(0x15 + ND645_OFFSET), frame.data[1]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(0x00 + ND645_OFFSET), frame.data[2]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(0x04 + ND645_OFFSET), frame.data[3]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(0xF1 + ND645_OFFSET), frame.data[4]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(0xF3 + ND645_OFFSET), frame.data[6]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(1 + ND645_OFFSET), frame.data[7]);
}

static void test_effect_queue_reports_dropped_entries(void)
{
    const uint8_t request[4] = { 0x00, 0x01, 0x00, 0x00 };
    nd645_effect_t effects[8];

    for (int i = 0; i < 10; i++) {
        TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY,
                              feed(0x11, tsa, request, 4));
        TEST_ASSERT_TRUE(take(&(nd645_frame_t){ 0 }) > 0);
    }
    TEST_ASSERT_EQUAL_UINT32(2, nd645_engine_effects_dropped(engine_storage));
    TEST_ASSERT_EQUAL_UINT8(8, nd645_engine_take_effects(engine_storage,
                                                         effects, 8));
    TEST_ASSERT_EQUAL_UINT32(0, nd645_engine_take_effects(engine_storage,
                                                          effects, 8));
}

/* A write with no handler payload must not copy the previous frame's bytes
 * into the link password or the HANDLER_STORE effect. */
static void test_short_write_keeps_the_password_zero(void)
{
    static const uint8_t stale[12] = { 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9,
                                       0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF };
    static const uint8_t zero[4] = { 0 };
    nd645_effect_t effects[4];
    uint8_t count;

    reset_fakes();
    init_engine();
    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY,
                          feed(0x11, tsa, stale, sizeof(stale)));
    TEST_ASSERT_TRUE(take(&(nd645_frame_t){ 0 }) > 0);
    TEST_ASSERT_EQUAL_INT(ND645_RX_FRAME_READY, feed(0x14, tsa, NULL, 0));
    TEST_ASSERT_EQUAL_INT(ND_DL645_WRITE_DI, seen_action);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(zero, seen_password, sizeof(zero));
    count = nd645_engine_take_effects(engine_storage, effects, 4);
    for (uint8_t i = 0; i < count; i++) {
        TEST_ASSERT_NOT_EQUAL(ND645_EFFECT_HANDLER_STORE, effects[i].kind);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_read_answers_with_the_meter_address);
    RUN_TEST(test_silent_port_result_sends_nothing);
    RUN_TEST(test_error_result_sends_one_error_byte);
    RUN_TEST(test_write_stores_the_handler_and_discards_the_payload);
    RUN_TEST(test_short_write_keeps_the_password_zero);
    RUN_TEST(test_read_address_is_answered_by_the_engine);
    RUN_TEST(test_unknown_control_is_rejected_without_a_port_call);
    RUN_TEST(test_a_foreign_address_is_ignored);
    RUN_TEST(test_a_long_read_is_segmented_and_pulled);
    RUN_TEST(test_a_report_block_becomes_a_follow_frame);
    RUN_TEST(test_effect_queue_reports_dropped_entries);
    return UNITY_END();
}
