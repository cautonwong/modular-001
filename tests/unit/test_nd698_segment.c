#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd698_segment.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_698_first_segment_accumulates_and_confirms(void)
{
    nd698_segment_rx_t seg;
    uint8_t base[64] = { 0 };
    uint8_t payload[] = { 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55 };
    uint8_t confirm[2] = { 0 };
    uint16_t confirm_len = 0;

    nd698_segment_rx_init(&seg);
    TEST_ASSERT_EQUAL_INT(ND698_SEG_CONFIRM,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                payload, sizeof(payload),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_UINT16(5, seg.block.total_len);
    TEST_ASSERT_EQUAL_UINT16(5, seg.apdu_len);
    TEST_ASSERT_EQUAL_UINT8(1, seg.segment_no);
    TEST_ASSERT_EQUAL_MEMORY(payload + 2, base, 5);
    TEST_ASSERT_EQUAL_UINT16(2, confirm_len);
    TEST_ASSERT_EQUAL_UINT8(0x00, confirm[0]);
    TEST_ASSERT_EQUAL_UINT8(0x80, confirm[1]);
}

static void test_698_out_of_order_segment_resets_block(void)
{
    nd698_segment_rx_t seg;
    uint8_t base[64] = { 0 };
    uint8_t payload[] = { 0x02, 0xc0, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE };
    uint8_t confirm[2] = { 0 };
    uint16_t confirm_len = 0;

    nd698_segment_rx_init(&seg);
    seg.segment_no = 5;
    TEST_ASSERT_EQUAL_INT(ND698_SEG_CONFIRM,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                payload, sizeof(payload),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_UINT16(0, seg.block.total_len);
    TEST_ASSERT_EQUAL_UINT8(0, seg.segment_no);
    TEST_ASSERT_EQUAL_UINT8(0xAA, base[0]);
    TEST_ASSERT_EQUAL_UINT8(0x02, confirm[0]);
    TEST_ASSERT_EQUAL_UINT8(0x80, confirm[1]);
}

static void test_698_segment_tx_selects_first_middle_last(void)
{
    uint8_t ctrl = 0;
    uint16_t no = 0;
    nd698_tx_segment_t phase = ND698_TX_SINGLE;

    TEST_ASSERT_EQUAL_UINT16(1024,
                             nd698_segment_tx_step(&ctrl, &no, &phase,
                                                   1300, 1024));
    TEST_ASSERT_TRUE((ctrl & 0x20u) != 0);
    TEST_ASSERT_EQUAL_INT(ND698_TX_FIRST, phase);
    TEST_ASSERT_EQUAL_UINT16(0, no);

    ctrl = 0;
    TEST_ASSERT_EQUAL_UINT16(1024,
                             nd698_segment_tx_step(&ctrl, &no, &phase,
                                                   1300, 1024));
    TEST_ASSERT_EQUAL_INT(ND698_TX_MIDDLE, phase);
    TEST_ASSERT_EQUAL_UINT16(0xc000, no);

    ctrl = 0;
    TEST_ASSERT_EQUAL_UINT16(100,
                             nd698_segment_tx_step(&ctrl, &no, &phase,
                                                   100, 1024));
    TEST_ASSERT_EQUAL_INT(ND698_TX_LAST, phase);
    TEST_ASSERT_EQUAL_UINT16(0x4000, no);
    TEST_ASSERT_TRUE((ctrl & 0x20u) != 0);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_698_first_segment_accumulates_and_confirms);
    RUN_TEST(test_698_out_of_order_segment_resets_block);
    RUN_TEST(test_698_segment_tx_selects_first_middle_last);
    return UNITY_END();
}
