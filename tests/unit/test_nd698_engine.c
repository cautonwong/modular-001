#include "unity.h"

#include <string.h>
#include <time.h>

#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_frame.h"

#define TEST_WORK_BYTES 2048u
#define TEST_RX_BYTES 544u

static nd698_apdu_work_t g_work;
static uint8_t g_work_apdu[TEST_WORK_BYTES];
static uint8_t g_work_response[TEST_WORK_BYTES];
static uint8_t g_rx_ring[TEST_RX_BYTES];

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

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_canonical_get_round_trip);
    RUN_TEST(test_effects_and_dropped_start_empty);
    RUN_TEST(test_tick_advances_time_without_session);
    return UNITY_END();
}
