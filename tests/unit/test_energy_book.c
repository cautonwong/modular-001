#include "unity.h"

#include "domains/metering/energy.h"

static nd_energy_book_storage_t storage;
static nd_energy_book_t *book;

static nd_energy_channel_t channel(nd_energy_direction_t direction)
{
    return nd_energy_book_channel(book, direction);
}

static void set_channel(nd_energy_direction_t direction,
                        const nd_energy_channel_t *value)
{
    nd_energy_book_set_channel(book, direction, value);
}

static uint32_t slot_integer(nd_energy_direction_t direction, uint8_t tariff)
{
    nd_energy_channel_t value = channel(direction);
    return value.slots[tariff].integer;
}

static uint16_t slot_fraction(nd_energy_direction_t direction, uint8_t tariff)
{
    nd_energy_channel_t value = channel(direction);
    return value.slots[tariff].fraction;
}

static void set_fraction(nd_energy_direction_t direction, uint8_t tariff,
                         uint16_t fraction)
{
    nd_energy_channel_t value = channel(direction);
    value.slots[tariff].fraction = fraction;
    set_channel(direction, &value);
}

static uint32_t month_integer(void)
{
    return nd_energy_book_month(book).integer;
}

static void set_month_fraction(uint16_t fraction)
{
    nd_energy_amount_t month = nd_energy_book_month(book);
    month.fraction = fraction;
    nd_energy_book_set_month(book, &month);
}

void setUp(void)
{
    book = nd_energy_book_init(&storage, 2000,
                               ND_CAL_ADD_POS | ND_CAL_ADD_NEG, 200);
}

void tearDown(void) {}

static void test_init_zeroes_book(void)
{
    TEST_ASSERT_EQUAL_UINT32(0, slot_integer(ND_ENERGY_FORWARD, 0));
    TEST_ASSERT_EQUAL_UINT32(0, month_integer());
}

static void test_one_pulse_lands_in_total_and_tariff(void)
{
    nd_energy_update_t update = nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 3, 1);

    TEST_ASSERT_EQUAL_UINT16(1, slot_fraction(ND_ENERGY_FORWARD, 0));
    TEST_ASSERT_EQUAL_UINT16(1, slot_fraction(ND_ENERGY_FORWARD, 3));
    TEST_ASSERT_TRUE(update.energy_changed);
    TEST_ASSERT_FALSE(update.energy_save_due);
}

static void test_step_carries_into_hundredths_of_kwh(void)
{
    nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 3, 20);

    TEST_ASSERT_EQUAL_UINT32(1, slot_integer(ND_ENERGY_FORWARD, 3));
    TEST_ASSERT_EQUAL_UINT16(0, slot_fraction(ND_ENERGY_FORWARD, 3));
    TEST_ASSERT_EQUAL_UINT32(1, slot_integer(ND_ENERGY_FORWARD, 0));
}

static void test_read_resolutions_match_legacy_formula(void)
{
    nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 0, 4000);

    TEST_ASSERT_EQUAL_INT64(20000, nd_energy_read(book, ND_ENERGY_FORWARD, 0,
                                                  ND_ENERGY_RES_0_0001_KWH));
    TEST_ASSERT_EQUAL_INT64(200, nd_energy_read(book, ND_ENERGY_FORWARD, 0,
                                                ND_ENERGY_RES_0_01_KWH));
}

static void test_save_due_when_total_crosses_step_boundary(void)
{
    nd_energy_update_t update = nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 0, 4000);

    TEST_ASSERT_TRUE(update.energy_save_due);
}

static void test_month_accumulates_when_cal_word_allows(void)
{
    nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 0, 20);
    nd_energy_add_pulses(book, ND_ENERGY_REVERSE, 0, 20);

    TEST_ASSERT_EQUAL_UINT32(2, month_integer());
}

static void test_month_ignores_direction_outside_cal_word(void)
{
    book = nd_energy_book_init(&storage, 2000, ND_CAL_ADD_POS, 200);

    nd_energy_update_t update = nd_energy_add_pulses(book, ND_ENERGY_REVERSE, 0, 20);

    TEST_ASSERT_TRUE(update.energy_changed);
    TEST_ASSERT_FALSE(update.month_changed);
    TEST_ASSERT_EQUAL_UINT32(0, month_integer());
}

static void test_combined_read_sums_both_directions(void)
{
    nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 0, 20);
    nd_energy_add_pulses(book, ND_ENERGY_REVERSE, 0, 20);

    TEST_ASSERT_EQUAL_INT64(200, nd_energy_read_combined(book, 0,
                                                         ND_ENERGY_RES_0_0001_KWH));
}

