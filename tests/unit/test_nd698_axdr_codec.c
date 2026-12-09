#include "unity.h"

#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"

void setUp(void) {}
void tearDown(void) {}

static void test_axdr_decode_short_and_long_forms(void)
{
    uint16_t len = 0;
    const uint8_t short_form[] = {0x05, 0x00};
    const uint8_t form_81[] = {0x81, 0x80, 0x00};
    const uint8_t form_82[] = {0x82, 0x01, 0x20, 0x00};
    const uint8_t invalid[] = {0x83, 0x00};

    TEST_ASSERT_EQUAL_UINT8(1, axdr_decode(ND698_TYPE_OCTET_STRING, short_form,
                                           sizeof(short_form), &len));
    TEST_ASSERT_EQUAL_UINT16(5, len);
    TEST_ASSERT_EQUAL_UINT8(2, axdr_decode(ND698_TYPE_OCTET_STRING, form_81,
                                           sizeof(form_81), &len));
    TEST_ASSERT_EQUAL_UINT16(0x80, len);
    TEST_ASSERT_EQUAL_UINT8(3, axdr_decode(ND698_TYPE_OCTET_STRING, form_82,
                                           sizeof(form_82), &len));
    TEST_ASSERT_EQUAL_UINT16(0x0120, len);
    TEST_ASSERT_EQUAL_UINT8(0, axdr_decode(ND698_TYPE_OCTET_STRING, invalid,
                                           sizeof(invalid), &len));
    TEST_ASSERT_EQUAL_UINT16(0, len);
}

/* A form whose continuation bytes do not fit must be rejected before they
 * are read; the one-byte arrays make an over-read an ASan failure. */
static void test_axdr_decode_rejects_truncated_forms(void)
{
    uint16_t len = 0xFFFFu;
    const uint8_t form_81[] = {0x81};
    const uint8_t form_82[] = {0x82, 0x01};

    TEST_ASSERT_EQUAL_UINT8(0, axdr_decode(ND698_TYPE_OCTET_STRING, form_81,
                                           sizeof(form_81), &len));
    TEST_ASSERT_EQUAL_UINT16(0, len);
    TEST_ASSERT_EQUAL_UINT8(0, axdr_decode(ND698_TYPE_OCTET_STRING, form_82,
                                           sizeof(form_82), &len));
    TEST_ASSERT_EQUAL_UINT16(0, len);
    TEST_ASSERT_EQUAL_UINT8(0, axdr_decode(ND698_TYPE_OCTET_STRING, form_81, 0,
                                           &len));
    TEST_ASSERT_EQUAL_UINT8(0, axdr_decode(ND698_TYPE_OCTET_STRING, NULL, 1,
                                           &len));
}

static void test_axdr_len_encode_boundaries(void)
{
    uint8_t buf[4] = {0};

    TEST_ASSERT_EQUAL_UINT8(1, axdr_len_encode(buf, 127));
    TEST_ASSERT_EQUAL_UINT8(127, buf[0]);
    TEST_ASSERT_EQUAL_UINT8(2, axdr_len_encode(buf, 128));
    TEST_ASSERT_EQUAL_UINT8(0x81, buf[0]);
    TEST_ASSERT_EQUAL_UINT8(128, buf[1]);
    TEST_ASSERT_EQUAL_UINT8(2, axdr_len_encode(buf, 255));
    TEST_ASSERT_EQUAL_UINT8(255, buf[1]);
    TEST_ASSERT_EQUAL_UINT8(3, axdr_len_encode(buf, 256));
    TEST_ASSERT_EQUAL_UINT8(0x82, buf[0]);
    TEST_ASSERT_EQUAL_UINT8(0x01, buf[1]);
    TEST_ASSERT_EQUAL_UINT8(0x00, buf[2]);
}

static void test_axdr_get_len_scalars_strings_and_array(void)
{
    const uint8_t null_value[] = {ND698_TYPE_NULL};
    const uint8_t long_value[] = {ND698_TYPE_LONG, 0x00, 0x01};
    const uint8_t string_value[] = {
        ND698_TYPE_OCTET_STRING, 5, 1, 2, 3, 4, 5
    };
    const uint8_t bit_string[] = {ND698_TYPE_BIT_STRING, 9, 0xaa, 0x80};
    const uint8_t array_value[] = {
        ND698_TYPE_ARRAY, 2, ND698_TYPE_BOOL, 0, ND698_TYPE_LONG, 0x00, 0x01
    };

    TEST_ASSERT_EQUAL_UINT16(1, axdr_get_len(null_value, sizeof(null_value)));
    TEST_ASSERT_EQUAL_UINT16(3, axdr_get_len(long_value, sizeof(long_value)));
    TEST_ASSERT_EQUAL_UINT16(7, axdr_get_len(string_value, sizeof(string_value)));
    TEST_ASSERT_EQUAL_UINT16(4, axdr_get_len(bit_string, sizeof(bit_string)));
    TEST_ASSERT_EQUAL_UINT16(7, axdr_get_len(array_value, sizeof(array_value)));
}

