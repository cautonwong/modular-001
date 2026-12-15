#include "unity.h"

#include <string.h>
#include <time.h>

#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_frame.h"
#include "components/protocol/dl698/nd698_report.h"

#define TEST_WORK_BYTES 2048u
#define TEST_RX_BYTES 544u
#define TEST_ENGINE_BYTES 12288u
#define TEST_LIST_BYTES 241u

static nd698_apdu_work_t g_work;
static uint8_t g_work_apdu[TEST_WORK_BYTES];
static uint8_t g_work_response[TEST_WORK_BYTES];
static uint8_t g_rx_ring[TEST_RX_BYTES];
static uint8_t g_list_buffer[TEST_LIST_BYTES];
static int g_confirm_calls;
static int g_write_calls;
static int g_event_out_calls;

static int fake_report_storage(void *ctx,
                               nd_dl698_report_storage_action_t action,
                               uint16_t channel, uint8_t *buffer,
                               uint16_t length)
{
    (void)ctx;
    (void)channel;
    if (length > TEST_LIST_BYTES) {
        return -1;
    }
    if (action == ND_DL698_REPORT_STORAGE_READ) {
        memset(buffer, 0, length);
        return 0;
    }
    memcpy(g_list_buffer, buffer, length);
    g_write_calls++;
    return 0;
}

static int fake_report_list(void *ctx, nd_dl698_report_list_action_t action,
                            uint16_t channel, uint32_t oad, uint8_t variants,
                            nd_dl698_report_list_t *list)
{
    (void)ctx;
    (void)channel;
    (void)oad;
    (void)variants;
    (void)list;
    if (action == ND_DL698_REPORT_LIST_ACTIVE_CONFIRM) {
        g_confirm_calls++;
        return 1;
    }
    return 0;
}

static int fake_report_state(void *ctx, nd_dl698_report_state_action_t action,
                             uint32_t mask,
                             const nd_dl698_report_list_t *list)
{
    (void)ctx;
    (void)mask;
    (void)list;
    if (action == ND_DL698_REPORT_STATE_EVENT_OUT) {
        g_event_out_calls++;
    }
    return 1;
}

static const nd_dl698_report_port_t fake_report_port = {
    .state = fake_report_state,
    .list = fake_report_list,
    .storage = fake_report_storage,
};

static const uint8_t test_tsa[6] = { 1, 2, 3, 4, 5, 6 };

static void bind_work(nd698_engine_bind_t *bind)
{
    memset(&g_work, 0, sizeof(g_work));
    g_work.apdu = g_work_apdu;
    g_work.apdu_cap = TEST_WORK_BYTES;
    g_work.response = g_work_response;
    g_work.response_cap = TEST_WORK_BYTES;
    bind->work = &g_work;
    bind->rx = (nd_mut_span_t){ g_rx_ring, TEST_RX_BYTES, 0 };
}

/* The canonical corpus frame is a GET normal request; with no object port the
 * engine still runs frame -> request -> handler and answers an error frame. */

uint32_t rtc_mktime(struct tm *t)
{
    (void)t;
    return 0;
}

void setUp(void)
{
}

void tearDown(void)
{
}

static const uint8_t canonical[] = {
    0x68, 0x17, 0x00, 0x43, 0x05, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x10, 0x26, 0xF6, 0x05, 0x01,
    0x00, 0x60, 0x12, 0x02, 0x00, 0x00, 0x10, 0x85,
    0x16
};

static void test_canonical_get_round_trip(void)
{
    uint8_t storage[12288];
    uint8_t response[256];
    nd698_engine_bind_t bind;
    nd698_engine_rx_t rx = ND698_RX_NEED_MORE;
    int response_len;

    TEST_ASSERT_TRUE(nd698_engine_size() <= sizeof(storage));
    memset(&bind, 0, sizeof(bind));
    bind.channel = ND698_CHL_RS485_1;
    bind_work(&bind);
    nd698_engine_init(storage, sizeof(storage), &bind);

    for (size_t i = 0; i < sizeof(canonical); i++) {
        rx = nd698_engine_feed(storage, canonical[i]);
    }
    TEST_ASSERT_EQUAL_INT(ND698_RX_FRAME_READY, rx);
    response_len = nd698_engine_take_response(
        storage, (nd_mut_span_t){ response, sizeof(response), 0 });
    TEST_ASSERT_EQUAL_INT(11, response_len);
    TEST_ASSERT_EQUAL_UINT8(ND698_SVC_GET_REQUEST | 0x80u, response[0]);
    TEST_ASSERT_EQUAL_UINT8(0x00, response[7]);
    TEST_ASSERT_EQUAL_UINT8(DAR_SECURITY_AUTH_NOT_MATCH, response[8]);
    TEST_ASSERT_EQUAL_UINT8(0x00, response[9]);
    TEST_ASSERT_EQUAL_UINT8(0x00, response[10]);
}

