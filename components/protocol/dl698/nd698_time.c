#include "components/protocol/dl698/nd698_time.h"

#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "domains/common/calendar.h"

#define EPOCH_MINUTES (24u * 60u)

static uint8_t field_ok(uint16_t value, uint16_t min, uint16_t max, uint8_t wildcard)
{
    if (wildcard && value == 0xFF) {
        return 1;
    }
    return (uint8_t)(value >= min && value <= max);
}

uint8_t nd698_data_time_check(const uint8_t *date_time, uint8_t type)
{
    static const uint8_t lo[5] = { 1, 1, 0, 0, 0 };
    static const uint8_t hi[5] = { 12, 31, 23, 59, 59 };
    uint16_t year = ((uint16_t)date_time[0] << 8) | date_time[1];
    uint8_t month = date_time[2];
    uint8_t day = date_time[3];
    uint8_t wildcard = (uint8_t)((type & ND698_TIME_WILDCARD) != 0);
    uint8_t i;

    if (!(wildcard && year == 0xFFFF) && (year < 2000 || year > 2099)) {
        return 0;
    }
    for (i = 0; i < 5u; i++) {
        if (!field_ok(date_time[i + 2u], lo[i], hi[i], wildcard)) {
            return 0;
        }
    }
    if (!(wildcard && day == 0xFF) && month != 0xFF && year != 0xFFFF
        && day > nd_calendar_days_in_month(month, year)) {
        return 0;
    }
    return 1;
}

uint32_t nd698_time_tag_interval(const uint8_t *date, uint8_t type)
{
    uint8_t unit = date[0];
    uint32_t interval = ((uint16_t)date[1] << 8) | date[2];
    uint32_t per = nd_dl698_ti_to_second(unit, 1u);
    uint64_t product;

    (void)type;
    /* A year-unit interval can exceed 32 bits; saturate instead of wrapping
     * the expiry back into the past. */
    product = (uint64_t)interval * per;
    return product > UINT32_MAX ? UINT32_MAX : (uint32_t)product;
}

uint32_t nd698_datetime_to_second(const uint8_t *date, uint8_t type)
{
    nd_datetime_t datetime;

    (void)type;
    datetime.year = ((uint16_t)date[0] << 8) | date[1];
    datetime.month = date[2];
    datetime.day = date[3];
    datetime.hour = date[4];
    datetime.minute = date[5];
    datetime.second = date[6];

    return (nd_calendar_total_minutes(&datetime) - EPOCH_MINUTES) * 60u
           + datetime.second;
}

uint8_t nd698_time_tag_check(const uint8_t *tag, uint32_t now_seconds)
{
    uint32_t interval;
    uint32_t tag_seconds;
    uint64_t expires;

    if (tag[0] != 1u) {
        return 0;
    }
    /* A concrete tag only: wildcard date/time fields are record-selector
     * syntax with no position on the clock, and their underflowed conversion
     * used to surface as a far-future 0xFFFE... value. The acceptance matrix
     * (ACC-LC-004) keeps the legacy rule that a concrete future tag is valid,
     * so only the non-concrete form is rejected. */
    if (!nd698_data_time_check(&tag[1], 0)) {
        return 2;
    }
    interval = nd698_time_tag_interval(&tag[8], 0);
    tag_seconds = nd698_datetime_to_second(&tag[1], 0);
    /* Valid while now < tag + interval; 64-bit so the sum cannot wrap. */
    expires = (uint64_t)tag_seconds + interval;
    return (uint8_t)(((uint64_t)now_seconds < expires) ? 1 : 2);
}
