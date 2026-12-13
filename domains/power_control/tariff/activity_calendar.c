#include "domains/power_control/tariff/activity_calendar.h"

#include <string.h>

struct nd_activity_calendar {
    nd_calendar_bank_t active;
    nd_calendar_bank_t passive;
    nd_calendar_datetime_t activate_time;
    uint8_t has_passive;
};

_Static_assert(sizeof(struct nd_activity_calendar)
                   <= ND_ACTIVITY_CALENDAR_STORAGE_BYTES,
               "nd_activity_calendar_storage_t is too small");
_Static_assert(_Alignof(struct nd_activity_calendar)
                   <= _Alignof(nd_activity_calendar_storage_t),
               "nd_activity_calendar_storage_t is under-aligned");

void nd_calendar_init(nd_activity_calendar_t *calendar,
                      const nd_calendar_bank_t *active)
{
    if (calendar == NULL) {
        return;
    }
    memset(calendar, 0, sizeof(*calendar));
    if (active != NULL) {
        calendar->active = *active;
    }
}

const nd_calendar_bank_t *nd_calendar_active_bank(
    const nd_activity_calendar_t *calendar)
{
    return calendar == NULL ? NULL : &calendar->active;
}

nd_calendar_bank_t nd_calendar_passive_bank(
    const nd_activity_calendar_t *calendar)
{
    nd_calendar_bank_t empty = {0};
    return calendar == NULL ? empty : calendar->passive;
}

void nd_calendar_set_active_bank(nd_activity_calendar_t *calendar,
                                 nd_calendar_bank_t bank)
{
    if (calendar != NULL) {
        calendar->active = bank;
    }
}

void nd_calendar_set_passive_bank(nd_activity_calendar_t *calendar,
                                  nd_calendar_bank_t bank)
{
    if (calendar != NULL) {
        calendar->passive = bank;
    }
}

void nd_calendar_set_activate_time(nd_activity_calendar_t *calendar,
                                   const nd_calendar_datetime_t *activate_time)
{
    if (calendar != NULL && activate_time != NULL) {
        calendar->activate_time = *activate_time;
    }
}

nd_calendar_datetime_t nd_calendar_activate_time(
    const nd_activity_calendar_t *calendar)
{
    nd_calendar_datetime_t empty = {0};
    return calendar == NULL ? empty : calendar->activate_time;
}

void nd_calendar_set_has_passive(nd_activity_calendar_t *calendar,
                                 uint8_t has_passive)
{
    if (calendar != NULL) {
        calendar->has_passive = has_passive;
    }
}

uint8_t nd_calendar_has_passive(const nd_activity_calendar_t *calendar)
{
    return calendar == NULL ? 0 : calendar->has_passive;
}

static int name_equal(const nd_calendar_name_t *left,
                      const nd_calendar_name_t *right)
{
    return left->len == right->len
        && memcmp(left->data, right->data, left->len) == 0;
}

static int datetime_key(const nd_calendar_datetime_t *value,
                        const nd_datetime_t *now)
{
    if (value->year != now->year) {
        return value->year < now->year ? -1 : 1;
    }
    if (value->month != now->month) {
        return value->month < now->month ? -1 : 1;
    }
    if (value->day != now->day) {
        return value->day < now->day ? -1 : 1;
    }
    if (value->hour != now->hour) {
        return value->hour < now->hour ? -1 : 1;
    }
    if (value->minute != now->minute) {
        return value->minute < now->minute ? -1 : 1;
    }
    if (value->second != now->second) {
        return value->second < now->second ? -1 : 1;
    }
    return 0;
}

