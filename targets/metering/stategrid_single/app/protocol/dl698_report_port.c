#include "components/profiles/stategrid_single/include/dl698_report_port.h"

#include <stdbool.h>
#include <stddef.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "domains/common/status.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_report_list_state.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_report_policy.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_report_retry.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"

/* The product report scheduler: retry state, 3320 list edits, 2015 status and
 * the source values the protocol lays out. Persistent state lives in the meter
 * base and the parameter EEPROM; the decoded lists are caller-owned and only
 * edited here. No protocol wire type and no allocation appear in this file. */

#define ND_REPORT_3011_OAD 0x30110200u
#define ND_REPORT_2015_OAD 0x20150200u

/* RPT_2015_* masks from nd698_types.h, kept numeric so this file stays
 * protocol-free. */
#define ND_REPORT_2015_ESAM_ERR (1u << 30)
#define ND_REPORT_2015_RTC_BATTERY_LOW (1u << 28)
#define ND_REPORT_2015_MEMORIZER_ERR (1u << 26)

static void report_retry_load(void *instance, nd_report_retry_t *retry)
{
    uint8_t i;

    retry->cmdtype = (uint16_t)nd_mb_get_active_report_cmdtype(instance);
    retry->piid = (uint8_t)nd_mb_get_report_piid(instance);
    for (i = 0; i < ND_REPORT_RETRY_COUNT; i++) {
        retry->retry_dly[i] =
            (uint8_t)nd_mb_get_active_report_retry_dly(instance, i);
        retry->retry_cnt[i] =
            (uint8_t)nd_mb_get_active_report_retry_cnt(instance, i);
    }
}

static void report_retry_store(void *instance, const nd_report_retry_t *retry)
{
    uint8_t i;

    nd_mb_set_active_report_cmdtype(instance, retry->cmdtype);
    nd_mb_set_report_piid(instance, retry->piid);
    for (i = 0; i < ND_REPORT_RETRY_COUNT; i++) {
        nd_mb_set_active_report_retry_dly(instance, i, retry->retry_dly[i]);
        nd_mb_set_active_report_retry_cnt(instance, i, retry->retry_cnt[i]);
    }
}

static void report_retry_input(nd_dl698_report_ctx_t *ctx,
                               nd_report_retry_input_t *input)
{
    void *instance = ctx->instance;

    input->power_on =
        (nd_mb_get_power_state(instance) == ND_POWER_ON) ? 1u : 0u;
    input->reset_flag =
        ctx->reset_flag != NULL ? *ctx->reset_flag : 0u;
    input->ac_power_off_sec =
        ctx->ac_power_off_sec_cnt != NULL
            ? (uint8_t)*ctx->ac_power_off_sec_cnt : 0u;
    input->power_on_sec =
        (uint16_t)nd_mb_get_power_on_sec_accum(instance);
    input->power_on_sec_limit =
        (uint16_t)nd_mb_get_active_report_sec_limit(instance);
    input->power_on_report_delay =
        (uint8_t)nd_mb_get_poweron_active_report_dly(instance);
}

/* 清主动上报 重发次数 和 间隔时间 */
void dl698_report_retry_clear(void *instance, uint8_t type)
{
    nd_mb_set_active_report_retry_dly(instance, type, 0);
    nd_mb_set_active_report_retry_cnt(instance, type, 0);

    if ((type == ND_REPORT_RETRY_3011_START)
        || (type == ND_REPORT_RETRY_3011_END)) {
        nd_mb_set_active_report_retry_dly(instance, ND_REPORT_RETRY_3011_START,
                                          0);
        nd_mb_set_active_report_retry_cnt(instance, ND_REPORT_RETRY_3011_START,
                                          0);
        nd_mb_set_active_report_retry_dly(instance, ND_REPORT_RETRY_3011_END,
                                          0);
        nd_mb_set_active_report_retry_cnt(instance, ND_REPORT_RETRY_3011_END,
                                          0);
    }
}

