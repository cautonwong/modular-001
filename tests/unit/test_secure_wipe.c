#include "unity.h"

#include <string.h>

#include "domains/common/secure_wipe.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_wipes_only_the_requested_range(void)
{
    uint8_t buffer[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    const uint8_t expected[8] = { 1, 2, 0, 0, 0, 0, 7, 8 };

    nd_secure_wipe(buffer + 2, 4);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(buffer));
}

static void test_zero_length_leaves_the_buffer(void)
{
    uint8_t buffer[4] = { 9, 8, 7, 6 };
    const uint8_t expected[4] = { 9, 8, 7, 6 };

    nd_secure_wipe(buffer, 0);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(buffer));
}

static void test_null_is_ignored(void)
{
    nd_secure_wipe(NULL, 0);
    nd_secure_wipe(NULL, 8);
    TEST_PASS();
}

static void test_consttime_eq_matches_and_rejects(void)
{
    const uint8_t expected[4] = { 1, 2, 3, 4 };
    const uint8_t actual[4] = { 1, 2, 3, 4 };
    const uint8_t first[4] = { 9, 2, 3, 4 };
    const uint8_t last[4] = { 1, 2, 3, 9 };
    const uint8_t cancel_pair[4] = { 1 ^ 0x55, 2 ^ 0x55, 3, 4 };
    const uint8_t cancel_ff[4] = { 0xFF, 0xFF, 0, 0 };
    const uint8_t zeros[4] = { 0, 0, 0, 0 };

    TEST_ASSERT_EQUAL_INT(1, nd_consttime_eq(expected, actual, 4));
    TEST_ASSERT_EQUAL_INT(0, nd_consttime_eq(expected, first, 4));
    TEST_ASSERT_EQUAL_INT(0, nd_consttime_eq(expected, last, 4));
    TEST_ASSERT_EQUAL_INT(0, nd_consttime_eq(expected, cancel_pair, 4));
    TEST_ASSERT_EQUAL_INT(0, nd_consttime_eq(zeros, cancel_ff, 4));
    TEST_ASSERT_EQUAL_INT(1, nd_consttime_eq(expected, last, 0));
    TEST_ASSERT_EQUAL_INT(0, nd_consttime_eq(NULL, actual, 4));
    TEST_ASSERT_EQUAL_INT(0, nd_consttime_eq(expected, NULL, 4));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_wipes_only_the_requested_range);
    RUN_TEST(test_zero_length_leaves_the_buffer);
    RUN_TEST(test_null_is_ignored);
    RUN_TEST(test_consttime_eq_matches_and_rejects);
    return UNITY_END();
}
