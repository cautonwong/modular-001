#include "unity.h"

#include <string.h>

#include "application/adapters/dl698/fr_axdr.h"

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

static void test_record_len_parses_without_touching_the_input(void)
{
    uint8_t buf[10] = { 0xaa, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                        0x00, 0x00 };
    uint8_t before[sizeof(buf)];
    uint16_t rsd_len = 0;
    uint16_t rcsd_len = 0;
    uint16_t total;

    memcpy(before, buf, sizeof(buf));
    total = axdr_record_len_get(buf + 1, 8, &rsd_len, &rcsd_len);

    TEST_ASSERT_EQUAL_UINT16(2, total);
    TEST_ASSERT_EQUAL_UINT16(1, rsd_len);
    TEST_ASSERT_EQUAL_UINT16(1, rcsd_len);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(before, buf, sizeof(buf));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ti_to_second_units);
    RUN_TEST(test_record_len_parses_without_touching_the_input);
    return UNITY_END();
}
