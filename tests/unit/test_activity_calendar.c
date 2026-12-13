#include "unity.h"
#include <string.h>

#include "domains/power_control/tariff/activity_calendar.h"

static const nd_calendar_action_t actions[] = {
    {.start = {8, 0, 0, 0}, .script_ln = {1, 2, 3, 4, 5, 6},
     .script_selector = 1},
    {.start = {20, 0, 0, 0}, .script_ln = {1, 2, 3, 4, 5, 6},
     .script_selector = 2},
};
static const nd_calendar_day_t days[] = {
    {.day_id = 1, .action_count = 2, .actions = actions},
    {.day_id = 2, .action_count = 2, .actions = actions},
};
static const nd_calendar_week_t weeks[] = {
    {.name = {2, {'W', '1'}}, .day_ids = {1, 1, 1, 1, 1, 1, 1}},
};
static const nd_calendar_season_t seasons[] = {
    {.name = {2, {'S', '1'}},
     .start = {.year = 2026, .month = 1, .day = 1},
     .week = {2, {'W', '1'}}},
};
static const nd_calendar_special_day_t special_days[] = {
    {.day = {.year = 2026, .month = 11, .day = 11}, .day_id = 2},
};
static const nd_calendar_bank_t bank = {
    .name = {2, {'A', 'C'}},
    .season_count = 1,
    .week_count = 1,
    .day_count = 2,
    .seasons = seasons,
    .weeks = weeks,
    .days = days,
    .special_day_count = 1,
    .special_days = special_days,
};

void setUp(void) {}
void tearDown(void) {}

static void test_selects_latest_season_and_week_day(void)
{
    nd_activity_calendar_storage_t calendar_storage;
    nd_activity_calendar_t *calendar = nd_activity_calendar_of(&calendar_storage);
    nd_calendar_init(calendar, &bank);
    nd_datetime_t now = {0, 0, 0, 10, 11, 2026}; /* Tuesday */
    TEST_ASSERT_EQUAL_UINT8(1, nd_calendar_day_id(&bank, &now));
    const nd_calendar_day_t *day = nd_calendar_find_day(&bank, 1);
    TEST_ASSERT_NOT_NULL(day);
    now.hour = 9;
    const nd_calendar_action_t *action = nd_calendar_select_action(day, &now);
    TEST_ASSERT_NOT_NULL(action);
    TEST_ASSERT_EQUAL_UINT8(1, action->script_selector);
    now.hour = 21;
    action = nd_calendar_select_action(day, &now);
    TEST_ASSERT_NOT_NULL(action);
    TEST_ASSERT_EQUAL_UINT8(2, action->script_selector);
    TEST_ASSERT_NOT_NULL(nd_calendar_active_season(calendar, &now));
}

static void test_special_day_overrides_week(void)
{
    nd_datetime_t now = {0, 0, 0, 11, 11, 2026};
    TEST_ASSERT_EQUAL_UINT8(2, nd_calendar_day_id(&bank, &now));
}

static void test_wildcard_matching(void)
{
    nd_calendar_datetime_t pattern = {
        .month = 11,
        .wildcard_mask = ND_CALENDAR_WILD_YEAR | ND_CALENDAR_WILD_DAY
            | ND_CALENDAR_WILD_HOUR | ND_CALENDAR_WILD_MINUTE
            | ND_CALENDAR_WILD_SECOND,
    };
    nd_datetime_t now = {0, 0, 0, 11, 11, 2026};
    TEST_ASSERT_TRUE(nd_calendar_match_date(&pattern, &now));
    now.month = 12;
    TEST_ASSERT_FALSE(nd_calendar_match_date(&pattern, &now));
}

