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

struct double_protocol_report_map_t
{
    uint32_t OAD_State698;
    uint8_t state_index645;
    uint8_t mode_index645;
};

int report_645stat_save(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    return nd_set_index_e2p_port(port, nd_mbase_report_stat_645(nd_mb_mbase(instance)),
                                 mbase_block_parameter, report_stat_645_E, 108);
}

int report_645stat_recover(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *stat = nd_mbase_report_stat_645(nd_mb_mbase(instance));
    memset(stat, 0, 108);
    int ret = nd_get_index_e2p_port(port, stat, mbase_block_parameter,
                                    report_stat_645_E, 108);
    if (ret < 0) memset(stat, 0, 108);
    return ret;
}

int report_645stat_clear(void *instance)
{
    memset(nd_mbase_report_stat_645(nd_mb_mbase(instance)), 0, 108);
    report_645stat_save(instance);
    return 0;
}

void event_out_check(void *instance)
{
    stategrid_event_out_check(instance);
}

static const struct double_protocol_report_map_t double_protocol_report_map_table[] = {
    {0x302B0200, 0, 0},
    {RPT_2015_ESAM_ERR, 1, 1 | REPORT_TYPE_2015},
    {RPT_2015_RTC_BATTERY_LOW, 3, 3 | REPORT_TYPE_2015},
    {RPT_2015_MEMORIZER_ERR, 5, 5 | REPORT_TYPE_2015},
    {RPT_2015_READ_BATTERY_LOW, 8, 8 | REPORT_TYPE_2015},
    {0x302E0200, 7, 7},
    {RPT_2015_OVERDRAFT, 9, 9 | REPORT_TYPE_2015},
    {0x301B0200, 10, 10},
    {0x301C0200, 11, 11},
    {0x302A0200, 12, 12},
    {0x302C0200, 13, 13},
    {RPT_2015_SWITCH_OFF_SUCCEES, 14, 14 | REPORT_TYPE_2015},
    {RPT_2015_SWITCH_ON_SUCCEES, 15, 15 | REPORT_TYPE_2015},
    {0x30050700, 20, 20},
    {0x30110200, 69, 37},
    {0xFF310000, 80, 48},
    {0x30130200, 81, 49},
    {0x30140200, 82, 50},
    {0x30150200, 83, 51},
    {0x30160200, 84, 52},
    {0x30170200, 85, 53},
    {0x30180200, 86, 54},
    {0x30190200, 87, 55},
    {0x30210200, 88, 56},
    {0x30220200, 89, 57},
    {0x30230200, 90, 58},
    {0x301A0200, 92, 60},
    {0x30240200, 93, 61},
    {0x30250200, 94, 62},
    {0x30260200, 95, 63},
};

#define REPORT_MAP_NUM (sizeof(double_protocol_report_map_table) / sizeof(double_protocol_report_map_table[0]))
#define REPORT_MAP_END (double_protocol_report_map_table + REPORT_MAP_NUM)

static void report_mode645_save(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index = ((uint32_t)(RES_DEV_EEPROM << 24)
                        + ((uint32_t)mbase_block_static_eprom << 16)
                        + nd_mb_offset_report_mode_645());
    nd_set_offset_port(port, s_index,
                       (uint8_t *)nd_mbase_report_mode_645(nd_mb_mbase(instance)), 8);
}

static void mode645_bit(struct mbase_control_block_t *m, uint8_t mode, uint8_t on)
{
    uint8_t bit = (uint8_t)(mode & 0x7Fu);
    if (bit >= 64u) return;
    if (on) nd_mbase_report_mode_645(m)[bit / 8] |= (uint8_t)(1u << (bit % 8));
    else nd_mbase_report_mode_645(m)[bit / 8] &= (uint8_t)~(1u << (bit % 8));
}

void report_mode_set_from_645(void *instance, uint8_t *report_mode)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    for (const struct double_protocol_report_map_t *e =
             double_protocol_report_map_table; e < REPORT_MAP_END; e++) {
        uint8_t bit = (uint8_t)(e->mode_index645 & 0x7Fu);
        uint8_t value = (report_mode[bit / 8] & (1u << (bit % 8))) ? 1u : 0u;
        if (e->mode_index645 & REPORT_TYPE_2015) {
            if (value) nd_mbase_report_2015mode(m) |= e->OAD_State698;
            else nd_mbase_report_2015mode(m) &= ~e->OAD_State698;
            void *port = stategrid_resource_port((stategrid_context_t *)instance);
            uint32_t s_index = ((uint32_t)(RES_DEV_EEPROM << 24)
                                + ((uint32_t)mbase_block_static_eprom << 16)
                                + nd_mb_offset_report_2015mode());
            nd_set_offset_port(port, s_index,
                               (uint8_t *)&nd_mbase_report_2015mode(m), 4);
        } else {
            if (e->OAD_State698 == 0x30110200u && value) value = 2;
            set_event_report_flag_mode(instance, e->OAD_State698, value, 0);
        }
    }
    event_out_check(instance);
}