static void test_effects_and_dropped_start_empty(void)
{
    uint8_t storage[12288];
    nd698_engine_bind_t bind;
    nd698_effect_t effects[8];

    memset(&bind, 0, sizeof(bind));
    bind.channel = ND698_CHL_RS485_1;
    bind_work(&bind);
    nd698_engine_init(storage, sizeof(storage), &bind);
    TEST_ASSERT_EQUAL_UINT8(0, nd698_engine_take_effects(storage, effects, 8));
    TEST_ASSERT_EQUAL_UINT32(0, nd698_engine_effects_dropped(storage));
    TEST_ASSERT_EQUAL_INT(0, nd698_engine_disconnect(storage, 0,
                                                     ND698_CHL_RS485_1));
    TEST_ASSERT_EQUAL_INT(-1, nd698_engine_disconnect(storage, 2,
                                                      ND698_CHL_RS485_1));
}

static void test_tick_advances_time_without_session(void)
{
    uint8_t storage[12288];
    nd698_engine_bind_t bind;

    memset(&bind, 0, sizeof(bind));
    bind.channel = ND698_CHL_RS485_1;
    bind_work(&bind);
    nd698_engine_init(storage, sizeof(storage), &bind);
    nd698_engine_tick(storage, 500);
    TEST_ASSERT_EQUAL_INT(0, nd698_engine_take_response(
                                 storage, (nd_mut_span_t){ NULL, 0, 0 }));
}

static uint16_t wrap_frame(uint8_t *out, uint16_t cap, const uint8_t *apdu,
                           uint16_t len, uint8_t sa)
{
    nd698_tx_frame_t tx;
    nd_mut_span_t span = { out, cap, 0 };

    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_begin(
                                 &tx, span, test_tsa, 6, sa, 0x10, 0x43,
                                 len));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_apdu(
                                 &tx, (nd_span_t){ apdu, len }));
    TEST_ASSERT_EQUAL_INT(0, nd698_frame_tx_finish(&tx));
    return tx.length;
}

static void init_report_engine(uint8_t *storage, uint8_t channel)
{
    nd698_engine_bind_t bind;

    g_confirm_calls = 0;
    g_write_calls = 0;
    g_event_out_calls = 0;
    memset(storage, 0, TEST_ENGINE_BYTES);
    memset(&bind, 0, sizeof(bind));
    bind.channel = channel;
    bind.report_port = &fake_report_port;
    bind_work(&bind);
    nd698_engine_init(storage, TEST_ENGINE_BYTES, &bind);
}

static nd698_engine_rx_t feed_report(uint8_t *storage, const uint8_t *apdu,
                                     uint16_t len, uint8_t sa)
{
    uint8_t frame[ND698_MAX_APDU_RX + 64u];
    uint16_t frame_len = wrap_frame(frame, sizeof(frame), apdu, len, sa);
    nd698_engine_rx_t rx = ND698_RX_NEED_MORE;

    for (uint16_t i = 0; i < frame_len; i++) {
        rx = nd698_engine_feed(storage, frame[i]);
        if (rx == ND698_RX_FRAME_READY) {
            break;
        }
    }
    return rx;
}

static void assert_silent(uint8_t *storage)
{
    TEST_ASSERT_EQUAL_INT(0, nd698_engine_take_response(
                                 storage, (nd_mut_span_t){ NULL, 0, 0 }));
}

/* A valid PLC REPORT-Response (choice 1) reaches nd698_report_response: the
 * 3320 active confirmation writes the list back, runs EVENT_OUT, and stays
 * silent. Choice 2 follows the same path. */
