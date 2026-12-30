#include <string.h>
#include "components/profiles/stategrid_single/include/resource_ids.h"

#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "targets/metering/stategrid_single/app/channels.h"
#include "components/core/ports/platform.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "targets/metering/stategrid_single/protocol645/645id_table.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"

#define REPORT_TYPE_2015   (0x80)

static struct mbase_control_block_t *mbase_of(void *instance)
{
    return ((stategrid_context_t *)instance)->mbase;
}

int report_645stat_save(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    return sg_param_write(port, report_stat_645_E,
                          nd_mbase_report_stat_645(mbase_of(instance)), 108);
}

int report_645stat_recover(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *stat = nd_mbase_report_stat_645(mbase_of(instance));
    int ret = sg_param_read(port, report_stat_645_E, stat, 108);
    if (ret < 0) memset(stat, 0, 108);
    return ret;
}

int report_645stat_clear(void *instance)
{
    memset(nd_mbase_report_stat_645(mbase_of(instance)), 0, 108);
    report_645stat_save(instance);
    return 0;
}

void event_out_check(void *instance)
{
    stategrid_event_out_check(instance);
}

static const uint32_t report_map_oad[] = {
    0x302B0200u, RPT_2015_ESAM_ERR, RPT_2015_RTC_BATTERY_LOW,
    RPT_2015_MEMORIZER_ERR, RPT_2015_READ_BATTERY_LOW, 0x302E0200u,
    RPT_2015_OVERDRAFT, 0x301B0200u, 0x301C0200u, 0x302A0200u,
    0x302C0200u, RPT_2015_SWITCH_OFF_SUCCEES, RPT_2015_SWITCH_ON_SUCCEES,
    0x30050700u, 0x30110200u, 0xFF310000u, 0x30130200u, 0x30140200u,
    0x30150200u, 0x30160200u, 0x30170200u, 0x30180200u, 0x30190200u,
    0x30210200u, 0x30220200u, 0x30230200u, 0x301A0200u, 0x30240200u,
    0x30250200u, 0x30260200u,
};

static const uint8_t report_map_mode[] = {
    0, 1 | REPORT_TYPE_2015, 3 | REPORT_TYPE_2015,
    5 | REPORT_TYPE_2015, 8 | REPORT_TYPE_2015, 7,
    9 | REPORT_TYPE_2015, 10, 11, 12,
    13, 14 | REPORT_TYPE_2015, 15 | REPORT_TYPE_2015,
    20, 37, 48, 49, 50,
    51, 52, 53, 54, 55,
    56, 57, 58, 60, 61,
    62, 63,
};

#define REPORT_MAP_NUM (sizeof(report_map_oad) / sizeof(report_map_oad[0]))

static uint8_t report_state_of(uint8_t mode)
{
    if (mode & REPORT_TYPE_2015) {
        return (uint8_t)(mode & 0x7Fu);
    }
    return (mode >= 37u) ? (uint8_t)(mode + 32u) : mode;
}

static int report_map_by_oad(uint32_t oad)
{
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        if (report_map_oad[i] == oad) {
            return (int)i;
        }
    }
    return -1;
}

static int report_map_by_oi(uint32_t oad)
{
    uint16_t oi = get_OAD_OI(oad);
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        if (get_OAD_OI(report_map_oad[i]) == oi) {
            return (int)i;
        }
    }
    return -1;
}

static int report_map_by_state(uint8_t state)
{
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        if (report_state_of(report_map_mode[i]) == state) {
            return (int)i;
        }
    }
    return -1;
}

static __attribute__((noinline)) void report_mode645_save(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    sg_ee_region_io(port, SG_EE_STATIC,
                    (uint16_t)nd_mbase_offset_report_mode_645(),
                    (uint8_t *)nd_mbase_report_mode_645(mbase_of(instance)), 8, 1);
}

static void mode645_bit(struct mbase_control_block_t *m, uint8_t mode, uint8_t on)
{
    uint8_t bit = (uint8_t)(mode & 0x7Fu);
    uint8_t mask = (uint8_t)(1u << (bit & 7u));
    uint8_t *cell = &nd_mbase_report_mode_645(m)[bit >> 3];
    if (on) *cell |= mask;
    else *cell &= (uint8_t)~mask;
}

static __attribute__((noinline)) void mode645_update(void *instance,
                                                     uint8_t for_2015,
                                                     uint32_t key,
                                                     uint8_t value)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint32_t mask = nd_mbase_report_2015mode(m);
    uint16_t oi = get_OAD_OI(key);
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        uint8_t mode = report_map_mode[i];
        if ((mode & REPORT_TYPE_2015) != 0u) {
            if (for_2015 != 0u) {
                mode645_bit(m, mode,
                            (uint8_t)((mask & report_map_oad[i]) ? 1u : 0u));
            }
        } else if ((for_2015 == 0u)
                   && (get_OAD_OI(report_map_oad[i]) == oi)) {
            mode645_bit(m, mode, value);
        }
    }
    report_mode645_save(instance);
    stategrid_event_out_check(instance);
}

