#include "components/profiles/stategrid_single/include/dl698_report_port.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "domains/common/status.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_report_list_state.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_report_policy.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_report_retry.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

/* The product report scheduler: retry state, 3320 list edits, 2015 status and
 * the source values the protocol lays out. Persistent state lives in the meter
 * base and the parameter EEPROM; the decoded lists are caller-owned and only
 * edited here. No protocol wire type and no allocation appear in this file. */

#define ND_REPORT_3011_OAD 0x30110200u
#define ND_REPORT_2015_OAD 0x20150200u

#define ND_REPORT_2015_ESAM_ERR (1u << 30)
#define ND_REPORT_2015_RTC_BATTERY_LOW (1u << 28)
#define ND_REPORT_2015_MEMORIZER_ERR (1u << 26)

static void report_retry_load(void *instance, nd_report_retry_t *retry)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    retry->cmdtype = nd_mbase_active_report_CMDtype(m);
    retry->piid = nd_mbase_report_piid(m);
    memcpy(retry->retry_dly, nd_mbase_active_report_retry_dly(m),
           ND_REPORT_RETRY_COUNT);
    memcpy(retry->retry_cnt, nd_mbase_active_report_retry_cnt(m),
           ND_REPORT_RETRY_COUNT);
}

static __attribute__((noinline)) void report_retry_store(void *instance, const nd_report_retry_t *retry)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    nd_mbase_active_report_CMDtype(m) = retry->cmdtype;
    nd_mbase_report_piid(m) = retry->piid;
    memcpy(nd_mbase_active_report_retry_dly(m), retry->retry_dly,
           ND_REPORT_RETRY_COUNT);
    memcpy(nd_mbase_active_report_retry_cnt(m), retry->retry_cnt,
           ND_REPORT_RETRY_COUNT);
}

static __attribute__((noinline)) int power_state_on(void *instance)
{
    return nd_wire_power_to_semantic(
               ((stategrid_context_t *)instance)->ac_power_status) ==
           ND_POWER_ON;
}

static void report_retry_input(nd_dl698_report_ctx_t *ctx,
                               nd_report_retry_input_t *input)
{
    stategrid_context_t *sg = ctx->instance;
    struct mbase_control_block_t *m = nd_mb_mbase(sg);
    input->power_on = power_state_on(sg) ? 1u : 0u;
    input->reset_flag = ctx->reset_flag != NULL ? *ctx->reset_flag : 0u;
    input->ac_power_off_sec =
        ctx->ac_power_off_sec_cnt != NULL
            ? (uint8_t)*ctx->ac_power_off_sec_cnt : 0u;
    input->power_on_sec = nd_mbase_power_on_sec_accum(m);
    input->power_on_sec_limit = nd_mbase_active_report_sec_limit(m);
    input->power_on_report_delay = nd_mbase_poweron_active_report_dly(m);
}

void dl698_report_retry_clear(void *instance, uint8_t type)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    nd_mbase_active_report_retry_dly(m)[type] = 0;
    nd_mbase_active_report_retry_cnt(m)[type] = 0;
    if ((type == ND_REPORT_RETRY_3011_START) ||
        (type == ND_REPORT_RETRY_3011_END)) {
        nd_mbase_active_report_retry_dly(m)[ND_REPORT_RETRY_3011_START] = 0;
        nd_mbase_active_report_retry_cnt(m)[ND_REPORT_RETRY_3011_START] = 0;
        nd_mbase_active_report_retry_dly(m)[ND_REPORT_RETRY_3011_END] = 0;
        nd_mbase_active_report_retry_cnt(m)[ND_REPORT_RETRY_3011_END] = 0;
    }
}

static void active_report_normal_CMD_set(void *instance, uint8_t chn,
                                         uint8_t setType)
{
    if (chn != ND_DL698_REPORT_CHANNEL_PLC) {
        return;
    }
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint16_t add = setType ? ND_REPORT_CMD_3320 : ND_REPORT_CMD_2015;
    nd_mbase_active_report_CMDtype(m) |= add;
    dl698_report_retry_clear(instance, ND_REPORT_RETRY_3320);
    dl698_report_retry_clear(instance, ND_REPORT_RETRY_2015);
    if (!power_state_on(instance)) {
        nd_mb_save_active_report_state(instance);
    }
}