static void test_report_response_dispatches_plc_ack(void)
{
    static const uint8_t ack1[] = {
        ND698_SVC_REPORT_RESPONSE, 1, 7, 1, 0x33, 0x20, 0x02, 0x00
    };
    static const uint8_t ack2[] = {
        ND698_SVC_REPORT_RESPONSE, 2, 8, 1, 0x33, 0x20, 0x02, 0x00
    };
    uint8_t storage[TEST_ENGINE_BYTES];

    init_report_engine(storage, ND698_CHL_PLC);
    TEST_ASSERT_EQUAL_INT(ND698_RX_NEED_MORE,
                          feed_report(storage, ack1, sizeof(ack1), 0x05));
    assert_silent(storage);
    TEST_ASSERT_EQUAL_INT(1, g_confirm_calls);
    TEST_ASSERT_EQUAL_INT(1, g_write_calls);
    TEST_ASSERT_EQUAL_INT(1, g_event_out_calls);

    init_report_engine(storage, ND698_CHL_PLC);
    TEST_ASSERT_EQUAL_INT(ND698_RX_NEED_MORE,
                          feed_report(storage, ack2, sizeof(ack2), 0x05));
    assert_silent(storage);
    TEST_ASSERT_EQUAL_INT(1, g_confirm_calls);
    TEST_ASSERT_EQUAL_INT(1, g_write_calls);
}

/* Non-PLC links and general SA addresses are ignored without touching the
 * 3320 list or emitting a reply. */
static void test_report_response_ignores_foreign_ack(void)
{
    static const uint8_t ack[] = {
        ND698_SVC_REPORT_RESPONSE, 1, 7, 1, 0x33, 0x20, 0x02, 0x00
    };
    uint8_t storage[TEST_ENGINE_BYTES];

    init_report_engine(storage, ND698_CHL_RS485_1);
    TEST_ASSERT_EQUAL_INT(ND698_RX_NEED_MORE,
                          feed_report(storage, ack, sizeof(ack), 0x05));
    assert_silent(storage);
    TEST_ASSERT_EQUAL_INT(0, g_confirm_calls);
    TEST_ASSERT_EQUAL_INT(0, g_write_calls);

    init_report_engine(storage, ND698_CHL_PLC);
    TEST_ASSERT_EQUAL_INT(ND698_RX_NEED_MORE,
                          feed_report(storage, ack, sizeof(ack), 0x45));
    assert_silent(storage);
    TEST_ASSERT_EQUAL_INT(0, g_confirm_calls);
    TEST_ASSERT_EQUAL_INT(0, g_write_calls);
    TEST_ASSERT_EQUAL_INT(0, g_event_out_calls);
}

/* Truncated or bad-choice REPORT-Response frames fail closed: no OOB read,
 * no reply, no list edit. */
static void test_report_response_rejects_malformed_ack(void)
{
    static const uint8_t only_service[] = { ND698_SVC_REPORT_RESPONSE };
    static const uint8_t no_piid[] = { ND698_SVC_REPORT_RESPONSE, 1 };
    static const uint8_t no_count[] = { ND698_SVC_REPORT_RESPONSE, 1, 7 };
    static const uint8_t bad_choice[] = {
        ND698_SVC_REPORT_RESPONSE, 3, 7, 1, 0x33, 0x20, 0x02, 0x00
    };
    static const uint8_t zero_choice[] = {
        ND698_SVC_REPORT_RESPONSE, 0, 7, 1, 0x33, 0x20, 0x02, 0x00
    };
    const uint8_t *frames[] = {
        only_service, no_piid, no_count, bad_choice, zero_choice
    };
    const uint16_t lengths[] = {
        sizeof(only_service), sizeof(no_piid), sizeof(no_count),
        sizeof(bad_choice), sizeof(zero_choice)
    };
    uint8_t storage[TEST_ENGINE_BYTES];

    for (size_t i = 0; i < sizeof(frames) / sizeof(frames[0]); i++) {
        init_report_engine(storage, ND698_CHL_PLC);
        TEST_ASSERT_EQUAL_INT(ND698_RX_NEED_MORE,
                              feed_report(storage, frames[i], lengths[i],
                                          0x05));
        assert_silent(storage);
        TEST_ASSERT_EQUAL_INT(0, g_confirm_calls);
        TEST_ASSERT_EQUAL_INT(0, g_write_calls);
        TEST_ASSERT_EQUAL_INT(0, g_event_out_calls);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_canonical_get_round_trip);
    RUN_TEST(test_effects_and_dropped_start_empty);
    RUN_TEST(test_tick_advances_time_without_session);
    RUN_TEST(test_report_response_dispatches_plc_ack);
    RUN_TEST(test_report_response_ignores_foreign_ack);
    RUN_TEST(test_report_response_rejects_malformed_ack);
    return UNITY_END();
}
