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
#include "components/protocol/dl698/nd698_report.h"
#include "components/protocol/dl698/nd698_types.h"
#include "domains/common/status.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

/* Unified State Grid 698/645 report engine: pure list/policy/retry helpers,
 * direct 698 report port & adapter entry points, and 645 report status/mode
 * synchronization backed by compact static const tables. */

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
    for (uint8_t i = index; (uint8_t)(i + 1u) < list->count; i++) {
        list->oad[i] = list->oad[i + 1u];
    }
    list->count--;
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

/* -------------------------------------------------------------------------
 * Pure 698 report retry policy (dl698_report_retry.h)
 * ------------------------------------------------------------------------- */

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

static __attribute__((noinline)) int normal_prepare_one(
    nd_report_retry_t *state, uint8_t get_data, uint8_t item, int has,
    int *include)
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

/* -------------------------------------------------------------------------
 * Shared target helpers (mbase, param IO, bitmap, retry state)
 * ------------------------------------------------------------------------- */

static inline struct mbase_control_block_t *sg_mb(void *instance)
{
    return ((stategrid_context_t *)instance)->mbase;
}

#ifdef __arm__
#define REP_PLAT(c)      ((c)->instance)
#define REP_RES(c)       ((c)->instance)
#define REP_RTC_CNT(c)   (&((stategrid_context_t *)(c)->instance)->fr698_report.rtc_cnt)
#define REP_PWROFF(c)    (&((stategrid_context_t *)(c)->instance)->ac_power_off_sec_cnt)
#define REP_RESET(c)     (&((stategrid_context_t *)(c)->instance)->reset_flag)
#define REP_FLAG(c)      (&((stategrid_context_t *)(c)->instance)->fr698_report.report_flag)
#else
#define REP_PLAT(c)      ((c)->platform)
#define REP_RES(c)       ((c)->resource)
#define REP_RTC_CNT(c)   ((c)->rtc_cnt)
#define REP_PWROFF(c)    ((c)->ac_power_off_sec_cnt)
#define REP_RESET(c)     ((c)->reset_flag)
#define REP_FLAG(c)      ((c)->report_flag)
#endif

static __attribute__((noinline)) nd_dl698_report_ctx_t *report_ctx_ready(
    void *instance)
{
    stategrid_context_t *sg = instance;
    if (sg == NULL) {
        return NULL;
    }
    nd_dl698_report_ctx_t *ctx = sg->dl698_report_ctx;
    return ((ctx != NULL) && (ctx->instance != NULL)) ? ctx : NULL;
}

