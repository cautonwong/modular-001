#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/protocol/dl698/nd698_report.h"
#include "components/protocol/dl698/nd698_wire.h"
#include "components/protocol/dl698/nd698_link_seams.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_report_list_state.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_report_policy.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_report_retry.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/core/ports/platform.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "domains/common/status.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

#define ND_REPORT_3011_OAD       0x30110200u
#define ND_REPORT_2015_OAD       0x20150200u
#define ND_STG_REPORT_LIST_BYTES (1u + ND_DL698_REPORT_LIST_MAX * 4u)
#define REPORT_TYPE_2015         0x80u

/* -------------------------------------------------------------------------
 * Pure 3320 list state helpers (dl698_report_list_state.h)
 * ------------------------------------------------------------------------- */

int nd_report_list_find(const nd_dl698_report_list_t *list, uint32_t oad)
{
    if (list == NULL) {
        return -1;
    }
    for (uint8_t i = 0; i < list->count; i++) {
        if (list->oad[i] == oad) {
            return (int)i;
        }
    }
    return -1;
}

int nd_report_list_remove_at(nd_dl698_report_list_t *list, uint8_t index)
{
    if ((list == NULL) || (index >= list->count)) {
        return 0;
    }
    uint8_t last = (uint8_t)(list->count - 1u);
    for (uint8_t i = index; i < last; i++) {
        list->oad[i] = list->oad[i + 1u];
    }
    list->count = last;
    return 1;
}

int nd_report_list_remove(nd_dl698_report_list_t *list, uint32_t oad)
{
    int index = nd_report_list_find(list, oad);
    return (index < 0) ? 0 : nd_report_list_remove_at(list, (uint8_t)index);
}

void nd_report_list_insert_front(nd_dl698_report_list_t *list, uint32_t oad)
{
    if (list == NULL) {
        return;
    }
    uint8_t count = list->count;
    if (count < ND_DL698_REPORT_LIST_MAX) {
        count++;
    }
    for (uint8_t i = (uint8_t)(count - 1u); i > 0u; i--) {
        list->oad[i] = list->oad[i - 1u];
    }
    list->oad[0] = oad;
    list->count = count;
}

/* -------------------------------------------------------------------------
 * Pure 698 report policy helpers (dl698_report_policy.h)
 * ------------------------------------------------------------------------- */

static const uint32_t report_channel_oads[4] = {
    0xF2020201u, 0xF2010201u, 0xF2090201u, 0xF2010202u,
};

static const uint8_t flag_scheme_mask[4] = {
    0u, 0x03u, 0x0Cu, 0x0Fu,
};

int nd_report_flag_matches(uint8_t report_flag, uint8_t scheme)
{
    if ((report_flag > 3u) || ((uint8_t)(scheme - 1u) > 3u)) {
        return 0;
    }
    return (int)((flag_scheme_mask[report_flag] >> (scheme - 1u)) & 1u);
}

int nd_report_channel_enabled(uint16_t channel, const uint8_t *buffer,
                              size_t length)
{
    if ((buffer == NULL) || (length < 1u) || (channel >= 4u)) {
        return 0;
    }
    uint32_t expected = report_channel_oads[channel];
    uint8_t count = buffer[0];
    if (((uint8_t)(count - 1u) > 3u)
        || (length < (size_t)(1u + 4u * count))) {
        return 0;
    }
    for (uint8_t i = 0; i < count; i++) {
        uint32_t oad;
        memcpy(&oad, buffer + 1u + 4u * i, sizeof(oad));
        if (oad == expected) {
            return 1;
        }
    }
    return 0;
}

int nd_report_2015_enabled(uint32_t configured_mask, uint32_t state_mask)
{
    return (configured_mask & state_mask) != 0u;
}

int nd_report_3011_active_allowed(uint8_t event_type, uint8_t report_flag,
                                  uint8_t report_mode, int has_start_record)
{
    if ((report_mode != ND_REPORT_MODE_ACTIVE) || (report_flag > 3u)) {
        return 0;
    }
    if (event_type == 1u) {
        return (has_start_record != 0)
               && ((report_flag & ND_REPORT_FLAG_END) != 0u);
    }
    return (report_flag & ND_REPORT_FLAG_START) != 0u;
}

uint32_t nd_report_3320_variant(uint32_t oad, unsigned index)
{
    return ((oad & 0xffff1fffu) + 0x100u * index) & 0xffff1fffu;
}

#ifndef __arm__
/* Pure retry policy helpers retained for host unit tests (test_report_retry.c). */

nd_report_action_t nd_report_retry_next(const nd_report_retry_t *state,
                                        const nd_report_retry_input_t *input)
{
    if (!input->power_on) {
        if ((input->reset_flag != ND_REPORT_RESET_FLAG)
            && ((uint8_t)(input->ac_power_off_sec - 1u) < 3u)
            && (input->power_on_sec >= input->power_on_sec_limit)
            && (state->retry_cnt[ND_REPORT_RETRY_3011_START]
                < ND_REPORT_RETRY_LIMIT)) {
            return ND_REPORT_ACTION_3011_START;
        }
        return ND_REPORT_ACTION_NONE;
    }
    if (input->power_on_report_delay < 5u) {
        return ND_REPORT_ACTION_WAIT;
    }
    if ((state->cmdtype & ND_REPORT_CMD_3011_END) != 0u) {
        if (state->retry_cnt[ND_REPORT_RETRY_3011_END]
            < ND_REPORT_RETRY_LIMIT) {
            return (state->retry_dly[ND_REPORT_RETRY_3011_END] == 0u)
                       ? ND_REPORT_ACTION_3011_END
                       : ND_REPORT_ACTION_NONE;
        }
    } else if ((state->cmdtype & ND_REPORT_CMD_3011_START) != 0u) {
        return ND_REPORT_ACTION_3011_START;
    }
    if ((state->retry_dly[ND_REPORT_RETRY_3011_END] == 0u)
        && ((state->cmdtype & (ND_REPORT_CMD_3320 | ND_REPORT_CMD_2015)) != 0u)) {
        return ND_REPORT_ACTION_NORMAL;
    }
    return ND_REPORT_ACTION_NONE;
}

void nd_report_retry_3011_sent(nd_report_retry_t *state, uint8_t event_type,
                               uint8_t get_data, int success)
{
    uint8_t item = event_type ? ND_REPORT_RETRY_3011_END
                              : ND_REPORT_RETRY_3011_START;
    if (!get_data) {
        return;
    }
    if (!success) {
        state->cmdtype &= (uint16_t)~(1u << item);
        return;
    }
    if (event_type) {
        state->retry_dly[item] = ND_REPORT_RETRY_DELAY_SEC;
    }
    state->retry_cnt[item]++;
    if (state->retry_cnt[item] == ND_REPORT_RETRY_LIMIT) {
        state->piid++;
        if (!event_type) {
            state->cmdtype &= (uint16_t)~ND_REPORT_CMD_3011_START;
        }
    }
}

void nd_report_retry_3011_start_off_sent(nd_report_retry_t *state,
                                         uint8_t get_data, int success)
{
    if (get_data && success) {
        state->retry_cnt[ND_REPORT_RETRY_3011_START]++;
    }
}

static int normal_prepare_one(nd_report_retry_t *state, uint8_t get_data,
                              uint8_t item, int has, int *include)
{
    *include = 0;
    if (((state->cmdtype & (1u << item)) == 0u)
        || (state->retry_dly[ND_REPORT_RETRY_3320] != 0u)
        || (state->retry_cnt[item] >= ND_REPORT_RETRY_LIMIT)) {
        return 0;
    }
    if (!has) {
        if (get_data) {
            state->cmdtype &= (uint16_t)~(1u << item);
        }
        return 0;
    }
    *include = 1;
    if (!get_data) {
        return 0;
    }
    state->retry_cnt[item]++;
    return state->retry_cnt[item] == ND_REPORT_RETRY_LIMIT;
}