static int report_parameter_read(nd_dl698_report_ctx_t *ctx, uint16_t id,
                                 uint8_t *buffer, uint16_t length)
{
    uint32_t address = ((uint32_t)RES_DEV_EEPROM << 24)
                       + ((uint32_t)mbase_block_parameter << 16) + id;
    if ((ctx == NULL) || (ctx->resource == NULL)) {
        return -1;
    }
    return nd_get_index_port(ctx->resource, address, buffer, length) < 0
               ? -1 : 0;
}

static int report_parameter_flag(nd_dl698_report_ctx_t *ctx, uint16_t id)
{
    uint8_t flag;
    if (report_parameter_read(ctx, id, &flag, 1) < 0) {
        return -1;
    }
    return flag;
}

static int active_report_enabled(nd_dl698_report_ctx_t *ctx)
{
    return report_parameter_flag(ctx, ActiveReport_en) > 0 ? 1 : 0;
}

static int report_channel_enabled(void *ctxp, uint16_t channel)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    uint8_t buf[13];
    if (report_parameter_read(ctx, Report_channel, buf, sizeof(buf)) < 0) {
        return 0;
    }
    return nd_report_channel_enabled(channel, buf, sizeof(buf));
}

static int follow_report_enabled(void *ctxp)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    return report_parameter_flag(ctx, FollowReport_en) == 1 ? 1 : 0;
}

static int follow_latest(void *ctxp, const nd_dl698_report_list_t *list,
                         uint32_t *oad)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if (list == NULL) {
        return 0;
    }
    for (uint8_t i = 0; i < list->count; i++) {
        if (read_event_report_flag_mode(ctx->instance, list->oad[i], 1) ==
            ND_REPORT_MODE_FOLLOW) {
            *oad = list->oad[i];
            return 1;
        }
    }
    return 0;
}

static uint32_t follow_2015_mask(void *ctxp, uint16_t channel)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if (read_event_report_flag_mode(ctx->instance, ND_REPORT_2015_OAD, 1) !=
        ND_REPORT_MODE_FOLLOW) {
        return 0;
    }
    return nd_mbase_report_2015state(nd_mb_mbase(ctx->instance))[channel];
}

static uint8_t select_items(void *instance,
                            const nd_dl698_report_list_t *list,
                            uint32_t *out, uint8_t capacity)
{
    uint8_t count = 0;
    if (list == NULL) {
        return 0;
    }
    for (uint8_t i = 0; (i < list->count) && (count < capacity); i++) {
        uint8_t rptmode =
            read_event_report_flag_mode(instance, list->oad[i], 1);
        if ((rptmode == ND_REPORT_MODE_FOLLOW) ||
            (list->oad[i] == ND_REPORT_3011_OAD)) {
            continue;
        }
        out[count++] = list->oad[i];
    }
    return count;
}

static int report_state_update(void *ctxp, uint32_t mask)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    stategrid_context_t *instance = ctx->instance;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (nd_report_2015_enabled(nd_mbase_report_2015mode(m), mask)) {
        for (uint8_t i = 0; i < 4; i++) {
            nd_mbase_report_2015state(m)[i] |= mask;
        }
        if (read_event_report_flag_mode(instance, ND_REPORT_2015_OAD, 1)
                == ND_REPORT_MODE_ACTIVE) {
            active_report_normal_CMD_set(instance,
                                         ND_DL698_REPORT_CHANNEL_PLC, 0);
        }
    }
    return 1;
}

static int poll_flag(uint32_t *cache_ptr, uint32_t mask, int active)
{
    uint32_t cache = *cache_ptr;
    if (active) {
        if ((cache & mask) == 0) {
            *cache_ptr = cache | mask;
            return 1;
        }
    } else {
        *cache_ptr = cache & ~mask;
    }
    return 0;
}

