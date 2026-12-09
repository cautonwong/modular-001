#include "unity.h"

#include <string.h>

#include "components/protocol/dl645/nd645_frame.h"

static const uint8_t tsa[ND645_ADDR_LEN] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 };
static uint8_t wire[ND645_TX_FRAME_MAX];

void setUp(void)
{
}

void tearDown(void)
{
}

static int build(uint8_t ctrl, const uint8_t *data, uint16_t data_len,
                 uint8_t segment_no)
{
    nd_mut_span_t out = { wire, sizeof(wire), 0 };

    return nd645_frame_tx(out, tsa, ctrl, data, data_len, segment_no);
}

static void test_tx_lays_out_the_legacy_frame(void)
{
    const uint8_t data[2] = { 0xAA, 0xBB };
    int length = build(0x11, data, sizeof(data), 0);

    TEST_ASSERT_EQUAL_INT(18, length);
    TEST_ASSERT_EQUAL_UINT8(0xFE, wire[0]);
    TEST_ASSERT_EQUAL_UINT8(0xFE, wire[3]);
    TEST_ASSERT_EQUAL_UINT8(0x68, wire[4]);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(tsa, wire + 5, ND645_ADDR_LEN);
    TEST_ASSERT_EQUAL_UINT8(0x68, wire[11]);
    TEST_ASSERT_EQUAL_UINT8(0x11, wire[12]);
    TEST_ASSERT_EQUAL_UINT8(2, wire[13]);
    TEST_ASSERT_EQUAL_UINT8(0xDD, wire[14]);
    TEST_ASSERT_EQUAL_UINT8(0xEE, wire[15]);
    TEST_ASSERT_EQUAL_UINT8(0xC3, wire[16]);
    TEST_ASSERT_EQUAL_UINT8(0x16, wire[17]);
}

static void test_tx_appends_the_segment_number(void)
{
    const uint8_t data[2] = { 0xAA, 0xBB };
    int length = build(0x12, data, sizeof(data), 1);

    TEST_ASSERT_EQUAL_INT(19, length);
    TEST_ASSERT_EQUAL_UINT8(3, wire[13]);
    TEST_ASSERT_EQUAL_UINT8(0xDD, wire[14]);
    TEST_ASSERT_EQUAL_UINT8(0xEE, wire[15]);
    TEST_ASSERT_EQUAL_UINT8(0x34, wire[16]);
    TEST_ASSERT_EQUAL_UINT8(0xF9, wire[17]);
    TEST_ASSERT_EQUAL_UINT8(0x16, wire[18]);
}

static void test_tx_rejects_a_short_buffer(void)
{
    const uint8_t data[8] = { 0 };
    nd_mut_span_t out = { wire, 10, 0 };

    TEST_ASSERT_EQUAL_INT(-1, nd645_frame_tx(out, tsa, 0x11, data,
                                             sizeof(data), 0));
}

static void test_parse_round_trips_a_frame(void)
{
    const uint8_t data[2] = { 0xAA, 0xBB };
    nd645_frame_t frame;
    int length = build(0x11, data, sizeof(data), 0);

    TEST_ASSERT_EQUAL_INT(ND645_FRAME_OK,
                          nd645_frame_parse(wire + ND645_PREAMBLE_LEN,
                                            (uint16_t)(length
                                                       - ND645_PREAMBLE_LEN),
                                            &frame));
    TEST_ASSERT_EQUAL_UINT8(0x11, frame.ctrl);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(tsa, frame.addr, ND645_ADDR_LEN);
    TEST_ASSERT_EQUAL_UINT16(2, frame.data_len);
    TEST_ASSERT_EQUAL_UINT8(0xDD, frame.data[0]);
    TEST_ASSERT_EQUAL_UINT8(0xEE, frame.data[1]);
}

static void test_parse_needs_more_until_the_tail_arrives(void)
{
    const uint8_t data[2] = { 0xAA, 0xBB };
    nd645_frame_t frame;
    int length = build(0x11, data, sizeof(data), 0);
    int frame_len = length - (int)ND645_PREAMBLE_LEN;

    for (int i = 1; i < frame_len; i++) {
        TEST_ASSERT_EQUAL_INT(ND645_FRAME_NEED_MORE,
                              nd645_frame_parse(wire + ND645_PREAMBLE_LEN,
                                                (uint16_t)i, &frame));
    }
}