int nd_report_retry_normal_prepare(nd_report_retry_t *state, uint8_t get_data,
                                   int has_3320, int has_2015,
                                   int *include_3320, int *include_2015)
{
    int need = normal_prepare_one(state, get_data, ND_REPORT_RETRY_3320,
                                  has_3320, include_3320);
    need |= normal_prepare_one(state, get_data, ND_REPORT_RETRY_2015,
                               has_2015, include_2015);
    if (need) {
        state->piid++;
    }
    return need;
}

void nd_report_retry_normal_sent(nd_report_retry_t *state, uint8_t get_data,
                                 int success)
{
    if (get_data && success) {
        state->retry_dly[ND_REPORT_RETRY_3320] = ND_REPORT_RETRY_DELAY_SEC;
        state->retry_dly[ND_REPORT_RETRY_2015] = ND_REPORT_RETRY_DELAY_SEC;
    }
}
#endif

/* -------------------------------------------------------------------------
 * Direct target helpers (operate directly on stategrid_context_t + mbase)
 * ------------------------------------------------------------------------- */

static inline struct mbase_control_block_t *sg_mb(stategrid_context_t *sg)
{
    return sg->mbase;
}

static inline void *sg_res(stategrid_context_t *sg)
{
    return stategrid_resource_port(sg);
}

static inline void *sg_plat(stategrid_context_t *sg)
{
#ifdef __arm__
    return sg;
#else
    return (sg->dl698_report_ctx != NULL) ? sg->dl698_report_ctx->platform : sg;
#endif
}

static inline int sg_ready(void *instance)
{
#ifdef __arm__
    (void)instance;
    return 1;
#else
    stategrid_context_t *sg = instance;
    return (sg != NULL) && (sg->dl698_report_ctx != NULL)
           && (sg->dl698_report_ctx->instance != NULL);
#endif
}

static __attribute__((noinline)) uint8_t report_param_u8(
    stategrid_context_t *sg, uint16_t id, uint8_t fallback)
{
    uint8_t value = fallback;
    void *res = sg_res(sg);
    if ((res == NULL) || (sg_param_read(res, id, &value, 1) < 0)) {
        return fallback;
    }
    return value;
}

static __attribute__((noinline)) void bitmap_set_bit(uint8_t *buf, uint8_t bit,
                                                     uint8_t on)
{
    uint8_t mask = (uint8_t)(1u << (bit & 7u));
    uint8_t *cell = &buf[bit >> 3];
    if (on) {
        *cell |= mask;
    } else {
        *cell &= (uint8_t)~mask;
    }
}

static __attribute__((noinline)) uint8_t bitmap_get_bit(const uint8_t *buf,
                                                        uint8_t bit)
{
    return (uint8_t)((buf[bit >> 3] >> (bit & 7u)) & 1u);
}

static int power_state_on(stategrid_context_t *sg)
{
    return nd_wire_power_to_semantic(sg->ac_power_status) == ND_POWER_ON;
}

static void retry_clear_range(struct mbase_control_block_t *m, uint8_t first,
                              uint8_t last)
{
    uint8_t *dly = nd_mbase_active_report_retry_dly(m);
    uint8_t *cnt = nd_mbase_active_report_retry_cnt(m);
    for (uint8_t i = first; i <= last; i++) {
        dly[i] = 0;
        cnt[i] = 0;
    }
}

void dl698_report_retry_clear(void *instance, uint8_t type)
{
    uint8_t first = type;
    uint8_t last = type;
    if ((type == ND_REPORT_RETRY_3011_START)
        || (type == ND_REPORT_RETRY_3011_END)) {
        first = ND_REPORT_RETRY_3011_END;
        last = ND_REPORT_RETRY_3011_START;
    }
    retry_clear_range(sg_mb((stategrid_context_t *)instance), first, last);
}

static void active_report_normal_CMD_set(stategrid_context_t *sg, uint8_t chn,
                                         uint8_t setType)
{
    if (chn != ND_DL698_REPORT_CHANNEL_PLC) {
        return;
    }
    struct mbase_control_block_t *m = sg_mb(sg);
    nd_mbase_active_report_CMDtype(m) |=
        setType ? ND_REPORT_CMD_3320 : ND_REPORT_CMD_2015;
    retry_clear_range(m, ND_REPORT_RETRY_3320, ND_REPORT_RETRY_2015);
    if (!power_state_on(sg)) {
        nd_mb_save_active_report_state(sg);
    }
}

static __attribute__((noinline)) int report_list_io(
    stategrid_context_t *sg, uint16_t channel, uint8_t *buffer,
    uint16_t length, uint8_t write)
{
    void *res = sg_res(sg);
    if ((res == NULL) || (channel >= 4u)) {
        return -1;
    }
    uint16_t id = (uint16_t)(Report3320_OADList1 + channel);
    int rc = write ? sg_param_write(res, id, buffer, length)
                   : sg_param_read(res, id, buffer, length);
    return (rc < 0) ? -1 : 0;
}

static __attribute__((noinline)) int report_channel_enabled_sg(
    stategrid_context_t *sg, uint16_t channel)
{
    uint8_t buf[13];
    void *res = sg_res(sg);
    if ((res == NULL) || (sg_param_read(res, Report_channel, buf, sizeof(buf)) < 0)) {
        return 0;
    }
    return nd_report_channel_enabled(channel, buf, sizeof(buf));
}

static int follow_report_enabled_sg(stategrid_context_t *sg)
{
    return report_param_u8(sg, FollowReport_en, 0u) == 1u;
}

static __attribute__((noinline)) int follow_latest_sg(
    stategrid_context_t *sg, const nd_dl698_report_list_t *list, uint32_t *oad)
{
    if (list == NULL) {
        return 0;
    }
    for (uint8_t i = 0; i < list->count; i++) {
        if (read_event_report_flag_mode(sg, list->oad[i], 1)
            == ND_REPORT_MODE_FOLLOW) {
            *oad = list->oad[i];
            return 1;
        }
    }
    return 0;
}

static __attribute__((noinline)) uint32_t follow_2015_mask_sg(
    stategrid_context_t *sg, uint16_t channel)
{
    if (read_event_report_flag_mode(sg, ND_REPORT_2015_OAD, 1)
        != ND_REPORT_MODE_FOLLOW) {
        return 0;
    }
    return nd_mbase_report_2015state(sg_mb(sg))[channel];
}

static __attribute__((noinline)) int list_read(
    stategrid_context_t *sg, uint16_t channel, uint8_t *buffer,
    nd_dl698_report_list_t *list)
{
    if (report_list_io(sg, channel, buffer, ND_STG_REPORT_LIST_BYTES, 0u) != 0) {
        return -1;
    }
    return nd698_report_list_parse(
        list, (nd_span_t){ buffer, ND_STG_REPORT_LIST_BYTES });
}

static __attribute__((noinline)) int list_write_buf(
    stategrid_context_t *sg, uint16_t channel, uint8_t *buffer,
    const nd_dl698_report_list_t *list)
{
    uint16_t length = nd698_report_list_encode(
        list, (nd_mut_span_t){ buffer, ND_STG_REPORT_LIST_BYTES, 0 });
    if (length == 0u) {
        return -1;
    }
    return report_list_io(sg, channel, buffer, length, 1u);
}

static __attribute__((noinline)) void report_event_out(
    stategrid_context_t *sg, const nd_dl698_report_list_t *list)
{
    if (sg->dl698_report_ctx->piid_pending != 0u) {
        sg->dl698_report_ctx->piid_pending = 0u;
        nd_mbase_report_piid(sg_mb(sg))++;
    }
    void *plat = sg_plat(sg);
    if (plat == NULL) {
        return;
    }
    bool active = false;
    if (follow_report_enabled_sg(sg)
        && report_channel_enabled_sg(sg, ND_DL698_REPORT_CHANNEL_PLC)) {
        uint32_t latest = 0;
        (void)follow_latest_sg(sg, list, &latest);
        active = (latest != 0u)
                 || (follow_2015_mask_sg(sg, ND_DL698_REPORT_CHANNEL_PLC) != 0u);
    }
    nd_platform_event_output_set(plat, active);
}