static void report_poll_state(void *ctxp, struct mbase_control_block_t *m,
                              uint32_t *cache, uint32_t mask, int active)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if (poll_flag(cache, mask, active)) {
        nd_mbase_report_2015state_cache(m) = *cache;
        report_645state_judge(ctx->instance, mask);
        (void)report_state_update(ctxp, mask);
    } else if (!active) {
        nd_mbase_report_2015state_cache(m) = *cache;
    }
}

static int report_poll(void *ctxp)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    stategrid_context_t *instance = ctx->instance;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *rtc_cnt = ctx->rtc_cnt;
    void *platform = ctx->platform;
    if (rtc_cnt == NULL) {
        return 0;
    }
    uint32_t cache = nd_mbase_report_2015state_cache(m);
    uint16_t battery = nd_mbase_voltage_battery(m);
    if (battery < 300) {
        if (*rtc_cnt > 2) {
            report_poll_state(ctxp, m, &cache, ND_REPORT_2015_RTC_BATTERY_LOW, 1);
        } else {
            (*rtc_cnt)++;
        }
    } else if (battery > 305) {
        *rtc_cnt = 0;
        report_poll_state(ctxp, m, &cache, ND_REPORT_2015_RTC_BATTERY_LOW, 0);
    }
    if (nd_wire_status_to_semantic(nd_mbase_esam_chip_abnormal(m)) ==
        ND_STATUS_SET) {
        report_poll_state(ctxp, m, &cache, ND_REPORT_2015_ESAM_ERR, 1);
    } else {
        report_poll_state(ctxp, m, &cache, ND_REPORT_2015_ESAM_ERR, 0);
    }
    if (nd_platform_device_error(platform)) {
        report_poll_state(ctxp, m, &cache, ND_REPORT_2015_MEMORIZER_ERR, 1);
        nd_platform_device_error_reported(platform);
    } else {
        report_poll_state(ctxp, m, &cache, ND_REPORT_2015_MEMORIZER_ERR, 0);
    }
    return 0;
}

static int report_event_out(void *ctxp, const nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    stategrid_context_t *instance = ctx->instance;
    void *platform = ctx->platform;
    if (platform == NULL) {
        return 0;
    }
    if (!follow_report_enabled(ctx) ||
        !report_channel_enabled(ctx, ND_DL698_REPORT_CHANNEL_PLC)) {
        nd_platform_event_output_set(platform, false);
        return 0;
    }
    uint32_t latest = 0;
    (void)follow_latest(ctxp, list, &latest);
    uint32_t mask = nd_mbase_report_2015state(nd_mb_mbase(instance))
                        [ND_DL698_REPORT_CHANNEL_PLC];
    if (read_event_report_flag_mode(instance, ND_REPORT_2015_OAD, 1) !=
        ND_REPORT_MODE_FOLLOW) {
        mask = 0;
    }
    nd_platform_event_output_set(platform, (latest != 0) || (mask != 0));
    return 0;
}

static int report_list_add(void *ctxp, uint8_t channel, uint32_t oad,
                           nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    stategrid_context_t *instance = ctx->instance;
    uint32_t masked_oad = oad & 0xffff1fffu;
    uint8_t scheme = (uint8_t)(0x07u & (uint8_t)(oad >> 13));
    uint8_t rptflag = read_event_report_flag_mode(instance, oad, 0);
    if (!nd_report_flag_matches(rptflag, scheme)) {
        return 0;
    }
    if (((uint16_t)((oad & 0xFFFF0000u) >> 16) == 0x3013) &&
        (nd_mbase_key_state(nd_mb_mbase(instance)))) {
        return 0;
    }
    if (nd_report_list_find(list, masked_oad) >= 0) {
        return 0;
    }
    nd_report_list_insert_front(list, masked_oad);
    if (read_event_report_flag_mode(instance, masked_oad, 1) ==
            ND_REPORT_MODE_ACTIVE &&
        masked_oad != ND_REPORT_3011_OAD) {
        active_report_normal_CMD_set(instance, channel, 1);
    }
    return 1;
}