void report_2015mode_set_from_698(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    for (const struct double_protocol_report_map_t *e =
             double_protocol_report_map_table; e < REPORT_MAP_END; e++) {
        if (e->mode_index645 & REPORT_TYPE_2015) {
            uint8_t value = (nd_mbase_report_2015mode(m) & e->OAD_State698) ? 1u : 0u;
            if ((e->mode_index645 & 0x7Fu) < 64u)
                mode645_bit(m, e->mode_index645, value);
        }
    }
    report_mode645_save(instance);
    stategrid_event_out_check(instance);
}

void report_3320flag_set_from_698(void *instance, uint32_t oad, uint8_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (value == 2) return;
    for (const struct double_protocol_report_map_t *e =
             double_protocol_report_map_table; e < REPORT_MAP_END; e++) {
        if (e->mode_index645 & REPORT_TYPE_2015) continue;
        if (get_OAD_OI(e->OAD_State698) == get_OAD_OI(oad)) {
            if (e->mode_index645 < 64u)
                mode645_bit(m, e->mode_index645, value);
        }
    }
    report_mode645_save(instance);
    stategrid_event_out_check(instance);
}

static void stat_bit_set(uint8_t *stat, uint8_t stat_cnt645)
{
    stat[stat_cnt645 / 8] |= (uint8_t)(1u << (stat_cnt645 % 8));
}

static void stat_clear_645(void *instance, uint8_t state_cnt645)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
    stat[12 + state_cnt645] = 0;
    stat[state_cnt645 / 8] &= (uint8_t)~(1u << (state_cnt645 % 8));
    cache[state_cnt645 / 8] &= (uint8_t)~(1u << (state_cnt645 % 8));
    report_645stat_save(instance);
    nd_mbase_report_stat_already_read645(m) = 0;
    event_out_check(instance);
}

void report_645state_judge(void *instance, uint32_t OAD_State698)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *stat = nd_mbase_report_stat_645(m);

    if (OAD_State698 == 0x30110200u) {
        uint8_t rptflag = read_event_report_flag_mode(instance, OAD_State698, 0);
        uint8_t rptmode = read_event_report_flag_mode(instance, OAD_State698, 1);
        if (rptmode == 0x00 && rptflag != 0x00
            && nd_mbase_power_on_sec_accum(m) < nd_mbase_active_report_sec_limit(m))
            return;
    }
    const struct double_protocol_report_map_t *e;
    for (e = double_protocol_report_map_table; e < REPORT_MAP_END; e++) {
        if (e->OAD_State698 == OAD_State698) break;
    }
    if (e == REPORT_MAP_END) return;
    uint8_t mod_cnt645 = (uint8_t)(e->mode_index645 & 0x7Fu);
    uint8_t stat_cnt645 = e->state_index645;

    if (nd_mbase_report_mode_645(m)[mod_cnt645 / 8] & (1u << (mod_cnt645 % 8))) {
        switch (OAD_State698) {
        case RPT_2015_ESAM_ERR:
        case RPT_2015_RTC_BATTERY_LOW:
        case RPT_2015_READ_BATTERY_LOW:
        case RPT_2015_MEMORIZER_ERR:
        case RPT_2015_OVERDRAFT:
            stat[12 + stat_cnt645] = 0xFF;
            stat_bit_set(stat, stat_cnt645);
            break;
        case 0x30130200u:
            memset(stat, 0, 108);
            if (!nd_mbase_key_state(m)) {
                stat[12 + stat_cnt645] = 0x01;
                stat_bit_set(stat, stat_cnt645);
            }
            break;
        case 0x30150200u: {
            if (nd_mbase_flag_event_clear(m) == 0) break;
            nd_mbase_flag_event_clear(m) = 0;
            uint8_t tmp = stat[12 + stat_cnt645];
            memset(stat, 0, 108);
            if (stat[10] & 0x02) {
                stat[10] |= 0x02;
                stat[12 + 81] = 0x01;
            }
            stat[12 + stat_cnt645] = tmp;
            if (tmp != 0xff) stat[12 + stat_cnt645]++;
            stat_bit_set(stat, stat_cnt645);
            break;
        }
        default:
            if (stat[12 + stat_cnt645] != 0xFF) stat[12 + stat_cnt645]++;
            stat_bit_set(stat, stat_cnt645);
            break;
        }
        report_645stat_save(instance);
        event_out_check(instance);
        return;
    }
    if (OAD_State698 == 0x30130200u) {
        memset(stat, 0, 108);
        report_645stat_save(instance);
    } else if (OAD_State698 == 0x30150200u) {
        if (nd_mbase_flag_event_clear(m) == 0) return;
        nd_mbase_flag_event_clear(m) = 0;
        if (stat[10] & 0x02) {
            memset(stat, 0, 108);
            stat[10] |= 0x02;
            stat[12 + 81] = 0x01;
        } else {
            memset(stat, 0, 108);
        }
        report_645stat_save(instance);
    }
    event_out_check(instance);
}

