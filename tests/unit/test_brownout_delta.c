#include "unity.h"

#include <string.h>

#include "domains/common/brownout_delta.h"

static nd_brownout_delta_t first;
static nd_brownout_delta_t second;

void setUp(void) {}
void tearDown(void) {}

static void fill(nd_brownout_delta_t *delta, uint32_t generation,
                 uint16_t forward)
{
    nd_brownout_delta_init(delta);
    delta->gen_seq = generation;
    delta->fwd_pulses[0] = forward;
    delta->rev_pulses[12] = (uint16_t)(forward + 1u);
    delta->flags = 0xA5A5u;
    delta->tariff = 3u;
    delta->power_ts_lo = 0x11223344u;
    delta->power_ts_hi = 0x55667788u;
    nd_brownout_delta_seal(delta);
}

static void test_layout_is_exactly_128_bytes(void)
{
    TEST_ASSERT_EQUAL_UINT32(128u, sizeof(nd_brownout_delta_t));
    TEST_ASSERT_EQUAL_UINT32(4u, offsetof(nd_brownout_delta_t, gen_seq));
    TEST_ASSERT_EQUAL_UINT32(8u, offsetof(nd_brownout_delta_t, fwd_pulses));
    TEST_ASSERT_EQUAL_UINT32(34u, offsetof(nd_brownout_delta_t, rev_pulses));
    TEST_ASSERT_EQUAL_UINT32(60u, offsetof(nd_brownout_delta_t, flags));
    TEST_ASSERT_EQUAL_UINT32(68u, offsetof(nd_brownout_delta_t, power_ts_lo));
    TEST_ASSERT_EQUAL_UINT32(76u, offsetof(nd_brownout_delta_t, tail_rsv));
    TEST_ASSERT_EQUAL_UINT32(124u, offsetof(nd_brownout_delta_t, crc32));
}

static void test_seal_and_decode_round_trip(void)
{
    uint8_t bytes[ND_BROWNOUT_DELTA_BYTES];
    nd_brownout_delta_t decoded;

    fill(&first, 7u, 42u);
    TEST_ASSERT_EQUAL_INT(1, nd_brownout_delta_valid(&first));
    TEST_ASSERT_EQUAL_INT(0, nd_brownout_delta_decode(&first, sizeof(first),
                                                      &decoded));
    TEST_ASSERT_EQUAL_UINT32(7u, decoded.gen_seq);
    TEST_ASSERT_EQUAL_UINT16(42u, decoded.fwd_pulses[0]);
    TEST_ASSERT_EQUAL_UINT16(43u, decoded.rev_pulses[12]);
    TEST_ASSERT_EQUAL_UINT32(0x11223344u, decoded.power_ts_lo);
    TEST_ASSERT_EQUAL_UINT32(0x55667788u, decoded.power_ts_hi);
    TEST_ASSERT_EQUAL_UINT32(3u, decoded.tariff);

    memcpy(bytes, &first, sizeof(bytes));
    bytes[ND_BROWNOUT_DELTA_BYTES - 2u] ^= 0x01u; /* torn tail write */
    TEST_ASSERT_EQUAL_INT(-1, nd_brownout_delta_decode(bytes, sizeof(bytes),
                                                       &decoded));
    TEST_ASSERT_EQUAL_INT(-1, nd_brownout_delta_decode(&first,
                                                       sizeof(first) - 1u,
                                                       &decoded));
    TEST_ASSERT_EQUAL_INT(-1, nd_brownout_delta_decode(NULL, sizeof(first),
                                                       &decoded));
}

static void test_crc_rejects_each_payload_change(void)
{
    fill(&first, 1u, 1u);
    first.fwd_pulses[3] ^= 0x8000u;
    TEST_ASSERT_EQUAL_INT(0, nd_brownout_delta_valid(&first));
    fill(&first, 1u, 1u);
    first.magic = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_brownout_delta_valid(&first));
    fill(&first, 1u, 1u);
    first.version = 2u;
    TEST_ASSERT_EQUAL_INT(0, nd_brownout_delta_valid(&first));
}

static void test_newest_prefers_the_higher_generation(void)
{
    fill(&first, 10u, 1u);
    fill(&second, 11u, 2u);
    TEST_ASSERT_EQUAL_PTR(&second, nd_brownout_delta_newest(&first, &second));
    TEST_ASSERT_EQUAL_PTR(&second, nd_brownout_delta_newest(&second, &first));

    second.tail_rsv[0] ^= 0xFFu; /* torn slot */
    TEST_ASSERT_EQUAL_PTR(&first, nd_brownout_delta_newest(&first, &second));
    TEST_ASSERT_EQUAL_PTR(&first, nd_brownout_delta_newest(&second, &first));
    TEST_ASSERT_NULL(nd_brownout_delta_newest(&second, &second));
}

static void test_generation_comparison_wraps(void)
{
    fill(&first, 0xFFFFFFFFu, 1u);
    fill(&second, 1u, 2u);
    TEST_ASSERT_EQUAL_PTR(&second, nd_brownout_delta_newest(&first, &second));
}

static void test_base_generation_round_trip(void)
{
    uint8_t bytes[ND_BROWNOUT_DELTA_BYTES];
    nd_brownout_delta_t decoded;

    fill(&first, 3u, 1u);
    nd_brownout_delta_set_base_generation(&first, 0x12345678u);
    nd_brownout_delta_seal(&first);
    TEST_ASSERT_EQUAL_UINT32(0x12345678u,
                             nd_brownout_delta_base_generation(&first));
    memcpy(bytes, &first, sizeof(bytes));
    TEST_ASSERT_EQUAL_INT(0, nd_brownout_delta_decode(bytes, sizeof(bytes),
                                                      &decoded));
    TEST_ASSERT_EQUAL_UINT32(0x12345678u,
                             nd_brownout_delta_base_generation(&decoded));
    bytes[offsetof(nd_brownout_delta_t, tail_rsv) + 1u] ^= 0x01u;
    TEST_ASSERT_EQUAL_INT(-1, nd_brownout_delta_decode(bytes, sizeof(bytes),
                                                       &decoded));
}

static void test_write_budget_formula(void)
{
    TEST_ASSERT_EQUAL_UINT32(6u, ND_BROWNOUT_MAX_WRITE_MS(5u, 128u));
    TEST_ASSERT_EQUAL_UINT32(6u, nd_brownout_delta_write_ms(5u, 128u));
    TEST_ASSERT_EQUAL_UINT32(7u, ND_BROWNOUT_MAX_WRITE_MS(3u, 64u));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_brownout_delta_write_ms(5u, 0u));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_layout_is_exactly_128_bytes);
    RUN_TEST(test_seal_and_decode_round_trip);
    RUN_TEST(test_crc_rejects_each_payload_change);
    RUN_TEST(test_newest_prefers_the_higher_generation);
    RUN_TEST(test_generation_comparison_wraps);
    RUN_TEST(test_base_generation_round_trip);
    RUN_TEST(test_write_budget_formula);
    return UNITY_END();
}