/* 置位3320或2015的主动上报 setType: 0 开启2015主动上报 1 开启3320主动上报 */
static void active_report_normal_CMD_set(void *instance, uint8_t chn,
                                         uint8_t setType)
{
    if (chn != ND_DL698_REPORT_CHANNEL_PLC) {
        return;
    }

    if (setType) {
        nd_mb_set_active_report_cmdtype(
            instance,
            nd_mb_get_active_report_cmdtype(instance) | ND_REPORT_CMD_3320);
    } else {
        nd_mb_set_active_report_cmdtype(
            instance,
            nd_mb_get_active_report_cmdtype(instance) | ND_REPORT_CMD_2015);
    }

    dl698_report_retry_clear(instance, ND_REPORT_RETRY_3320);
    dl698_report_retry_clear(instance, ND_REPORT_RETRY_2015);

    if (nd_mb_get_power_state(instance) == ND_POWER_OFF) {
        nd_mb_do_save_active_report_state(instance);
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

static int active_report_enabled(nd_dl698_report_ctx_t *ctx)
{
    uint8_t flag = 0;

    if (report_parameter_read(ctx, ActiveReport_en, &flag, 1) < 0) {
        return 0;
    }
    return flag != 0 ? 1 : 0;
}

static int report_channel_enabled(void *ctxp, uint16_t channel)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    uint8_t buf[13] = {0};

    if (report_parameter_read(ctx, Report_channel, buf, sizeof(buf)) < 0) {
        return 0;
    }
    return nd_report_channel_enabled(channel, buf, sizeof(buf));
}

static int follow_report_enabled(void *ctxp)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    uint8_t buf[1] = {0};

    if (report_parameter_read(ctx, FollowReport_en, buf, 1) < 0) {
        return 0;
    }
    return buf[0] == 1 ? 1 : 0;
}

static int follow_latest(void *ctxp, const nd_dl698_report_list_t *list,
                         uint32_t *oad)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    uint8_t i;

    if (list == NULL) {
        return 0;
    }
    for (i = 0; i < list->count; i++) {
        uint8_t rptmode =
            read_event_report_flag_mode(ctx->instance, list->oad[i], 1);

        if (rptmode == ND_REPORT_MODE_FOLLOW) {
            *oad = list->oad[i];
            return 1;
        }
    }
    return 0;
}

static uint32_t follow_2015_mask(void *ctxp, uint16_t channel)
{
    nd_dl698_report_ctx_t *ctx = ctxp;

    if (read_event_report_flag_mode(ctx->instance, ND_REPORT_2015_OAD, 1)
        != ND_REPORT_MODE_FOLLOW) {
        return 0;
    }
    return (uint32_t)nd_mb_get_report_2015_state(ctx->instance, channel);
}

static uint8_t select_items(void *instance,
                            const nd_dl698_report_list_t *list,
                            uint32_t *out, uint8_t capacity)
{
    uint8_t i;
    uint8_t count = 0;

    if (list == NULL) {
        return 0;
    }
    for (i = 0; (i < list->count) && (count < capacity); i++) {
        uint8_t rptmode =
            read_event_report_flag_mode(instance, list->oad[i], 1);

        if ((rptmode == ND_REPORT_MODE_FOLLOW)
            || (list->oad[i] == ND_REPORT_3011_OAD)) {
            continue;
        }
        out[count++] = list->oad[i];
    }
    return count;
}

//2015状态字更新 (不含 EventOut，调用方负责)
static int report_state_update(void *ctxp, uint32_t mask)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    void *instance = ctx->instance;
    uint8_t i;

    if (nd_report_2015_enabled(
            (uint32_t)nd_mb_get_report_2015_mode(instance), mask)) {
        for (i = 0; i < 4; i++) {
            nd_mb_set_report_2015_state(
                instance, i,
                nd_mb_get_report_2015_state(instance, i) | (int32_t)mask);
            if (i == ND_DL698_REPORT_CHANNEL_PLC) {
                uint8_t rptmode = read_event_report_flag_mode(
                    instance, ND_REPORT_2015_OAD, 1);

                if (rptmode == ND_REPORT_MODE_ACTIVE) {
                    active_report_normal_CMD_set(
                        instance, ND_DL698_REPORT_CHANNEL_PLC, 0);
                }
            }
        }
    }
    return 1;
}

