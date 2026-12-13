#include "unity.h"

#include <string.h>

#include "components/protocol/dl645/nd645_report.h"

static uint8_t window[ND645_FOLLOW_WINDOW_MAX];
static uint8_t source[ND645_FOLLOW_WINDOW_MAX];
static nd645_follow_t follow;

void setUp(void)
{
    memset(window, 0, sizeof(window));
    for (size_t i = 0; i < sizeof(source); i++) {
        source[i] = (uint8_t)(i & 0xFFu);
    }
    nd645_report_reset(&follow);
}

void tearDown(void)
{
}

static void test_reset_restores_the_default_limit(void)
{
    follow.active = 1;
    follow.segment_no = 3;
    follow.follow_max = 120;
    nd645_report_reset(&follow);
    TEST_ASSERT_EQUAL_UINT8(0, follow.active);
    TEST_ASSERT_EQUAL_UINT8(MAX_READ_DATAFILED_LEN, follow.follow_max);
}

static void test_window_copies_behind_the_prefix(void)
{
    TEST_ASSERT_EQUAL_INT(0, nd645_report_window(&follow, window,
                                                 sizeof(window), source, 3, 0));
    TEST_ASSERT_EQUAL_UINT8(1, follow.active);
    TEST_ASSERT_EQUAL_UINT8(0, follow.report);
    TEST_ASSERT_EQUAL_UINT16(4, follow.rd);
    TEST_ASSERT_EQUAL_UINT16(7, follow.wr);
    TEST_ASSERT_EQUAL_HEX8(0x00, window[4]);
    TEST_ASSERT_EQUAL_HEX8(0x01, window[5]);
    TEST_ASSERT_EQUAL_HEX8(0x02, window[6]);
}

static void test_window_rejects_an_oversized_copy(void)
{
    TEST_ASSERT_EQUAL_INT(-1, nd645_report_window(&follow, window, 8,
                                                  source, 5, 0));
    TEST_ASSERT_EQUAL_UINT8(0, follow.active);
}

static void test_pull_returns_the_master_prefix_and_a_chunk(void)
{
    const uint8_t data[5] = { 0x10, 0x20, 0x30, 0x40, 0x01 };
    nd645_follow_reply_t reply;

    TEST_ASSERT_EQUAL_INT(0, nd645_report_window(&follow, window,
                                                 sizeof(window), source, 100,
                                                 0));
    TEST_ASSERT_EQUAL_INT(1, nd645_report_pull(&follow, window, sizeof(window),
                                               data, sizeof(data), &reply));
    TEST_ASSERT_EQUAL_UINT8(0x92, reply.ctrl);
    TEST_ASSERT_EQUAL_UINT8(1, reply.append_segment);
    TEST_ASSERT_EQUAL_UINT8(1, reply.segment_no);
    TEST_ASSERT_EQUAL_PTR(window, reply.data.ptr);
    TEST_ASSERT_EQUAL_UINT16(104, reply.data.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(data, window, 4);
    TEST_ASSERT_EQUAL_UINT16(104, follow.rd);
}

static void test_pull_caps_a_long_window(void)
{
    const uint8_t data[5] = { 0x10, 0x20, 0x30, 0x40, 0x01 };
    nd645_follow_reply_t reply;

    TEST_ASSERT_EQUAL_INT(0, nd645_report_window(&follow, window,
                                                 sizeof(window), source, 200,
                                                 0));
    follow.follow_max = 100;
    TEST_ASSERT_EQUAL_INT(1, nd645_report_pull(&follow, window, sizeof(window),
                                               data, sizeof(data), &reply));
    TEST_ASSERT_EQUAL_UINT8(0x12 | 0x80 | FOLLOW_FRAM_FLAG, reply.ctrl);
    TEST_ASSERT_EQUAL_UINT16(104, reply.data.len);
    TEST_ASSERT_EQUAL_UINT16(104, follow.rd);
}

static void test_pull_uses_the_fixed_report_identifier(void)
{
    const uint8_t data[5] = { 0x10, 0x20, 0x30, 0x40, 0x02 };
    static const uint8_t expected[4] = { 0x01, 0x15, 0x00, 0x04 };
    nd645_follow_reply_t reply;

    TEST_ASSERT_EQUAL_INT(0, nd645_report_window(&follow, window,
                                                 sizeof(window), source, 20,
                                                 1));
    follow.segment_no = 1;
    TEST_ASSERT_EQUAL_INT(1, nd645_report_pull(&follow, window, sizeof(window),
                                               data, sizeof(data), &reply));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, window, 4);
    TEST_ASSERT_EQUAL_UINT16(24, reply.data.len);
    TEST_ASSERT_EQUAL_UINT8(2, reply.segment_no);
}