void report_mode_set_from_645(void *instance, uint8_t *report_mode)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        uint8_t mode = report_map_mode[i];
        uint8_t bit = (uint8_t)(mode & 0x7Fu);
        uint8_t value = (uint8_t)((report_mode[bit >> 3] >> (bit & 7u)) & 1u);
        if ((mode & REPORT_TYPE_2015) != 0u) {
            if (value != 0u) {
                nd_mbase_report_2015mode(m) |= report_map_oad[i];
            } else {
                nd_mbase_report_2015mode(m) &= ~report_map_oad[i];
            }
        } else {
            if ((report_map_oad[i] == 0x30110200u) && (value != 0u)) {
                value = 2;
            }
            set_event_report_flag_mode(instance, report_map_oad[i], value, 0);
        }
    }
    sg_ee_region_io(port, SG_EE_STATIC,
                    (uint16_t)nd_mbase_offset_report_2015mode(),
                    (uint8_t *)&nd_mbase_report_2015mode(m), 4, 1);
    event_out_check(instance);
}

void report_2015mode_set_from_698(void *instance)
{
    mode645_update(instance, 1u, 0u, 0u);
}

void report_3320flag_set_from_698(void *instance, uint32_t oad, uint8_t value)
{
    if (value == 2) return;
    mode645_update(instance, 0u, oad, value);
}

static __attribute__((noinline)) void stat_bit_set(uint8_t *stat, uint8_t stat_cnt645)
{
    stat[stat_cnt645 / 8] |= (uint8_t)(1u << (stat_cnt645 % 8));
}

static void stat_clear_entry(uint8_t *stat, uint8_t *cache,
                             uint8_t state_cnt645)
{
    uint8_t mask = (uint8_t)~(1u << (state_cnt645 % 8));
    stat[12 + state_cnt645] = 0;
    stat[state_cnt645 / 8] &= mask;
    cache[state_cnt645 / 8] &= mask;
}

static __attribute__((noinline)) void stat_commit(void *instance, struct mbase_control_block_t *m)
{
    report_645stat_save(instance);
    nd_mbase_report_stat_already_read645(m) = 0;
    event_out_check(instance);
}

static void stat_clear_645(void *instance, uint8_t state_cnt645)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
    stat_clear_entry(stat, cache, state_cnt645);
    stat_commit(instance, m);
}

void report_645state_judge(void *instance, uint32_t OAD_State698)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t *stat = nd_mbase_report_stat_645(m);

    if (OAD_State698 == 0x30110200u) {
        uint8_t rptflag = read_event_report_flag_mode(instance, OAD_State698, 0);
        uint8_t rptmode = read_event_report_flag_mode(instance, OAD_State698, 1);
        if (rptmode == 0x00 && rptflag != 0x00
            && nd_mbase_power_on_sec_accum(m) < nd_mbase_active_report_sec_limit(m))
            return;
    }
    int idx = report_map_by_oad(OAD_State698);
    if (idx < 0) return;
    uint8_t mode = report_map_mode[idx];
    uint8_t mod_bit = (uint8_t)(mode & 0x7Fu);
    uint8_t state_cnt645 = report_state_of(mode);
    uint8_t *cell = &stat[12 + state_cnt645];
    int mode_on = (nd_mbase_report_mode_645(m)[mod_bit / 8] &
                   (1u << (mod_bit % 8))) != 0;

    if (state_cnt645 == 81) {
        memset(stat, 0, 108);
        if (mode_on && !nd_mbase_key_state(m)) {
            *cell = 0x01;
            stat_bit_set(stat, state_cnt645);
        }
        report_645stat_save(instance);
        event_out_check(instance);
        return;
    }
    if (state_cnt645 == 83) {
        if (nd_mbase_flag_event_clear(m) == 0) {
            if (!mode_on) {
                return;
            }
        } else {
            nd_mbase_flag_event_clear(m) = 0;
            uint8_t tmp = *cell;
            uint8_t keep = (uint8_t)(stat[10] & 0x02);
            memset(stat, 0, 108);
            if (mode_on) {
                if (tmp != 0xff) tmp++;
                *cell = tmp;
                stat_bit_set(stat, state_cnt645);
            } else if (keep) {
                stat[10] |= 0x02;
                stat[12 + 81] = 0x01;
            }
        }
        report_645stat_save(instance);
        event_out_check(instance);
        return;
    }
    if (mode_on) {
        if (state_cnt645 == 1 || state_cnt645 == 3 || state_cnt645 == 5 ||
            state_cnt645 == 8 || state_cnt645 == 9) {
            *cell = 0xFF;
        } else if (*cell != 0xFF) {
            (*cell)++;
        }
        stat_bit_set(stat, state_cnt645);
        report_645stat_save(instance);
    }
    event_out_check(instance);
}