#ifdef __arm__
static __attribute__((noinline)) void event_out_sg_arm(void);
#define event_out_sg(sg) ((void)(sg), event_out_sg_arm())
static __attribute__((noinline)) void event_out_sg_arm(void)
{
    stategrid_context_t *sg = stategrid_arm_ctx();
#else
static __attribute__((noinline)) void event_out_sg(stategrid_context_t *sg)
{
#endif
    nd_dl698_report_list_t *list = &sg->work.work.report.list;
    const nd_dl698_report_list_t *list_ptr =
        (list_read(sg, ND_DL698_REPORT_CHANNEL_PLC, sg->work.work.report.wire,
                   list)
         == 0)
            ? list
            : NULL;
    report_event_out(sg, list_ptr);
}

static __attribute__((noinline)) void report_state_update_sg(
    stategrid_context_t *sg, uint32_t mask)
{
    struct mbase_control_block_t *m = sg_mb(sg);
    if ((nd_mbase_report_2015mode(m) & mask) != 0u) {
        for (uint8_t i = 0; i < 4u; i++) {
            nd_mbase_report_2015state(m)[i] |= mask;
        }
        if (read_event_report_flag_mode(sg, ND_REPORT_2015_OAD, 1)
            == ND_REPORT_MODE_ACTIVE) {
            active_report_normal_CMD_set(sg, ND_DL698_REPORT_CHANNEL_PLC, 0);
        }
    }
}

static int report_confirm_2015_sg(stategrid_context_t *sg)
{
    struct mbase_control_block_t *m = sg_mb(sg);
    if (nd_mbase_report_2015state(m)[ND_DL698_REPORT_CHANNEL_PLC] == 0u) {
        return 0;
    }
    nd_mbase_report_2015state(m)[ND_DL698_REPORT_CHANNEL_PLC] = 0u;
    nd_mbase_active_report_CMDtype(m) &= (uint16_t)~ND_REPORT_CMD_2015;
    nd_mbase_active_report_retry_cnt(m)[ND_REPORT_RETRY_2015] = 0u;
    (void)report_stat_reset_from_698(sg, 0xFFFFFFFFu);
    sg->dl698_report_ctx->piid_pending = 1u;
    return 1;
}

static void report_confirm_done_sg(stategrid_context_t *sg, uint16_t channel,
                                   uint32_t oad)
{
    int is_3011 = ((uint16_t)(oad >> 16) == 0x3011u);
    (void)report_stat_reset_from_3320_698(sg, oad);
    if ((channel == ND_DL698_REPORT_CHANNEL_PLC) && is_3011) {
        struct mbase_control_block_t *m = sg_mb(sg);
        nd_mbase_active_report_CMDtype(m) &= (uint16_t)~ND_REPORT_CMD_3011_END;
        nd_mbase_active_report_retry_cnt(m)[ND_REPORT_RETRY_3011_END] = 0;
    }
    if (is_3011) {
        sg->dl698_report_ctx->piid_pending = 1u;
    }
}

static int report_list_add_sg(stategrid_context_t *sg, uint16_t channel,
                              uint32_t oad, nd_dl698_report_list_t *list)
{
    uint32_t masked_oad = oad & 0xffff1fffu;
    uint8_t scheme = (uint8_t)(0x07u & (uint8_t)(oad >> 13));
    if (!nd_report_flag_matches(read_event_report_flag_mode(sg, oad, 0), scheme)) {
        return 0;
    }
    if (((uint16_t)(oad >> 16) == 0x3013u) && (nd_mbase_key_state(sg_mb(sg)) != 0u)) {
        return 0;
    }
    if (nd_report_list_find(list, masked_oad) >= 0) {
        return 0;
    }
    nd_report_list_insert_front(list, masked_oad);
    if ((read_event_report_flag_mode(sg, masked_oad, 1) == ND_REPORT_MODE_ACTIVE)
        && (masked_oad != ND_REPORT_3011_OAD)) {
        active_report_normal_CMD_set(sg, (uint8_t)channel, 1);
    }
    return 1;
}

static int report_list_remove_sg(uint32_t oad, uint8_t variants,
                                 nd_dl698_report_list_t *list)
{
    uint32_t masked_oad = oad & 0xffff1fffu;
    if (variants == 0u) {
        variants = 1u;
    }
    uint8_t changed = 0;
    for (uint8_t k = 0; k < variants; k++) {
        if (nd_report_list_remove(list, nd_report_3320_variant(masked_oad, k))) {
            changed = 1;
        }
    }
    return changed;
}

static int report_list_active_confirm_sg(stategrid_context_t *sg,
                                         nd_dl698_report_list_t *list)
{
    uint8_t i = 0;
    uint8_t removed = 0;
    while (i < list->count) {
        if ((list->oad[i] != ND_REPORT_3011_OAD)
            && (read_event_report_flag_mode(sg, list->oad[i], 1)
                == ND_REPORT_MODE_ACTIVE)) {
            (void)report_stat_reset_from_3320_698(sg, list->oad[i]);
            (void)nd_report_list_remove_at(list, i);
            removed = 1;
        } else {
            i++;
        }
    }
    if (removed != 0u) {
        sg->dl698_report_ctx->piid_pending = 1u;
    }
    return removed;
}

static void report_poll_state(stategrid_context_t *sg, uint32_t mask, int active)
{
    struct mbase_control_block_t *m = sg_mb(sg);
    uint32_t old = nd_mbase_report_2015state_cache(m);
    uint32_t cur = active ? (old | mask) : (old & ~mask);
    nd_mbase_report_2015state_cache(m) = cur;
    if (active && (old != cur)) {
        report_645state_judge(sg, mask);
        report_state_update_sg(sg, mask);
    }
}

static __attribute__((noinline)) void report_poll_sg(stategrid_context_t *sg)
{
    struct mbase_control_block_t *m = sg_mb(sg);
    uint16_t battery = nd_mbase_voltage_battery(m);
    int bat = -1;
    if (battery < 300u) {
        if (sg->fr698_report.rtc_cnt > 2u) {
            bat = 1;
        } else {
            sg->fr698_report.rtc_cnt++;
        }
    } else if (battery > 305u) {
        sg->fr698_report.rtc_cnt = 0u;
        bat = 0;
    }
    if (bat >= 0) {
        report_poll_state(sg, RPT_2015_RTC_BATTERY_LOW, bat);
    }
    int esam = nd_wire_status_to_semantic(nd_mbase_esam_chip_abnormal(m))
               == ND_STATUS_SET;
    report_poll_state(sg, RPT_2015_ESAM_ERR, esam);
    void *plat = sg_plat(sg);
    int memerr = nd_platform_device_error(plat);
    report_poll_state(sg, RPT_2015_MEMORIZER_ERR, memerr);
    if (memerr) {
        nd_platform_device_error_reported(plat);
    }
}

/* -------------------------------------------------------------------------
 * Direct active report next / prepare / commit (zero intermediate structs)
 * ------------------------------------------------------------------------- */

static __attribute__((noinline)) uint8_t sg_report_next_kind(
    stategrid_context_t *sg, uint8_t skip_3011_start)
{
    struct mbase_control_block_t *m = sg_mb(sg);
    uint16_t cmdtype = nd_mbase_active_report_CMDtype(m);
    uint8_t *dly = nd_mbase_active_report_retry_dly(m);
    uint8_t *cnt = nd_mbase_active_report_retry_cnt(m);

    if (skip_3011_start) {
        cmdtype &= (uint16_t)~ND_REPORT_CMD_3011_START;
    }
    if (!power_state_on(sg)) {
        if ((sg->reset_flag != ND_REPORT_RESET_FLAG)
            && ((uint8_t)((uint8_t)sg->ac_power_off_sec_cnt - 1u) < 3u)
            && (nd_mbase_power_on_sec_accum(m)
                >= nd_mbase_active_report_sec_limit(m))
            && (cnt[ND_REPORT_RETRY_3011_START] < ND_REPORT_RETRY_LIMIT)) {
            return ND_DL698_REPORT_3011_START;
        }
        return ND_DL698_REPORT_NONE;
    }
    if (nd_mbase_poweron_active_report_dly(m) < 5u) {
        return ND_DL698_REPORT_NONE;
    }
    if ((cmdtype & ND_REPORT_CMD_3011_END) != 0u) {
        if (cnt[ND_REPORT_RETRY_3011_END] < ND_REPORT_RETRY_LIMIT) {
            return (dly[ND_REPORT_RETRY_3011_END] == 0u)
                       ? ND_DL698_REPORT_3011_END
                       : ND_DL698_REPORT_NONE;
        }
    } else if ((cmdtype & ND_REPORT_CMD_3011_START) != 0u) {
        return ND_DL698_REPORT_3011_START;
    }
    if ((dly[ND_REPORT_RETRY_3011_END] == 0u)
        && ((cmdtype & (ND_REPORT_CMD_3320 | ND_REPORT_CMD_2015)) != 0u)) {
        return ND_DL698_REPORT_NORMAL;
    }
    return ND_DL698_REPORT_NONE;
}

static __attribute__((noinline)) int sg_normal_prepare_one(
    struct mbase_control_block_t *m, uint8_t get_data, uint8_t item, int has,
    uint8_t *include)
{
    uint16_t bit = (uint16_t)(1u << item);
    uint8_t *cnt = nd_mbase_active_report_retry_cnt(m);
    *include = 0;
    if (((nd_mbase_active_report_CMDtype(m) & bit) == 0u)
        || (nd_mbase_active_report_retry_dly(m)[ND_REPORT_RETRY_3320] != 0u)
        || (cnt[item] >= ND_REPORT_RETRY_LIMIT)) {
        return 0;
    }
    if (!has) {
        if (get_data) {
            nd_mbase_active_report_CMDtype(m) &= (uint16_t)~bit;
        }
        return 0;
    }
    *include = 1;
    if (!get_data) {
        return 0;
    }
    cnt[item]++;
    return cnt[item] == ND_REPORT_RETRY_LIMIT;
}

static __attribute__((noinline)) int sg_report_prepare_source(
    stategrid_context_t *sg, uint8_t kind, uint8_t get_data,
    const nd_dl698_report_list_t *list, nd_dl698_report_source_t *src)
{
    if ((report_param_u8(sg, ActiveReport_en, 0u) == 0u)
        || !report_channel_enabled_sg(sg, ND_DL698_REPORT_CHANNEL_PLC)) {
        return 0;
    }
    if ((kind == ND_DL698_REPORT_3011_START)
        || (kind == ND_DL698_REPORT_3011_END)) {
        uint8_t event_type = (uint8_t)(kind == ND_DL698_REPORT_3011_END);
        if (event_type && (nd_report_list_find(list, ND_REPORT_3011_OAD) < 0)) {
            return 0;
        }
        uint8_t rptflag = read_event_report_flag_mode(sg, ND_REPORT_3011_OAD, 0);
        uint8_t rptmode = read_event_report_flag_mode(sg, ND_REPORT_3011_OAD, 1);
        if (!nd_report_3011_active_allowed(event_type, rptflag, rptmode, 1)
            || (src->rcsd == NULL)
            || (src->rcsd_capacity < (ND_DL698_REPORT_MAX_RCSD + 1u))) {
            return 0;
        }
        src->rcsd[0] = 0;
        if ((get_capture_list(sg, ND_REPORT_3011_OAD, src->rcsd, 3) < 0)
            || (src->rcsd[0] > ND_DL698_REPORT_MAX_RCSD)) {
            return 0;
        }
        src->rcsd_n = (uint8_t)src->rcsd[0];
        return 1;
    }
    if ((src->items == NULL)
        || (src->items_capacity < ND_DL698_REPORT_LIST_MAX)) {
        return 0;
    }
    struct mbase_control_block_t *m = sg_mb(sg);
    uint16_t cmdtype = nd_mbase_active_report_CMDtype(m);
    int has_3320 = 0;
    int has_2015 = 0;
    if ((cmdtype & ND_REPORT_CMD_3320) != 0u) {
        uint8_t n = 0;
        if (list != NULL) {
            for (uint8_t i = 0;
                 (i < list->count) && (n < src->items_capacity); i++) {
                uint32_t oad = list->oad[i];
                if ((oad == ND_REPORT_3011_OAD)
                    || (read_event_report_flag_mode(sg, oad, 1)
                        == ND_REPORT_MODE_FOLLOW)) {
                    continue;
                }
                src->items[n++] = oad;
            }
        }
        src->item_count = n;
        has_3320 = (n != 0u);
    }
    if ((cmdtype & ND_REPORT_CMD_2015) != 0u) {
        if (read_event_report_flag_mode(sg, ND_REPORT_2015_OAD, 1)
            == ND_REPORT_MODE_ACTIVE) {
            src->mask_2015 =
                nd_mbase_report_2015state(m)[ND_DL698_REPORT_CHANNEL_PLC];
        }
        has_2015 = (src->mask_2015 != 0u);
    }
    int need = sg_normal_prepare_one(m, get_data, ND_REPORT_RETRY_3320,
                                     has_3320, &src->include_3320);
    need |= sg_normal_prepare_one(m, get_data, ND_REPORT_RETRY_2015,
                                  has_2015, &src->include_2015);
    if (need) {
        nd_mbase_report_piid(m)++;
    }
    return (src->include_3320 != 0u) || (src->include_2015 != 0u);
}

static __attribute__((noinline)) void sg_report_commit(
    stategrid_context_t *sg, uint8_t kind, uint8_t get_data, int delivered)
{
    if (!get_data) {
        return;
    }
    struct mbase_control_block_t *m = sg_mb(sg);
    uint8_t *dly = nd_mbase_active_report_retry_dly(m);
    uint8_t *cnt = nd_mbase_active_report_retry_cnt(m);

    if ((kind == ND_DL698_REPORT_3011_START) && !power_state_on(sg)) {
        if (delivered) {
            cnt[ND_REPORT_RETRY_3011_START]++;
            report_port_open(sg);
            sg->fr698_report.report_flag = 0xa55au;
        }
    } else if ((kind == ND_DL698_REPORT_3011_START)
               || (kind == ND_DL698_REPORT_3011_END)) {
        uint8_t event_type = (uint8_t)(kind == ND_DL698_REPORT_3011_END);
        uint8_t item = event_type ? ND_REPORT_RETRY_3011_END
                                  : ND_REPORT_RETRY_3011_START;
        if (!delivered) {
            nd_mbase_active_report_CMDtype(m) &= (uint16_t)~(1u << item);
        } else {
            if (event_type) {
                dly[item] = ND_REPORT_RETRY_DELAY_SEC;
            }
            cnt[item]++;
            if (cnt[item] == ND_REPORT_RETRY_LIMIT) {
                nd_mbase_report_piid(m)++;
                if (!event_type) {
                    nd_mbase_active_report_CMDtype(m) &=
                        (uint16_t)~ND_REPORT_CMD_3011_START;
                }
            }
        }
    } else if ((kind == ND_DL698_REPORT_NORMAL) && delivered) {
        dly[ND_REPORT_RETRY_3320] = ND_REPORT_RETRY_DELAY_SEC;
        dly[ND_REPORT_RETRY_2015] = ND_REPORT_RETRY_DELAY_SEC;
    }
}

#ifndef __arm__
/* Host vtable port adapter (dead on ARM where direct hooks are linked). */
static int report_storage(void *ctxp, nd_dl698_report_storage_action_t action,
                          uint16_t channel, uint8_t *buffer, uint16_t length)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if (ctx == NULL) {
        return -1;
    }
    return report_list_io((stategrid_context_t *)ctx->instance, channel,
                          buffer, length,
                          (uint8_t)(action != ND_DL698_REPORT_STORAGE_READ));
}