static __attribute__((noinline)) uint8_t report_param_u8(
    void *resource, uint16_t id, uint8_t fallback)
{
    uint8_t value = fallback;
    if ((resource == NULL) || (sg_param_read(resource, id, &value, 1) < 0)) {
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

static int power_state_on(void *instance)
{
    return nd_wire_power_to_semantic(
               ((stategrid_context_t *)instance)->ac_power_status)
           == ND_POWER_ON;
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
    retry_clear_range(sg_mb(instance), first, last);
}

static __attribute__((noinline)) void report_retry_io(
    void *instance, nd_report_retry_t *retry, int store)
{
    struct mbase_control_block_t *m = sg_mb(instance);
    uint8_t *dly = nd_mbase_active_report_retry_dly(m);
    uint8_t *cnt = nd_mbase_active_report_retry_cnt(m);
    if (store) {
        nd_mbase_active_report_CMDtype(m) = retry->cmdtype;
        nd_mbase_report_piid(m) = retry->piid;
    } else {
        retry->cmdtype = nd_mbase_active_report_CMDtype(m);
        retry->piid = nd_mbase_report_piid(m);
    }
    if (store) {
        memcpy(dly, retry->retry_dly, ND_REPORT_RETRY_COUNT);
        memcpy(cnt, retry->retry_cnt, ND_REPORT_RETRY_COUNT);
    } else {
        memcpy(retry->retry_dly, dly, ND_REPORT_RETRY_COUNT);
        memcpy(retry->retry_cnt, cnt, ND_REPORT_RETRY_COUNT);
    }
}

static void active_report_normal_CMD_set(void *instance, uint8_t chn,
                                         uint8_t setType)
{
    if (chn != ND_DL698_REPORT_CHANNEL_PLC) {
        return;
    }
    struct mbase_control_block_t *m = sg_mb(instance);
    nd_mbase_active_report_CMDtype(m) |=
        setType ? ND_REPORT_CMD_3320 : ND_REPORT_CMD_2015;
    retry_clear_range(m, ND_REPORT_RETRY_3320, ND_REPORT_RETRY_2015);
    if (!power_state_on(instance)) {
        nd_mb_save_active_report_state(instance);
    }
}

/* -------------------------------------------------------------------------
 * 698 report storage, follow/event-out & port methods
 * ------------------------------------------------------------------------- */

static int report_storage(void *ctxp, nd_dl698_report_storage_action_t action,
                          uint16_t channel, uint8_t *buffer, uint16_t length)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if ((ctx == NULL) || (REP_RES(ctx) == NULL) || (channel >= 4u)) {
        return -1;
    }
    uint16_t id = (uint16_t)(Report3320_OADList1 + channel);
    int rc = (action == ND_DL698_REPORT_STORAGE_READ)
                 ? sg_param_read(REP_RES(ctx), id, buffer, length)
                 : sg_param_write(REP_RES(ctx), id, buffer, length);
    return (rc < 0) ? -1 : 0;
}

static __attribute__((noinline)) int report_channel_enabled_ctx(
    nd_dl698_report_ctx_t *ctx, uint16_t channel)
{
    uint8_t buf[13];
    if ((ctx == NULL) || (REP_RES(ctx) == NULL)
        || (sg_param_read(REP_RES(ctx), Report_channel, buf, sizeof(buf)) < 0)) {
        return 0;
    }
    return nd_report_channel_enabled(channel, buf, sizeof(buf));
}

static int follow_report_enabled_ctx(nd_dl698_report_ctx_t *ctx)
{
    return (ctx != NULL)
           && (report_param_u8(REP_RES(ctx), FollowReport_en, 0u) == 1u);
}

static __attribute__((noinline)) int follow_latest_ctx(
    nd_dl698_report_ctx_t *ctx, const nd_dl698_report_list_t *list,
    uint32_t *oad)
{
    if (list == NULL) {
        return 0;
    }
    for (uint8_t i = 0; i < list->count; i++) {
        if (read_event_report_flag_mode(ctx->instance, list->oad[i], 1)
            == ND_REPORT_MODE_FOLLOW) {
            *oad = list->oad[i];
            return 1;
        }
    }
    return 0;
}

static __attribute__((noinline)) uint32_t follow_2015_mask_ctx(
    nd_dl698_report_ctx_t *ctx, uint16_t channel)
{
    if (read_event_report_flag_mode(ctx->instance, ND_REPORT_2015_OAD, 1)
        != ND_REPORT_MODE_FOLLOW) {
        return 0;
    }
    return nd_mbase_report_2015state(sg_mb(ctx->instance))[channel];
}

/* Concrete EVENT_OUT helper called directly by both report_state(EVENT_OUT)
 * and event_out_ctx(). Keeping it separate from report_state() breaks the old
 * call-graph cycle with CONFIRM_2015 -> report_stat_reset_from_698. */
static __attribute__((noinline)) void report_event_out(
    nd_dl698_report_ctx_t *ctx, const nd_dl698_report_list_t *list)
{
    if (ctx->piid_pending != 0u) {
        ctx->piid_pending = 0u;
        nd_mbase_report_piid(sg_mb(ctx->instance))++;
    }
    if (REP_PLAT(ctx) == NULL) {
        return;
    }
    bool active = false;
    if (follow_report_enabled_ctx(ctx)
        && report_channel_enabled_ctx(ctx, ND_DL698_REPORT_CHANNEL_PLC)) {
        uint32_t latest = 0;
        (void)follow_latest_ctx(ctx, list, &latest);
        uint32_t mask2015 =
            follow_2015_mask_ctx(ctx, ND_DL698_REPORT_CHANNEL_PLC);
        active = (latest != 0u) || (mask2015 != 0u);
    }
    nd_platform_event_output_set(REP_PLAT(ctx), active);
}

static __attribute__((noinline)) void report_state_update(
    nd_dl698_report_ctx_t *ctx, uint32_t mask)
{
    void *instance = ctx->instance;
    struct mbase_control_block_t *m = sg_mb(instance);
    if (nd_report_2015_enabled(nd_mbase_report_2015mode(m), mask)) {
        for (uint8_t i = 0; i < 4u; i++) {
            nd_mbase_report_2015state(m)[i] |= mask;
        }
        if (read_event_report_flag_mode(instance, ND_REPORT_2015_OAD, 1)
            == ND_REPORT_MODE_ACTIVE) {
            active_report_normal_CMD_set(instance, ND_DL698_REPORT_CHANNEL_PLC,
                                         0);
        }
    }
}

static __attribute__((noinline)) int list_read(
    nd_dl698_report_ctx_t *ctx, uint16_t channel, uint8_t *buffer,
    nd_dl698_report_list_t *list)
{
    if (report_storage(ctx, ND_DL698_REPORT_STORAGE_READ, channel, buffer,
                       ND_STG_REPORT_LIST_BYTES)
        != 0) {
        return -1;
    }
    return nd698_report_list_parse(
        list, (nd_span_t){ buffer, ND_STG_REPORT_LIST_BYTES });
}

static int list_write(stategrid_context_t *sg, nd_dl698_report_ctx_t *ctx,
                      uint16_t channel, const nd_dl698_report_list_t *list)
{
    uint8_t *buffer = sg->work.work.report.wire;
    uint16_t length = nd698_report_list_encode(
        list, (nd_mut_span_t){ buffer, ND_STG_REPORT_LIST_BYTES, 0 });
    if (length == 0u) {
        return -1;
    }
    return report_storage(ctx, ND_DL698_REPORT_STORAGE_WRITE, channel, buffer,
                          length);
}

static __attribute__((noinline)) void event_out_ctx(
    void *instance, nd_dl698_report_ctx_t *ctx)
{
    stategrid_context_t *sg = instance;
    nd_dl698_report_list_t *list = &sg->work.work.report.list;
    const nd_dl698_report_list_t *list_ptr = NULL;
    if (list_read(ctx, ND_DL698_REPORT_CHANNEL_PLC, sg->work.work.report.wire,
                  list)
        == 0) {
        list_ptr = list;
    }
    report_event_out(ctx, list_ptr);
}

static void report_poll_state(nd_dl698_report_ctx_t *ctx, uint32_t mask,
                              int active)
{
    struct mbase_control_block_t *m = sg_mb(ctx->instance);
    uint32_t old = nd_mbase_report_2015state_cache(m);
    uint32_t cur = active ? (old | mask) : (old & ~mask);
    nd_mbase_report_2015state_cache(m) = cur;
    if (active && (old != cur)) {
        report_645state_judge(ctx->instance, mask);
        report_state_update(ctx, mask);
    }
}

static __attribute__((noinline)) int report_poll(void *ctxp)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if (REP_RTC_CNT(ctx) == NULL) {
        return 0;
    }
    struct mbase_control_block_t *m = sg_mb(ctx->instance);
    uint16_t battery = nd_mbase_voltage_battery(m);
    int bat = -1;
    if (battery < 300u) {
        if (*REP_RTC_CNT(ctx) > 2u) {
            bat = 1;
        } else {
            (*REP_RTC_CNT(ctx))++;
        }
    } else if (battery > 305u) {
        *REP_RTC_CNT(ctx) = 0u;
        bat = 0;
    }
    if (bat >= 0) {
        report_poll_state(ctx, RPT_2015_RTC_BATTERY_LOW, bat);
    }
    int esam = nd_wire_status_to_semantic(nd_mbase_esam_chip_abnormal(m))
               == ND_STATUS_SET;
    report_poll_state(ctx, RPT_2015_ESAM_ERR, esam);
    int memerr = nd_platform_device_error(REP_PLAT(ctx));
    report_poll_state(ctx, RPT_2015_MEMORIZER_ERR, memerr);
    if (memerr) {
        nd_platform_device_error_reported(REP_PLAT(ctx));
    }
    return 0;
}

