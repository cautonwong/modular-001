/* Guards the range-selection and delta paths of the IDIS profile-generic
 * class: unsigned LONG64 range endpoints above INT64_MAX used to compare as
 * negatives, and the signed delta subtraction could overflow. */
#include "unity.h"

#include <string.h>

#include "components/profiles/idis_pack3/cosem/classes/nd_ic_profile_generic.h"
#include "components/profiles/idis_pack3/cosem/nd_profile_store.h"
#include "components/protocol/dlms/include/nd_axdr.h"
#include "components/storage/memory/byte_store.h"

static nd_idis_profile_state_t g_profile;
static nd_byte_store_t bstore;
static nd_profile_store_storage_t pstorage;
static nd_profile_store_t *pstore;

/* The class calls these two only from action/lookup paths this test does not
 * drive; the store and the profile struct are enough for GET. */
nd_idis_profile_state_t *nd_idis_profiles_find(nd_idis_profiles_t *profiles,
                                               const nd_obis_t *ln)
{
    (void)profiles;
    (void)ln;
    return &g_profile;
}

int nd_idis_profile_capture(nd_idis_profile_state_t *profile, void *port,
                            uint8_t client_sap, const nd_clock_value_t *clock)
{
    (void)profile;
    (void)port;
    (void)client_sap;
    (void)clock;
    return -1;
}

int nd_idis_profile_reset(nd_idis_profile_state_t *profile)
{
    (void)profile;
    return -1;
}

int nd_idis_profiles_reset(nd_idis_profiles_t *profiles,
                           nd_idis_profile_state_t *profile)
{
    (void)profiles;
    (void)profile;
    return -1;
}

void setUp(void)
{
    static uint8_t backing[4096];

    memset(backing, 0xFF, sizeof(backing));
    memset(&bstore, 0, sizeof(bstore));
    nd_byte_store_init(&bstore, backing, sizeof(backing));
    TEST_ASSERT_EQUAL_INT(0, nd_profile_store_init(
                                 &pstorage, nd_byte_store_port(&bstore), 0u, 8u,
                                 64u, 0u, NULL));
    pstore = nd_profile_store_of(&pstorage);
    memset(&g_profile, 0, sizeof(g_profile));
    g_profile.ln = (nd_obis_t){1, 0, 99, 1, 0, 255};
    g_profile.store = pstore;
    g_profile.capture_count = 1;
    g_profile.captures[0] = (nd_capture_object_t){
        .class_id = 3, .ln = {1, 0, 1, 8, 0, 255}, .attribute_id = 2,
        .data_index = 0,
    };
}

void tearDown(void) {}

static void append_record(const uint8_t *record, uint16_t length)
{
    nd_datetime_t now = {.year = 2026, .month = 12, .day = 8};

    TEST_ASSERT_EQUAL_INT(0, nd_profile_store_append(pstore, &now, 0, record,
                                                     length));
}

static void test_signed_delta_does_not_overflow(void)
{
    static const uint8_t minus_one[9] = {
        ND_AXDR_LONG64, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    };
    static const uint8_t int64_max[9] = {
        ND_AXDR_LONG64, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    };
    uint8_t out_buf[256];
    nd_axdr_writer_t writer;

    g_profile.delta = 1;
    append_record(minus_one, sizeof(minus_one));
    append_record(int64_max, sizeof(int64_max));
    nd_axdr_writer_init(&writer, out_buf, sizeof(out_buf));
    /* INT64_MAX - (-1) does not fit a signed delta; the row is emitted as
     * a full value instead of overflowing the subtraction. */
    TEST_ASSERT_EQUAL_INT(ND_OK, nd_ic_profile_generic_get(NULL, 16,
                                                           &g_profile.ln, 2,
                                                           NULL, &writer));
    TEST_ASSERT_GREATER_THAN_size_t(0, writer.len);
}