static int report_poll(void *ctxp)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if ((ctx == NULL) || (ctx->instance == NULL)) {
        return 0;
    }
    report_poll_sg((stategrid_context_t *)ctx->instance);
    return 0;
}

static int report_next(void *ctxp, const nd_dl698_report_query_t *query,
                       nd_dl698_report_job_t *job)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if ((ctx == NULL) || (query == NULL) || (job == NULL)) {
        return -1;
    }
    uint8_t kind = sg_report_next_kind((stategrid_context_t *)ctx->instance,
                                       query->skip_3011_start);
    if (kind == ND_DL698_REPORT_NONE) {
        return 0;
    }
    job->kind = (nd_dl698_report_kind_t)kind;
    job->oad = (kind <= ND_DL698_REPORT_3011_END) ? ND_REPORT_3011_OAD : 0u;
    job->record_index = 0;
    return 1;
}

static int report_source(void *ctxp, const nd_dl698_report_job_t *job,
                         const nd_dl698_report_query_t *query,
                         const nd_dl698_report_list_t *list,
                         nd_dl698_report_source_t *src)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if ((ctx == NULL) || (job == NULL) || (query == NULL) || (src == NULL)) {
        return 0;
    }
    src->include_3320 = 0;
    src->include_2015 = 0;
    src->item_count = 0;
    src->rcsd_n = 0;
    src->mask_2015 = 0;
    return sg_report_prepare_source((stategrid_context_t *)ctx->instance,
                                    (uint8_t)job->kind, query->get_data,
                                    list, src);
}