static int report_next(void *ctxp, const nd_dl698_report_query_t *query,
                       nd_dl698_report_job_t *job)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if ((ctx == NULL) || (query == NULL) || (job == NULL)) {
        return -1;
    }
    nd_report_retry_t retry;
    report_retry_io(ctx->instance, &retry, 0);
    struct mbase_control_block_t *m = sg_mb(ctx->instance);
    nd_report_retry_input_t input = {
        .power_on = (uint8_t)power_state_on(ctx->instance),
        .reset_flag = (REP_RESET(ctx) != NULL) ? *REP_RESET(ctx) : 0u,
        .ac_power_off_sec = (REP_PWROFF(ctx) != NULL)
                                ? (uint8_t)*REP_PWROFF(ctx) : 0u,
        .power_on_sec = nd_mbase_power_on_sec_accum(m),
        .power_on_sec_limit = nd_mbase_active_report_sec_limit(m),
        .power_on_report_delay = nd_mbase_poweron_active_report_dly(m),
    };
    if (query->skip_3011_start) {
        retry.cmdtype &= (uint16_t)~ND_REPORT_CMD_3011_START;
    }
    nd_report_action_t action = nd_report_retry_next(&retry, &input);
    if (((unsigned)action - 1u) > 2u) {
        return 0;
    }
    job->oad = 0;
    job->record_index = 0;
    if (action <= ND_REPORT_ACTION_3011_END) {
        job->kind = (nd_dl698_report_kind_t)action;
        job->oad = ND_REPORT_3011_OAD;
    } else {
        job->kind = ND_DL698_REPORT_NORMAL;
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
    if ((report_param_u8(REP_RES(ctx), ActiveReport_en, 0u) == 0u)
        || !report_channel_enabled_ctx(ctx, ND_DL698_REPORT_CHANNEL_PLC)) {
        return 0;
    }
    void *instance = ctx->instance;
    if ((job->kind == ND_DL698_REPORT_3011_START)
        || (job->kind == ND_DL698_REPORT_3011_END)) {
        uint8_t event_type = (uint8_t)(job->kind == ND_DL698_REPORT_3011_END);
        if (event_type && (nd_report_list_find(list, ND_REPORT_3011_OAD) < 0)) {
            return 0;
        }
        uint8_t rptflag =
            read_event_report_flag_mode(instance, ND_REPORT_3011_OAD, 0);
        uint8_t rptmode =
            read_event_report_flag_mode(instance, ND_REPORT_3011_OAD, 1);
        if (!nd_report_3011_active_allowed(event_type, rptflag, rptmode, 1)
            || (src->rcsd == NULL)
            || (src->rcsd_capacity < (ND_DL698_REPORT_MAX_RCSD + 1u))) {
            return 0;
        }
        src->rcsd[0] = 0;
        if ((get_capture_list(instance, job->oad, src->rcsd, 3) < 0)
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
    struct mbase_control_block_t *m = sg_mb(instance);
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
                    || (read_event_report_flag_mode(instance, oad, 1)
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
        if (read_event_report_flag_mode(instance, ND_REPORT_2015_OAD, 1)
            == ND_REPORT_MODE_ACTIVE) {
            src->mask_2015 =
                nd_mbase_report_2015state(m)[ND_DL698_REPORT_CHANNEL_PLC];
        }
        has_2015 = (src->mask_2015 != 0u);
    }
    nd_report_retry_t retry;
    report_retry_io(instance, &retry, 0);
    int include_3320;
    int include_2015;
    (void)nd_report_retry_normal_prepare(&retry, query->get_data, has_3320,
                                         has_2015, &include_3320,
                                         &include_2015);
    report_retry_io(instance, &retry, 1);
    src->include_3320 = (uint8_t)include_3320;
    src->include_2015 = (uint8_t)include_2015;
    return (include_3320 != 0) || (include_2015 != 0);
}

static int report_commit(void *ctxp, const nd_dl698_report_job_t *job,
                         const nd_dl698_report_query_t *query, int delivered)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if ((ctx == NULL) || (job == NULL) || (query == NULL)) {
        return 0;
    }
    nd_report_retry_t retry;
    report_retry_io(ctx->instance, &retry, 0);
    if ((job->kind == ND_DL698_REPORT_3011_START)
        && !power_state_on(ctx->instance)) {
        nd_report_retry_3011_start_off_sent(&retry, query->get_data, delivered);
        if ((delivered != 0) && (query->get_data != 0u)) {
            report_port_open((stategrid_context_t *)ctx->instance);
            if (REP_FLAG(ctx) != NULL) {
                *REP_FLAG(ctx) = 0xa55au;
            }
        }
    } else if ((job->kind == ND_DL698_REPORT_3011_START)
               || (job->kind == ND_DL698_REPORT_3011_END)) {
        nd_report_retry_3011_sent(
            &retry, (uint8_t)(job->kind == ND_DL698_REPORT_3011_END),
            query->get_data, delivered);
    } else if (job->kind == ND_DL698_REPORT_NORMAL) {
        nd_report_retry_normal_sent(&retry, query->get_data, delivered);
    }
    report_retry_io(ctx->instance, &retry, 1);
    return 0;
}

static int report_follow(void *ctxp, nd_dl698_report_follow_action_t action,
                         uint16_t channel,
                         const nd_dl698_report_list_t *list,
                         nd_dl698_report_value_t *value)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if (action == ND_DL698_REPORT_FOLLOW_ENABLED) {
        return follow_report_enabled_ctx(ctx);
    }
    if (action == ND_DL698_REPORT_CHANNEL_ENABLED) {
        return report_channel_enabled_ctx(ctx, channel);
    }
    if (value == NULL) {
        return 0;
    }
    if (action == ND_DL698_REPORT_LATEST_OAD) {
        return follow_latest_ctx(ctx, list, &value->oad);
    }
    if (action == ND_DL698_REPORT_MASK_2015) {
        value->mask = follow_2015_mask_ctx(ctx, channel);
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
    switch (action) {
    case ND_DL698_REPORT_LIST_ADD: {
        void *instance = ctx->instance;
        uint32_t masked_oad = oad & 0xffff1fffu;
        uint8_t scheme = (uint8_t)(0x07u & (uint8_t)(oad >> 13));
        if (!nd_report_flag_matches(
                read_event_report_flag_mode(instance, oad, 0), scheme)) {
            return 0;
        }
        if (((uint16_t)(oad >> 16) == 0x3013u)
            && (nd_mbase_key_state(sg_mb(instance)) != 0u)) {
            return 0;
        }
        if (nd_report_list_find(list, masked_oad) >= 0) {
            return 0;
        }
        nd_report_list_insert_front(list, masked_oad);
        if ((read_event_report_flag_mode(instance, masked_oad, 1)
             == ND_REPORT_MODE_ACTIVE)
            && (masked_oad != ND_REPORT_3011_OAD)) {
            active_report_normal_CMD_set(instance, (uint8_t)channel, 1);
        }
        return 1;
    }
    case ND_DL698_REPORT_LIST_REMOVE: {
        uint32_t masked_oad = oad & 0xffff1fffu;
        uint8_t variants = remove_variants != 0u ? remove_variants : 1u;
        uint8_t changed = 0;
        for (uint8_t k = 0; k < variants; k++) {
            if (nd_report_list_remove(
                    list, nd_report_3320_variant(masked_oad, k))) {
                changed = 1;
            }
        }
        return changed;
    }
    case ND_DL698_REPORT_LIST_ACTIVE_CONFIRM: {
        uint8_t i = 0;
        uint8_t removed = 0;
        while (i < list->count) {
            if ((list->oad[i] != ND_REPORT_3011_OAD)
                && (read_event_report_flag_mode(ctx->instance, list->oad[i], 1)
                    == ND_REPORT_MODE_ACTIVE)) {
                (void)report_stat_reset_from_3320_698(ctx->instance,
                                                      list->oad[i]);
                (void)nd_report_list_remove_at(list, i);
                removed = 1;
            } else {
                i++;
            }
        }
        if (removed != 0u) {
            ctx->piid_pending = 1u;
        }
        return removed;
    }
    case ND_DL698_REPORT_LIST_CONFIRM_DONE: {
        int is_3011 = ((uint16_t)(oad >> 16) == 0x3011u);
        (void)report_stat_reset_from_3320_698(ctx->instance, oad);
        if ((channel == ND_DL698_REPORT_CHANNEL_PLC) && is_3011) {
            struct mbase_control_block_t *m = sg_mb(ctx->instance);
            nd_mbase_active_report_CMDtype(m) &=
                (uint16_t)~ND_REPORT_CMD_3011_END;
            nd_mbase_active_report_retry_cnt(m)[ND_REPORT_RETRY_3011_END] = 0;
        }
        if (is_3011) {
            ctx->piid_pending = 1u;
        }
        return 1;
    }
    default:
        return 0;
    }
}

static int report_state(void *ctxp, nd_dl698_report_state_action_t action,
                        uint32_t mask, const nd_dl698_report_list_t *list)
{
    nd_dl698_report_ctx_t *ctx = ctxp;
    if (action == ND_DL698_REPORT_STATE_UPDATE_2015) {
        report_state_update(ctx, mask);
        return 1;
    }
    if (action == ND_DL698_REPORT_STATE_CONFIRM_2015) {
        struct mbase_control_block_t *m = sg_mb(ctx->instance);
        if (nd_mbase_report_2015state(m)[ND_DL698_REPORT_CHANNEL_PLC] == 0u) {
            return 0;
        }
        nd_mbase_report_2015state(m)[ND_DL698_REPORT_CHANNEL_PLC] = 0u;
        nd_mbase_active_report_CMDtype(m) &= (uint16_t)~ND_REPORT_CMD_2015;
        nd_mbase_active_report_retry_cnt(m)[ND_REPORT_RETRY_2015] = 0u;
        (void)report_stat_reset_from_698(ctx->instance, 0xFFFFFFFFu);
        ctx->piid_pending = 1u;
        return 1;
    }
    if (action == ND_DL698_REPORT_STATE_EVENT_OUT) {
        report_event_out(ctx, list);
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

const nd_dl698_report_port_t *dl698_report_port(void)
{
    return &report_port;
}

/* -------------------------------------------------------------------------
 * Target-side 698 report adapters (dl698_report_adapter.h)
 * ------------------------------------------------------------------------- */

void stategrid_event_out_check(void *instance)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    if (ctx != NULL) {
        event_out_ctx(instance, ctx);
    }
}

void event_out_check(void *instance)
{
    stategrid_event_out_check(instance);
}

/* add_or_del: 1 add, 0 remove one variant, 0xFF remove four variants. */
static __attribute__((noinline)) int list_update_ctx(
    void *instance, nd_dl698_report_ctx_t *ctx, uint8_t channel,
    uint8_t add_or_del, uint32_t oad)
{
    stategrid_context_t *sg = instance;
    nd_dl698_report_list_t *list = &sg->work.work.report.list;
    if (list_read(ctx, channel, sg->work.work.report.wire, list) != 0) {
        return 0;
    }
    nd_dl698_report_list_action_t action = ND_DL698_REPORT_LIST_ADD;
    uint16_t list_channel = channel;
    uint8_t variants = 0;
    if (add_or_del != 1u) {
        action = ND_DL698_REPORT_LIST_REMOVE;
        list_channel = 0;
        variants = (add_or_del == 0xFFu) ? 4u : 1u;
    }
    if (!report_list(ctx, action, list_channel, oad, variants, list)) {
        return 1;
    }
    return list_write(sg, ctx, channel, list) == 0;
}

void stategrid_report_3320_list_add(void *instance, uint32_t oad)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    if (ctx == NULL) {
        return;
    }
    for (uint8_t i = 0; i < 4u; i++) {
        (void)list_update_ctx(instance, ctx, i, 1u, oad);
    }
    event_out_ctx(instance, ctx);
}

static __attribute__((noinline)) uint8_t list_confirmed_ctx(
    void *instance, nd_dl698_report_ctx_t *ctx, uint8_t channel, uint32_t oad,
    uint8_t confirm_sub_event)
{
    if (!list_update_ctx(instance, ctx, channel,
                         (confirm_sub_event == 0xFFu) ? 0xFFu : 0u, oad)) {
        return 0;
    }
    (void)report_list(ctx, ND_DL698_REPORT_LIST_CONFIRM_DONE, channel, oad, 0,
                      NULL);
    event_out_ctx(instance, ctx);
    return 1;
}

uint8_t stategrid_report_3320_list_confirmed(void *instance, uint8_t channel,
                                             uint32_t oad,
                                             uint8_t confirm_sub_event)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    return (ctx != NULL)
               ? list_confirmed_ctx(instance, ctx, channel, oad,
                                    confirm_sub_event)
               : 0u;
}