int nd_calendar_match_datetime(const nd_calendar_datetime_t *pattern,
                               const nd_datetime_t *now)
{
    if (pattern == NULL || now == NULL) {
        return 0;
    }
    if (!(pattern->wildcard_mask & ND_CALENDAR_WILD_YEAR)
        && pattern->year != now->year) {
        return 0;
    }
    if (!(pattern->wildcard_mask & ND_CALENDAR_WILD_MONTH)
        && pattern->month != now->month) {
        return 0;
    }
    if (!(pattern->wildcard_mask & ND_CALENDAR_WILD_DAY)
        && pattern->day != now->day) {
        return 0;
    }
    if (!(pattern->wildcard_mask & ND_CALENDAR_WILD_HOUR)
        && pattern->hour != now->hour) {
        return 0;
    }
    if (!(pattern->wildcard_mask & ND_CALENDAR_WILD_MINUTE)
        && pattern->minute != now->minute) {
        return 0;
    }
    if (!(pattern->wildcard_mask & ND_CALENDAR_WILD_SECOND)
        && pattern->second != now->second) {
        return 0;
    }
    return 1;
}

int nd_calendar_match_date(const nd_calendar_datetime_t *pattern,
                           const nd_datetime_t *now)
{
    if (pattern == NULL || now == NULL) {
        return 0;
    }
    if (!(pattern->wildcard_mask & ND_CALENDAR_WILD_YEAR)
        && pattern->year != now->year) {
        return 0;
    }
    if (!(pattern->wildcard_mask & ND_CALENDAR_WILD_MONTH)
        && pattern->month != now->month) {
        return 0;
    }
    return (pattern->wildcard_mask & ND_CALENDAR_WILD_DAY)
        || pattern->day == now->day;
}

/* Seconds of a calendar date/time since 2000-01-01; the caller owns the
 * year domain nd_calendar_total_day accepts. */
static int64_t wall_seconds(uint16_t year, uint8_t month, uint8_t day,
                            uint8_t hour, uint8_t minute, uint8_t second)
{
    return (int64_t)nd_calendar_total_day(day, month, year) * 86400
        + (int64_t)hour * 3600 + (int64_t)minute * 60 + second;
}

/* Age in seconds of a season start relative to now, or -1 when the season
 * has not started yet. A year-wildcard season recurs, so a start later in
 * the year than now belongs to the previous year's cycle. */
static int64_t season_age(const nd_calendar_season_t *season,
                          const nd_datetime_t *now)
{
    const nd_calendar_datetime_t *start = &season->start;
    uint16_t year = (start->wildcard_mask & ND_CALENDAR_WILD_YEAR)
                        ? now->year
                        : start->year;
    uint8_t month = (start->wildcard_mask & ND_CALENDAR_WILD_MONTH)
                        ? now->month
                        : start->month;
    uint8_t day = (start->wildcard_mask & ND_CALENDAR_WILD_DAY)
                      ? now->day
                      : start->day;
    uint8_t hour = (start->wildcard_mask & ND_CALENDAR_WILD_HOUR)
                       ? now->hour
                       : start->hour;
    uint8_t minute = (start->wildcard_mask & ND_CALENDAR_WILD_MINUTE)
                         ? now->minute
                         : start->minute;
    uint8_t second = (start->wildcard_mask & ND_CALENDAR_WILD_SECOND)
                         ? now->second
                         : start->second;
    int64_t now_seconds = wall_seconds(now->year, now->month, now->day,
                                       now->hour, now->minute, now->second);
    int64_t start_seconds = wall_seconds(year, month, day, hour, minute,
                                         second);
    int64_t age = now_seconds - start_seconds;

    if ((start->wildcard_mask & ND_CALENDAR_WILD_YEAR) && age < 0
        && now->year > 2000u) {
        /* The previous cycle starts in year - 1. The intervening Feb 29 is
         * in year - 1 for Jan/Feb starts, otherwise in this year. */
        uint16_t feb_year = month <= 2u ? (uint16_t)(now->year - 1u)
                                        : now->year;
        uint16_t days =
            nd_calendar_days_in_month(2, feb_year) == 29u ? 366u : 365u;
        age += (int64_t)days * 86400;
    }
    return age;
}