static int report_commit(void *ctxp, const nd_dl698_report_job_t *job,
                         const nd_dl698_report_query_t *query, int delivered)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if ((ctx == NULL) || (job == NULL) || (query == NULL)) {
        return 0;
    }
    sg_report_commit((stategrid_context_t *)ctx->instance, (uint8_t)job->kind,
                     query->get_data, delivered);
    return 0;
}

static int report_follow(void *ctxp, nd_dl698_report_follow_action_t action,
                         uint16_t channel,
                         const nd_dl698_report_list_t *list,
                         nd_dl698_report_value_t *value)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if (ctx == NULL) {
        return 0;
    }
    stategrid_context_t *sg = ctx->instance;
    if (action == ND_DL698_REPORT_FOLLOW_ENABLED) {
        return follow_report_enabled_sg(sg);
    }
    if (action == ND_DL698_REPORT_CHANNEL_ENABLED) {
        return report_channel_enabled_sg(sg, channel);
    }
    if (value == NULL) {
        return 0;
    }
    if (action == ND_DL698_REPORT_LATEST_OAD) {
        return follow_latest_sg(sg, list, &value->oad);
    }
    if (action == ND_DL698_REPORT_MASK_2015) {
        value->mask = follow_2015_mask_sg(sg, channel);
        return 1;
    }
    return 0;
}

static int report_list(void *ctxp, nd_dl698_report_list_action_t action,
                       uint16_t channel, uint32_t oad,
                       uint8_t remove_variants,
                       nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    stategrid_context_t *sg = ctx->instance;
    switch (action) {
    case ND_DL698_REPORT_LIST_ADD:
        return report_list_add_sg(sg, channel, oad, list);
    case ND_DL698_REPORT_LIST_REMOVE:
        return report_list_remove_sg(oad, remove_variants, list);
    case ND_DL698_REPORT_LIST_ACTIVE_CONFIRM:
        return report_list_active_confirm_sg(sg, list);
    case ND_DL698_REPORT_LIST_CONFIRM_DONE:
        report_confirm_done_sg(sg, channel, oad);
        return 1;
    default:
        return 0;
    }
}

static int report_state(void *ctxp, nd_dl698_report_state_action_t action,
                        uint32_t mask, const nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    stategrid_context_t *sg = ctx->instance;
    if (action == ND_DL698_REPORT_STATE_UPDATE_2015) {
        report_state_update_sg(sg, mask);
        return 1;
    }
    if (action == ND_DL698_REPORT_STATE_CONFIRM_2015) {
        return report_confirm_2015_sg(sg);
    }
    if (action == ND_DL698_REPORT_STATE_EVENT_OUT) {
        report_event_out(sg, list);
    }
    return 0;
}

static const nd_dl698_report_port_t report_port = {
    .next = report_next,
    .source = report_source,
    .commit = report_commit,
    .poll = report_poll,
    .state = report_state,
    .list = report_list,
    .follow = report_follow,
    .storage = report_storage,
};
#endif

const nd_dl698_report_port_t *dl698_report_port(void)
{
#ifdef __arm__
    return NULL;
#else
    return &report_port;
#endif
}

/* -------------------------------------------------------------------------
 * Target-side 698 report adapters (dl698_report_adapter.h)
 * ------------------------------------------------------------------------- */

void stategrid_event_out_check(void *instance)
{
    if (sg_ready(instance)) {
        event_out_sg((stategrid_context_t *)instance);
    }
}

void event_out_check(void *instance)
{
    stategrid_event_out_check(instance);
}

/* add_or_del: 1 add, 0 remove one variant, 0xFF remove four variants. */
static __attribute__((noinline)) int list_update_sg(
    stategrid_context_t *sg, uint8_t channel, uint8_t add_or_del, uint32_t oad)
{
    nd_dl698_report_list_t *list = &sg->work.work.report.list;
    if (list_read(sg, channel, sg->work.work.report.wire, list) != 0) {
        return 0;
    }
    int changed = (add_or_del == 1u)
                      ? report_list_add_sg(sg, channel, oad, list)
                      : report_list_remove_sg(
                            oad, (add_or_del == 0xFFu) ? 4u : 1u, list);
    if (!changed) {
        return 1;
    }
    return list_write_buf(sg, channel, sg->work.work.report.wire, list) == 0;
}

void stategrid_report_3320_list_add(void *instance, uint32_t oad)
{
    if (!sg_ready(instance)) {
        return;
    }
    stategrid_context_t *sg = instance;
    for (uint8_t i = 0; i < 4u; i++) {
        (void)list_update_sg(sg, i, 1u, oad);
    }
    event_out_sg(sg);
}

static __attribute__((noinline)) uint8_t list_confirmed_sg(
    stategrid_context_t *sg, uint8_t channel, uint32_t oad,
    uint8_t confirm_sub_event)
{
    if (!list_update_sg(sg, channel, (confirm_sub_event == 0xFFu) ? 0xFFu : 0u,
                        oad)) {
        return 0;
    }
    report_confirm_done_sg(sg, channel, oad);
    event_out_sg(sg);
    return 1;
}

uint8_t stategrid_report_3320_list_confirmed(void *instance, uint8_t channel,
                                             uint32_t oad,
                                             uint8_t confirm_sub_event)
{
    return sg_ready(instance)
               ? list_confirmed_sg((stategrid_context_t *)instance, channel,
                                   oad, confirm_sub_event)
               : 0u;
}

uint8_t stategrid_report_3320_list_confirmed_all_channel(void *instance,
                                                         uint32_t oad)
{
    if (!sg_ready(instance)) {
        return 0;
    }
    stategrid_context_t *sg = instance;
    uint32_t base = oad & 0xffff0000u;
    int is24 = (get_event_oad_class(base) == 24u);
    uint32_t target = base + (is24 ? 0x00000600u : 0x00000200u);
    uint8_t sub = is24 ? 0xFFu : 0u;
    for (uint8_t i = 0; i < 4u; i++) {
        (void)list_confirmed_sg(sg, i, target, sub);
    }
    return 1;
}

void stategrid_report_2015_state_judge(void *instance)
{
    if (sg_ready(instance)) {
        stategrid_context_t *sg = instance;
        report_poll_sg(sg);
        event_out_sg(sg);
    }
}

uint8_t stategrid_report_2015_state_update(void *instance, uint32_t mask)
{
    if (!sg_ready(instance)) {
        return 0;
    }
    stategrid_context_t *sg = instance;
    report_state_update_sg(sg, mask);
    event_out_sg(sg);
    return 1;
}

void stategrid_report_2015_state_clear(void *instance)
{
    if (!sg_ready(instance)) {
        return;
    }
    stategrid_context_t *sg = instance;
    uint8_t empty[1] = { 0 };
    struct mbase_control_block_t *m = sg_mb(sg);
    for (uint8_t i = 0; i < 4u; i++) {
        nd_mbase_report_2015state(m)[i] = 0u;
        (void)report_list_io(sg, i, empty, sizeof(empty), 1u);
    }
    nd_mb_save_report_2015_state(sg);
    nd_mbase_report_2015state_cache(m) = 0u;
    event_out_sg(sg);
}