uint8_t stategrid_report_3320_list_confirmed_all_channel(void *instance,
                                                         uint32_t oad)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    if (ctx == NULL) {
        return 0;
    }
    uint32_t base = oad & 0xffff0000u;
    int is24 = (get_event_oad_class(base) == 24u);
    uint32_t target = base + (is24 ? 0x00000600u : 0x00000200u);
    uint8_t sub = is24 ? 0xFFu : 0u;
    for (uint8_t i = 0; i < 4u; i++) {
        (void)list_confirmed_ctx(instance, ctx, i, target, sub);
    }
    return 1;
}

void stategrid_report_2015_state_judge(void *instance)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    if (ctx != NULL) {
        (void)report_poll(ctx);
        event_out_ctx(instance, ctx);
    }
}

uint8_t stategrid_report_2015_state_update(void *instance, uint32_t mask)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    if (ctx == NULL) {
        return 0;
    }
    report_state_update(ctx, mask);
    event_out_ctx(instance, ctx);
    return 1;
}

void stategrid_report_2015_state_clear(void *instance)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    if (ctx == NULL) {
        return;
    }
    uint8_t empty[1] = { 0 };
    struct mbase_control_block_t *m = sg_mb(ctx->instance);
    for (uint8_t i = 0; i < 4u; i++) {
        nd_mbase_report_2015state(m)[i] = 0u;
        (void)report_storage(ctx, ND_DL698_REPORT_STORAGE_WRITE, i, empty,
                             sizeof(empty));
    }
    nd_mb_save_report_2015_state(ctx->instance);
    nd_mbase_report_2015state_cache(m) = 0u;
    event_out_ctx(instance, ctx);
}