static int report_list_remove(void *ctxp, uint32_t oad,
                              uint8_t remove_variants,
                              nd_dl698_report_list_t *list)
{
    uint32_t masked_oad = oad & 0xffff1fffu;
    uint8_t variants = remove_variants != 0 ? remove_variants : 1u;
    uint8_t changed = 0;
    (void)ctxp;
    for (uint8_t k = 0; k < variants; k++) {
        if (nd_report_list_remove(
                list, nd_report_3320_variant(masked_oad, k))) {
            changed = 1;
        }
    }
    return changed;
}

static int report_active_confirm(void *ctxp, nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    uint8_t i = 0, removed = 0;
    while (i < list->count) {
        if (read_event_report_flag_mode(ctx->instance, list->oad[i], 1) ==
                ND_REPORT_MODE_ACTIVE &&
            list->oad[i] != ND_REPORT_3011_OAD) {
            report_stat_reset_from_3320_698(ctx->instance, list->oad[i]);
            (void)nd_report_list_remove_at(list, i);
            removed = 1;
        } else {
            i++;
        }
    }
    return removed;
}

static int report_confirm_done(void *ctxp, uint8_t channel, uint32_t oad)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    report_stat_reset_from_3320_698(ctx->instance, oad);
    if ((channel == ND_DL698_REPORT_CHANNEL_PLC) &&
        (((oad & 0xFFFF0000u) >> 16) == 0x3011)) {
        struct mbase_control_block_t *m = nd_mb_mbase(ctx->instance);
        nd_mbase_active_report_CMDtype(m) &= ~ND_REPORT_CMD_3011_END;
        nd_mbase_active_report_retry_cnt(m)[ND_REPORT_RETRY_3011_END] = 0;
    }
    return 1;
}

static int report_confirm_variant(void *ctxp, uint32_t oad,
                                  uint32_t *out_oad, uint8_t *out_sub)
{
    uint32_t base = oad & 0xffff0000u;
    (void)ctxp;
    if (get_event_oad_class(base) == 24) {
        *out_oad = base + 0x00000600u;
        *out_sub = 0xFF;
    } else {
        *out_oad = base + 0x00000200u;
        *out_sub = 0;
    }
    return 1;
}

static int report_3011_allowed(void *instance, uint8_t event_type,
                               const nd_dl698_report_list_t *list)
{
    int has_start_record = 1;
    if (event_type) {
        if (list == NULL) {
            return 0;
        }
        has_start_record = nd_report_list_find(list, ND_REPORT_3011_OAD) >= 0;
        if (!has_start_record) {
            return 0;
        }
    }
    uint8_t rptflag = read_event_report_flag_mode(instance, ND_REPORT_3011_OAD, 0);
    uint8_t rptmode = read_event_report_flag_mode(instance, ND_REPORT_3011_OAD, 1);
    return nd_report_3011_active_allowed(event_type, rptflag, rptmode,
                                         has_start_record);
}