static void test_unsigned_long64_range_matches_above_int64_max(void)
{
    static const uint8_t value_100[9] = {
        ND_AXDR_LONG64_UNSIGNED, 0, 0, 0, 0, 0, 0, 0, 100,
    };
    static const uint8_t from_u64[9] = {
        ND_AXDR_LONG64_UNSIGNED, 0, 0, 0, 0, 0, 0, 0, 0,
    };
    static const uint8_t to_u64[9] = {
        ND_AXDR_LONG64_UNSIGNED, 0x80, 0, 0, 0, 0, 0, 0, 0,
    };
    uint8_t sel_buf[128];
    uint8_t out_buf[256];
    nd_axdr_writer_t sw;
    nd_axdr_writer_t writer;
    nd_axdr_reader_t sel_reader;

    append_record(value_100, sizeof(value_100));
    nd_axdr_writer_init(&sw, sel_buf, sizeof(sel_buf));
    nd_axdr_put_structure_header(&sw, 2);
    nd_axdr_put_tag(&sw, ND_AXDR_UNSIGNED);
    nd_axdr_put_u8(&sw, 1);
    nd_axdr_put_structure_header(&sw, 4);
    nd_axdr_put_structure_header(&sw, 4);
    nd_axdr_put_tag(&sw, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(&sw, 3);
    nd_axdr_put_tag(&sw, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(&sw, 6);
    nd_axdr_put_octets(&sw, (const uint8_t *)&g_profile.captures[0].ln, 6);
    nd_axdr_put_tag(&sw, ND_AXDR_INTEGER);
    nd_axdr_put_u8(&sw, 2);
    nd_axdr_put_tag(&sw, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(&sw, 0);
    nd_axdr_put_octets(&sw, from_u64, sizeof(from_u64));
    nd_axdr_put_octets(&sw, to_u64, sizeof(to_u64));
    nd_axdr_put_array_header(&sw, 0);
    nd_axdr_reader_init(&sel_reader, sel_buf, sw.len);

    nd_axdr_writer_init(&writer, out_buf, sizeof(out_buf));
    TEST_ASSERT_EQUAL_INT(ND_OK, nd_ic_profile_generic_get(NULL, 16,
                                                           &g_profile.ln, 2,
                                                           &sel_reader,
                                                           &writer));
    /* The response is an array whose count byte is the matched row count. */
    TEST_ASSERT_EQUAL_HEX8(ND_AXDR_ARRAY, out_buf[0]);
    TEST_ASSERT_EQUAL_UINT8(1, out_buf[1]);
}

/* Unsigned LONG64 rows compare in unsigned order: a decrease must fall back
 * to the full value instead of encoding a wrapped delta. */
static void test_unsigned_delta_rejects_a_decrease(void)
{
    static const uint8_t near_max[9] = {
        ND_AXDR_LONG64_UNSIGNED, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF0,
    };
    static const uint8_t ten[9] = {
        ND_AXDR_LONG64_UNSIGNED, 0, 0, 0, 0, 0, 0, 0, 10,
    };
    uint8_t out_buf[256];
    nd_axdr_writer_t writer;

    g_profile.delta = 1;
    append_record(near_max, sizeof(near_max));
    append_record(ten, sizeof(ten));
    nd_axdr_writer_init(&writer, out_buf, sizeof(out_buf));
    TEST_ASSERT_EQUAL_INT(ND_OK, nd_ic_profile_generic_get(NULL, 16,
                                                           &g_profile.ln, 2,
                                                           NULL, &writer));
    /* Row 0 holds 11 bytes; row 1 must be the 9-byte full value, not a
     * 2-byte delta. */
    TEST_ASSERT_EQUAL_size_t(24, writer.len);
    TEST_ASSERT_EQUAL_HEX8(ND_AXDR_LONG64_UNSIGNED, out_buf[15]);
}

/* A +1 step across INT64_MAX is a valid unsigned delta of one. */
static void test_unsigned_delta_crosses_int64_max(void)
{
    static const uint8_t int64_max[9] = {
        ND_AXDR_LONG64_UNSIGNED, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF,
    };
    static const uint8_t int64_max_plus_one[9] = {
        ND_AXDR_LONG64_UNSIGNED, 0x80, 0, 0, 0, 0, 0, 0, 0,
    };
    uint8_t out_buf[256];
    nd_axdr_writer_t writer;

    g_profile.delta = 1;
    append_record(int64_max, sizeof(int64_max));
    append_record(int64_max_plus_one, sizeof(int64_max_plus_one));
    nd_axdr_writer_init(&writer, out_buf, sizeof(out_buf));
    TEST_ASSERT_EQUAL_INT(ND_OK, nd_ic_profile_generic_get(NULL, 16,
                                                           &g_profile.ln, 2,
                                                           NULL, &writer));
    TEST_ASSERT_EQUAL_size_t(17, writer.len);
    TEST_ASSERT_EQUAL_HEX8(ND_AXDR_DELTA_UNSIGNED, out_buf[15]);
    TEST_ASSERT_EQUAL_HEX8(1, out_buf[16]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_signed_delta_does_not_overflow);
    RUN_TEST(test_unsigned_long64_range_matches_above_int64_max);
    RUN_TEST(test_unsigned_delta_rejects_a_decrease);
    RUN_TEST(test_unsigned_delta_crosses_int64_max);
    return UNITY_END();
}
