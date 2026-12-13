#include "domains/telemetry/freeze/backfill.h"

static uint32_t total_day(const nd_datetime_t *datetime)
{
    return nd_calendar_total_day(datetime->day, datetime->month, datetime->year);
}

static uint32_t total_seconds(const nd_datetime_t *datetime)
{
    return nd_calendar_total_minutes(datetime) * 60u + datetime->second;
}

uint8_t nd_freeze_day_backfill(const nd_datetime_t *now,
                               const nd_datetime_t *power_down,
                               const nd_datetime_t *last_day,
                               uint16_t period_days,
                               nd_datetime_t *out, uint8_t max)
{
    uint32_t now_day = total_day(now);
    uint32_t measured_from = total_day(power_down);
    uint32_t last = total_day(last_day);
    uint32_t periods;
    uint32_t first;
    uint32_t step;
    uint8_t count = 0;

    if (period_days == 0) {
        period_days = 1;
    }
    if (now_day <= measured_from) {
        return 0;
    }

    /* The settlement grid starts at the power-down day: only whole periods
     * count, and the oldest replayed period is the first one of the last
     * ND_FREEZE_DAY_CATCH_UP_MAX periods. Anchoring the window on now_day
     * instead shifted every date off the grid. */
    periods = (now_day - measured_from) / period_days;
    first = periods > ND_FREEZE_DAY_CATCH_UP_MAX
                ? periods - ND_FREEZE_DAY_CATCH_UP_MAX + 1u
                : 1u;

    for (step = first; step <= periods && count < max; step++) {
        uint32_t point = measured_from + step * period_days;

        if (point > last) {
            last = point;
            nd_calendar_from_total_day(point, &out[count]);
            count++;
        }
    }
    return count;
}

uint8_t nd_freeze_bill_backfill(const nd_datetime_t *now,
                                const nd_datetime_t *power_down,
                                const nd_datetime_t *last_bill,
                                const nd_freeze_bill_date_t *bill_dates,
                                nd_freeze_bill_event_t *out, uint8_t max)
{
    nd_datetime_t cursor = *power_down;
    nd_datetime_t last = *last_bill;
    uint32_t now_seconds = total_seconds(now);
    uint32_t power_down_seconds = total_seconds(power_down);
    uint32_t last_seconds = total_seconds(&last);
    uint8_t count = 0;
    uint8_t month;

    cursor.second = 0;
    cursor.minute = 0;

    for (month = 0; month < ND_FREEZE_BILL_CATCH_UP_MONTHS; month++) {
        nd_datetime_t when[ND_FREEZE_BILL_DATES] = {0};
        uint8_t slot[ND_FREEZE_BILL_DATES] = {0};
        uint8_t n = 0;
        uint8_t i;

        for (i = 0; i < ND_FREEZE_BILL_DATES; i++) {
            nd_datetime_t candidate;
            uint32_t candidate_seconds;
            uint8_t j;

            if (!nd_freeze_bill_date_valid(&bill_dates[i])) {
                continue;
            }

            candidate = cursor;
            /* A billing day past the month's end settles on its last day
             * (Feb 30 does not exist and used to be emitted invalid). */
            candidate.day = bill_dates[i].day;
            uint8_t month_end = nd_calendar_days_in_month(cursor.month,
                                                          cursor.year);
            if (candidate.day > month_end) {
                candidate.day = month_end;
            }
            candidate.hour = bill_dates[i].hour;
            candidate.minute = 0;
            candidate.second = 0;
            candidate_seconds = total_seconds(&candidate);

            for (j = n; j > 0 && total_seconds(&when[j - 1]) > candidate_seconds; j--) {
                when[j] = when[j - 1];
                slot[j] = slot[j - 1];
            }
            when[j] = candidate;
            slot[j] = i;
            n++;
        }

        for (i = 0; i < n; i++) {
            uint32_t when_seconds = total_seconds(&when[i]);

            if (when_seconds > now_seconds) {
                return count;
            }
            if (when_seconds > last_seconds && when_seconds >= power_down_seconds) {
                if (count == max) {
                    return count;
                }
                out[count].when = when[i];
                out[count].slot = slot[i];
                count++;
                last = when[i];
                last_seconds = when_seconds;
            }
        }

        if (cursor.month < 12) {
            cursor.month++;
        } else {
            cursor.month = 1;
            cursor.year++;
        }
    }
    return count;
}