static void test_pull_rejects_a_wrong_segment_number(void)
{
    const uint8_t data[5] = { 0x10, 0x20, 0x30, 0x40, 0x05 };
    nd645_follow_reply_t reply;

    TEST_ASSERT_EQUAL_INT(0, nd645_report_window(&follow, window,
                                                 sizeof(window), source, 100,
                                                 0));
    TEST_ASSERT_EQUAL_INT(1, nd645_report_pull(&follow, window, sizeof(window),
                                               data, sizeof(data), &reply));
    TEST_ASSERT_EQUAL_UINT8(0xD2, reply.ctrl);
    TEST_ASSERT_EQUAL_UINT8(0, reply.append_segment);
    TEST_ASSERT_EQUAL_UINT16(1, reply.data.len);
    TEST_ASSERT_EQUAL_UINT8(0, reply.data.ptr[0]);
    TEST_ASSERT_EQUAL_UINT8(0, follow.active);
}

static void test_pull_without_pending_data_is_silent(void)
{
    const uint8_t data[5] = { 0x10, 0x20, 0x30, 0x40, 0x01 };
    nd645_follow_reply_t reply;

    TEST_ASSERT_EQUAL_INT(0, nd645_report_pull(&follow, window, sizeof(window),
                                               data, sizeof(data), &reply));
    TEST_ASSERT_EQUAL_UINT8(0, reply.ctrl);
}

/* A reply shorter than the 4-byte id plus segment byte can not be matched;
 * the follow must fail closed instead of reading past the payload. */
static void test_pull_rejects_a_short_reply(void)
{
    const uint8_t short_data[1] = { 0xAA };
    nd645_follow_reply_t reply;

    TEST_ASSERT_EQUAL_INT(0, nd645_report_window(&follow, window,
                                                 sizeof(window), source, 4, 0));
    TEST_ASSERT_EQUAL_INT(0, nd645_report_pull(&follow, window, sizeof(window),
                                               short_data,
                                               sizeof(short_data), &reply));
    TEST_ASSERT_EQUAL_UINT8(0, follow.active);
    TEST_ASSERT_EQUAL_UINT8(0, reply.ctrl);
}

/* The final window chunk ends the follow; the next pull is silent. */
static void test_pull_ends_the_follow_after_the_last_chunk(void)
{
    const uint8_t data[5] = { 0x10, 0x20, 0x30, 0x40, 0x01 };
    nd645_follow_reply_t reply;

    TEST_ASSERT_EQUAL_INT(0, nd645_report_window(&follow, window,
                                                 sizeof(window), source, 4, 0));
    TEST_ASSERT_EQUAL_INT(1, nd645_report_pull(&follow, window, sizeof(window),
                                               data, sizeof(data), &reply));
    TEST_ASSERT_EQUAL_UINT8(0, follow.active);
    TEST_ASSERT_EQUAL_INT(0, nd645_report_pull(&follow, window, sizeof(window),
                                               data, sizeof(data), &reply));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_reset_restores_the_default_limit);
    RUN_TEST(test_window_copies_behind_the_prefix);
    RUN_TEST(test_window_rejects_an_oversized_copy);
    RUN_TEST(test_pull_returns_the_master_prefix_and_a_chunk);
    RUN_TEST(test_pull_caps_a_long_window);
    RUN_TEST(test_pull_uses_the_fixed_report_identifier);
    RUN_TEST(test_pull_rejects_a_wrong_segment_number);
    RUN_TEST(test_pull_without_pending_data_is_silent);
    RUN_TEST(test_pull_rejects_a_short_reply);
    RUN_TEST(test_pull_ends_the_follow_after_the_last_chunk);
    return UNITY_END();
}
