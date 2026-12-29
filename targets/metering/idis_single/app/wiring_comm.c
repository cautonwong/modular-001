#include "wiring_state.h"
#include "wiring_idis.h"
#include "targets/metering/idis_single/board/board_esam.h"
nd_crypto_port_t *idis_board_crypto(void)
{
    return board_esam_crypto(&idis_storage()->board, &idis_comm()->esam_crypto);
}
int maintenance_release(void *ctx, uint32_t confirmation)
{
    return nd_cosem_port_release_legacy(ctx, ND_IDIS_SAP_MANAGEMENT, confirmation) == ND_OK ? 0 : -1;
}
int clock_read(void *ctx, nd_dlms_datetime_t *now)
{
    (void)ctx;
    if (board_rtc_read(now) == 0) {
        return 0;
    }
    uint32_t seconds = idis_runtime_uptime_seconds();
    nd_datetime_t fallback;
    nd_calendar_from_elapsed(nd_calendar_total_day(1, 1, 2026), seconds, &fallback);
    *now = (nd_dlms_datetime_t){
        .year = fallback.year,
        .month = fallback.month,
        .day = fallback.day,
        .hour = fallback.hour,
        .minute = fallback.minute,
        .second = fallback.second,
        .status = 0x01, /* DLMS clock status: invalid value */
    };
    return 0;
}
int clock_write(void *ctx, const nd_dlms_datetime_t *now)
{
    (void)ctx;
    nd_datetime_t datetime = {
        .second = now->second,
        .minute = now->minute,
        .hour = now->hour,
        .day = now->day,
        .month = now->month,
        .year = now->year,
    };
    uint8_t buffer[7];
    nd_calendar_to_rtc_bcd(&datetime, buffer);
    buffer[6] = nd_calendar_weekday(datetime.day, datetime.month, datetime.year);
    return write_mcu_rtc(0, buffer, 7) ? 0 : -1;
}
void rtc_init(void)
{
    nd_dlms_datetime_t current;
    if (board_rtc_read(&current) == 0) {
        return;
    }
    nd_dlms_datetime_t default_time = {
        .year = 2026,
        .month = 1,
        .day = 1,
        .hour = 0,
        .minute = 0,
        .second = 0,
    };
    (void)clock_write(NULL, &default_time);
}
nd_datetime_t datetime_from_dlms(const nd_dlms_datetime_t *now)
{
    return (nd_datetime_t){
        .second = now->second,
        .minute = now->minute,
        .hour = now->hour,
        .day = now->day,
        .month = now->month,
        .year = now->year,
    };
}
void profile_watchdog_feed(void *ctx)
{
    (void)ctx;
    mcu_clear_watchdog();
}
