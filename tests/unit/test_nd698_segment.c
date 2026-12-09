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

/* A MIDDLE/LAST without an opened FIRST is dropped; it must not seed a
 * transfer with data from the middle of the stream. */
static void test_698_middle_without_first_is_dropped(void)
{
    nd698_segment_rx_t seg;
    uint8_t base[64] = { 0 };
    uint8_t payload[] = { 0x02, 0xc0, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE };
    uint8_t confirm[2] = { 0 };
    uint16_t confirm_len = 0;

    nd698_segment_rx_init(&seg);
    TEST_ASSERT_EQUAL_INT(ND698_SEG_DROP,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                payload, sizeof(payload),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_UINT16(0, seg.block.total_len);
    TEST_ASSERT_EQUAL_UINT8(0, seg.segment_no);
    TEST_ASSERT_EQUAL_UINT8(0, base[0]);
}

/* An in-order MIDDLE after FIRST accumulates and confirms. */
static void test_698_middle_after_first_accumulates(void)
{
    nd698_segment_rx_t seg;
    uint8_t base[64] = { 0 };
    uint8_t first[] = { 0x00, 0x00, 'A', 'A' };
    uint8_t middle[] = { 0x01, 0xc0, 'B', 'B', 'B' };
    uint8_t confirm[2] = { 0 };
    uint16_t confirm_len = 0;

    nd698_segment_rx_init(&seg);
    TEST_ASSERT_EQUAL_INT(ND698_SEG_CONFIRM,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                first, sizeof(first), confirm,
                                                &confirm_len));
    TEST_ASSERT_EQUAL_INT(ND698_SEG_CONFIRM,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                middle, sizeof(middle),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_UINT16(5, seg.block.total_len);
    TEST_ASSERT_EQUAL_MEMORY("AABBB", base, 5);
    TEST_ASSERT_EQUAL_UINT8(0x01, confirm[0]);
    TEST_ASSERT_EQUAL_UINT8(0x80, confirm[1]);
}

/* Segment zero is reserved: a rogue LAST(0) or MIDDLE(0) is dropped and the
 * opened FIRST stays intact. */
static void test_698_segment_zero_is_rejected(void)
{
    nd698_segment_rx_t seg;
    uint8_t base[64] = { 0 };
    uint8_t first[] = { 0x00, 0x00, 'X', 'Y', 'Z', 'W' };
    uint8_t last0[] = { 0x00, 0x40, 'P', 'W', 'N' };
    uint8_t middle0[] = { 0x00, 0xc0, 'P', 'W', 'N' };
    uint8_t confirm[2] = { 0 };
    uint16_t confirm_len = 0;

    nd698_segment_rx_init(&seg);
    TEST_ASSERT_EQUAL_INT(ND698_SEG_DROP,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                last0, sizeof(last0), confirm,
                                                &confirm_len));
    TEST_ASSERT_EQUAL_INT(ND698_SEG_CONFIRM,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                first, sizeof(first), confirm,
                                                &confirm_len));
    TEST_ASSERT_EQUAL_INT(ND698_SEG_DROP,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                last0, sizeof(last0), confirm,
                                                &confirm_len));
    TEST_ASSERT_EQUAL_UINT16(4, seg.block.total_len);
    TEST_ASSERT_EQUAL_MEMORY("XYZW", base, 4);
    TEST_ASSERT_EQUAL_INT(ND698_SEG_DROP,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                middle0, sizeof(middle0),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_UINT16(4, seg.block.total_len);
    TEST_ASSERT_EQUAL_MEMORY("XYZW", base, 4);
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

/* A LAST segment with no FIRST before it must not complete an empty APDU. */
static void test_698_last_without_first_is_dropped(void)
{
    nd698_segment_rx_t seg;
    uint8_t base[64] = { 0 };
    uint8_t payload[] = { 0x05, 0x40, 0x02, 0x99 };
    uint8_t confirm[2] = { 0 };
    uint16_t confirm_len = 0;

    nd698_segment_rx_init(&seg);
    TEST_ASSERT_EQUAL_INT(ND698_SEG_DROP,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                payload, sizeof(payload),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_UINT16(0, seg.apdu_len);
    TEST_ASSERT_EQUAL_UINT16(0, seg.block.total_len);
}

/* A new transfer's FIRST clears the previous transfer's retransmission
 * anchors, so its LAST cannot truncate against a stale length. */
static void test_698_new_first_clears_stale_retransmission_anchor(void)
{
    nd698_segment_rx_t seg;
    uint8_t base[64] = { 0 };
    uint8_t confirm[2] = { 0 };
    uint16_t confirm_len = 0;
    uint8_t t1_first[] = { 0x00, 0x00, 'A', 'A', 'A', 'A', 'A',
                           'A', 'A', 'A', 'A', 'A' };
    uint8_t t1_middle[] = { 0x01, 0xC0, 'B', 'B' };
    uint8_t t2_first[] = { 0x00, 0x00, 'X', 'Y', 'Z', 'W' };
    uint8_t t2_last[] = { 0x01, 0x40, '1', '2' };

    nd698_segment_rx_init(&seg);
    TEST_ASSERT_EQUAL_INT(ND698_SEG_CONFIRM,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                t1_first, sizeof(t1_first),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_INT(ND698_SEG_CONFIRM,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                t1_middle, sizeof(t1_middle),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_INT(ND698_SEG_CONFIRM,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                t2_first, sizeof(t2_first),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_INT(ND698_SEG_COMPLETE,
                          nd698_segment_rx_step(&seg, base, sizeof(base),
                                                t2_last, sizeof(t2_last),
                                                confirm, &confirm_len));
    TEST_ASSERT_EQUAL_UINT16(6, seg.apdu_len);
    TEST_ASSERT_EQUAL_MEMORY("XYZW12", base, 6);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_698_first_segment_accumulates_and_confirms);
    RUN_TEST(test_698_middle_without_first_is_dropped);
    RUN_TEST(test_698_middle_after_first_accumulates);
    RUN_TEST(test_698_segment_zero_is_rejected);
    RUN_TEST(test_698_last_without_first_is_dropped);
    RUN_TEST(test_698_new_first_clears_stale_retransmission_anchor);
    RUN_TEST(test_698_segment_tx_selects_first_middle_last);
    return UNITY_END();
}