/* -------------------------------------------------------------------------
 * 645 report status/mode synchronization (fr_645_report.h)
 * ------------------------------------------------------------------------- */

/* Compact 60-byte 698<->645 report map:
 * - mode bit 7 (REPORT_TYPE_2015) set: key is the 2015 status bit index
 *   (oad = 1u << key).
 * - mode bit 7 clear: key == 0xFF -> 0xFF310000u, key == 0x05 -> 0x30050700u,
 *   otherwise 0x30000200u | (key << 16). */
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

static __attribute__((noinline)) int stat_645_io(void *instance, uint8_t write)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *stat = nd_mbase_report_stat_645(sg_mb(instance));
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
    return stat_645_io(instance, 1u);
}

int report_645stat_recover(void *instance)
{
    return stat_645_io(instance, 0u);
}

int report_645stat_clear(void *instance)
{
    memset(nd_mbase_report_stat_645(sg_mb(instance)), 0, 108);
    (void)stat_645_io(instance, 1u);
    return 0;
}

static __attribute__((noinline)) void mode645_update(
    void *instance, uint8_t for_2015, uint32_t key, uint8_t value)
{
    struct mbase_control_block_t *m = sg_mb(instance);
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
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    sg_ee_region_io(port, SG_EE_STATIC,
                    (uint16_t)nd_mbase_offset_report_mode_645(),
                    (uint8_t *)nd_mbase_report_mode_645(m), 8, 1);
    stategrid_event_out_check(instance);
}