static void test_parse_rejects_a_bad_checksum(void)
{
    const uint8_t data[2] = { 0xAA, 0xBB };
    nd645_frame_t frame;
    int length = build(0x11, data, sizeof(data), 0);

    wire[ND645_PREAMBLE_LEN + 10] ^= 0x01;
    TEST_ASSERT_EQUAL_INT(ND645_FRAME_REJECT,
                          nd645_frame_parse(wire + ND645_PREAMBLE_LEN,
                                            (uint16_t)(length
                                                       - ND645_PREAMBLE_LEN),
                                            &frame));
}

static void test_parse_rejects_a_foreign_lead_byte(void)
{
    const uint8_t data[2] = { 0xAA, 0xBB };
    nd645_frame_t frame;
    int length = build(0x11, data, sizeof(data), 0);

    wire[ND645_PREAMBLE_LEN] = 0xFE;
    TEST_ASSERT_EQUAL_INT(ND645_FRAME_REJECT,
                          nd645_frame_parse(wire + ND645_PREAMBLE_LEN,
                                            (uint16_t)(length
                                                       - ND645_PREAMBLE_LEN),
                                            &frame));
}

static void test_parse_accepts_a_long_frame(void)
{
    uint8_t frame[32];
    nd645_frame_t view;
    uint8_t cs = 0;
    uint16_t total;
    uint16_t i;

    memset(frame, 0, sizeof(frame));
    frame[0] = 0x68;
    memcpy(frame + 1, tsa, ND645_ADDR_LEN);
    frame[7] = 0x68;
    frame[8] = 0xFA;
    frame[9] = 3;
    frame[10] = 0;
    frame[11] = 0x11;
    frame[12] = 0x22;
    frame[13] = 0x33;
    total = ND645_LONG_OVERHEAD + 3;
    for (i = 0; i + 2 < total; i++) {
        cs = (uint8_t)(cs + frame[i]);
    }
    frame[total - 2] = cs;
    frame[total - 1] = 0x16;

    TEST_ASSERT_EQUAL_INT(ND645_FRAME_OK,
                          nd645_frame_parse(frame, total, &view));
    TEST_ASSERT_EQUAL_UINT8(0xFA, view.ctrl);
    TEST_ASSERT_EQUAL_UINT16(3, view.data_len);
    TEST_ASSERT_EQUAL_UINT8(0x11, view.data[0]);
    TEST_ASSERT_EQUAL_UINT16(total, view.frame_len);
}

static void test_parse_rejects_an_overlong_length(void)
{
    uint8_t frame[ND645_OVERHEAD + 1];
    nd645_frame_t view;

    memset(frame, 0, sizeof(frame));
    frame[0] = 0x68;
    frame[7] = 0x68;
    frame[8] = 0x11;
    frame[9] = (uint8_t)(data_max_len + 1);
    TEST_ASSERT_EQUAL_INT(ND645_FRAME_REJECT,
                          nd645_frame_parse(frame, sizeof(frame), &view));
}

/* The wire length field is one byte; larger payloads must be refused, not
 * wrapped into a short frame. */
static void test_tx_rejects_a_payload_above_the_byte_length(void)
{
    uint8_t out[512];
    uint8_t payload[256] = { 0 };

    TEST_ASSERT_EQUAL_INT(-1, nd645_frame_tx(
                                 (nd_mut_span_t){ out, sizeof(out), 0 }, tsa,
                                 0x11, payload, sizeof(payload), 0));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_tx_lays_out_the_legacy_frame);
    RUN_TEST(test_tx_appends_the_segment_number);
    RUN_TEST(test_tx_rejects_a_short_buffer);
    RUN_TEST(test_parse_round_trips_a_frame);
    RUN_TEST(test_parse_needs_more_until_the_tail_arrives);
    RUN_TEST(test_parse_rejects_a_bad_checksum);
    RUN_TEST(test_parse_rejects_a_foreign_lead_byte);
    RUN_TEST(test_parse_accepts_a_long_frame);
    RUN_TEST(test_parse_rejects_an_overlong_length);
    RUN_TEST(test_tx_rejects_a_payload_above_the_byte_length);
    return UNITY_END();
}