uint8_t report_stat_reset_from_3320_698(void *instance, uint32_t OAD_State698)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    const struct double_protocol_report_map_t *e;
    for (e = double_protocol_report_map_table; e < REPORT_MAP_END; e++) {
        if (get_OAD_OI(OAD_State698) == get_OAD_OI(e->OAD_State698)) break;
    }
    if (e == REPORT_MAP_END) return false;
    if (e->state_index645 == 14 || e->state_index645 == 15) return false;
    stat_clear_645(instance, e->state_index645);
    return true;
}

uint8_t report_645stat_reset_from_645(void *instance, uint8_t state_cnt645)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    const struct double_protocol_report_map_t *e;
    for (e = double_protocol_report_map_table; e < REPORT_MAP_END; e++) {
        if (e->state_index645 == state_cnt645) break;
    }
    if (e == REPORT_MAP_END) return false;
    uint32_t event_oad = (e->mode_index645 & REPORT_TYPE_2015) ? 0xFFFFFFFFu : e->OAD_State698;
    uint32_t mod_2015 = (e->mode_index645 & REPORT_TYPE_2015) ? e->OAD_State698 : 0xFFFFFFFFu;
    if (event_oad == 0xFF310000u) return false;
    static const uint8_t comm_chn[4] = {
        chl_ir_698, chl_RS485_1_698, chl_PLC_698, chl_RS485_2_698
    };
    uint8_t value = false;
    for (uint8_t i = 0; i < 4; i++) {
        if (event_oad != 0xFFFFFFFFu) {
            value = stategrid_report_3320_list_confirmed(instance, comm_chn[i],
                                                         event_oad, 0);
            if (state_cnt645 == 14) {
                nd_mbase_report_2015state(m)[i] &= (uint8_t)~RPT_2015_SWITCH_OFF_SUCCEES;
                value = true;
            } else if (state_cnt645 == 15) {
                nd_mbase_report_2015state(m)[i] &= (uint8_t)~RPT_2015_SWITCH_ON_SUCCEES;
                value = true;
            }
        }
        if (mod_2015 != 0xFFFFFFFFu) {
            nd_mbase_report_2015state(m)[i] &= (uint8_t)~mod_2015;
            value = true;
        }
    }
    return value;
}

uint8_t report_stat_reset_from_698(void *instance, uint32_t State2015_698)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    for (const struct double_protocol_report_map_t *e =
             double_protocol_report_map_table; e < REPORT_MAP_END; e++) {
        if ((e->mode_index645 & REPORT_TYPE_2015)
            && (State2015_698 & e->OAD_State698)) {
            uint8_t stat_cnt645 = e->state_index645;
            uint8_t *stat = nd_mbase_report_stat_645(m);
            uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
            stat[12 + stat_cnt645] = 0;
            stat[stat_cnt645 / 8] &= (uint8_t)~(1u << (stat_cnt645 % 8));
            cache[stat_cnt645 / 8] &= (uint8_t)~(1u << (stat_cnt645 % 8));
        }
    }
    report_645stat_save(instance);
    nd_mbase_report_stat_already_read645(m) = 0;
    event_out_check(instance);
    return true;
}

void report_645state_reset_sec_judge(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (nd_mbase_report_reset_sec_cnt_645(m) == 0) return;
    nd_mbase_report_reset_sec_cnt_645(m)--;
    if (nd_mbase_report_reset_sec_cnt_645(m) != 0) return;
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
    for (uint8_t cnt = 0; cnt < 12; cnt++) {
        for (uint8_t index = 0; index < 8; index++) {
            if (cache[cnt] & (1u << index)) {
                stat[cnt] &= (uint8_t)~(1u << index);
                stat[12 + 8 * cnt + index] = 0;
                report_645stat_reset_from_645(instance, (uint8_t)(8 * cnt + index));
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
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t delay = 0x30, num = 0;

    nd_mbase_report_stat_already_read645(m) = 1;
    memcpy(nd_mbase_report_stat_read_cache645(m), stat, 12);
    memcpy(buff, stat, 12);
    buff[12] = 0xAA;
    for (uint8_t cnt = 0; cnt < 12; cnt++) {
        for (uint8_t index = 0; index < 8; index++) {
            if (stat[cnt] & (1u << index)) buff[13 + num++] = stat[12 + 8 * cnt + index];
        }
    }
    buff[13 + num] = 0xAA;
    *length = (uint8_t)(14 + num);
    if (nd_get_index_e2p_port(port, &delay, mbase_block_parameter,
                              ReportRstTime, 1) < 0)
        delay = 0x30;
    delay = bcd_to_hex(delay);
    nd_mbase_report_reset_sec_cnt_645(m) = 60u * delay;
    if (nd_mbase_report_reset_sec_cnt_645(m) == 0)
        nd_mbase_report_reset_sec_cnt_645(m) = 1;
}

int report_push_data_judge(void *instance, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t charact = 0, length = 0;

    if (nd_get_index_e2p_port(port, &charact, mbase_block_parameter,
                              MeterRunWord, 1) < 0)
        charact = 0;
    if ((charact & 0x04) == 0) return -1;
    if (mem_compare((uint8_t[12]){ 0 }, nd_mbase_report_stat_645(m), 12) == 0)
        return -1;
    report_state_read_pro(instance, databuf, &length);
    return length;
}
