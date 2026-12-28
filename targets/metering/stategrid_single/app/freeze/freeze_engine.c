/* State Grid freeze pipeline: one const slot table drives the periodic
 * judges; records go through the freeze data port bound in the root. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "components/core/ports/platform.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/storage/engine/freeze_layout.h"
#include "domains/telemetry/freeze/backfill.h"
#include "domains/telemetry/freeze/schedule.h"
#include "domains/telemetry/freeze/sequence.h"
#include "lib_ana.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/app/param_access.h"

#define MBASE_OF(instance) (((stategrid_context_t *)(instance))->mbase)
#define PARAM_ADDR(id) (((uint32_t)(DEV_EEPROM) << 24) + \
                        ((uint32_t)mbase_block_parameter << 16) + \
                        (uint32_t)(id))

static const nd_freeze_data_port_t *freeze_data(void *instance)
{
    return ((stategrid_context_t *)instance)->freeze_data;
}

static __attribute__((noinline)) void to_datetime(const struct tm *t, nd_datetime_t *out)
{
    out->second = (uint8_t)t->tm_sec;
    out->minute = (uint8_t)t->tm_min;
    out->hour = (uint8_t)t->tm_hour;
    out->day = (uint8_t)t->tm_mday;
    out->month = (uint8_t)(t->tm_mon + 1);
    out->year = (uint16_t)(t->tm_year + 1900);
}

static __attribute__((noinline)) void to_tm(const nd_datetime_t *in, struct tm *out)
{
    out->tm_sec = in->second;
    out->tm_min = in->minute;
    out->tm_hour = in->hour;
    out->tm_mday = in->day;
    out->tm_mon = in->month - 1;
    out->tm_year = in->year - 1900;
}

static __attribute__((noinline)) void read_stored_dt(void *instance, uint32_t id, nd_datetime_t *out)
{
    uint8_t p[6];
    (void)nd_get_index_port(instance, PARAM_ADDR(id), p, 6);
    out->second = p[0];
    out->minute = p[1];
    out->hour = p[2];
    out->day = p[3];
    out->month = (uint8_t)(p[4] ? p[4] : 1u);
    out->year = (uint16_t)(p[5] + 2000u);
}

static __attribute__((noinline)) void write_stored_time(void *instance, uint32_t id, const struct tm *t)
{
    uint8_t out[6] = {
        (uint8_t)t->tm_sec, (uint8_t)t->tm_min, (uint8_t)t->tm_hour,
        (uint8_t)t->tm_mday, (uint8_t)(t->tm_mon + 1),
        (uint8_t)((t->tm_year + 1900) - 2000),
    };
    (void)nd_set_index_port(instance, PARAM_ADDR(id), out, 6);
}

static const uint32_t k_freeze_oad[] = {
    0x50020200u, 0x50030200u, 0x50040200u,
    0x50060200u, 0x50050200u, 0x50000200u,
};
static const uint16_t k_freeze_record[] = {
    MinuteFreeze1, HourFreeze, DayFreeze, MonthFreeze, BillFreeze,
    InstantFreeze,
};

#define PERSISTENT_ADDR(offset) \
    (((uint32_t)(DEV_EEPROM << 24)) + \
     ((uint32_t)mbase_block_persistent_eprom << 16) + (uint32_t)(offset) - \
     nd_mbase_offset_persistent_section_start())

int nd_freeze_record_size_sectors(void *instance, nd_freeze_key_t key,
                                  uint8_t *capture_ptr, uint8_t *depth_ptr)
{
    const nd_freeze_data_port_t *data = freeze_data(instance);
    nd_freeze_record_info_t info;
    uint16_t sector_size[9];
    uint32_t sector = 0, sector_max;
    uint8_t minute = (uint8_t)(key.kind == ND_FREEZE_MINUTE);
    if (data == NULL || capture_ptr == NULL ||
        data->record_info(instance, key, &info) < 0) {
        return -1;
    }
    uint8_t scheme_num = minute ? 8 : 1;
    sector_max = info.on_flash ? (info.area_bytes / ND_FREEZE_SECTOR_BYTES)
                               : info.area_bytes;
    for (uint16_t i = 0; i < scheme_num; i++) {
        uint32_t offset = 0, depth = info.default_depth;
        if (data->capture_bytes(instance, (uint8_t)i, capture_ptr, &offset) < 0) {
            return -1;
        }
        if (depth_ptr != NULL) {
            depth = buf_to_uint16_msb(&depth_ptr[2 * i]);
        }
        if (minute) {
            sector_size[i] = info.on_flash ? (uint16_t)sector : 0;
        }
        if (depth != 0) {
            sector += nd_freeze_scheme_units(info.on_flash, offset, depth);
        }
    }
    if (sector > sector_max) {
        return -1;
    }
    if (minute) {
        sector_size[8] = (uint16_t)sector;
        (void)nd_set_index_port(instance, PARAM_ADDR(MinFrez_Sectors),
                                (uint8_t *)&sector_size[0], 18);
    }
    return 1;
}

int freez_size_sectors_init(void *instance, nd_freeze_key_t key)
{
    const nd_freeze_data_port_t *data = freeze_data(instance);
    nd_freeze_record_info_t info;
    uint8_t tempbuf[200], depth[1 + 2 * 15];
    if (data == NULL || data->record_info(instance, key, &info) < 0 ||
        nd_get_index_port(instance, info.capture_index, tempbuf, sizeof(tempbuf)) < 0 ||
        nd_get_index_port(instance, info.depth_index, depth, sizeof(depth)) < 0) {
        return -1;
    }
    return nd_freeze_record_size_sectors(instance, key, tempbuf, depth) < 0
               ? -1 : 1;
}

static void rollback_sequence(void *instance, const nd_freeze_record_info_t *info,
                              uint16_t rollback_num)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint16_t seq_id = (uint16_t)info->sequence_index;
    uint32_t slot = (uint32_t)(seq_id - MinuteFreeze1_seq);
    int minute = (uint16_t)(seq_id - MinuteFreeze1_seq) <= 7u;
    uint32_t sequence = 0;
    uint8_t tmpbuf[1];
    if (minute) {
        sequence = nd_mbase_minute_freeze_seq(m)[slot];
    } else {
        (void)nd_get_index_port(instance, info->sequence_index,
                                (uint8_t *)&sequence, sizeof(sequence));
    }
    struct circular_info_t circular_info;
    circular_info.mode = 0;
    circular_info.start_mark = 0;
    circular_info.curr_num = 0;
    circular_info.valid_num = 0;
    circular_info.end_mark = 0xffffffffU;
    (void)nd_log_output_port(instance, info->save_index, tmpbuf, 1, &circular_info);
    sequence = nd_freeze_sequence_rollback(sequence, rollback_num,
                                           (uint8_t)(circular_info.valid_num != 0));
    if (minute) {
        uint32_t *seq = &nd_mbase_minute_freeze_seq(m)[slot];
        *seq = sequence;
        nd_set_offset_port(instance,
                           PERSISTENT_ADDR(nd_mbase_offset_minute_freeze_seq() + slot * 4u),
                           (uint8_t *)seq, 4);
    } else {
        (void)nd_set_index_port(instance, info->sequence_index,
                                (uint8_t *)&sequence, sizeof(sequence));
    }
}

static __attribute__((noinline)) void write_rollback_flag(void *instance, uint32_t value)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    nd_mbase_record_rollback_flag(m) = (uint8_t)value;
    nd_set_offset_port(instance, PERSISTENT_ADDR(nd_mbase_offset_record_rollback_flag()),
                       (uint8_t *)&nd_mbase_record_rollback_flag(m), 1u);
}

int record_rollback_after_set_time(void *instance, uint8_t finish_check)
{
    const nd_freeze_data_port_t *data = freeze_data(instance);
    uint32_t last_timesec, curr_timesec;
    if (finish_check == 0x5A &&
        nd_mbase_record_rollback_flag(MBASE_OF(instance)) != 0x5A) {
        return 1;
    }
    if (data->time_change_markers(
            instance, &last_timesec, &curr_timesec) < 0) {
        return -1;
    }
    if (!nd_freeze_rollback_required(last_timesec, curr_timesec)) {
        return 1;
    }
    if (finish_check != 0x5A) {
        write_rollback_flag(instance, 0x5A);
    }
    for (uint8_t i = 0; i < 11; i++) {
        nd_freeze_record_info_t info;
        if (ANA_GetStatus(ANA_STATUS_VDCINDROP)) {
            return 1;
        }
        nd_platform_watchdog_kick(instance);
        nd_freeze_key_t key = {
            (uint8_t)(i < 8 ? ND_FREEZE_MINUTE : ND_FREEZE_HOUR + i - 8),
            (uint8_t)(i < 8 ? i : 0),
        };
        if (data->record_info(instance, key, &info) < 0) {
            continue;
        }
        uint16_t rollback = nd_log_append_rollback(
            instance, info.save_index, public_block_flash, last_timesec,
            curr_timesec);
        if (rollback > 0) {
            rollback_sequence(instance, &info, rollback);
        }
    }
    write_rollback_flag(instance, 0);
    return 1;
}

typedef struct {
    uint8_t kind;
    uint8_t schemes;
    uint16_t period_id;
    uint16_t unit_minutes;
} freeze_slot_t;

static const freeze_slot_t periodic_slots[] = {
    {ND_FREEZE_MINUTE, 8, MinuteFreeze_period, 1},
    {ND_FREEZE_HOUR, 1, HourFreeze_period, 60},
    {ND_FREEZE_DAY, 1, DayFreeze_period, 60 * 24},
};

static __attribute__((noinline)) void read_bill_dates(void *instance, nd_freeze_bill_date_t dates[3])
{
    (void)nd_get_index_port(instance, PARAM_ADDR(Balance_Time),
                            (uint8_t *)dates, 6);
}

int freeze_pro(void *instance, void *task, void *mesg)
{
    (void)task;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    struct tm *time = &((stategrid_context_t *)instance)->time;
    const nd_freeze_data_port_t *data = freeze_data(instance);
    uint8_t minute_allowed = 1;
    record_rollback_after_set_time(instance, 0x5A);
#if (UPGRADE_MODE == UPGRADE_MODE_LOCAL)
    minute_allowed = (uint8_t)(nd_mbase_frz_min_start_dlysec(m) == 0);
#endif
    nd_datetime_t now;
    to_datetime(time, &now);
    if (time->tm_sec == 0) {
        const freeze_slot_t *slot = &periodic_slots[minute_allowed ? 0 : 1];
        for (; slot < &periodic_slots[3]; slot++) {
            uint8_t kind = slot->kind;
            if ((kind >= ND_FREEZE_HOUR && time->tm_min != 0) ||
                (kind >= ND_FREEZE_DAY && time->tm_hour != 0)) {
                break;
            }
            uint8_t period[3 * 8];
            (void)nd_get_index_port(instance, PARAM_ADDR(slot->period_id), period,
                                    (uint16_t)(3 * slot->schemes));
            for (uint8_t i = 0; i < slot->schemes; i++) {
                nd_freeze_period_t entry = {
                    period[3 * i], buf_to_uint16_msb(&period[3 * i + 1])
                };
                if (!nd_freeze_period_due(&now, &entry, slot->unit_minutes)) {
                    continue;
                }
                if (slot->kind == ND_FREEZE_DAY) {
                    write_stored_time(instance, LastDayFreezTime, time);
                }
                data->record_create(
                    instance, (nd_freeze_key_t){slot->kind, i}, NULL);
            }
        }
    }
    if (nd_freeze_month_due(&now)) {
        data->record_create(
            instance, (nd_freeze_key_t){ND_FREEZE_MONTH, 0}, NULL);
    }
    if (nd_mbase_trigger_insfreeze_delay_sec(m) != 0xFFFF) {
        union {
            nd_freeze_instant_storage_t storage;
            nd_freeze_instant_view_t view;
        } instant;
        instant.view = (nd_freeze_instant_view_t){
            .remaining = nd_mbase_trigger_insfreeze_delay_sec(m),
            .armed = 1,
        };
        nd_freeze_instant_t *state = (nd_freeze_instant_t *)(void *)&instant.storage;
        if (!nd_freeze_instant_step(state)) {
            nd_mbase_trigger_insfreeze_delay_sec(m) = instant.view.remaining;
        } else {
            nd_mbase_trigger_insfreeze_delay_sec(m) = 0xFFFF;
            data->record_create(
                instance, (nd_freeze_key_t){ND_FREEZE_INSTANT, 0}, time);
        }
    }
    if (time->tm_sec == 0 && time->tm_min == 0) {
        nd_datetime_t last_bill;
        nd_freeze_bill_date_t billdate[3];
        read_stored_dt(instance, LastBillingTime, &last_bill);
        read_bill_dates(instance, billdate);
        nd_mbase_first_MbillDay_flag(m) = 0;
        for (uint8_t i = 0; i < 3; i++) {
            if (!nd_freeze_bill_due(&now, &last_bill, &billdate[i])) {
                continue;
            }
            if (i == 0) {
                nd_mbase_first_MbillDay_flag(m) = 0x5A;
            }
            write_stored_time(instance, LastBillingTime, time);
            data->record_create(
                instance, (nd_freeze_key_t){ND_FREEZE_BILL, 0}, NULL);
            last_bill = now;
        }
    }
    return 1;
}

static __attribute__((noinline)) void create_freeze_at(
    void *instance, nd_freeze_key_t key, uint32_t last_id,
    const nd_datetime_t *when, uint8_t set_flag)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    const nd_freeze_data_port_t *data = freeze_data(instance);
    struct tm record_tm;
    to_tm(when, &record_tm);
    if (set_flag) {
        nd_mbase_first_MbillDay_flag(m) = 0x5A;
    }
    write_stored_time(instance, last_id, &record_tm);
    data->record_create(instance, key, &record_tm);
    nd_platform_watchdog_kick(instance);
}

__attribute__((noinline))
int freeze_power_on_pro(void *instance, void *task, void *mesg)
{
    (void)task;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    const nd_freeze_data_port_t *data = freeze_data(instance);
    uint32_t tmp_u32 = 0;
    nd_mbase_trigger_insfreeze_delay_sec(m) = 0xFFFF;
    record_rollback_after_set_time(instance, 0x5A);
    if (((stategrid_context_t *)instance)->reset_flag == 0x5A) {
        uint32_t *seq = nd_mbase_minute_freeze_seq(m);
        for (uint8_t i = 0; i < 8; i++) {
            uint32_t stored = 0;
            if (data->last_sequence(instance, i, &stored) == 0) {
                seq[i] = nd_freeze_sequence_recover(seq[i], stored);
            }
        }
    }
    nd_datetime_t pd_dt, now_dt;
    int have_times = 0;
    {
        const struct tm *value = &nd_mbase_v_powerdown_tm(m);
        struct tm tm_out;
        int ok = rtc_tm_valid(value) ? 1 : 0;
        if (!ok) {
            uint32_t stored = 0;
            int ret = nd_get_index_port(instance, PARAM_ADDR(PDTime_Frez),
                                        (uint8_t *)&stored, 4);
            if (ret >= 0 && stored != 0) {
                rtc_localtime(stored, &tm_out);
                if (rtc_tm_valid(&tm_out)) {
                    value = &tm_out;
                    ok = 1;
                }
            }
            if (!ok) {
                value = &nd_mbase_powerdown_tm(m);
                ok = rtc_tm_valid(value) ? 1 : 0;
            }
        }
        if (ok) {
            to_datetime(value, &pd_dt);
            have_times = 1;
        }
    }
    if (have_times) {
        to_datetime(&((stategrid_context_t *)instance)->time, &now_dt);
    }
    {
        nd_datetime_t last_dt;
        nd_datetime_t dates[ND_FREEZE_DAY_CATCH_UP_MAX];
        uint8_t tmp[3];
        (void)nd_get_index_port(instance, PARAM_ADDR(DayFreeze_period), tmp, 3);
        uint16_t period = buf_to_uint16_msb(&tmp[1]);
        if (period == 0) {
            period = 1;
        }
        if (have_times) {
            read_stored_dt(instance, LastDayFreezTime, &last_dt);
            uint8_t count = nd_freeze_day_backfill(
                &now_dt, &pd_dt, &last_dt, period, dates,
                ND_FREEZE_DAY_CATCH_UP_MAX);
            for (uint8_t i = 0; i < count; i++) {
                create_freeze_at(instance, (nd_freeze_key_t){ND_FREEZE_DAY, 0},
                                 LastDayFreezTime, &dates[i], 0);
            }
        }
    }
    if (have_times) {
        nd_datetime_t last_dt;
        nd_freeze_bill_date_t bill_dates[ND_FREEZE_BILL_DATES];
        read_stored_dt(instance, LastBillingTime, &last_dt);
        read_bill_dates(instance, bill_dates);
        for (;;) {
            nd_freeze_bill_event_t event;
            if (nd_freeze_bill_backfill(&now_dt, &pd_dt, &last_dt, bill_dates,
                                        &event, 1) == 0) {
                break;
            }
            create_freeze_at(instance, (nd_freeze_key_t){ND_FREEZE_BILL, 0},
                             LastBillingTime, &event.when, event.slot == 0);
            last_dt = event.when;
        }
    }
    nd_mbase_frz_replenish_end(m) = 0x5A;
    (void)nd_set_index_port(instance, PARAM_ADDR(PDTime_Frez),
                            (uint8_t *)&tmp_u32, 4);
    memset((uint8_t *)&nd_mbase_v_powerdown_tm(m), 0,
           sizeof(nd_mbase_v_powerdown_tm(m)));
    return 1;
}