void report_mode_set_from_645(void *instance, uint8_t *report_mode)
{
    struct mbase_control_block_t *m = sg_mb(instance);
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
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
            (void)set_event_report_flag_mode(instance, oad, value, 0);
        }
    }
    sg_ee_region_io(port, SG_EE_STATIC,
                    (uint16_t)nd_mbase_offset_report_2015mode(),
                    (uint8_t *)&nd_mbase_report_2015mode(m), 4, 1);
    stategrid_event_out_check(instance);
}

void report_2015mode_set_from_698(void *instance)
{
    mode645_update(instance, 1u, 0u, 0u);
}

void report_3320flag_set_from_698(void *instance, uint32_t oad, uint8_t value)
{
    if (value == 2u) {
        return;
    }
    mode645_update(instance, 0u, oad, value);
}

static __attribute__((noinline)) void stat_clear_entry(
    uint8_t *stat, uint8_t *cache, uint8_t state_cnt645)
{
    stat[12u + state_cnt645] = 0u;
    bitmap_set_bit(stat, state_cnt645, 0u);
    bitmap_set_bit(cache, state_cnt645, 0u);
}

static __attribute__((noinline)) void stat_commit(
    void *instance, struct mbase_control_block_t *m)
{
    (void)stat_645_io(instance, 1u);
    nd_mbase_report_stat_already_read645(m) = 0u;
    stategrid_event_out_check(instance);
}

void report_645state_judge(void *instance, uint32_t OAD_State698)
{
    struct mbase_control_block_t *m = sg_mb(instance);
    uint8_t *stat = nd_mbase_report_stat_645(m);
    if (OAD_State698 == ND_REPORT_3011_OAD) {
        uint8_t rptflag = read_event_report_flag_mode(instance, OAD_State698, 0);
        uint8_t rptmode = read_event_report_flag_mode(instance, OAD_State698, 1);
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
        (void)stat_645_io(instance, 1u);
    }
    stategrid_event_out_check(instance);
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
    struct mbase_control_block_t *m = sg_mb(instance);
    stat_clear_entry(nd_mbase_report_stat_645(m),
                     nd_mbase_report_stat_read_cache645(m), state);
    stat_commit(instance, m);
    return true;
}

uint8_t report_645stat_reset_from_645(void *instance, uint8_t state_cnt645)
{
    int idx = report_map_find(state_cnt645, 2u);
    if (idx < 0) {
        return false;
    }
    uint8_t mode = report_map[idx].mode;
    uint32_t oad = report_map_oad_of(&report_map[idx]);
    if ((mode & REPORT_TYPE_2015) != 0u) {
        struct mbase_control_block_t *m = sg_mb(instance);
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
        value = stategrid_report_3320_list_confirmed(instance, i, oad, 0);
    }
    return value;
}

uint8_t report_stat_reset_from_698(void *instance, uint32_t State2015_698)
{
    struct mbase_control_block_t *m = sg_mb(instance);
    uint8_t *stat = nd_mbase_report_stat_645(m);
    uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
    for (uint8_t i = 0; i < REPORT_MAP_NUM; i++) {
        uint8_t mode = report_map[i].mode;
        if (((mode & REPORT_TYPE_2015) != 0u)
            && ((State2015_698 & report_map_oad_of(&report_map[i])) != 0u)) {
            stat_clear_entry(stat, cache, report_state_of(mode));
        }
    }
    stat_commit(instance, m);
    return true;
}

void report_645state_reset_sec_judge(void *instance)
{
    struct mbase_control_block_t *m = sg_mb(instance);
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
            (void)report_645stat_reset_from_645(instance, bit);
        }
    }
    stat_commit(instance, m);
}

void report_state_read_pro(void *instance, uint8_t *buff, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = sg_mb(instance);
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
    uint8_t delay = report_param_u8(port, ReportRstTime, 0x30u);
    uint16_t sec = (uint16_t)(60u * bcd_to_hex(delay));
    if (sec == 0u) {
        sec = 1u;
    }
    nd_mbase_report_reset_sec_cnt_645(m) = sec;
}

int report_push_data_judge(void *instance, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    if ((report_param_u8(port, MeterRunWord, 0u) & 0x04u) == 0u) {
        return -1;
    }
    uint8_t *stat = nd_mbase_report_stat_645(sg_mb(instance));
    uint8_t any = 0;
    for (uint8_t i = 0; i < 12u; i++) {
        any |= stat[i];
    }
    if (any == 0u) {
        return -1;
    }
    uint8_t length = 0;
    report_state_read_pro(instance, databuf, &length);
    return (int)length;
}

