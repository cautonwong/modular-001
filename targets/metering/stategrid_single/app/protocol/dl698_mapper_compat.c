#include "targets/metering/stategrid_single/app/protocol/dl698_mapper_compat.h"

#include <time.h>

#include "components/core/utils/utils.h"
#include "targets/metering/stategrid_single/protocol645/ctl_11_rsd_info.h"

/* Date time <-> seconds for the mapper data encoders. */
uint32_t dt_buf_to_second(uint8_t *dt)
{
    uint16_t year;
    struct tm time;

    year = buf_to_uint16_msb(dt);
    dt += 2;
    time.tm_year = (uint8_t)(year - 1900);
    time.tm_mon = (*dt++) - 1;
    time.tm_mday = *dt++;
    time.tm_hour = *dt++;
    time.tm_min = *dt++;
    time.tm_sec = *dt++;
    return rtc_mktime(&time);
}

int second_to_dt_buf(uint32_t timesec, uint8_t *dt)
{
    struct tm time;
    uint8_t *p = dt;

    rtc_localtime(timesec, &time);
    p += uint16_to_buf_msb((uint16_t)(time.tm_year + 1900), p);
    *p++ = (uint8_t)time.tm_mon + 1;
    *p++ = (uint8_t)time.tm_mday;
    *p++ = (uint8_t)time.tm_hour;
    *p++ = (uint8_t)time.tm_min;
    *p++ = (uint8_t)time.tm_sec;
    return (int)(p - dt);
}

uint8_t select_record_time_check(uint8_t *src, uint8_t non_period,
                                 struct rsd_info_t *rsd_info)
{
    uint8_t *p;
    uint8_t v = 0;
    uint16_t selec_mode;
    uint32_t row_start;
    uint32_t row_end;
    uint32_t cur_data;

    if (!non_period) {
        return 2;
    }
    if ((rsd_info->mode != 2) && (rsd_info->mode != 3)) {
        return 2;
    }
    p = src;
    selec_mode = rsd_info->mode;
    row_start = rsd_info->start_mark;
    row_end = rsd_info->end_mark;
    p += (selec_mode == 2) ? 6 : 11;
    cur_data = buf_to_uint32_msb(p);
    if ((rsd_info->select == 1) && (cur_data == row_start)
        && (cur_data == row_end)) {
        v = 1;
    }
    if ((rsd_info->select == 2) && (cur_data >= row_start)
        && (cur_data <= row_end)) {
        v = 2;
    }
    return v;
}