static int report_next(void *ctxp, const nd_dl698_report_query_t *query,
                       nd_dl698_report_job_t *job)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    nd_report_retry_t retry;
    nd_report_retry_input_t input;
    if ((ctx == NULL) || (query == NULL) || (job == NULL)) {
        return -1;
    }
    report_retry_load(ctx->instance, &retry);
    report_retry_input(ctx, &input);
    if (query->skip_3011_start) {
        retry.cmdtype &= (uint16_t)~ND_REPORT_CMD_3011_START;
    }
    nd_report_action_t action = nd_report_retry_next(&retry, &input);
    if ((action == ND_REPORT_ACTION_NONE) || (action == ND_REPORT_ACTION_WAIT)) {
        return 0;
    }
    job->oad = 0;
    job->record_index = 0;
    switch (action) {
    case ND_REPORT_ACTION_3011_START:
        job->kind = ND_DL698_REPORT_3011_START;
        job->oad = ND_REPORT_3011_OAD;
        break;
    case ND_REPORT_ACTION_3011_END:
        job->kind = ND_DL698_REPORT_3011_END;
        job->oad = ND_REPORT_3011_OAD;
        break;
    default:
        job->kind = ND_DL698_REPORT_NORMAL;
        break;
    }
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
    if (!active_report_enabled(ctx) ||
        !report_channel_enabled(ctx, ND_DL698_REPORT_CHANNEL_PLC)) {
        return 0;
    }
    stategrid_context_t *instance = ctx->instance;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if ((job->kind == ND_DL698_REPORT_3011_START) ||
        (job->kind == ND_DL698_REPORT_3011_END)) {
        if (!report_3011_allowed(instance,
                                 job->kind == ND_DL698_REPORT_3011_END,
                                 list)) {
            return 0;
        }
        if ((src->rcsd == NULL) ||
            (src->rcsd_capacity < (ND_DL698_REPORT_MAX_RCSD + 1u))) {
            return 0;
        }
        src->rcsd[0] = 0;
        if (get_capture_list(instance, job->oad, src->rcsd, 3) < 0) {
            return 0;
        }
        if (src->rcsd[0] > ND_DL698_REPORT_MAX_RCSD) {
            return 0;
        }
        src->rcsd_n = (uint8_t)src->rcsd[0];
        return 1;
    }
    if ((src->items == NULL) ||
        (src->items_capacity < ND_DL698_REPORT_LIST_MAX)) {
        return 0;
    }
    uint16_t cmdtype = nd_mbase_active_report_CMDtype(m);
    int has_3320 = 0, has_2015 = 0;
    if ((cmdtype & ND_REPORT_CMD_3320) != 0) {
        src->item_count = select_items(instance, list, src->items,
                                       src->items_capacity);
        has_3320 = src->item_count != 0;
    }
    if ((cmdtype & ND_REPORT_CMD_2015) != 0) {
        if (read_event_report_flag_mode(instance, ND_REPORT_2015_OAD, 1) ==
            ND_REPORT_MODE_ACTIVE) {
            src->mask_2015 = nd_mbase_report_2015state(m)
                                 [ND_DL698_REPORT_CHANNEL_PLC];
        }
        has_2015 = src->mask_2015 != 0;
    }
    nd_report_retry_t retry;
    report_retry_load(instance, &retry);
    int include_3320, include_2015;
    (void)nd_report_retry_normal_prepare(&retry, query->get_data,
                                         has_3320, has_2015,
                                         &include_3320, &include_2015);
    report_retry_store(instance, &retry);
    src->include_3320 = (uint8_t)include_3320;
    src->include_2015 = (uint8_t)include_2015;
    return (include_3320 != 0) || (include_2015 != 0);
}

static int report_commit(void *ctxp, const nd_dl698_report_job_t *job,
                         const nd_dl698_report_query_t *query, int delivered)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    nd_report_retry_t retry;
    if ((ctx == NULL) || (job == NULL) || (query == NULL)) {
        return 0;
    }
    report_retry_load(ctx->instance, &retry);
    switch (job->kind) {
    case ND_DL698_REPORT_3011_START:
        if (power_state_on(ctx->instance)) {
            nd_report_retry_3011_sent(&retry, 0, query->get_data, delivered);
        } else {
            nd_report_retry_3011_start_off_sent(&retry, query->get_data,
                                                delivered);
            if ((delivered != 0) && (query->get_data != 0)) {
                report_port_open((stategrid_context_t *)ctx->instance);
                if (ctx->report_flag != NULL) {
                    *ctx->report_flag = 0xa55a;
                }
            }
        }
        break;
    case ND_DL698_REPORT_3011_END:
        nd_report_retry_3011_sent(&retry, 1, query->get_data, delivered);
        break;
    case ND_DL698_REPORT_NORMAL:
        nd_report_retry_normal_sent(&retry, query->get_data, delivered);
        break;
    default:
        break;
    }
    report_retry_store(ctx->instance, &retry);
    return 0;
}

