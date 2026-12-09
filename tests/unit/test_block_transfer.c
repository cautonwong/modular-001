#include "unity.h"

#include "components/services/block_transfer/include/block_transfer.h"

static nd_bt_storage_t storage;
static nd_bt_t *bt;

void setUp(void)
{
    bt = nd_bt_of(&storage);
    nd_bt_init(bt);
}

void tearDown(void)
{
}

static nd_bt_view_t view(void)
{
    nd_bt_view_t value;
    nd_bt_view(bt, &value);
    return value;
}

static void test_init_is_idle(void)
{
    nd_bt_view_t state = view();
    TEST_ASSERT_EQUAL_UINT8(0, state.active);
    TEST_ASSERT_EQUAL_UINT16(0, state.total_blocks);
    TEST_ASSERT_EQUAL_UINT16(1, state.next_block);
}

static void test_start_rejects_zero_and_keeps_state(void)
{
    uint8_t is_last = 0;

    TEST_ASSERT_EQUAL_INT(0, nd_bt_start(bt, 3));
    TEST_ASSERT_EQUAL_INT(-1, nd_bt_start(bt, 0));
    nd_bt_view_t state = view();
    TEST_ASSERT_EQUAL_UINT8(1, state.active);
    TEST_ASSERT_EQUAL_UINT16(3, state.total_blocks);
    TEST_ASSERT_EQUAL_UINT16(1, state.next_block);
    TEST_ASSERT_EQUAL_INT(ND_BT_OK, nd_bt_next(bt, 1, &is_last));
}

static void test_start_resets_transfer_in_progress(void)
{
    uint8_t is_last = 0;

    TEST_ASSERT_EQUAL_INT(0, nd_bt_start(bt, 3));
    TEST_ASSERT_EQUAL_INT(ND_BT_OK, nd_bt_next(bt, 1, &is_last));
    TEST_ASSERT_EQUAL_INT(0, nd_bt_start(bt, 2));
    nd_bt_view_t state = view();
    TEST_ASSERT_EQUAL_UINT8(1, state.active);
    TEST_ASSERT_EQUAL_UINT16(2, state.total_blocks);
    TEST_ASSERT_EQUAL_UINT16(1, state.next_block);
    TEST_ASSERT_EQUAL_INT(ND_BT_OK, nd_bt_next(bt, 1, &is_last));
}

static void test_sequence_is_monotonic_and_last_closes(void)
{
    uint8_t is_last = 0xFF;

    TEST_ASSERT_EQUAL_INT(0, nd_bt_start(bt, 3));
    TEST_ASSERT_EQUAL_INT(ND_BT_OK, nd_bt_next(bt, 1, &is_last));
    TEST_ASSERT_EQUAL_UINT8(0, is_last);
    TEST_ASSERT_EQUAL_UINT16(2, view().next_block);
    TEST_ASSERT_EQUAL_INT(ND_BT_OK, nd_bt_next(bt, 2, &is_last));
    TEST_ASSERT_EQUAL_UINT8(0, is_last);
    TEST_ASSERT_EQUAL_UINT16(3, view().next_block);
    TEST_ASSERT_EQUAL_INT(ND_BT_OK, nd_bt_next(bt, 3, &is_last));
    TEST_ASSERT_EQUAL_UINT8(1, is_last);
    nd_bt_view_t state = view();
    TEST_ASSERT_EQUAL_UINT8(0, state.active);
    TEST_ASSERT_EQUAL_UINT16(4, state.next_block);
    TEST_ASSERT_EQUAL_UINT16(3, state.total_blocks);
}

static void test_duplicate_and_out_of_order_reject_unchanged(void)
{
    uint8_t is_last = 0xAA;

    TEST_ASSERT_EQUAL_INT(0, nd_bt_start(bt, 4));
    TEST_ASSERT_EQUAL_INT(ND_BT_OK, nd_bt_next(bt, 1, &is_last));
    nd_bt_view_t before = view();

    is_last = 0xAA;
    TEST_ASSERT_EQUAL_INT(ND_BT_REJECT, nd_bt_next(bt, 1, &is_last));
    TEST_ASSERT_EQUAL_UINT8(0xAA, is_last);
    nd_bt_view_t after = view();
    TEST_ASSERT_EQUAL_UINT8(before.active, after.active);
    TEST_ASSERT_EQUAL_UINT16(before.total_blocks, after.total_blocks);
    TEST_ASSERT_EQUAL_UINT16(before.next_block, after.next_block);

    TEST_ASSERT_EQUAL_INT(ND_BT_REJECT, nd_bt_next(bt, 3, &is_last));
    after = view();
    TEST_ASSERT_EQUAL_UINT16(before.next_block, after.next_block);
}

static void test_bounds_reject_zero_and_past_total(void)
{
    uint8_t is_last = 0;

    TEST_ASSERT_EQUAL_INT(ND_BT_REJECT, nd_bt_next(bt, 1, &is_last));
    TEST_ASSERT_EQUAL_INT(0, nd_bt_start(bt, 2));
    TEST_ASSERT_EQUAL_INT(ND_BT_REJECT, nd_bt_next(bt, 0, &is_last));
    TEST_ASSERT_EQUAL_INT(ND_BT_REJECT, nd_bt_next(bt, 3, &is_last));
    TEST_ASSERT_EQUAL_UINT16(1, view().next_block);
    TEST_ASSERT_EQUAL_INT(ND_BT_OK, nd_bt_next(bt, 1, &is_last));
    TEST_ASSERT_EQUAL_INT(ND_BT_OK, nd_bt_next(bt, 2, &is_last));
    TEST_ASSERT_EQUAL_INT(ND_BT_REJECT, nd_bt_next(bt, 3, &is_last));
    TEST_ASSERT_EQUAL_UINT8(0, view().active);
}

static void test_full_uint16_total_completes_without_wrap(void)
{
    uint8_t is_last = 0;
    uint32_t block;

    TEST_ASSERT_EQUAL_INT(0, nd_bt_start(bt, UINT16_MAX));
    for (block = 1u; block <= (uint32_t)UINT16_MAX; block++) {
        TEST_ASSERT_EQUAL_INT(ND_BT_OK,
                              nd_bt_next(bt, (uint16_t)block, &is_last));
    }
    TEST_ASSERT_EQUAL_UINT8(1, is_last);
    nd_bt_view_t state = view();
    TEST_ASSERT_EQUAL_UINT8(0, state.active);
    TEST_ASSERT_EQUAL_UINT16(UINT16_MAX, state.total_blocks);
    TEST_ASSERT_EQUAL_UINT32((uint32_t)UINT16_MAX + 1u, state.next_block);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_is_idle);
    RUN_TEST(test_start_rejects_zero_and_keeps_state);
    RUN_TEST(test_start_resets_transfer_in_progress);
    RUN_TEST(test_sequence_is_monotonic_and_last_closes);
    RUN_TEST(test_duplicate_and_out_of_order_reject_unchanged);
    RUN_TEST(test_bounds_reject_zero_and_past_total);
    RUN_TEST(test_full_uint16_total_completes_without_wrap);
    return UNITY_END();
}