/* Direct zero-vtable 698 report engine hooks for stategrid_single. */
#define SG_REPORT_LIST_BYTES (1u + ND_DL698_REPORT_LIST_MAX * 4u)
static uint8_t *sg_put_head_u32(uint8_t *p, const uint8_t *hdr, uint8_t hlen,
                                uint32_t v)
{
    memcpy(p, hdr, hlen);
    p += hlen;
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
    return p + 4;
}

static int sg_read_list(nd_dl698_report_ctx_t *ctx, uint16_t channel,
                        uint8_t *buf, nd_dl698_report_list_t *list)
{
    if (report_storage(ctx, ND_DL698_REPORT_STORAGE_READ, channel, buf,
                       SG_REPORT_LIST_BYTES) != 0) {
        return -1;
    }
    return nd698_report_list_parse(list, (nd_span_t){ buf, SG_REPORT_LIST_BYTES });
}

static int sg_save_list(nd_dl698_report_ctx_t *ctx,
                        const nd_dl698_report_list_t *list, uint8_t *buf)
{
    return (nd698_report_list_encode(list, (nd_mut_span_t){ buf, SG_REPORT_LIST_BYTES, 0 }) != 0u)
           && (report_storage(ctx, ND_DL698_REPORT_STORAGE_WRITE,
                              ND_DL698_REPORT_CHANNEL_PLC, buf,
                              SG_REPORT_LIST_BYTES) == 0);
}

__attribute__((noinline)) int nd698_report_follow(const nd698_engine_bind_t *bind,
                                                  uint8_t channel, nd_mut_span_t out)
{
    static const uint8_t head_follow_oad[] = { 0x33, 0x20, 0x02, 0x01, 0x01, ND698_TYPE_OAD };
    static const uint8_t head_2015[] = { 0x20, 0x15, 0x02, 0x00, 0x01, ND698_TYPE_BIT_STRING, 0x20 };
    nd_dl698_report_ctx_t *ctx = (bind != NULL) ? (nd_dl698_report_ctx_t *)bind->report_ctx : NULL;
    nd_dl698_report_list_t *list;
    uint8_t *buffer;
    uint32_t latest_oad = 0u, mask_2015 = 0u;
    uint8_t num = 0u, has_oad = 0u;

    if ((bind == NULL) || (ctx == NULL) || (out.ptr == NULL)
        || (bind->scratch.ptr == NULL) || (bind->scratch.cap < SG_REPORT_LIST_BYTES)
        || ((bind->meter != NULL) && (nd_mb_get_valid(bind->meter) == 0))
        || (report_channel_enabled_ctx(ctx, channel) == 0)
        || (follow_report_enabled_ctx(ctx) == 0)) {
        return 0;
    }
    list = &((stategrid_context_t *)ctx->instance)->work.work.report.list;
    buffer = bind->scratch.ptr;
    if ((sg_read_list(ctx, channel, buffer, list) == 0)
        && (follow_latest_ctx(ctx, list, &latest_oad) != 0)
        && (latest_oad != 0u)) {
        num++;
        has_oad = 1u;
    }
    mask_2015 = follow_2015_mask_ctx(ctx, channel);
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
    p[0] = 0x01; p[1] = 0x01; p[2] = num; p += 3;
    if (has_oad != 0u) {
        p = sg_put_head_u32(p, head_follow_oad, sizeof(head_follow_oad), latest_oad);
    }
    if (mask_2015 != 0u) {
        (void)sg_put_head_u32(p, head_2015, sizeof(head_2015), mask_2015);
    }
    return (int)(out.len + len);
}

static __attribute__((noinline)) int sg_report_build_job(
    const nd698_engine_bind_t *bind, nd_dl698_report_ctx_t *ctx,
    const nd_dl698_report_job_t *job, const nd_dl698_report_query_t *query,
    nd_mut_span_t apdu)
{
    nd_dl698_report_source_t src;
    nd_dl698_report_list_t *list = &((stategrid_context_t *)ctx->instance)->work.work.report.list;
    uint8_t *list_buffer = bind->scratch.ptr;
    const nd_dl698_report_list_t *list_ptr = NULL;
    uint8_t random[12] = { 0 };
    uint8_t mac[4] = { 0 };
    uint8_t abnormal = 0u, piid = 0u;
    int len = 0;

    if ((list_buffer == NULL) || (bind->scratch.cap < SG_REPORT_LIST_BYTES)) {
        goto done;
    }
    if (sg_read_list(ctx, ND_DL698_REPORT_CHANNEL_PLC, list_buffer, list) == 0) {
        list_ptr = list;
    }
    src = (nd_dl698_report_source_t){ 0 };
    src.items = (uint32_t *)list_buffer;
    src.rcsd = (uint32_t *)list_buffer;
    src.items_capacity = ND_DL698_REPORT_LIST_MAX;
    src.rcsd_capacity = (uint8_t)(ND_DL698_REPORT_MAX_RCSD + 1u);
    if (report_source(ctx, job, query, list_ptr, &src) <= 0) {
        goto done;
    }
    if (bind->meter != NULL) {
        piid = (uint8_t)nd_mb_get_report_piid(bind->meter);
        abnormal = (uint8_t)(nd_mb_get_esam_chip_abnormal(bind->meter) == 1);
        nd_mb_get_report_random_data(bind->meter, random, 12);
    }
    if (job->kind == ND_DL698_REPORT_NORMAL) {
        len = nd698_report_normal_body(bind, piid, &src, apdu);
    } else if ((job->kind == ND_DL698_REPORT_3011_START) || (job->kind == ND_DL698_REPORT_3011_END)) {
        len = nd698_report_3011_body(bind, (uint8_t)(job->kind == ND_DL698_REPORT_3011_END),
                                     piid, &src, apdu);
    }
    if ((len > 0) && (job->kind != ND_DL698_REPORT_3011_START)) {
        uint16_t total = (uint16_t)len;
        if (abnormal == 0u) {
            uint8_t first_len = apdu.ptr[2];
            uint16_t inner = (first_len & 0x80u) != 0u
                                 ? (uint16_t)(3u + (uint16_t)(first_len & 0x7Fu))
                                 : 3u;
            if (inner < total) {
                nd_dl698_esam_sign_req_t req = { apdu.ptr + inner, (uint16_t)(total - inner), mac, sizeof(mac) };
                nd_dl698_esam_sign_rsp_t rsp = { 0, 0 };
#ifdef __arm__
                (void)nd698_link_esam_report_sign(bind->meter, &req, &rsp);
#else
                if ((bind->esam_port != NULL) && (bind->esam_port->report_sign != NULL)) {
                    (void)bind->esam_port->report_sign(bind->esam_ctx, &req, &rsp);
                } else {
                    (void)nd698_link_esam_report_sign(bind->esam_ctx, &req, &rsp);
                }
#endif
            }
        }
        len = (nd698_report_append_tail(apdu, &total, abnormal, random, mac) == 0) ? (int)total : 0;
    }
done:
    (void)report_commit(ctx, job, query, len > 0);
    return len;
}