static void test_tariff_zero_and_out_of_range_map_to_first_step(void)
{
    nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 0, 20);
    nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 200, 20);

    TEST_ASSERT_EQUAL_UINT32(2, slot_integer(ND_ENERGY_FORWARD, 1));
    TEST_ASSERT_EQUAL_UINT32(2, slot_integer(ND_ENERGY_FORWARD, 0));
}

static void test_zero_meter_const_is_inert(void)
{
    book = nd_energy_book_init(&storage, 0, ND_CAL_ADD_POS, 200);

    nd_energy_update_t update = nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 1, 100);

    TEST_ASSERT_FALSE(update.energy_changed);
    TEST_ASSERT_EQUAL_UINT32(0, slot_integer(ND_ENERGY_FORWARD, 0));
}

static void test_clear_zeroes_energy_and_month(void)
{
    nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 1, 4000);
    nd_energy_add_pulses(book, ND_ENERGY_REVERSE, 2, 4000);

    nd_energy_clear(book);

    TEST_ASSERT_EQUAL_UINT32(0, slot_integer(ND_ENERGY_FORWARD, 0));
    TEST_ASSERT_EQUAL_UINT32(0, slot_integer(ND_ENERGY_REVERSE, 2));
    TEST_ASSERT_EQUAL_UINT32(0, month_integer());
}

static void test_zero_pulse_call_carries_a_pending_fraction(void)
{
    set_fraction(ND_ENERGY_FORWARD, 1, 20);
    set_fraction(ND_ENERGY_FORWARD, 0, 20);
    nd_energy_update_t update = nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 1, 0);

    TEST_ASSERT_TRUE(update.energy_changed);
    TEST_ASSERT_EQUAL_UINT32(1, slot_integer(ND_ENERGY_FORWARD, 1));
    TEST_ASSERT_EQUAL_UINT16(0, slot_fraction(ND_ENERGY_FORWARD, 1));
    TEST_ASSERT_EQUAL_UINT32(1, slot_integer(ND_ENERGY_FORWARD, 0));
}

static void test_month_carries_without_the_cal_word_bit(void)
{
    book = nd_energy_book_init(&storage, 2000, ND_CAL_ADD_POS, 200);
    set_month_fraction(20);
    nd_energy_update_t update = nd_energy_add_pulses(book, ND_ENERGY_REVERSE, 1, 0);

    TEST_ASSERT_TRUE(update.month_changed);
    TEST_ASSERT_EQUAL_UINT32(1, month_integer());
    TEST_ASSERT_EQUAL_UINT16(0, nd_energy_book_month(book).fraction);
}

static void test_combined_read_sums_components_before_converting(void)
{
    book = nd_energy_book_init(&storage, 300, ND_CAL_ADD_POS | ND_CAL_ADD_NEG, 200);
    set_fraction(ND_ENERGY_FORWARD, 0, 1);
    set_fraction(ND_ENERGY_REVERSE, 0, 2);

    TEST_ASSERT_EQUAL_INT64(100, nd_energy_read_combined(book, 0,
                                                         ND_ENERGY_RES_0_0001_KWH));
}

static void test_set_total_matches_factory_behaviour(void)
{
    nd_energy_add_pulses(book, ND_ENERGY_FORWARD, 3, 4000);

    nd_energy_set_total(book, ND_ENERGY_FORWARD, 1234);

    TEST_ASSERT_EQUAL_UINT32(1234, slot_integer(ND_ENERGY_FORWARD, 0));
    TEST_ASSERT_EQUAL_UINT32(1234, slot_integer(ND_ENERGY_FORWARD, 1));
    TEST_ASSERT_EQUAL_UINT32(0, slot_integer(ND_ENERGY_FORWARD, 3));
    TEST_ASSERT_EQUAL_UINT32(0, month_integer());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_zeroes_book);
    RUN_TEST(test_one_pulse_lands_in_total_and_tariff);
    RUN_TEST(test_step_carries_into_hundredths_of_kwh);
    RUN_TEST(test_read_resolutions_match_legacy_formula);
    RUN_TEST(test_save_due_when_total_crosses_step_boundary);
    RUN_TEST(test_month_accumulates_when_cal_word_allows);
    RUN_TEST(test_month_ignores_direction_outside_cal_word);
    RUN_TEST(test_combined_read_sums_both_directions);
    RUN_TEST(test_tariff_zero_and_out_of_range_map_to_first_step);
    RUN_TEST(test_zero_pulse_call_carries_a_pending_fraction);
    RUN_TEST(test_month_carries_without_the_cal_word_bit);
    RUN_TEST(test_combined_read_sums_components_before_converting);
    RUN_TEST(test_zero_meter_const_is_inert);
    RUN_TEST(test_clear_zeroes_energy_and_month);
    RUN_TEST(test_set_total_matches_factory_behaviour);
    return UNITY_END();
}