static int report_follow(void *ctxp, nd_dl698_report_follow_action_t action,
                         uint16_t channel,
                         const nd_dl698_report_list_t *list,
                         nd_dl698_report_value_t *value)
{
    switch (action) {
    case ND_DL698_REPORT_FOLLOW_ENABLED:
        return follow_report_enabled(ctxp);
    case ND_DL698_REPORT_CHANNEL_ENABLED:
        return report_channel_enabled(ctxp, channel);
    case ND_DL698_REPORT_LATEST_OAD:
        return (value != NULL) ? follow_latest(ctxp, list, &value->oad) : 0;
    case ND_DL698_REPORT_MASK_2015:
        if (value == NULL) {
            return 0;
        }
        value->mask = follow_2015_mask(ctxp, channel);
        return 1;
    case ND_DL698_REPORT_CONFIRM_VARIANT:
        if (value == NULL) {
            return 0;
        }
        return report_confirm_variant(ctxp, value->oad, &value->oad,
                                      &value->sub);
    default:
        return 0;
    }
}

static int report_list(void *ctxp, nd_dl698_report_list_action_t action,
                       uint16_t channel, uint32_t oad,
                       uint8_t remove_variants,
                       nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    int result;
    switch (action) {
    case ND_DL698_REPORT_LIST_ADD:
        return report_list_add(ctxp, (uint8_t)channel, oad, list);
    case ND_DL698_REPORT_LIST_REMOVE:
        return report_list_remove(ctxp, oad, remove_variants, list);
    case ND_DL698_REPORT_LIST_ACTIVE_CONFIRM:
        result = report_active_confirm(ctxp, list);
        if ((result != 0) && (ctx != NULL)) {
            ctx->piid_pending = 1;
        }
        return result;
    case ND_DL698_REPORT_LIST_CONFIRM_DONE:
        result = report_confirm_done(ctxp, (uint8_t)channel, oad);
        if ((ctx != NULL) && (((oad & 0xFFFF0000u) >> 16) == 0x3011u)) {
            ctx->piid_pending = 1;
        }
        return result;
    default:
        return 0;
    }
}

static int report_confirm_2015(void *ctxp)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    struct mbase_control_block_t *m = nd_mb_mbase(ctx->instance);
    if (nd_mbase_report_2015state(m)[ND_DL698_REPORT_CHANNEL_PLC] == 0) {
        return 0;
    }
    nd_mbase_report_2015state(m)[ND_DL698_REPORT_CHANNEL_PLC] = 0;
    nd_mbase_active_report_CMDtype(m) &= ~ND_REPORT_CMD_2015;
    nd_mbase_active_report_retry_cnt(m)[ND_REPORT_RETRY_2015] = 0;
    report_stat_reset_from_698(ctx->instance, 0xFFFFFFFFu);
    ctx->piid_pending = 1;
    return 1;
}

static int report_state(void *ctxp, nd_dl698_report_state_action_t action,
                        uint32_t mask, const nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    switch (action) {
    case ND_DL698_REPORT_STATE_UPDATE_2015:
        return report_state_update(ctxp, mask);
    case ND_DL698_REPORT_STATE_CONFIRM_2015:
        return report_confirm_2015(ctxp);
    case ND_DL698_REPORT_STATE_EVENT_OUT:
        if ((ctx != NULL) && (ctx->piid_pending != 0)) {
            ctx->piid_pending = 0;
            struct mbase_control_block_t *m = nd_mb_mbase(ctx->instance);
            nd_mbase_report_piid(m)++;
        }
        return report_event_out(ctxp, list);
    default:
        return 0;
    }
}

static const uint16_t report_3320_list_ids[4] = {
    Report3320_OADList1, Report3320_OADList2, Report3320_OADList3,
    Report3320_OADList4,
};

static int report_storage(void *ctxp, nd_dl698_report_storage_action_t action,
                          uint16_t channel, uint8_t *buffer, uint16_t length)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if ((ctx == NULL) || (ctx->resource == NULL) || (channel >= 4u)) {
        return -1;
    }
    uint32_t address = ((uint32_t)RES_DEV_EEPROM << 24)
                       + ((uint32_t)mbase_block_parameter << 16)
                       + report_3320_list_ids[channel];
    if (action == ND_DL698_REPORT_STORAGE_READ) {
        return nd_get_index_port(ctx->resource, address, buffer, length) < 0
                   ? -1 : 0;
    }
    return nd_set_index_port(ctx->resource, address, buffer, length) < 0
               ? -1 : 0;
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

const nd_dl698_report_port_t *dl698_report_port(void)
{
    return &report_port;
}