static void test_passive_activation(void)
{
    nd_activity_calendar_storage_t calendar_storage;
    nd_activity_calendar_t *calendar = nd_activity_calendar_of(&calendar_storage);
    nd_calendar_init(calendar, &bank);
    nd_calendar_bank_t passive = bank;
    passive.name = (nd_calendar_name_t){2, {'P', 'A'}};
    nd_calendar_datetime_t activate = {.year = 2026, .month = 11, .day = 12};
    TEST_ASSERT_EQUAL_INT(0, nd_calendar_set_passive(calendar, &passive,
                                                     &activate));
    nd_datetime_t now = {0, 0, 0, 11, 11, 2026};
    TEST_ASSERT_FALSE(nd_calendar_activation_due(calendar, &now));
    now.day = 12;
    TEST_ASSERT_TRUE(nd_calendar_activation_due(calendar, &now));
    TEST_ASSERT_EQUAL_INT(0, nd_calendar_activate(calendar));
    TEST_ASSERT_EQUAL_UINT8('P', nd_calendar_active_bank(calendar)->name.data[0]);
    TEST_ASSERT_FALSE(nd_calendar_has_passive(calendar));
    TEST_ASSERT_EQUAL_INT(-1, nd_calendar_activate(calendar));
}

/* A year-wildcard season recurs yearly: June selects the April season even
 * when the DLMS decoder stored the wildcard year as 0. */
static void test_wildcard_year_season_selection(void)
{
    static const nd_calendar_season_t wild[] = {
        {.name = {2, {'S', 'U'}},
         .start = {.year = 0, .month = 4, .day = 1,
                   .wildcard_mask = ND_CALENDAR_WILD_YEAR},
         .week = {2, {'W', '1'}}},
        {.name = {2, {'W', 'I'}},
         .start = {.year = 0, .month = 10, .day = 1,
                   .wildcard_mask = ND_CALENDAR_WILD_YEAR},
         .week = {2, {'W', '1'}}},
    };
    static const nd_calendar_bank_t wild_bank = {
        .season_count = 2,
        .seasons = wild,
    };
    nd_activity_calendar_storage_t calendar_storage;
    nd_activity_calendar_t *calendar =
        nd_activity_calendar_of(&calendar_storage);
    nd_datetime_t june = {0, 0, 12, 15, 6, 2026};

    nd_calendar_init(calendar, &wild_bank);
    const nd_calendar_season_t *selected =
        nd_calendar_active_season(calendar, &june);
    TEST_ASSERT_NOT_NULL(selected);
    TEST_ASSERT_EQUAL_UINT8('S', selected->name.data[0]);

    nd_datetime_t january = {0, 0, 12, 15, 1, 2026};
    selected = nd_calendar_active_season(calendar, &january);
    TEST_ASSERT_NOT_NULL(selected);
    TEST_ASSERT_EQUAL_UINT8('W', selected->name.data[0]);
}

/* A year-wildcard start must be evaluated in the previous year's cycle; a
 * fixed 365-day shift is one day short across a leap year. */
static void test_wildcard_year_uses_the_previous_year_cycle(void)
{
    static const nd_calendar_season_t recurrent[] = {
        {.name = {8, {'R', 'E', 'C', 'J', 'A', 'N', '1', '9'}},
         .start = {.year = 0, .month = 1, .day = 19, .hour = 12,
                   .wildcard_mask = ND_CALENDAR_WILD_YEAR},
         .week = {2, {'W', '1'}}},
        {.name = {8, {'C', 'O', 'N', 'J', 'A', 'N', '2', '0'}},
         .start = {.year = 2024, .month = 1, .day = 20, .hour = 0},
         .week = {2, {'W', '1'}}},
    };
    static const nd_calendar_bank_t leap_bank = {
        .season_count = 2,
        .seasons = recurrent,
    };
    nd_activity_calendar_storage_t calendar_storage;
    nd_activity_calendar_t *calendar =
        nd_activity_calendar_of(&calendar_storage);
    nd_datetime_t now = {0, 0, 0, 15, 1, 2025};

    nd_calendar_init(calendar, &leap_bank);
    const nd_calendar_season_t *selected =
        nd_calendar_active_season(calendar, &now);
    TEST_ASSERT_NOT_NULL(selected);
    TEST_ASSERT_EQUAL_UINT8('C', selected->name.data[0]);
}

/* The activate tick may arrive one second late; the passive calendar is
 * still due. */
static void test_passive_activation_is_due_after_the_tick(void)
{
    nd_activity_calendar_storage_t calendar_storage;
    nd_activity_calendar_t *calendar =
        nd_activity_calendar_of(&calendar_storage);
    nd_calendar_init(calendar, &bank);
    nd_calendar_datetime_t activate = {.year = 2026, .month = 6, .day = 1};
    nd_datetime_t now = {.year = 2026, .month = 6, .day = 1, .second = 1};

    TEST_ASSERT_EQUAL_INT(0, nd_calendar_set_passive(calendar, &bank,
                                                     &activate));
    TEST_ASSERT_TRUE(nd_calendar_activation_due(calendar, &now));
}

