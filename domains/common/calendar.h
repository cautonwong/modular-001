#ifndef ND_DOMAIN_COMMON_CALENDAR_H
#define ND_DOMAIN_COMMON_CALENDAR_H

#include <stdint.h>

#define ND_RTC_HEX_LEN 7
#define ND_RTC_BCD_LEN 6

typedef struct {
    uint8_t second;
    uint8_t minute;
    uint8_t hour;
    uint8_t day;
    uint8_t month; /* 1..12 */
    uint16_t year; /* full year, legacy math uses the low two digits */
} nd_datetime_t;

uint8_t nd_calendar_bcd(uint8_t value);

uint8_t nd_calendar_from_bcd(uint8_t value);

uint8_t nd_calendar_days_in_month(uint8_t month, uint16_t year);

int nd_calendar_date_valid(const nd_datetime_t *datetime);

int nd_calendar_time_valid(const nd_datetime_t *datetime);

/* Returns 0 when month is outside 1..12; valid days start at 1. */
uint32_t nd_calendar_total_day(uint8_t day, uint8_t month, uint16_t year);

/* Inverse of nd_calendar_total_day; produces a date at 00:00:00. */
void nd_calendar_from_total_day(uint32_t total_day, nd_datetime_t *out);

/* Legal calendar time for base_day plus an elapsed second count. */
void nd_calendar_from_elapsed(uint32_t base_day, uint32_t seconds,
                              nd_datetime_t *out);

uint32_t nd_calendar_total_minutes(const nd_datetime_t *datetime);
int nd_calendar_add_seconds(const nd_datetime_t *datetime, int32_t seconds,
                            nd_datetime_t *out);

uint8_t nd_calendar_weekday(uint8_t day, uint8_t month, uint16_t year);

/* Small runtime helpers for 64-bit by 32-bit division without libgcc.
 * The compact helper path is selected for flash-tight product images; other
 * builds use the compiler's native division with identical results. */
uint64_t nd_div_u64_u32(uint64_t value, uint32_t divisor);
int64_t nd_div_s64_u32(int64_t value, uint32_t divisor);
#if defined(HFP_DOMAIN_FAST_DIV)
#define ND_DIV_U64_U32(value, divisor) \
    nd_div_u64_u32((uint64_t)(value), (uint32_t)(divisor))
#define ND_DIV_S64_U32(value, divisor) \
    nd_div_s64_u32((int64_t)(value), (uint32_t)(divisor))
#else
#define ND_DIV_U64_U32(value, divisor) \
    ((uint64_t)(value) / (uint64_t)(divisor))
#define ND_DIV_S64_U32(value, divisor) \
    ((int64_t)(value) / (int64_t)(divisor))
#endif

void nd_calendar_to_rtc_hex(const nd_datetime_t *datetime, uint8_t out[ND_RTC_HEX_LEN]);

void nd_calendar_to_rtc_bcd(const nd_datetime_t *datetime, uint8_t out[ND_RTC_BCD_LEN]);

#endif