int nd698_report_poll(const nd698_engine_bind_t *bind, uint32_t now_seconds,
                      nd_mut_span_t out)
{
    nd_dl698_report_ctx_t *ctx = (bind != NULL) ? (nd_dl698_report_ctx_t *)bind->report_ctx : NULL;
    nd_dl698_report_query_t query = { 1, 0 };
    nd_dl698_report_job_t job;
    int status, len;
    (void)now_seconds;
    if ((bind == NULL) || (ctx == NULL) || (out.ptr == NULL)) {
        return -1;
    }
    status = report_next(ctx, &query, &job);
    if (status <= 0) {
        return (status < 0) ? -1 : 0;
    }
    len = sg_report_build_job(bind, ctx, &job, &query, out);
    if ((len <= 0) && (bind->meter != NULL) && (nd_mb_get_power_state(bind->meter) == 1)
        && (job.kind != ND_DL698_REPORT_NORMAL)) {
        query.skip_3011_start = 1;
        status = report_next(ctx, &query, &job);
        len = ((status > 0) && (job.kind == ND_DL698_REPORT_NORMAL))
                  ? sg_report_build_job(bind, ctx, &job, &query, out) : 0;
    }
    return (len > 0) ? len : 0;
}

__attribute__((noinline)) nd698_result_t nd698_report_response(
    const nd698_engine_bind_t *bind, const nd698_request_t *request)
{
    nd698_result_t result = { ND698_STATUS_ERROR, DAR_OTHERS_ERROR };
    nd_dl698_report_ctx_t *ctx = (bind != NULL) ? (nd_dl698_report_ctx_t *)bind->report_ctx : NULL;
    nd_dl698_report_list_t list;
    uint8_t *buffer;
    const nd_dl698_report_list_t *list_ptr = NULL;

    if ((bind == NULL) || (ctx == NULL) || (request == NULL)
        || (bind->scratch.ptr == NULL) || (bind->scratch.cap < SG_REPORT_LIST_BYTES)) {
        return result;
    }
    buffer = bind->scratch.ptr;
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
    const uint8_t *p = request->oads.ptr + 1u;
    for (uint8_t i = 0; i < count; i++, p += 4) {
        uint32_t oad = nd698_read_u32_be(p);
        if (oad == 0x20150200u) {
            if (report_state(ctx, ND_DL698_REPORT_STATE_CONFIRM_2015, 0, NULL) == 0) {
                return (nd698_result_t){ ND698_STATUS_SILENT, 0 };
            }
        } else if ((oad | 1u) == 0x33200201u) {
            if ((sg_read_list(ctx, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list) == 0)
                && (report_list(ctx, ND_DL698_REPORT_LIST_ACTIVE_CONFIRM, 0, 0, 0, &list) != 0)) {
                (void)sg_save_list(ctx, &list, buffer);
            }
        } else if (oad == 0x30110201u) {
            uint32_t frame_oad = oad & 0xffffff00u;
            if ((sg_read_list(ctx, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list) == 0)
                && ((report_list(ctx, ND_DL698_REPORT_LIST_REMOVE, 0, frame_oad, 1, &list) == 0)
                    || sg_save_list(ctx, &list, buffer))) {
                (void)report_list(ctx, ND_DL698_REPORT_LIST_CONFIRM_DONE,
                                  ND_DL698_REPORT_CHANNEL_PLC, frame_oad, 0, NULL);
            }
        }
    }
    if (sg_read_list(ctx, ND_DL698_REPORT_CHANNEL_PLC, buffer, &list) == 0) {
        list_ptr = &list;
    }
    (void)report_state(ctx, ND_DL698_REPORT_STATE_EVENT_OUT, 0, list_ptr);
    return (nd698_result_t){ ND698_STATUS_SILENT, 0 };
}