static void test_invalid_inputs(void)
{
    TEST_ASSERT_FALSE(nd_calendar_match_datetime(NULL, NULL));
    TEST_ASSERT_NULL(nd_calendar_active_season(NULL, NULL));
    TEST_ASSERT_NULL(nd_calendar_find_week(NULL, NULL));
    TEST_ASSERT_NULL(nd_calendar_find_day(NULL, 1));
    TEST_ASSERT_NULL(nd_calendar_select_action(NULL, NULL));
    TEST_ASSERT_EQUAL_INT(-1, nd_calendar_set_passive(NULL, &bank, NULL));
}


/* A March-start year-wildcard season must count the leap day in the current
 * year: the Feb 29 between the previous cycle start and now is in now->year
 * for month >= 3, and in now->year - 1 for January/February starts. */
static void test_wildcard_march_previous_cycle(void)
{
    static const nd_calendar_season_t march_2024[] = {
        {.name = {8, {'R', 'E', 'C', '_', 'M', 'A', 'R', '1'}},
         .start = {.year = 0, .month = 3, .day = 1, .hour = 12,
                   .wildcard_mask = ND_CALENDAR_WILD_YEAR},
         .week = {2, {'W', '1'}}},
        {.name = {8, {'C', 'O', 'N', '_', 'M', 'A', 'R', '2'}},
         .start = {.year = 2023, .month = 3, .day = 2, .hour = 0},
         .week = {2, {'W', '2'}}},
    };
    static const nd_calendar_bank_t bank_2024 = {
        .season_count = 2,
        .seasons = march_2024,
    };
    static const nd_calendar_season_t march_2025[] = {
        {.name = {8, {'R', 'E', 'C', '_', 'M', 'A', 'R', '2'}},
         .start = {.year = 0, .month = 3, .day = 2, .hour = 0,
                   .wildcard_mask = ND_CALENDAR_WILD_YEAR},
         .week = {2, {'W', '1'}}},
        {.name = {8, {'C', 'O', 'N', '_', 'M', 'A', 'R', '1'}},
         .start = {.year = 2024, .month = 3, .day = 1, .hour = 12},
         .week = {2, {'W', '2'}}},
    };
    static const nd_calendar_bank_t bank_2025 = {
        .season_count = 2,
        .seasons = march_2025,
    };
    nd_activity_calendar_storage_t storage;
    nd_activity_calendar_t *calendar = nd_activity_calendar_of(&storage);
    nd_datetime_t jan_2024 = {.year = 2024, .month = 1, .day = 15};
    nd_datetime_t jan_2025 = {.year = 2025, .month = 1, .day = 15};

    nd_calendar_init(calendar, &bank_2024);
    const nd_calendar_season_t *selected =
        nd_calendar_active_season(calendar, &jan_2024);
    TEST_ASSERT_NOT_NULL(selected);
    TEST_ASSERT_EQUAL_UINT8(8, selected->name.len);
    TEST_ASSERT_EQUAL_MEMORY("CON_MAR2", selected->name.data, 8);

    nd_calendar_init(calendar, &bank_2025);
    selected = nd_calendar_active_season(calendar, &jan_2025);
    TEST_ASSERT_NOT_NULL(selected);
    TEST_ASSERT_EQUAL_UINT8(8, selected->name.len);
    TEST_ASSERT_EQUAL_MEMORY("REC_MAR2", selected->name.data, 8);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_selects_latest_season_and_week_day);
    RUN_TEST(test_special_day_overrides_week);
    RUN_TEST(test_wildcard_matching);
    RUN_TEST(test_wildcard_year_season_selection);
    RUN_TEST(test_wildcard_year_uses_the_previous_year_cycle);
    RUN_TEST(test_wildcard_march_previous_cycle);
    RUN_TEST(test_passive_activation);
    RUN_TEST(test_passive_activation_is_due_after_the_tick);
    RUN_TEST(test_invalid_inputs);
    return UNITY_END();
}