//每秒调用
static int report_poll(void *ctxp)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    void *instance = ctx->instance;
    uint8_t *rtc_cnt = ctx->rtc_cnt;
    void *platform = ctx->platform;
    uint32_t cache;

    if (rtc_cnt == NULL) {
        return 0;
    }

    if (nd_mb_get_voltage_battery(instance) < 300) {
        if (*rtc_cnt > 2) {
            if (!((uint32_t)nd_mb_get_report_2015_cache(instance)
                  & ND_REPORT_2015_RTC_BATTERY_LOW)) {
                cache = (uint32_t)nd_mb_get_report_2015_cache(instance)
                        | ND_REPORT_2015_RTC_BATTERY_LOW;
                nd_mb_set_report_2015_cache(instance, (int32_t)cache);
                report_645state_judge(instance,
                                      ND_REPORT_2015_RTC_BATTERY_LOW);
                (void)report_state_update(ctxp,
                                          ND_REPORT_2015_RTC_BATTERY_LOW);
            }
        } else {
            (*rtc_cnt)++;
        }
    } else if (nd_mb_get_voltage_battery(instance) > 305) {
        *rtc_cnt = 0;
        cache = (uint32_t)nd_mb_get_report_2015_cache(instance)
                & ~ND_REPORT_2015_RTC_BATTERY_LOW;
        nd_mb_set_report_2015_cache(instance, (int32_t)cache);
    }

    //ESAM故障
    if (nd_mb_get_esam_chip_abnormal(instance) == ND_STATUS_SET) {
        if (!((uint32_t)nd_mb_get_report_2015_cache(instance)
              & ND_REPORT_2015_ESAM_ERR)) {
            cache = (uint32_t)nd_mb_get_report_2015_cache(instance)
                    | ND_REPORT_2015_ESAM_ERR;
            nd_mb_set_report_2015_cache(instance, (int32_t)cache);
            report_645state_judge(instance, ND_REPORT_2015_ESAM_ERR);
            (void)report_state_update(ctxp, ND_REPORT_2015_ESAM_ERR);
        }
    } else {
        cache = (uint32_t)nd_mb_get_report_2015_cache(instance)
                & ~ND_REPORT_2015_ESAM_ERR;
        nd_mb_set_report_2015_cache(instance, (int32_t)cache);
    }

    //存储器故障
    if (nd_platform_device_error(platform)) {
        if (!((uint32_t)nd_mb_get_report_2015_cache(instance)
              & ND_REPORT_2015_MEMORIZER_ERR)) {
            cache = (uint32_t)nd_mb_get_report_2015_cache(instance)
                    | ND_REPORT_2015_MEMORIZER_ERR;
            nd_mb_set_report_2015_cache(instance, (int32_t)cache);
            report_645state_judge(instance, ND_REPORT_2015_MEMORIZER_ERR);
            (void)report_state_update(ctxp, ND_REPORT_2015_MEMORIZER_ERR);
        }
        nd_platform_device_error_reported(platform);
    } else {
        cache = (uint32_t)nd_mb_get_report_2015_cache(instance)
                & ~ND_REPORT_2015_MEMORIZER_ERR;
        nd_mb_set_report_2015_cache(instance, (int32_t)cache);
    }

    return 0;
}

static int report_event_out(void *ctxp, const nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    void *instance = ctx->instance;
    void *platform = ctx->platform;
    uint32_t latest = 0;
    uint32_t mask;

    if (platform == NULL) {
        return 0;
    }

    if (!follow_report_enabled(ctx)) {
        nd_platform_event_output_set(platform, false);
        return 0;
    }

    if (!report_channel_enabled(ctx, ND_DL698_REPORT_CHANNEL_PLC)) {
        nd_platform_event_output_set(platform, false);
        return 0;
    }

    (void)follow_latest(ctxp, list, &latest);
    mask = (uint32_t)nd_mb_get_report_2015_state(
        instance, ND_DL698_REPORT_CHANNEL_PLC);
    if (read_event_report_flag_mode(instance, ND_REPORT_2015_OAD, 1)
        != ND_REPORT_MODE_FOLLOW) {
        mask = 0;
    }

    nd_platform_event_output_set(platform, (latest != 0) || (mask != 0));
    return 0;
}