static void test_axdr_get_len_rejects_truncated_values(void)
{
    const uint8_t short_string[] = {ND698_TYPE_OCTET_STRING, 5, 1, 2};
    const uint8_t long_form_string[] = {ND698_TYPE_OCTET_STRING, 0x82, 0x01, 0x00, 1};
    const uint8_t truncated_array[] = {ND698_TYPE_ARRAY, 2, ND698_TYPE_BOOL, 0};
    const uint8_t truncated_scalar[] = {ND698_TYPE_LONG, 0};

    TEST_ASSERT_EQUAL_UINT16(0,
        axdr_get_len(short_string, sizeof(short_string)));
    TEST_ASSERT_EQUAL_UINT16(0,
        axdr_get_len(long_form_string, sizeof(long_form_string)));
    TEST_ASSERT_EQUAL_UINT16(0,
        axdr_get_len(truncated_array, sizeof(truncated_array)));
    TEST_ASSERT_EQUAL_UINT16(0,
        axdr_get_len(truncated_scalar, sizeof(truncated_scalar)));
}

/* Reserved tags between the scalar block and the 80..95 block must not index
 * the high-tag table; OI and OAD keep their fixed wire sizes. */
static void test_axdr_get_len_tag_table(void)
{
    const uint8_t oi_value[] = { ND698_TYPE_OI, 0x20, 0x01 };
    const uint8_t oad_value[] = { ND698_TYPE_OAD, 0x20, 0x01, 0x02, 0x00 };
    const uint8_t reserved[] = { 64, 1, 2, 3 };
    const uint8_t reserved_high[] = { 96, 1 };

    TEST_ASSERT_EQUAL_UINT16(3, axdr_get_len(oi_value, sizeof(oi_value)));
    TEST_ASSERT_EQUAL_UINT16(5, axdr_get_len(oad_value, sizeof(oad_value)));
    TEST_ASSERT_EQUAL_UINT16(0, axdr_get_len(reserved, sizeof(reserved)));
    TEST_ASSERT_EQUAL_UINT16(0,
        axdr_get_len(reserved_high, sizeof(reserved_high)));
}

/* ROAD and RCSD wire lengths include their count bytes: a 14-byte ROAD with
 * count 2 and a 17-byte RCSD with a ROAD CSD plus one OAD CSD. */
static void test_axdr_get_len_road_and_rcsd_count_bytes(void)
{
    const uint8_t road[] = { 82, 0x50, 0x02, 0x02, 0x00, 0x02,
                             0x00, 0x10, 0x02, 0x00, 0x00, 0x20, 0x02, 0x00 };
    const uint8_t rcsd[] = { 96, 2,
                             1, 0x50, 0x02, 0x02, 0x00, 1,
                             0x00, 0x10, 0x02, 0x00,
                             0, 0x00, 0x20, 0x02, 0x00 };

    TEST_ASSERT_EQUAL_UINT16(14, axdr_get_len(road, sizeof(road)));
    TEST_ASSERT_EQUAL_UINT16(17, axdr_get_len(rcsd, sizeof(rcsd)));
    TEST_ASSERT_EQUAL_UINT16(0, axdr_get_len(road, sizeof(road) - 1u));
    TEST_ASSERT_EQUAL_UINT16(0, axdr_get_len(rcsd, sizeof(rcsd) - 1u));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_axdr_decode_short_and_long_forms);
    RUN_TEST(test_axdr_decode_rejects_truncated_forms);
    RUN_TEST(test_axdr_len_encode_boundaries);
    RUN_TEST(test_axdr_get_len_scalars_strings_and_array);
    RUN_TEST(test_axdr_get_len_rejects_truncated_values);
    RUN_TEST(test_axdr_get_len_tag_table);
    RUN_TEST(test_axdr_get_len_road_and_rcsd_count_bytes);
    return UNITY_END();
}
