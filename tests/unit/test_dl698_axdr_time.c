#include "unity.h"

#include <string.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_ti_to_second_units(void)
{
    TEST_ASSERT_EQUAL_UINT32(0, nd_dl698_ti_to_second(0, 0));
    TEST_ASSERT_EQUAL_UINT32(7, nd_dl698_ti_to_second(0, 7));
    TEST_ASSERT_EQUAL_UINT32(60, nd_dl698_ti_to_second(1, 1));
    TEST_ASSERT_EQUAL_UINT32(3600, nd_dl698_ti_to_second(2, 1));
    TEST_ASSERT_EQUAL_UINT32(86400, nd_dl698_ti_to_second(3, 1));
    TEST_ASSERT_EQUAL_UINT32(2592000, nd_dl698_ti_to_second(4, 1));
    TEST_ASSERT_EQUAL_UINT32(31536000, nd_dl698_ti_to_second(5, 1));
    TEST_ASSERT_EQUAL_UINT32(0, nd_dl698_ti_to_second(6, 1));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ti_to_second_units);
    return UNITY_END();
}
