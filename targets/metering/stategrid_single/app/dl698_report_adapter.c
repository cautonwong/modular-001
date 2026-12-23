#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"

#include <stddef.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/protocol/dl698/nd698_report.h"
#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

/* Legacy 3320 list storage is one count octet plus 60 little-endian OADs. */
#define ND_STG_REPORT_LIST_BYTES (1u + ND_DL698_REPORT_LIST_MAX * 4u)

static nd_dl698_report_ctx_t *report_ctx_ready(void *instance)
{
    stategrid_context_t *sg = instance;
    if (sg == NULL) {
        return NULL;
    }
    nd_dl698_report_ctx_t *ctx = sg->dl698_report_ctx;
    if ((ctx == NULL) || (ctx->instance == NULL)) {
        return NULL;
    }
    return ctx;
}

/* The 3320 list work runs on the instance work area, never on the stack: the
 * list decode/encode buffer and the decoded list are the report member. */
static uint8_t *report_wire(void *instance)
{
    return ((stategrid_context_t *)instance)->work.work.report.wire;
}

static nd_dl698_report_list_t *report_list_scratch(void *instance)
{
    return &((stategrid_context_t *)instance)->work.work.report.list;
}

static int list_read(nd_dl698_report_ctx_t *ctx, uint16_t channel,
                     uint8_t *buffer, nd_dl698_report_list_t *list)
{
    if (dl698_report_port()->storage(ctx, ND_DL698_REPORT_STORAGE_READ,
                                     channel, buffer,
                                     ND_STG_REPORT_LIST_BYTES) != 0) {
        return -1;
    }
    return nd698_report_list_parse(
        list, (nd_span_t){ buffer, ND_STG_REPORT_LIST_BYTES });
}

static int list_write(void *instance, nd_dl698_report_ctx_t *ctx,
                      uint16_t channel, const nd_dl698_report_list_t *list)
{
    uint8_t *buffer = report_wire(instance);
    uint16_t length;

    length = nd698_report_list_encode(
        list, (nd_mut_span_t){ buffer, ND_STG_REPORT_LIST_BYTES, 0 });
    if (length == 0u) {
        return -1;
    }
    return dl698_report_port()->storage(ctx, ND_DL698_REPORT_STORAGE_WRITE,
                                        channel, buffer, length);
}
static void event_out_ctx(void *instance, nd_dl698_report_ctx_t *ctx)
{
    nd_dl698_report_list_t *list = report_list_scratch(instance);
    uint8_t *buffer = report_wire(instance);
    const nd_dl698_report_list_t *list_ptr = NULL;
    if (list_read(ctx, ND_DL698_REPORT_CHANNEL_PLC, buffer, list) == 0) {
        list_ptr = list;
    }
    (void)dl698_report_port()->state(ctx, ND_DL698_REPORT_STATE_EVENT_OUT, 0,
                                     list_ptr);
}

static void event_out(void *instance)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    if (ctx != NULL) {
        event_out_ctx(instance, ctx);
    }
}

void stategrid_event_out_check(void *instance)
{
    event_out(instance);
}

/* add_or_del: 1 add, 0 remove one variant, 0xFF remove four variants. */
static int list_update_ctx(void *instance, nd_dl698_report_ctx_t *ctx,
                           uint8_t channel, uint8_t add_or_del, uint32_t oad)
{
    const nd_dl698_report_port_t *port = dl698_report_port();
    nd_dl698_report_list_t *list = report_list_scratch(instance);
    uint8_t *buffer = report_wire(instance);
    if (list_read(ctx, channel, buffer, list) != 0) {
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
    int changed = port->list(ctx, action, list_channel, oad, variants, list);
    if (!changed) {
        return 1;
    }
    return list_write(instance, ctx, channel, list) == 0;
}

static int list_update(void *instance, uint8_t channel, uint8_t add_or_del,
                       uint32_t oad)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    if (ctx == NULL) {
        return 0;
    }
    return list_update_ctx(instance, ctx, channel, add_or_del, oad);
}

void stategrid_report_3320_list_add(void *instance, uint32_t oad)
{
    for (uint16_t i = 0; i < 4u; i++) {
        (void)list_update(instance, (uint8_t)i, 1u, oad);
    }
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    if (ctx != NULL) {
        event_out_ctx(instance, ctx);
    }
}

uint8_t stategrid_report_3320_list_confirmed(void *instance, uint8_t channel,
                                             uint32_t oad,
                                             uint8_t confirm_sub_event)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);

    if (ctx == NULL) {
        return 0;
    }
    if (confirm_sub_event != 0xFFu) {
        confirm_sub_event = 0;
    }
    if (!list_update_ctx(instance, ctx, channel, confirm_sub_event, oad)) {
        return 0;
    }
    (void)dl698_report_port()->list(ctx, ND_DL698_REPORT_LIST_CONFIRM_DONE,
                                    channel, oad, 0, NULL);
    event_out_ctx(instance, ctx);
    return 1;
}

uint8_t stategrid_report_3320_list_confirmed_all_channel(void *instance,
                                                         uint32_t oad)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    nd_dl698_report_value_t value = { 0 };
    uint16_t i;

    if (ctx == NULL) {
        return 0;
    }
    value.oad = oad;
    if (!dl698_report_port()->follow(ctx, ND_DL698_REPORT_CONFIRM_VARIANT, 0,
                                     NULL, &value)) {
        return 0;
    }
    for (i = 0; i < 4u; i++) {
        (void)stategrid_report_3320_list_confirmed(instance, (uint8_t)i,
                                                   value.oad, value.sub);
    }
    return 1;
}

void stategrid_report_2015_state_judge(void *instance)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);

    if (ctx == NULL) {
        return;
    }
    (void)dl698_report_port()->poll(ctx);
    event_out_ctx(instance, ctx);
}

uint8_t stategrid_report_2015_state_update(void *instance, uint32_t mask)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);

    if (ctx == NULL) {
        return 0;
    }
    (void)dl698_report_port()->state(ctx, ND_DL698_REPORT_STATE_UPDATE_2015,
                                     mask, NULL);
    event_out_ctx(instance, ctx);
    return 1;
}

void stategrid_report_2015_state_clear(void *instance)
{
    nd_dl698_report_ctx_t *ctx = report_ctx_ready(instance);
    uint8_t empty[1] = { 0 };
    uint16_t i;

    if (ctx == NULL) {
        return;
    }
    struct mbase_control_block_t *m = ((stategrid_context_t *)ctx->instance)->mbase;
    for (i = 0; i < 4u; i++) {
        nd_mbase_report_2015state(m)[i] = 0;
        (void)dl698_report_port()->storage(ctx, ND_DL698_REPORT_STORAGE_WRITE,
                                           i, empty, sizeof(empty));
    }
    nd_mb_save_report_2015_state(ctx->instance);
    nd_mbase_report_2015state_cache(m) = 0;
    event_out_ctx(instance, ctx);
}
