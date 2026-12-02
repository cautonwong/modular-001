#include "unity.h"

#include <string.h>
#include <time.h>

#include "components/protocol/dl698/fr_698_context.h"
#include "components/protocol/dl698/fr_698_internal.h"
#include "support/fake_meter_base.h"

uint8_t mem_compare(void *data1, void *data2, uint16_t length)
{
    return memcmp(data1, data2, length) == 0 ? 0 : 1;
}

uint32_t rtc_mktime(struct tm *unused)
{
    (void)unused;
    return 0;
}

int get_CONNECT_Request_len(void *unused,
                            void *unused2,
                            nd_dl698_msg_t *unused3)
{
    (void)unused;
    (void)unused2;
    (void)unused3;
    return 0;
}

int get_GET_Request_len(void *unused,
                        void *unused2, nd_dl698_msg_t *unused3)
{
    (void)unused;
    (void)unused2;
    (void)unused3;
    return 0;
}

int get_SET_and_ACTION_Request_len(void *unused,
                                   void *unused2,
                                   nd_dl698_msg_t *unused3)
{
    (void)unused;
    (void)unused2;
    (void)unused3;
    return 0;
}

int fr_follow_report_optional(void *unused,
                              void *unused2,
                              nd_dl698_msg_t *unused3)
{
    (void)unused;
    (void)unused2;
    (void)unused3;
    return 0;
}

void setUp(void)
{
    test_meter_base_reset();
}
void tearDown(void) {}

static void test_698_frame_matches(void)
{
    struct context_698_t ctx;
    uint8_t frame[] = {
        0x68, 0x17, 0x00, 0x43, 0x05, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x10, 0x26, 0xF6, 0x05, 0x01,
        0x00, 0x60, 0x12, 0x02, 0x00, 0x00, 0x10, 0x85,
        0x16
    };
    enum nd698_frame_result result = ND698_FRAME_NEED_MORE;

    memset(&ctx, 0, sizeof(ctx));
    for (size_t i = 0; i < sizeof(frame); i++) {
        result = nd698_frame_step(&ctx, frame[i]);
    }
    TEST_ASSERT_EQUAL_INT(ND698_FRAME_FRAME_OK, result);
    TEST_ASSERT_EQUAL_UINT16(0x17, ctx.min_len);
    TEST_ASSERT_EQUAL_UINT8(0x43, ctx.ctrl);
    TEST_ASSERT_EQUAL_UINT8(0x05, ctx.SA);
}

static void test_698_frame_reports_header_then_complete(void)
{
    struct context_698_t ctx;
    uint8_t frame[] = {
        0x68, 0x17, 0x00, 0x43, 0x05, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x10, 0x26, 0xF6, 0x05, 0x01,
        0x00, 0x60, 0x12, 0x02, 0x00, 0x00, 0x10, 0x85,
        0x16
    };
    enum nd698_frame_result result = ND698_FRAME_NEED_MORE;

    memset(&ctx, 0, sizeof(ctx));
    for (size_t i = 0; i < 14; i++) {
        result = nd698_frame_step(&ctx, frame[i]);
    }
    TEST_ASSERT_EQUAL_INT(ND698_FRAME_HEADER_OK, result);
    TEST_ASSERT_EQUAL_UINT8(ND698_RX_PAYLOAD, ctx.rx_phase);

    result = nd698_frame_step(&ctx, frame[14]);
    TEST_ASSERT_EQUAL_INT(ND698_FRAME_NEED_MORE, result);
}

static void test_698_frame_rejects_bad_hcs(void)
{
    struct context_698_t ctx;
    uint8_t frame[] = {
        0x68, 0x17, 0x00, 0x43, 0x05, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x10, 0x26, 0xF6, 0x05, 0x01,
        0x00, 0x60, 0x12, 0x02, 0x00, 0x00, 0x10, 0x85,
        0x16
    };
    enum nd698_frame_result result = ND698_FRAME_NEED_MORE;

    frame[11] ^= 0x01;
    memset(&ctx, 0, sizeof(ctx));
    for (size_t i = 0; i < sizeof(frame); i++) {
        result = nd698_frame_step(&ctx, frame[i]);
        if (result == ND698_FRAME_REJECT) {
            break;
        }
    }
    TEST_ASSERT_EQUAL_INT(ND698_FRAME_REJECT, result);
    TEST_ASSERT_EQUAL_UINT8(ND698_RX_HEADER, ctx.rx_phase);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_698_frame_matches);
    RUN_TEST(test_698_frame_reports_header_then_complete);
    RUN_TEST(test_698_frame_rejects_bad_hcs);
    return UNITY_END();
}