static int report_list_add(void *ctxp, uint8_t channel, uint32_t oad,
                           nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    void *instance = ctx->instance;
    uint32_t masked_oad = oad & 0xffff1fffu;
    uint8_t scheme = (uint8_t)(0x07u & (uint8_t)(oad >> 13));
    uint8_t rptflag = read_event_report_flag_mode(instance, oad, 0);
    uint8_t rptmode;

    if (!nd_report_flag_matches(rptflag, scheme)) {
        return 0;
    }
    //本地表在公钥状态下, 电表清零事情不允许上报
    if (((uint16_t)((oad & 0xFFFF0000u) >> 16) == 0x3013)
        && (nd_mb_get_key_state(instance) != 0)) {
        return 0;
    }
    /* Pending OADs are unique: a repeated event keeps its slot and retry state. */
    if (nd_report_list_find(list, masked_oad) >= 0) {
        return 0;
    }

    nd_report_list_insert_front(list, masked_oad);
    rptmode = read_event_report_flag_mode(instance, masked_oad, 1);
    if ((rptmode == ND_REPORT_MODE_ACTIVE)
        && (masked_oad != ND_REPORT_3011_OAD)) {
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
    uint8_t k;

    (void)ctxp;
    for (k = 0; k < variants; k++) {
        if (nd_report_list_remove(list, nd_report_3320_variant(masked_oad,
                                                               k))) {
            changed = 1;
        }
    }
    return changed;
}

static int report_active_confirm(void *ctxp, nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    void *instance = ctx->instance;
    uint8_t i = 0;
    uint8_t removed = 0;

    while (i < list->count) {
        uint8_t rptmode =
            read_event_report_flag_mode(instance, list->oad[i], 1);

        if ((rptmode == ND_REPORT_MODE_ACTIVE)
            && (list->oad[i] != ND_REPORT_3011_OAD)) {
            report_stat_reset_from_3320_698(instance, list->oad[i]);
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
    void *instance = ctx->instance;

    report_stat_reset_from_3320_698(instance, oad);
    if ((channel == ND_DL698_REPORT_CHANNEL_PLC)
        && (((oad & 0xFFFF0000u) >> 16) == 0x3011)) {
        nd_mb_set_active_report_cmdtype(
            instance,
            nd_mb_get_active_report_cmdtype(instance) & ~ND_REPORT_CMD_3011_END);
        nd_mb_set_active_report_retry_cnt(instance,
                                          ND_REPORT_RETRY_3011_END, 0);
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
    uint8_t rptflag;
    uint8_t rptmode;

    if (event_type) {
        if (list == NULL) {
            return 0;
        }
        has_start_record = nd_report_list_find(list, ND_REPORT_3011_OAD) >= 0;
        if (!has_start_record) {
            return 0;
        }
    }

    rptflag = read_event_report_flag_mode(instance, ND_REPORT_3011_OAD, 0);
    rptmode = read_event_report_flag_mode(instance, ND_REPORT_3011_OAD, 1);
    return nd_report_3011_active_allowed(event_type, rptflag, rptmode,
                                         has_start_record);
}

static int report_next(void *ctxp, const nd_dl698_report_query_t *query,
                       nd_dl698_report_job_t *job)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    nd_report_retry_t retry;
    nd_report_retry_input_t input;
    nd_report_action_t action;

    if ((ctx == NULL) || (query == NULL) || (job == NULL)) {
        return -1;
    }

    report_retry_load(ctx->instance, &retry);
    report_retry_input(ctx, &input);
    if (query->skip_3011_start) {
        retry.cmdtype &= (uint16_t)~ND_REPORT_CMD_3011_START;
    }

    action = nd_report_retry_next(&retry, &input);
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
    void *instance = ctx->instance;

    if ((ctx == NULL) || (job == NULL) || (query == NULL) || (src == NULL)) {
        return 0;
    }

    src->include_3320 = 0;
    src->include_2015 = 0;
    src->item_count = 0;
    src->rcsd_n = 0;
    src->mask_2015 = 0;

    if (!active_report_enabled(ctx)) {
        return 0;
    }
    if (!report_channel_enabled(ctx, ND_DL698_REPORT_CHANNEL_PLC)) {
        return 0;
    }

    if ((job->kind == ND_DL698_REPORT_3011_START)
        || (job->kind == ND_DL698_REPORT_3011_END)) {
        if (!report_3011_allowed(instance,
                                 job->kind == ND_DL698_REPORT_3011_END,
                                 list)) {
            return 0;
        }
        if ((src->rcsd == NULL)
            || (src->rcsd_capacity < (ND_DL698_REPORT_MAX_RCSD + 1u))) {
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

    {
        uint16_t cmdtype = (uint16_t)nd_mb_get_active_report_cmdtype(instance);
        int has_3320 = 0;
        int has_2015 = 0;
        int include_3320 = 0;
        int include_2015 = 0;
        nd_report_retry_t retry;

        if ((src->items == NULL)
            || (src->items_capacity < ND_DL698_REPORT_LIST_MAX)) {
            return 0;
        }

        if ((cmdtype & ND_REPORT_CMD_3320) != 0) {
            src->item_count = select_items(instance, list, src->items,
                                           src->items_capacity);
            has_3320 = src->item_count != 0;
        }
        if ((cmdtype & ND_REPORT_CMD_2015) != 0) {
            if (read_event_report_flag_mode(instance, ND_REPORT_2015_OAD, 1)
                == ND_REPORT_MODE_ACTIVE) {
                src->mask_2015 = (uint32_t)nd_mb_get_report_2015_state(
                    instance, ND_DL698_REPORT_CHANNEL_PLC);
            }
            has_2015 = src->mask_2015 != 0;
        }

        report_retry_load(instance, &retry);
        (void)nd_report_retry_normal_prepare(&retry, query->get_data,
                                             has_3320, has_2015,
                                             &include_3320, &include_2015);
        report_retry_store(instance, &retry);

        src->include_3320 = (uint8_t)include_3320;
        src->include_2015 = (uint8_t)include_2015;
        if ((include_3320 == 0) && (include_2015 == 0)) {
            return 0;
        }
    }
    return 1;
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
        if (nd_mb_get_power_state(ctx->instance) == ND_POWER_ON) {
            nd_report_retry_3011_sent(&retry, 0, query->get_data, delivered);
        } else {
            nd_report_retry_3011_start_off_sent(&retry, query->get_data,
                                                delivered);
            if ((delivered != 0) && (query->get_data != 0)) {
                report_port_open(
                    (struct stategrid_context_t *)ctx->instance);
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
    void *instance = ctx->instance;

    if (nd_mb_get_report_2015_state(instance, ND_DL698_REPORT_CHANNEL_PLC)
        == 0) {
        return 0;
    }
    nd_mb_set_report_2015_state(instance, ND_DL698_REPORT_CHANNEL_PLC, 0);
    nd_mb_set_active_report_cmdtype(
        instance,
        nd_mb_get_active_report_cmdtype(instance) & ~ND_REPORT_CMD_2015);
    nd_mb_set_active_report_retry_cnt(instance, ND_REPORT_RETRY_2015, 0);
    report_stat_reset_from_698(instance, 0xFFFFFFFFu);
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
            nd_mb_set_report_piid(
                ctx->instance, nd_mb_get_report_piid(ctx->instance) + 1);
        }
        return report_event_out(ctxp, list);
    default:
        return 0;
    }
}

static const uint16_t report_3320_list_ids[4] = {
    Report3320_OADList1,
    Report3320_OADList2,
    Report3320_OADList3,
    Report3320_OADList4,
};

static int report_storage(void *ctxp, nd_dl698_report_storage_action_t action,
                          uint16_t channel, uint8_t *buffer, uint16_t length)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    uint32_t address;

    if ((ctx == NULL) || (ctx->resource == NULL) || (channel >= 4u)) {
        return -1;
    }
    address = ((uint32_t)RES_DEV_EEPROM << 24)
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
