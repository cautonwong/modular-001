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

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_wipes_only_the_requested_range);
    RUN_TEST(test_zero_length_leaves_the_buffer);
    RUN_TEST(test_null_is_ignored);
    return UNITY_END();
}