/* -------------------------------------------------------------------------
 * 645 report status/mode synchronization (fr_645_report.h)
 * ------------------------------------------------------------------------- */

typedef struct {
    uint8_t key;
    uint8_t mode;
} sg_report_map_entry_t;

static const sg_report_map_entry_t report_map[] = {
    { 0x2Bu, 0u },
    { 30u,   1u | REPORT_TYPE_2015 },
    { 28u,   3u | REPORT_TYPE_2015 },
    { 26u,   5u | REPORT_TYPE_2015 },
    { 23u,   8u | REPORT_TYPE_2015 },
    { 0x2Eu, 7u },
    { 22u,   9u | REPORT_TYPE_2015 },
    { 0x1Bu, 10u },
    { 0x1Cu, 11u },
    { 0x2Au, 12u },
    { 0x2Cu, 13u },
    { 17u,   14u | REPORT_TYPE_2015 },
    { 16u,   15u | REPORT_TYPE_2015 },
    { 0x05u, 20u },
    { 0x11u, 37u },
    { 0xFFu, 48u },
    { 0x13u, 49u },
    { 0x14u, 50u },
    { 0x15u, 51u },
    { 0x16u, 52u },
    { 0x17u, 53u },
    { 0x18u, 54u },
    { 0x19u, 55u },
    { 0x21u, 56u },
    { 0x22u, 57u },
    { 0x23u, 58u },
    { 0x1Au, 60u },
    { 0x24u, 61u },
    { 0x25u, 62u },
    { 0x26u, 63u },
};

#define REPORT_MAP_NUM (sizeof(report_map) / sizeof(report_map[0]))

static __attribute__((noinline)) uint8_t report_state_of(uint8_t mode)
{
    if ((mode & REPORT_TYPE_2015) != 0u) {
        return (uint8_t)(mode & 0x7Fu);
    }
    return (mode >= 37u) ? (uint8_t)(mode + 32u) : mode;
}

static __attribute__((noinline)) uint32_t report_map_oad_of(
    const sg_report_map_entry_t *e)
{
    uint8_t k = e->key;
    if ((e->mode & REPORT_TYPE_2015) != 0u) {
        return 1u << k;
    }
    if (k == 0xFFu) {
        return 0xFF310000u;
    }
    uint32_t oad = 0x30000200u | ((uint32_t)k << 16);
    return (k == 0x05u) ? (oad | 0x0500u) : oad;
}

/* by: 0 = exact OAD/mask, 1 = 16-bit OI, 2 = 645 state index. */
static __attribute__((noinline)) int report_map_find(uint32_t key, uint8_t by)
{
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        const sg_report_map_entry_t *e = &report_map[i];
        if (by == 2u) {
            if (report_state_of(e->mode) == (uint8_t)key) {
                return (int)i;
            }
        } else {
            uint32_t oad = report_map_oad_of(e);
            if ((by == 0u) ? (oad == key) : ((oad >> 16) == (key >> 16))) {
                return (int)i;
            }
        }
    }
    return -1;
}

static __attribute__((noinline)) int stat_645_io(stategrid_context_t *sg,
                                                 uint8_t write)
{
    void *port = sg_res(sg);
    uint8_t *stat = nd_mbase_report_stat_645(sg_mb(sg));
    if (write) {
        return sg_param_write(port, report_stat_645_E, stat, 108);
    }
    int ret = sg_param_read(port, report_stat_645_E, stat, 108);
    if (ret < 0) {
        memset(stat, 0, 108);
    }
    return ret;
}

int report_645stat_save(void *instance)
{
    return stat_645_io((stategrid_context_t *)instance, 1u);
}

int report_645stat_recover(void *instance)
{
    return stat_645_io((stategrid_context_t *)instance, 0u);
}

int report_645stat_clear(void *instance)
{
    stategrid_context_t *sg = instance;
    memset(nd_mbase_report_stat_645(sg_mb(sg)), 0, 108);
    (void)stat_645_io(sg, 1u);
    return 0;
}

static __attribute__((noinline)) void mode645_update(
    stategrid_context_t *sg, uint8_t for_2015, uint32_t key, uint8_t value)
{
    struct mbase_control_block_t *m = sg_mb(sg);
    uint32_t mask = nd_mbase_report_2015mode(m);
    uint16_t oi = get_OAD_OI(key);
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        uint8_t mode = report_map[i].mode;
        uint32_t oad = report_map_oad_of(&report_map[i]);
        if ((mode & REPORT_TYPE_2015) != 0u) {
            if (for_2015 != 0u) {
                bitmap_set_bit(nd_mbase_report_mode_645(m),
                               (uint8_t)(mode & 0x7Fu),
                               (uint8_t)((mask & oad) != 0u));
            }
        } else if ((for_2015 == 0u) && (get_OAD_OI(oad) == oi)) {
            bitmap_set_bit(nd_mbase_report_mode_645(m),
                           (uint8_t)(mode & 0x7Fu), value);
        }
    }
    sg_ee_region_io(sg_res(sg), SG_EE_STATIC,
                    (uint16_t)nd_mbase_offset_report_mode_645(),
                    (uint8_t *)nd_mbase_report_mode_645(m), 8, 1);
    stategrid_event_out_check(sg);
}

void report_mode_set_from_645(void *instance, uint8_t *report_mode)
{
    stategrid_context_t *sg = instance;
    struct mbase_control_block_t *m = sg_mb(sg);
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        uint8_t mode = report_map[i].mode;
        uint8_t value = bitmap_get_bit(report_mode, (uint8_t)(mode & 0x7Fu));
        uint32_t oad = report_map_oad_of(&report_map[i]);
        if ((mode & REPORT_TYPE_2015) != 0u) {
            if (value != 0u) {
                nd_mbase_report_2015mode(m) |= oad;
            } else {
                nd_mbase_report_2015mode(m) &= ~oad;
            }
        } else {
            if ((oad == ND_REPORT_3011_OAD) && (value != 0u)) {
                value = 2u;
            }
            (void)set_event_report_flag_mode(sg, oad, value, 0);
        }
    }
    sg_ee_region_io(sg_res(sg), SG_EE_STATIC,
                    (uint16_t)nd_mbase_offset_report_2015mode(),
                    (uint8_t *)&nd_mbase_report_2015mode(m), 4, 1);
    stategrid_event_out_check(sg);
}

void report_2015mode_set_from_698(void *instance)
{
    mode645_update((stategrid_context_t *)instance, 1u, 0u, 0u);
}

void report_3320flag_set_from_698(void *instance, uint32_t oad, uint8_t value)
{
    if (value == 2u) {
        return;
    }
    mode645_update((stategrid_context_t *)instance, 0u, oad, value);
}

static __attribute__((noinline)) void stat_clear_entry(
    uint8_t *stat, uint8_t *cache, uint8_t state_cnt645)
{
    stat[12u + state_cnt645] = 0u;
    bitmap_set_bit(stat, state_cnt645, 0u);
    bitmap_set_bit(cache, state_cnt645, 0u);
}

static __attribute__((noinline)) void stat_commit(
    stategrid_context_t *sg, struct mbase_control_block_t *m)
{
    (void)stat_645_io(sg, 1u);
    nd_mbase_report_stat_already_read645(m) = 0u;
    stategrid_event_out_check(sg);
}

