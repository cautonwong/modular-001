#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "components/core/utils/utils.h"
#include "domains/common/calendar.h"

#define MINUTE  (60U)
#define HOUR    (60U * MINUTE)
#define DAY     (24U * HOUR)

void rtc_tm_normalize(struct tm *t)
{
    if (t->tm_mday == 0) {
        t->tm_mday = 1;
    }

    t->tm_min += t->tm_sec / 60;
    t->tm_sec %= 60;

    t->tm_hour += t->tm_min / 60;
    t->tm_min %= 60;

    t->tm_mday += t->tm_hour / 24;
    t->tm_hour %= 24;

    t->tm_year += t->tm_mon / 12;
    t->tm_mon %= 12;

    while (1) {
        int days = (int)nd_calendar_days_in_month(
            (uint8_t)(t->tm_mon + 1), (uint16_t)(t->tm_year + 1900));
        if (days <= 0 || t->tm_mday <= days) {
            break;
        }
        if (++t->tm_mon > 11) {
            t->tm_mon = 0;
            ++t->tm_year;
        }
        t->tm_mday -= days;
    }

#if !defined(RTC_NORMALIZE_COMPAT) || RTC_NORMALIZE_COMPAT
    uint16_t year = (uint16_t)(t->tm_year + 1900);
    uint8_t mon = (uint8_t)(t->tm_mon + 1);
    uint8_t mday = (uint8_t)t->tm_mday;
    if (year >= 2000u) {
        uint32_t d = nd_calendar_total_day(mday, mon, year);
        uint32_t jan1 = nd_calendar_total_day(1u, 1u, year);
        t->tm_yday = (int)(d - jan1);
        t->tm_wday = (int)((d + 5u) % 7u);
    }
#endif
}

uint32_t rtc_mktime(struct tm *t)
{
    rtc_tm_normalize(t);
    uint32_t days = nd_calendar_total_day(
        (uint8_t)t->tm_mday, (uint8_t)(t->tm_mon + 1),
        (uint16_t)(t->tm_year + 1900));
    if (days > 0u) {
        days -= 1u;
    }
    return (uint32_t)t->tm_sec
           + (uint32_t)t->tm_min * MINUTE
           + (uint32_t)t->tm_hour * HOUR
           + days * DAY;
}

void rtc_localtime(uint32_t time, struct tm *t)
{
    nd_datetime_t dt;

    memset(t, 0, sizeof(*t));
    nd_calendar_from_elapsed(1u, time, &dt);
    t->tm_sec = dt.second;
    t->tm_min = dt.minute;
    t->tm_hour = dt.hour;
    t->tm_mday = dt.day;
    t->tm_mon = dt.month - 1;
    t->tm_year = dt.year - 1900;
#if !defined(RTC_NORMALIZE_COMPAT) || RTC_NORMALIZE_COMPAT
    uint32_t d = nd_calendar_total_day(dt.day, dt.month, dt.year);
    t->tm_yday = (int)(d - nd_calendar_total_day(1u, 1u, dt.year));
    t->tm_wday = (int)((d + 5u) % 7u);
#endif
}

#define RETURN_IF_DIFFERENT(a, b, member)   \
    if (a->member != b->member) {           \
        return a->member-b->member;         \
    }

int rtc_tm_compare(const struct tm *a, const struct tm *b)
{
    RETURN_IF_DIFFERENT(a, b, tm_year);
    RETURN_IF_DIFFERENT(a, b, tm_mon);
    RETURN_IF_DIFFERENT(a, b, tm_mday);
    RETURN_IF_DIFFERENT(a, b, tm_hour);
    RETURN_IF_DIFFERENT(a, b, tm_min);
    RETURN_IF_DIFFERENT(a, b, tm_sec);
    return 0;
}

bool rtc_tm_valid(const struct tm *t)
{
    if ((unsigned)t->tm_sec > 59u || (unsigned)t->tm_min > 59u
        || (unsigned)t->tm_hour > 23u || (unsigned)t->tm_mon > 11u
        || t->tm_mday < 1) {
        return false;
    }
    return t->tm_mday <= (int)nd_calendar_days_in_month(
        (uint8_t)(t->tm_mon + 1), (uint16_t)(t->tm_year + 1900));
}

int time_to_array_0(struct tm *time, uint8_t* buf, size_t len)
{
    n_assert(len >= 6);
    (void)len;
    buf[0] = (uint8_t)(time->tm_year - 100);
    buf[1] = (uint8_t)(time->tm_mon + 1);
    buf[2] = (uint8_t)time->tm_mday;
    buf[3] = (uint8_t)time->tm_hour;
    buf[4] = (uint8_t)time->tm_min;
    buf[5] = (uint8_t)time->tm_sec;
    return 0;
}

int array_0_to_time(struct tm* time, uint8_t* buf, size_t len)
{
    n_assert(len >= 6);
    (void)len;
    time->tm_year = buf[0] + 100;
    time->tm_mon = buf[1] - 1;
    time->tm_mday = buf[2];
    time->tm_hour = buf[3];
    time->tm_min = buf[4];
    time->tm_sec = buf[5];
    return 0;
}