const nd_calendar_season_t *nd_calendar_active_season(
    const nd_activity_calendar_t *calendar, const nd_datetime_t *now)
{
    if (calendar == NULL || now == NULL) {
        return NULL;
    }
    const nd_calendar_bank_t *bank = &calendar->active;
    const nd_calendar_season_t *selected = NULL;
    int64_t selected_age = 0;
    for (uint8_t index = 0; index < bank->season_count; index++) {
        const nd_calendar_season_t *season = &bank->seasons[index];
        int64_t age = season_age(season, now);
        if (age >= 0 && (selected == NULL || age < selected_age)) {
            selected = season;
            selected_age = age;
        }
    }
    return selected;
}

const nd_calendar_week_t *nd_calendar_find_week(const nd_calendar_bank_t *bank,
                                                const nd_calendar_name_t *name)
{
    if (bank == NULL || name == NULL) {
        return NULL;
    }
    for (uint8_t index = 0; index < bank->week_count; index++) {
        if (name_equal(&bank->weeks[index].name, name)) {
            return &bank->weeks[index];
        }
    }
    return NULL;
}

uint8_t nd_calendar_day_id(const nd_calendar_bank_t *bank,
                           const nd_datetime_t *now)
{
    if (bank == NULL || now == NULL) {
        return 0;
    }
    for (uint8_t index = 0; index < bank->special_day_count; index++) {
        if (nd_calendar_match_date(&bank->special_days[index].day, now)) {
            return bank->special_days[index].day_id;
        }
    }
    nd_activity_calendar_t view = {.active = *bank};
    const nd_calendar_season_t *season = nd_calendar_active_season(&view, now);
    if (season == NULL) {
        return 0;
    }
    const nd_calendar_week_t *week = nd_calendar_find_week(bank, &season->week);
    if (week == NULL) {
        return 0;
    }
    uint8_t weekday = nd_calendar_weekday(now->day, now->month, now->year);
    uint8_t index = (uint8_t)((weekday + 6u) % 7u);
    return week->day_ids[index];
}

const nd_calendar_day_t *nd_calendar_find_day(const nd_calendar_bank_t *bank,
                                              uint8_t day_id)
{
    if (bank == NULL) {
        return NULL;
    }
    for (uint8_t index = 0; index < bank->day_count; index++) {
        if (bank->days[index].day_id == day_id) {
            return &bank->days[index];
        }
    }
    return NULL;
}

const nd_calendar_action_t *nd_calendar_select_action(
    const nd_calendar_day_t *day, const nd_datetime_t *now)
{
    if (day == NULL || now == NULL) {
        return NULL;
    }
    const nd_calendar_action_t *selected = NULL;
    for (uint8_t index = 0; index < day->action_count; index++) {
        const nd_time_of_day_t *start = &day->actions[index].start;
        if (start->hour > now->hour
            || (start->hour == now->hour && start->minute > now->minute)
            || (start->hour == now->hour && start->minute == now->minute
                && start->second > now->second)) {
            break;
        }
        selected = &day->actions[index];
    }
    return selected;
}

int nd_calendar_set_passive(nd_activity_calendar_t *calendar,
                            const nd_calendar_bank_t *passive,
                            const nd_calendar_datetime_t *activate_time)
{
    if (calendar == NULL || passive == NULL || activate_time == NULL) {
        return -1;
    }
    calendar->passive = *passive;
    calendar->activate_time = *activate_time;
    calendar->has_passive = 1;
    return 0;
}

int nd_calendar_activate(nd_activity_calendar_t *calendar)
{
    if (calendar == NULL || !calendar->has_passive) {
        return -1;
    }
    calendar->active = calendar->passive;
    calendar->has_passive = 0;
    return 0;
}

int nd_calendar_activation_due(const nd_activity_calendar_t *calendar,
                               const nd_datetime_t *now)
{
    if (calendar == NULL || now == NULL || !calendar->has_passive) {
        return 0;
    }
    /* A concrete activate time is due from its second onwards: requiring an
     * exact match missed the single tick and blocked the passive calendar
     * forever. A wildcard pattern stays a recurring match. */
    if (calendar->activate_time.wildcard_mask != 0u) {
        return nd_calendar_match_datetime(&calendar->activate_time, now);
    }
    return datetime_key(&calendar->activate_time, now) <= 0;
}