void report_645state_judge(void *instance, uint32_t OAD_State698)
{
    stategrid_context_t *sg = instance;
    struct mbase_control_block_t *m = sg_mb(sg);
    uint8_t *stat = nd_mbase_report_stat_645(m);
    if (OAD_State698 == ND_REPORT_3011_OAD) {
        uint8_t rptflag = read_event_report_flag_mode(sg, OAD_State698, 0);
        uint8_t rptmode = read_event_report_flag_mode(sg, OAD_State698, 1);
        if ((rptmode == 0u) && (rptflag != 0u)
            && (nd_mbase_power_on_sec_accum(m)
                < nd_mbase_active_report_sec_limit(m))) {
            return;
        }
    }
    int idx = report_map_find(OAD_State698, 0u);
    if (idx < 0) {
        return;
    }
    uint8_t mode = report_map[idx].mode;
    uint8_t state_cnt645 = report_state_of(mode);
    uint8_t mode_on =
        bitmap_get_bit(nd_mbase_report_mode_645(m), (uint8_t)(mode & 0x7Fu));
    uint8_t set_bit = state_cnt645;
    uint8_t set_val = 0u;
    uint8_t do_set = 0u;
    uint8_t save = 1u;

    if (state_cnt645 == 81u) {
        memset(stat, 0, 108);
        if (mode_on && (nd_mbase_key_state(m) == 0u)) {
            set_val = 1u;
            do_set = 1u;
        }
    } else if (state_cnt645 == 83u) {
        if (nd_mbase_flag_event_clear(m) == 0u) {
            if (!mode_on) {
                return;
            }
        } else {
            nd_mbase_flag_event_clear(m) = 0u;
            uint8_t tmp = stat[12u + 83u];
            uint8_t keep = bitmap_get_bit(stat, 81u);
            memset(stat, 0, 108);
            if (mode_on) {
                set_val = (uint8_t)(tmp + (tmp != 0xFFu));
                do_set = 1u;
            } else if (keep != 0u) {
                set_bit = 81u;
                set_val = 1u;
                do_set = 1u;
            }
        }
    } else {
        save = mode_on;
        if (mode_on) {
            uint8_t cur = stat[12u + state_cnt645];
            set_val = (((mode & REPORT_TYPE_2015) != 0u)
                       && (state_cnt645 < 14u))
                          ? 0xFFu
                          : (uint8_t)(cur + (cur != 0xFFu));
            do_set = 1u;
        }
    }
    if (do_set != 0u) {
        stat[12u + set_bit] = set_val;
        bitmap_set_bit(stat, set_bit, 1u);
    }
    if (save != 0u) {
        (void)stat_645_io(sg, 1u);
    }
    stategrid_event_out_check(sg);
}

uint8_t report_stat_reset_from_3320_698(void *instance, uint32_t OAD_State698)
{
    int idx = report_map_find(OAD_State698, 1u);
    if (idx < 0) {
        return false;
    }
    uint8_t state = report_state_of(report_map[idx].mode);
    if ((state & (uint8_t)~1u) == 14u) {
        return false;
    }
    stategrid_context_t *sg = instance;
    struct mbase_control_block_t *m = sg_mb(sg);
    stat_clear_entry(nd_mbase_report_stat_645(m),
                     nd_mbase_report_stat_read_cache645(m), state);
    stat_commit(sg, m);
    return true;
}

uint8_t report_645stat_reset_from_645(void *instance, uint8_t state_cnt645)
{
    int idx = report_map_find(state_cnt645, 2u);
    if (idx < 0) {
        return false;
    }
    stategrid_context_t *sg = instance;
    uint8_t mode = report_map[idx].mode;
    uint32_t oad = report_map_oad_of(&report_map[idx]);
    if ((mode & REPORT_TYPE_2015) != 0u) {
        struct mbase_control_block_t *m = sg_mb(sg);
        uint32_t clear = ~oad;
        for (uint8_t i = 0; i < 4u; i++) {
            nd_mbase_report_2015state(m)[i] &= clear;
        }
        return true;
    }
    if (oad == 0xFF310000u) {
        return false;
    }
    uint8_t value = false;
    for (uint8_t i = 0; i < 4u; i++) {
        value = stategrid_report_3320_list_confirmed(sg, i, oad, 0);
    }
    return value;
}

uint8_t report_stat_reset_from_698(void *instance, uint32_t State2015_698)
{
    stategrid_context_t *sg = instance;
    struct mbase_control_block_t *m = sg_mb(sg);
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        uint8_t mode = report_map[i].mode;
        if (((mode & REPORT_TYPE_2015) != 0u)
            && ((State2015_698 & report_map_oad_of(&report_map[i])) != 0u)) {
            stat_clear_entry(stat, cache, report_state_of(mode));
        }
    }
    stat_commit(sg, m);
    return true;
}

void report_645state_reset_sec_judge(void *instance)
{
    stategrid_context_t *sg = instance;
    struct mbase_control_block_t *m = sg_mb(sg);
    uint16_t cnt = nd_mbase_report_reset_sec_cnt_645(m);
    if (cnt == 0u) {
        return;
    }
    cnt--;
    nd_mbase_report_reset_sec_cnt_645(m) = cnt;
    if (cnt != 0u) {
        return;
    }
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
    for (uint8_t bit = 0; bit < 96u; bit++) {
        if (bitmap_get_bit(cache, bit) != 0u) {
            stat_clear_entry(stat, cache, bit);
            (void)report_645stat_reset_from_645(sg, bit);
        }
    }
    stat_commit(sg, m);
}

void report_state_read_pro(void *instance, uint8_t *buff, uint8_t *length)
{
    stategrid_context_t *sg = instance;
    struct mbase_control_block_t *m = sg_mb(sg);
    uint8_t *stat = nd_mbase_report_stat_645(m);

    nd_mbase_report_stat_already_read645(m) = 1u;
    memcpy(nd_mbase_report_stat_read_cache645(m), stat, 12);
    memcpy(buff, stat, 12);
    buff[12] = 0xAAu;
    uint8_t *out = buff + 13;
    for (uint8_t bit = 0; bit < 96u; bit++) {
        if (bitmap_get_bit(stat, bit) != 0u) {
            *out++ = stat[12u + bit];
        }
    }
    *out = 0xAAu;
    *length = (uint8_t)(out - buff + 1u);
    uint8_t delay = report_param_u8(sg, ReportRstTime, 0x30u);
    uint16_t sec = (uint16_t)(60u * bcd_to_hex(delay));
    if (sec == 0u) {
        sec = 1u;
    }
    nd_mbase_report_reset_sec_cnt_645(m) = sec;
}

int report_push_data_judge(void *instance, uint8_t *databuf)
{
    stategrid_context_t *sg = instance;
    if ((report_param_u8(sg, MeterRunWord, 0u) & 0x04u) == 0u) {
        return -1;
    }
    uint8_t *stat = nd_mbase_report_stat_645(sg_mb(sg));
    uint8_t any = 0;
    for (uint8_t i = 0; i < 12u; i++) {
        any |= stat[i];
    }
    if (any == 0u) {
        return -1;
    }
    uint8_t length = 0;
    report_state_read_pro(sg, databuf, &length);
    return (int)length;
}

/* -------------------------------------------------------------------------
 * Direct zero-vtable 698 report engine hooks for stategrid_single
 * ------------------------------------------------------------------------- */

static uint8_t *sg_put_head_u32(uint8_t *p, const uint8_t *hdr, uint8_t hlen,
                                uint32_t v)
{
    memcpy(p, hdr, hlen);
    p += hlen;
    return p + uint32_to_buf_msb(v, p);
}