uint8_t report_stat_reset_from_3320_698(void *instance, uint32_t OAD_State698)
{
    int idx = report_map_by_oi(OAD_State698);
    if (idx < 0) return false;
    uint8_t state = report_state_of(report_map_mode[idx]);
    if (state == 14 || state == 15) return false;
    stat_clear_645(instance, state);
    return true;
}

uint8_t report_645stat_reset_from_645(void *instance, uint8_t state_cnt645)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    int idx = report_map_by_state(state_cnt645);
    if (idx < 0) return false;
    uint8_t mode = report_map_mode[idx];
    uint32_t oad = report_map_oad[idx];
    uint32_t event_oad = (mode & REPORT_TYPE_2015) ? 0xFFFFFFFFu : oad;
    uint32_t mod_2015 = (mode & REPORT_TYPE_2015) ? oad : 0xFFFFFFFFu;
    if (event_oad == 0xFF310000u) return false;
    if (event_oad == 0xFFFFFFFFu) {
        uint8_t clear = (uint8_t)~mod_2015;
        for (uint8_t i = 0; i < 4; i++) {
            nd_mbase_report_2015state(m)[i] &= clear;
        }
        return true;
    }
    uint8_t value = false;
    for (uint8_t i = 0; i < 4; i++) {
        value = stategrid_report_3320_list_confirmed(instance, i,
                                                     event_oad, 0);
    }
    return value;
}

uint8_t report_stat_reset_from_698(void *instance, uint32_t State2015_698)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        uint8_t mode = report_map_mode[i];
        if ((mode & REPORT_TYPE_2015)
            && (State2015_698 & report_map_oad[i])) {
            stat_clear_entry(stat, cache, report_state_of(mode));
        }
    }
    stat_commit(instance, m);
    return true;
}

void report_645state_reset_sec_judge(void *instance)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint16_t cnt = nd_mbase_report_reset_sec_cnt_645(m);
    if (cnt == 0) return;
    cnt--;
    nd_mbase_report_reset_sec_cnt_645(m) = cnt;
    if (cnt != 0) return;
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
    for (uint8_t b = 0; b < 12u; b++) {
        uint8_t v = cache[b];
        if (v == 0u) continue;
        for (uint8_t k = 0; k < 8u; k++, v >>= 1) {
            if ((v & 1u) != 0u) {
                uint8_t bit = (uint8_t)(b * 8u + k);
                stat[b] &= (uint8_t)~(1u << k);
                stat[12u + bit] = 0;
                report_645stat_reset_from_645(instance, bit);
            }
        }
    }
    nd_mbase_report_stat_already_read645(m) = 0;
    memset(cache, 0, 12);
    report_645stat_save(instance);
    event_out_check(instance);
}

void report_state_read_pro(void *instance, uint8_t *buff, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t delay = 0x30;

    nd_mbase_report_stat_already_read645(m) = 1;
    uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
    memcpy(cache, stat, 12);
    memcpy(buff, stat, 12);
    buff[12] = 0xAA;
    uint8_t *out = buff + 13;
    for (uint8_t b = 0; b < 12u; b++) {
        uint8_t v = stat[b];
        if (v == 0u) continue;
        for (uint8_t k = 0; k < 8u; k++, v >>= 1) {
            if ((v & 1u) != 0u) {
                *out++ = stat[12u + (uint8_t)(b * 8u + k)];
            }
        }
    }
    *out = 0xAA;
    *length = (uint8_t)(out - buff + 1u);
    if (sg_param_read(port, ReportRstTime, &delay, 1) < 0)
        delay = 0x30;
    uint16_t sec = (uint16_t)(60u * bcd_to_hex(delay));
    if (sec == 0) sec = 1;
    nd_mbase_report_reset_sec_cnt_645(m) = sec;
}

int report_push_data_judge(void *instance, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t charact = 0, length = 0;

    if (sg_param_read(port, MeterRunWord, &charact, 1) < 0)
        charact = 0;
    if ((charact & 0x04) == 0) return -1;
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t i = 0;
    while (i < 12 && stat[i] == 0) {
        i++;
    }
    if (i == 12) return -1;
    report_state_read_pro(instance, databuf, &length);
    return length;
}