__attribute__((noinline)) int nd698_report_follow(
    const nd698_engine_bind_t *bind, uint8_t channel, nd_mut_span_t out)
{
    static const uint8_t head_follow_oad[] = {
        0x33, 0x20, 0x02, 0x01, 0x01, ND698_TYPE_OAD
    };
    static const uint8_t head_2015[] = {
        0x20, 0x15, 0x02, 0x00, 0x01, ND698_TYPE_BIT_STRING, 0x20
    };
#ifndef __arm__
    if ((bind == NULL) || (bind->report_ctx == NULL) || (out.ptr == NULL)
        || (bind->scratch.ptr == NULL)
        || (bind->scratch.cap < ND_STG_REPORT_LIST_BYTES)) {
        return 0;
    }
#endif
    stategrid_context_t *sg =
        ((nd_dl698_report_ctx_t *)bind->report_ctx)->instance;
    if ((nd_mb_get_valid(sg) == 0)
        || (report_channel_enabled_sg(sg, channel) == 0)
        || (follow_report_enabled_sg(sg) == 0)) {
        return 0;
    }
    nd_dl698_report_list_t *list = &sg->work.work.report.list;
    uint32_t latest_oad = 0u;
    uint8_t num = 0u;
    uint8_t has_oad = 0u;
    if ((list_read(sg, channel, bind->scratch.ptr, list) == 0)
        && (follow_latest_sg(sg, list, &latest_oad) != 0)
        && (latest_oad != 0u)) {
        num++;
        has_oad = 1u;
    }
    uint32_t mask_2015 = follow_2015_mask_sg(sg, channel);
    if (mask_2015 != 0u) {
        num++;
    }
    if (num == 0u) {
        return 0;
    }
    uint16_t len = (uint16_t)(3u + (has_oad ? (sizeof(head_follow_oad) + 4u) : 0u)
                              + (mask_2015 != 0u ? (sizeof(head_2015) + 4u) : 0u));
    if ((uint32_t)out.len + len > out.cap) {
        return 0;
    }
    uint8_t *p = out.ptr + out.len;
    p[0] = 0x01;
    p[1] = 0x01;
    p[2] = num;
    p += 3;
    if (has_oad != 0u) {
        p = sg_put_head_u32(p, head_follow_oad, sizeof(head_follow_oad),
                            latest_oad);
    }
    if (mask_2015 != 0u) {
        (void)sg_put_head_u32(p, head_2015, sizeof(head_2015), mask_2015);
    }
    return (int)(out.len + len);
}

static __attribute__((noinline)) int sg_report_build_job(
    const nd698_engine_bind_t *bind, stategrid_context_t *sg, uint8_t kind,
    nd_mut_span_t apdu)
{
    nd_dl698_report_source_t src;
    nd_dl698_report_list_t *list = &sg->work.work.report.list;
    uint8_t *list_buffer = bind->scratch.ptr;
    const nd_dl698_report_list_t *list_ptr = NULL;
    uint8_t random[12] = { 0 };
    uint8_t mac[4] = { 0 };
    int len = 0;

#ifndef __arm__
    if ((list_buffer == NULL) || (bind->scratch.cap < ND_STG_REPORT_LIST_BYTES)) {
        goto done;
    }
#endif
    if (list_read(sg, ND_DL698_REPORT_CHANNEL_PLC, list_buffer, list) == 0) {
        list_ptr = list;
    }
    memset(&src, 0, sizeof(src));
    src.items = (uint32_t *)list_buffer;
    src.rcsd = (uint32_t *)list_buffer;
    src.items_capacity = ND_DL698_REPORT_LIST_MAX;
    src.rcsd_capacity = (uint8_t)(ND_DL698_REPORT_MAX_RCSD + 1u);
    if (sg_report_prepare_source(sg, kind, 1u, list_ptr, &src) <= 0) {
        goto done;
    }
    uint8_t piid = (uint8_t)nd_mb_get_report_piid(sg);
    uint8_t abnormal = (uint8_t)(nd_mb_get_esam_chip_abnormal(sg) == 1);
    nd_mb_get_report_random_data(sg, random, 12);

    if (kind == ND_DL698_REPORT_NORMAL) {
        len = nd698_report_normal_body(bind, piid, &src, apdu);
    } else {
        len = nd698_report_3011_body(
            bind, (uint8_t)(kind == ND_DL698_REPORT_3011_END), piid, &src, apdu);
    }
    if ((len > 0) && (kind != ND_DL698_REPORT_3011_START)) {
        uint16_t total = (uint16_t)len;
        if (abnormal == 0u) {
            uint8_t first_len = apdu.ptr[2];
            uint16_t inner = (first_len & 0x80u) != 0u
                                 ? (uint16_t)(3u + (uint16_t)(first_len & 0x7Fu))
                                 : 3u;
            if (inner < total) {
                nd_dl698_esam_sign_req_t req = {
                    apdu.ptr + inner, (uint16_t)(total - inner), mac, sizeof(mac)
                };
                nd_dl698_esam_sign_rsp_t rsp = { 0, 0 };
#ifdef __arm__
                (void)nd698_link_esam_report_sign(sg, &req, &rsp);
#else
                if ((bind->esam_port != NULL)
                    && (bind->esam_port->report_sign != NULL)) {
                    (void)bind->esam_port->report_sign(bind->esam_ctx, &req, &rsp);
                } else {
                    (void)nd698_link_esam_report_sign(bind->esam_ctx, &req, &rsp);
                }
#endif
            }
        }
        len = (nd698_report_append_tail(apdu, &total, abnormal, random, mac) == 0)
                  ? (int)total
                  : 0;
    }
done:
    sg_report_commit(sg, kind, 1u, len > 0);
    return len;
}

int nd698_report_poll(const nd698_engine_bind_t *bind, uint32_t now_seconds,
                      nd_mut_span_t out)
{
    (void)now_seconds;
#ifndef __arm__
    if ((bind == NULL) || (bind->report_ctx == NULL) || (out.ptr == NULL)) {
        return -1;
    }
#endif
    stategrid_context_t *sg =
        ((nd_dl698_report_ctx_t *)bind->report_ctx)->instance;
    uint8_t kind = sg_report_next_kind(sg, 0u);
    if (kind == ND_DL698_REPORT_NONE) {
        return 0;
    }
    int len = sg_report_build_job(bind, sg, kind, out);
    if ((len <= 0) && power_state_on(sg) && (kind != ND_DL698_REPORT_NORMAL)) {
        kind = sg_report_next_kind(sg, 1u);
        len = (kind == ND_DL698_REPORT_NORMAL)
                  ? sg_report_build_job(bind, sg, kind, out)
                  : 0;
    }
    return (len > 0) ? len : 0;
}

__attribute__((noinline)) nd698_result_t nd698_report_response(
    const nd698_engine_bind_t *bind, const nd698_request_t *request)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
#ifndef __arm__
    if ((bind == NULL) || (bind->report_ctx == NULL) || (request == NULL)
        || (bind->scratch.ptr == NULL)
        || (bind->scratch.cap < ND_STG_REPORT_LIST_BYTES)) {
        return result;
    }
#endif
    if ((ND698_SA_TYPE(request->header.sa) == ND698_SA_GENERAL)
        || (request->channel != ND698_CHL_PLC)) {
        return (nd698_result_t){ ND698_STATUS_SILENT, 0 };
    }
    if ((request->oads.ptr == NULL) || (request->oads.len < 1u)) {
        return result;
    }
    uint8_t count = request->oads.ptr[0];
    if (request->oads.len < (uint16_t)(1u + (uint16_t)count * 4u)) {
        return result;
    }
    stategrid_context_t *sg =
        ((nd_dl698_report_ctx_t *)bind->report_ctx)->instance;
    nd_dl698_report_list_t list_buf;
    nd_dl698_report_list_t *list = &list_buf;
    uint8_t *buffer = bind->scratch.ptr;
    const uint8_t *p = request->oads.ptr + 1u;
    for (uint8_t i = 0; i < count; i++, p += 4) {
        uint32_t oad = nd698_read_u32_be(p);
        if (oad == ND_REPORT_2015_OAD) {
            if (!report_confirm_2015_sg(sg)) {
                return (nd698_result_t){ ND698_STATUS_SILENT, 0 };
            }
        } else if ((oad | 1u) == 0x33200201u) {
            if ((list_read(sg, ND_DL698_REPORT_CHANNEL_PLC, buffer, list) == 0)
                && (report_list_active_confirm_sg(sg, list) != 0)) {
                (void)list_write_buf(sg, ND_DL698_REPORT_CHANNEL_PLC, buffer, list);
            }
        } else if (oad == 0x30110201u) {
            uint32_t frame_oad = oad & 0xffffff00u;
            if ((list_read(sg, ND_DL698_REPORT_CHANNEL_PLC, buffer, list) == 0)
                && ((report_list_remove_sg(frame_oad, 1u, list) == 0)
                    || (list_write_buf(sg, ND_DL698_REPORT_CHANNEL_PLC, buffer,
                                       list)
                        == 0))) {
                report_confirm_done_sg(sg, ND_DL698_REPORT_CHANNEL_PLC,
                                       frame_oad);
            }
        }
    }
    event_out_sg(sg);
    return (nd698_result_t){ ND698_STATUS_SILENT, 0 };
}
