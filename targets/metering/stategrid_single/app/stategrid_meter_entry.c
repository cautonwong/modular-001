#include "targets/metering/stategrid_single/board/time_link_instance.h"
#include "targets/metering/stategrid_single/board/uart_driver.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_frame.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_connect_security_port.h"
#include "targets/metering/stategrid_single/security/dl698_esam_port.h"
#include "components/core/ports/pipeline_view.h"
#include "wiring/wiring_stategrid.h"
#include "components/core/utils/utils.h"
#include "components/core/bus/nd_bus.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "targets/metering/stategrid_single/board/meter_config.h"
#include "targets/metering/stategrid_single/board/meter_status.h"
#include "components/profiles/stategrid_single/protocol698/factory_cfg.h"
#include "targets/metering/stategrid_single/app/display/display_data_port.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "components/profiles/stategrid_single/include/event_data_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_object_port.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_record_port.h"
#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_security_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl645_object_port.h"
#include "resource_tool.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/app/app_entry.h"
#include "targets/metering/stategrid_single/app/pids.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/app/ram_budget.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "targets/metering/stategrid_single/board/board_flash.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_layout.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/driver_entry.h"
#include "targets/metering/stategrid_single/app/iar_linker_symbols.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "targets/metering/stategrid_single/app/key_config.h"
#include "targets/metering/stategrid_single/app/uart_timeout.h"
#include "app_core.h"
#include "components/protocol/dl645/nd645_engine.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "domains/power_control/load_control/load_control.h"
#include "components/profiles/stategrid_single/include/demand_adapter.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "targets/metering/stategrid_single/board/board_eeprom.h"
#include "infra/drivers/storage/block/block_ops.h"
#include "components/storage/engine/pulse_snapshot.h"
#include <string.h>

/* The supply callbacks take void *instance; register_* declares a typed
 * instance pointer. The ABI is identical, so match it here. */
typedef int16_t (*resource_supply_fn)(stategrid_context_t *, uint16_t,
                                      uint32_t *, uint32_t *, uint32_t *);
typedef int (*resource_map_fn)(stategrid_context_t *, uint32_t, uint8_t *,
                               uint16_t, void *, uint16_t);


#ifdef ND_FIRMWARE_SIM
int nd_sim_should_stop(stategrid_context_t * instance);
void nd_sim_after_run(stategrid_context_t * instance);
void nd_sim_event(uint8_t from, uint8_t to, uint8_t ctrl, uint16_t len);
void nd_sim_filter(const char *pipeline, uint8_t filter_id, int ret);
void nd_sim_storage_layout(uint32_t used, uint32_t region);
#endif



/* What the pipeline container used to hold: one 698 engine and the inbound
 * and outbound FIFO pair for a serial channel. */
typedef struct
{
    uint8_t id;
    uint8_t channel;
    void *engine;
    void *meter;
    struct fifo_t *in;
    struct fifo_t *out;
    nd_dl698_record_ctx_t record_ctx;
    nd_dl698_report_ctx_t report_ctx;
    nd_dl698_security_ctx_t security_ctx;
    nd_dl698_esam_ctx_t esam_ctx;
    nd_dl698_connect_ctx_t connect_ctx;
    nd698_rx_frame_t shadow;
    nd_mut_span_t rx;
} stategrid_698_link_t;

static stategrid_698_link_t link_4851;
static stategrid_698_link_t link_plc;
static stategrid_698_link_t link_ir;

/* One entry per 698 channel. The 698 block is sized from
 * STG_698_LINK_COUNT, so a link missing from this table has no budget; the
 * static assert keeps the count and the table equal. */
typedef struct
{
    stategrid_698_link_t *link;
    uint8_t id;
    uint8_t uart;
    uint8_t channel;
} stategrid_698_channel_t;

static const stategrid_698_channel_t stategrid_698_channels[] = {
    { &link_4851, STG_PID_RX_698, UART_RS4851_CHL, ND698_CHL_RS485_1 },
    { &link_plc, STG_PID_PLC_RX_698, UART_MODULE_CHL, ND698_CHL_PLC },
    { &link_ir, STG_PID_IR_RX_698, UART_IR_CHL, ND698_CHL_IR },
};

_Static_assert(STG_698_LINK_COUNT
                   == sizeof(stategrid_698_channels)
                          / sizeof(stategrid_698_channels[0]),
               "STG_698_LINK_COUNT must match the 698 channel table");

typedef struct
{
    void *engine;
    void *meter;
    nd645_effect_t effects[4];
} stategrid_645_link_t;

static stategrid_645_link_t ctx_645_server;


/* The engine writes the response APDU at the headroom of the shared frame
 * buffer; the frame builder then prepends the header behind it. Both copies
 * move forward with the destination below the source, so the overlap is safe. */

static void stategrid_698_frame_to_out(stategrid_context_t *instance,
                                       stategrid_698_link_t *link,
                                       const uint8_t *addr, uint8_t addr_len,
                                       uint8_t sa, uint8_t ca, uint8_t ctrl,
                                       uint16_t apdu_len)
{
    nd698_tx_frame_t tx;
    nd_mut_span_t out = { instance->dl698_tx, STG_698_TX_SIZE, 0 };
    const uint8_t *apdu = instance->dl698_tx + STG_698_TX_OFFSET;

    if ((apdu_len == 0) || (link->out == NULL)
        || (nd698_frame_tx_begin(&tx, out, addr, addr_len, sa, ca, ctrl,
                                 apdu_len) != 0)
        || (nd698_frame_tx_apdu(&tx, (nd_span_t){ apdu, apdu_len }) != 0)
        || (nd698_frame_tx_finish(&tx) != 0)) {
        return;
    }
    (void)fifoBuf_putData(link->out, instance->dl698_tx, tx.length);
}

static void stategrid_698_send_response(stategrid_context_t *instance,
                                        stategrid_698_link_t *link)
{
    nd_mut_span_t out = { instance->dl698_tx + STG_698_TX_OFFSET,
                          (uint16_t)(STG_698_TX_SIZE - STG_698_TX_OFFSET), 0 };
    uint8_t tsa[6] = { 0 };
    int length;

    length = nd698_engine_take_response(link->engine, out);
    if (length <= 0) {
        return;
    }
    nd_mb_get_tsa(instance, tsa, sizeof(tsa));
    stategrid_698_frame_to_out(instance, link, tsa, sizeof(tsa),
                               (uint8_t)((sizeof(tsa) - 1u) & 0x0Fu),
                               link->shadow.ca,
                               nd698_engine_response_ctrl(link->engine),
                               (uint16_t)length);
}

/* Legacy receive side effects: the frame proves the channel is alive. */
static void stategrid_698_rx_side_effects(stategrid_context_t *instance,
                                          stategrid_698_link_t *link)
{
    if (link->channel == ND698_CHL_IR) {
        nd_mb_set_backlight_tmr(
            instance, 2 * nd_mb_get_lcd_autodis_list_num(instance)
                          * nd_mb_get_lcd_autodis_keep_sec(instance));
        nd_mb_set_commdisp_ir485(instance, 2);
    } else if (link->channel == ND698_CHL_RS485_1) {
        nd_mb_set_commdisp_ir485(instance, 2);
    } else if (link->channel == ND698_CHL_PLC) {
        nd_mb_set_commdisp_plc(instance, 2);
    }
}

static int stategrid_698_apply_effect(stategrid_context_t *instance,
                                      const nd698_effect_t *effect)
{
    uint16_t channel = effect->channel;
    uint16_t client = effect->client;

    switch (effect->kind) {
    case ND698_EFFECT_CONNECT_SET:
        nd_mb_set_connect_status(instance, channel, client, 1);
        nd_mb_set_current_connect_channel(instance, client, channel);
        nd_mb_set_connect_timeout_cnt(instance, channel, client, 0);
        break;
    case ND698_EFFECT_CONNECT_CLEAR:
        nd_mb_set_connect_status(instance, channel, client, 0);
        nd_mb_set_connect_timeout(instance, channel, client, 0);
        nd_mb_set_esam_connect_timeout(instance, channel, client, 0);
        break;
    case ND698_EFFECT_CONNECT_REJECT:
        nd_mb_set_connect_status(instance, channel, client, 0);
        nd_mb_set_connect_timeout(instance, channel, client, 0);
        break;
    case ND698_EFFECT_CONNECT_DEADLINE:
        nd_mb_set_connect_timeout(instance, channel, client,
                                  (int32_t)effect->value);
        break;
    case ND698_EFFECT_ESAM_DEADLINE:
        nd_mb_set_esam_connect_timeout(instance, channel, client,
                                       (int32_t)effect->value);
        break;
    case ND698_EFFECT_SESSION_TIMEOUT:
        nd_mb_set_connect_status(instance, channel, client, 0);
        nd_mb_set_connect_timeout(instance, channel, client, 0);
        nd_mb_set_esam_connect_timeout(instance, channel, client, 0);
        break;
    case ND698_EFFECT_PROGRAM_LIST_CLEAR:
        return nd_record_storage_clear_program_list(instance, NULL, NULL);
    case ND698_EFFECT_TERM_AUTH_CLEAR:
        nd_mb_set_term_auth_timeout(instance, 0);
        break;
    case ND698_EFFECT_CLIENT_ADDR_SET:
        nd_mb_set_clientaddr(instance, channel, (int32_t)effect->value);
        break;
    default:
        break;
    }
    return 0;
}

static int stategrid_698_apply_effects(stategrid_context_t *instance,
                                       stategrid_698_link_t *link)
{
    nd698_effect_t effects[8];
    uint8_t count;
    uint8_t i;
    int status = 0;

    while ((count = nd698_engine_take_effects(link->engine, effects, 8)) > 0) {
        for (i = 0; i < count; i++) {
            if (stategrid_698_apply_effect(instance, &effects[i]) != 0) {
                status = -1;
            }
        }
    }
    return status;
}

static void stategrid_698_poll(stategrid_698_link_t *link,
                               stategrid_context_t *instance)
{
    if ((link == NULL) || (instance == NULL) || (link->engine == NULL)
        || (link->in == NULL) || (link->out == NULL)) {
        return;
    }

    if ((fr_uart_timeout(instance, link->id) != 0)
        && (fifoBuf_getUsed(link->in) >= 12))
    {
        while (fifoBuf_getUsed(link->in) > 0)
        {
            uint8_t byte = (uint8_t)fifoBuf_getByte(link->in);
            nd698_rx_event_t shadow = nd698_frame_rx_step(&link->shadow, byte);
            nd698_engine_rx_t rx = nd698_engine_feed(link->engine, byte);

            if (shadow == ND698_RX_EV_FRAME_OK)
            {
                stategrid_698_rx_side_effects(instance, link);
                nd698_frame_rx_reset(&link->shadow);
            }
            if (rx == ND698_RX_FRAME_READY)
            {
                stategrid_698_send_response(instance, link);
                break;
            }
        }
    }

    nd698_engine_tick(link->engine, rtc_mktime(&instance->time));
    if (stategrid_698_apply_effects(instance, link) != 0) {
        /* Fail closed: a storage-side failure drops the frame state so the
         * next request starts clean instead of reusing half-applied effects. */
        nd698_frame_rx_reset(&link->shadow);
    }
}

static stategrid_698_link_t *stategrid_698_link_for(uint8_t channel)
{
    uint8_t i;

    for (i = 0; i < STG_698_LINK_COUNT; i++) {
        if (stategrid_698_channels[i].channel == channel) {
            return stategrid_698_channels[i].link;
        }
    }
    return NULL;
}

int stategrid_dl698_disconnect(void *instance, uint8_t client,
                               uint8_t channel)
{
    stategrid_698_link_t *link = stategrid_698_link_for(channel);

    if (link == NULL) {
        return -1;
    }
    if (nd698_engine_disconnect(link->engine, client, channel) != 0) {
        return -1;
    }
    if (stategrid_698_apply_effects(instance, link) != 0) {
        return -1;
    }
    return 1;
}

int stategrid_dl698_disconnect_all_channel(void *instance, uint8_t client)
{
    uint8_t channel;
    int result = 1;

    for (channel = 0; channel < ND698_CHL_NUM; channel++) {
        if (stategrid_dl698_disconnect(instance, client, channel) != 1) {
            result = -1;
        }
    }
    return result;
}

/* One active-report pass. The engine owns scheduling/retry; the target only
 * frames the returned APDU and queues it on the PLC link. */
int stategrid_dl698_active_report(void *instance)
{
    stategrid_context_t *ctx = instance;
    nd_mut_span_t out;
    uint8_t tsa[6] = { 0 };
    uint8_t addr[6];
    uint32_t now;
    int length;
    uint8_t i;

    if ((ctx == NULL) || (link_plc.engine == NULL)
        || (ctx->dl698_tx == NULL)) {
        return -1;
    }
    out = (nd_mut_span_t){ ctx->dl698_tx + STG_698_TX_OFFSET,
                           (uint16_t)(STG_698_TX_SIZE - STG_698_TX_OFFSET), 0 };
    now = rtc_mktime(&ctx->time);
    length = nd698_engine_report_poll(link_plc.engine, now, out);
    if (length <= 0) {
        return length;
    }
    nd_mb_get_tsa(instance, tsa, sizeof(tsa));
    for (i = 0; i < sizeof(addr); i++) {
        addr[i] = tsa[sizeof(tsa) - 1u - i];
    }
    stategrid_698_frame_to_out(ctx, &link_plc, addr, sizeof(addr), 0x05, 0x00,
                               0x83, (uint16_t)length);
    return length;
}


static int communication_channel_init(stategrid_context_t * p_instance,
                                      stategrid_698_link_t *link,
                                      uint8_t uart_chl, uint8_t channel)
{
    stategrid_context_t *ctx = p_instance;
    nd698_engine_bind_t bind = { 0 };
    struct fifo_t *fifo;
    uint8_t *buffer;
    uint8_t *out_buf;
    uint8_t *rx_buf;

    if ((ctx->dl698_scratch == NULL) || (ctx->dl698_tx == NULL)
        || (ctx->dl698_work == NULL)) {
        return false;
    }

    /* Engine storage is a user allocation from the 698 resource block. */
    link->engine = nd_malloc(p_instance, control_block_698_name,
                             nd698_engine_size());
    if (link->engine == NULL) {
        return false;
    }

    link->record_ctx.instance = ctx;
    link->record_ctx.record_storage = ctx;
    link->record_ctx.resource = ctx;
    link->record_ctx.platform = ctx;
    link->record_ctx.apdu_cache = ctx->apdu_cache;
    link->record_ctx.channel = channel;
    link->record_ctx.object_size = nd_size;

    link->report_ctx.instance = ctx;
    link->report_ctx.platform = ctx;
    link->report_ctx.resource = ctx;
    link->report_ctx.rtc_cnt = &ctx->fr698_report.rtc_cnt;
    link->report_ctx.ac_power_off_sec_cnt = &ctx->ac_power_off_sec_cnt;
    link->report_ctx.reset_flag = &ctx->reset_flag;
    link->report_ctx.report_flag = &ctx->fr698_report.report_flag;

    link->security_ctx.instance = ctx;
    link->security_ctx.parameter = ctx;

    link->esam_ctx.instance = ctx;
    link->connect_ctx.instance = ctx;
    link->connect_ctx.parameter = ctx;
    link->channel = channel;

    link->in = nd_malloc(p_instance, control_block_698_name, sizeof(struct fifo_t));
    buffer = nd_malloc(p_instance, control_block_698_name, STG_698_WIRE_FRAME_MAX);
    link->out = nd_malloc(p_instance, control_block_698_name, sizeof(struct fifo_t));
    fifo = link->out;
    out_buf = nd_malloc(p_instance, control_block_698_name,
                        STG_698_TX_SIZE);
    rx_buf = nd_malloc(p_instance, control_block_698_name,
                       STG_698_RX_RING_SIZE);
    if ((link->in == NULL) || (buffer == NULL) || (link->out == NULL)
        || (out_buf == NULL) || (rx_buf == NULL)) {
        return false;
    }
    fifoBuf_init(link->in, buffer, STG_698_WIRE_FRAME_MAX);
    fifoBuf_init(fifo, out_buf, STG_698_TX_SIZE);

    if (uart_chl < 4) {
        uint8_t *buf = nd_malloc(p_instance, control_block_cache, 8);
        if (buf == NULL) {
            return false;
        }
        fifoBuf_init(&ctx->pipe_uart[uart_chl], buf, 8);
    }

    link->meter = ctx;
    link->rx = (nd_mut_span_t){ rx_buf, STG_698_RX_RING_SIZE, 0 };
    bind.scratch = (nd_mut_span_t){ ctx->dl698_scratch, STG_698_SCRATCH_SIZE, 0 };
    bind.work = ctx->dl698_work;
    bind.rx = link->rx;
    bind.object_port = dl698_object_port();
    bind.object_ctx = ctx;
    bind.record_port = dl698_record_port();
    bind.record_ctx = &link->record_ctx;
    bind.report_port = dl698_report_port();
    bind.report_ctx = &link->report_ctx;
    bind.security_port = dl698_security_port();
    bind.security_ctx = &link->security_ctx;
    bind.esam_port = dl698_esam_port();
    bind.esam_ctx = &link->esam_ctx;
    bind.connect_port = dl698_connect_security_port();
    bind.connect_ctx = &link->connect_ctx;
    bind.meter = link->meter;
    bind.tsa = (nd_mbase_tsa(nd_mb_mbase(ctx)));
    bind.channel = channel;
    nd698_engine_init(link->engine, nd698_engine_size(), &bind);
    nd698_frame_rx_reset(&link->shadow);

    if (channel == ND698_CHL_PLC) {
        ctx->dl698_report_ctx = &link->report_ctx;
        ctx->dl698_record_port = dl698_record_port();
        ctx->dl698_record_ctx = &link->record_ctx;
    }

    communication_chlx_init(link->out, link->in, uart_chl, p_instance);
    return true;
}

static void stategrid_645_apply_effect(stategrid_context_t *instance,
                                       const nd645_effect_t *effect)
{
    switch (effect->kind) {
    case ND645_EFFECT_COMM_DISPLAY:
        if ((effect->channel == ND645_CHL_IR)
            || (effect->channel == ND645_CHL_RS485_1)) {
            nd_mb_set_commdisp_ir485(instance, 2);
        } else if (effect->channel == ND645_CHL_PLC) {
            nd_mb_set_commdisp_plc(instance, 2);
        }
        break;
    case ND645_EFFECT_BACKLIGHT:
        nd_mb_set_backlight_tmr(instance, (int32_t)effect->value);
        break;
    case ND645_EFFECT_HANDLER_STORE:
        memcpy(nd_mbase_handler_code(instance->mbase), effect->bytes, 4);
        break;
    default:
        break;
    }
}

static void stategrid_645_apply_effects(stategrid_context_t *instance)
{
    uint8_t count;

    while ((count = nd645_engine_take_effects(ctx_645_server.engine,
                                              ctx_645_server.effects, 4)) > 0) {
        uint8_t i;

        for (i = 0; i < count; i++) {
            stategrid_645_apply_effect(instance, &ctx_645_server.effects[i]);
        }
    }
}

static int stategrid_645_follow_report(void *ctx, nd_mut_span_t out)
{
    return report_push_data_judge(ctx, out.ptr);
}

/* RS485-1 carries both 698 and 645. A 645 frame is 68 | 6-byte address | 68,
 * so byte 7 separates it from a 698 frame, whose length bytes occupy 1..3. */
static void dispatch_645_rs4851(stategrid_context_t * instance)
{
    struct fifo_t* irq = &((stategrid_context_t *)instance)->pipe_uart[UART_RS4851_CHL];
    struct fifo_t* rx = link_4851.in;
    nd645_engine_rx_t event = ND645_RX_NEED_MORE;
    uint16_t used;
    uint16_t fed = 0;
    int length;

    if ((ctx_645_server.engine == NULL) || (fifoBuf_getUsed(irq) == 0)
        || (fifoBuf_getUsed(rx) < 8)
        || (fifoBuf_peekByteB(rx, 0) != 0x68)
        || (fifoBuf_peekByteB(rx, 7) != 0x68))
    {
        return;
    }
    (void)fifoBuf_getByte(irq);
    used = fifoBuf_getUsed(rx);
    while (fed < used)
    {
        uint8_t byte = (uint8_t)fifoBuf_peekByteB(rx, fed);

        fed++;
        event = nd645_engine_feed(ctx_645_server.engine, byte);
        if (event == ND645_RX_FRAME_READY)
        {
            break;
        }
    }
    if (event != ND645_RX_FRAME_READY)
    {
        /* The legacy filter rewinds the queue when no frame completes. */
        nd645_engine_rx_reset(ctx_645_server.engine);
        return;
    }
    fifoBuf_removeData(rx, fed);
    length = nd645_engine_take_response(ctx_645_server.engine,
        (nd_mut_span_t){ ((stategrid_context_t *)instance)->dl698_tx,
                         STG_698_TX_SIZE, 0 });
    if (length > 0)
    {
        (void)fifoBuf_putData(link_4851.out,
                              ((stategrid_context_t *)instance)->dl698_tx,
                              (uint16_t)length);
    }
    stategrid_645_apply_effects(instance);
}

__no_init uint8_t nd_memory[STG_RAM_ARENA_SIZE]; //26

stategrid_board_state_t stategrid_board;

struct ndv_time_link *ndv_time_link_root(void)
{
    return &stategrid_board.time_link;
}

void stategrid_board_init(stategrid_board_state_t *state)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
}

static void trace_event(uint8_t to, uint8_t ctrl)
{
#ifdef ND_FIRMWARE_SIM
    nd_sim_event(STG_PID_KERNEL, to, ctrl, 0);
#else
    (void)to;
    (void)ctrl;
#endif
}

static void push_meter_event(stategrid_context_t *instance, uint8_t ctrl)
{
    fifoBuf_putByte(((stategrid_context_t *)instance)->meter_events, ctrl);
    trace_event(STG_PID_METER_BASE, ctrl);
}

static void push_lowpower_event(stategrid_context_t *instance, uint8_t ctrl)
{
    fifoBuf_putByte(((stategrid_context_t *)instance)->lowpower_events, ctrl);
    trace_event(STG_PID_LOWPOWER_WAKEUP, ctrl);
}

/* The record adapter posts here; the resource tick consumes one per pass,
 * matching the kernel's one-message-per-pass dispatch order. */
void stategrid_record_enqueue(stategrid_context_t *instance, uint16_t record_id)
{
    fifoBuf_putData(((stategrid_context_t *)instance)->records, &record_id,
                    sizeof(record_id));
    trace_event(STG_PID_RESOURCE_MANAGER, 0);
}


static void power_tick(stategrid_context_t *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

#ifndef WIN32
    uint32_t addr = 0;
    int ret = 0;
    uint16_t metertype = 0;
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (ctx->ac_power_status == AC_POWER_ON)
    {
        if (ac_power_off_monitor())
        {
            nd_power_event_t event = {.kind = ND_POWER_EVENT_AC_LOST};
            (void)nd_power_fsm_dispatch(app_core_power(&((stategrid_context_t *)instance)->core), &event,
                                        app_core_rings_empty(&((stategrid_context_t *)instance)->core));
            device_power_close(instance);
            PowerOff_Save_data(instance);

            ringbuffer_clear(ctx->meter_events);
            push_meter_event(instance, MSG_POWEROFF);
            ctx->ac_power_status = AC_POWER_OFF;
            stategrid_comm_publish_power_event(instance, 0);
        }
    }
    else if (ac_power_on_monitor())
    {
        nd_power_event_t event = {.kind = ND_POWER_EVENT_AC_RESTORED};
        (void)nd_power_fsm_dispatch(app_core_power(&((stategrid_context_t *)instance)->core), &event,
                                    app_core_rings_empty(&((stategrid_context_t *)instance)->core));
        addr = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ND_METER_TYPE_PARAM_ID);
        ret = nd_get_index_port(port, addr, (uint8_t*)&metertype, 2);
        if(ret < 0)
        {
            metertype = (uint16_t)(init_Meter_Type[0] |
                                   ((uint16_t)init_Meter_Type[1] << 8));
        }
        nd_meter_status_metertype_set(instance, metertype);

        device_power_open(instance, NULL);
        ringbuffer_clear(ctx->meter_events);
        push_meter_event(instance, MSG_POWERON);
        ctx->ac_power_status = AC_POWER_ON;
        stategrid_comm_publish_power_event(instance, 1);
    }
#else
    (void)instance;
#endif
}

static void second_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (fifoBuf_getUsed(&ctx->pipe_rtc) > 0)
    {
        uint8_t byte = (uint8_t)fifoBuf_getByte(&ctx->pipe_rtc);
#if WIN32
        if (byte == 1)
#else
        if (byte == IRQ_RTC)
#endif
        {
            if (ctx->ac_power_status == AC_POWER_ON)
            {
                push_meter_event(instance, MSG_SECOND);
            }
            else
            {
                push_lowpower_event(instance, MSG_SECOND);
            }
            stategrid_comm_publish_event(instance, ND_EVENT_TICK_SECOND);
        }
    }
}

static void key_tick(stategrid_context_t *instance)
{
    uint8_t keydly = 0;
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (fifoBuf_getUsed(&ctx->pipe_key) > 0)
    {
        uint8_t byte = (uint8_t)fifoBuf_getByte(&ctx->pipe_key);
#if WIN32
        if (byte == 2)
#else
        if (byte == IRQ_PMU)
#endif
        {
            if (ctx->ac_power_status == AC_POWER_ON)
            {
                push_meter_event(instance, MSG_PAGE_KEY_UP);
            }
            else
            {
                for (keydly = 0; keydly < keydlymax; keydly++)
                {
                    if (nd_board_key_released())
                    {
                        return;
                    }
                }
                if (keydly >= keydlymax)
                {
                    push_lowpower_event(instance, MSG_PAGE_KEY_UP);
                }
            }
        }
    }
}

static void io_poll(stategrid_context_t *instance)
{
    dispatch_645_rs4851(instance);
    stategrid_698_poll(&link_4851, instance);
    stategrid_698_poll(&link_plc, instance);
    stategrid_698_poll(&link_ir, instance);
}

/* The loop steps are kept out of line: with LTO each one-call step folded its
 * locals into the main-loop frame, so the worst-case .ci stack charged every
 * scattered statement buffer to every path. */
static __attribute__((noinline)) void event_tick(stategrid_context_t *instance)
{
#ifndef WIN32
    mcu_clear_watchdog();
    irq_transform_to_instance(instance);
#endif
    power_tick(instance);
    second_tick(instance);
    key_tick(instance);
}

static __attribute__((noinline)) void meter_base_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (fifoBuf_getUsed(ctx->meter_events) > 0)
    {
        uint8_t ctrl = (uint8_t)fifoBuf_getByte(ctx->meter_events);
        int ret = app_meter_base_event(instance, ctrl);

#ifdef ND_FIRMWARE_SIM
        nd_sim_filter("app_meter_base", 0x00, ret);
#endif
    }
}

static __attribute__((noinline)) void resource_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);
    uint16_t record_id;

    if (fifoBuf_getUsed(ctx->records) >= sizeof(record_id))
    {
        fifoBuf_getData(ctx->records, &record_id, sizeof(record_id));
        sync_data_event(instance, record_id);
#ifdef ND_FIRMWARE_SIM
        nd_sim_filter("app_resource_manager", 0x01, 0);
#endif
    }
}

static __attribute__((noinline)) void lowpower_tick(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (fifoBuf_getUsed(ctx->lowpower_events) > 0)
    {
        uint8_t ctrl = (uint8_t)fifoBuf_getByte(ctx->lowpower_events);
        int ret = app_meter_lowpower_event(instance, ctrl);

#ifdef ND_FIRMWARE_SIM
        nd_sim_filter("pl_lowpower_wakeup", 0x01, ret);
#endif
    }
}

/* Waits for the PLC transmitter to drain before the report is cleared. The
 * bounds are the kernel loop's: 0x4FFFF watchdog-cleared polls, then a short
 * busy delay so the last byte leaves the shift register. */
static __attribute__((noinline)) void report_poll(stategrid_context_t *instance)
{
    if (((stategrid_context_t *)instance)->fr698_report.report_flag == 0xa55a)
    {
        uint32_t tick_report = 0x4FFFF;
        uint16_t dly = 0;
        while (tick_report)
        {
            mcu_clear_watchdog();
            if (fifoBuf_getUsed(link_plc.out) == 0)
            {
                tick_report = 1;
                dly = 10000;
                while (dly)
                {
                    dly--;
                }
            }
            tick_report--;
        }
        ((stategrid_context_t *)instance)->fr698_report.report_flag = 0;
    }
}

static __attribute__((noinline)) void sleep_tick(stategrid_context_t *instance)
{
    if (((stategrid_context_t *)instance)->ac_power_status != AC_POWER_ON
        && nd_power_fsm_sleep_allowed(app_core_power(&((stategrid_context_t *)instance)->core),
                                      app_core_rings_empty(&((stategrid_context_t *)instance)->core)))
    {
        cpu_sleep_manage(instance, NULL);
    }
}

/* The snapshot region starts at STG_ENERGY_SNAPSHOT_OFFSET. A high water mark
 * equal to the region start means the next block would land on it, so the
 * guard rejects >=, not just >. */

/* Composition-root wiring runs once before the loop. Keeping it out of line
 * keeps its locals out of the main-loop frame: with LTO the one-call function
 * was folded into the loop body and its ~340 bytes were charged to every path
 * that entered the loop. */
static int __attribute__((noinline))
stategrid_wiring_all(stategrid_context_t *instance)
{
    stategrid_context_t *ctx = instance;

    if (stategrid_wiring_power_init(ctx) != 0)
    {
        return -1;
    }
    if (stategrid_wiring_storage_cache(ctx) != 0)
    {
        return -1;
    }


    if (stategrid_wiring_comm_buffers(ctx) != 0)
    {
        return -1;
    }

    if (stategrid_wiring_comm_698_block(ctx) != 0)
    {
        return -1;
    }

    if (stategrid_wiring_comm_645_block(ctx) != 0)
    {
        return -1;
    }

    if (stategrid_wiring_metering_mbase(ctx) != 0)
    {
        return -1;
    }

    for (unsigned i = 0; i < STG_698_LINK_COUNT; i++)
    {
        stategrid_698_channels[i].link->id = stategrid_698_channels[i].id;
        if (!communication_channel_init(instance,
                                        stategrid_698_channels[i].link,
                                        stategrid_698_channels[i].uart,
                                        stategrid_698_channels[i].channel))
        {
            return -1;
        }
    }
    {
        stategrid_context_t *product = (stategrid_context_t *)instance;
        nd645_engine_bind_t bind = { 0 };

        ctx_645_server.engine = nd_malloc(instance, control_block_645,
                                          nd645_engine_size());
        if (ctx_645_server.engine == NULL)
        {
            return -1;
        }
        ctx_645_server.meter = instance;
        bind.scratch = (nd_mut_span_t){ product->dl698_scratch,
                                        STG_698_SCRATCH_SIZE, 0 };
        bind.object_port = dl645_object_port();
        bind.object_ctx = product;
        bind.meter = ctx_645_server.meter;
        bind.tsa = (nd_mbase_tsa(nd_mb_mbase(product)));
        bind.channel = ND645_CHL_RS485_1;
        bind.follow_report = stategrid_645_follow_report;
        bind.follow_ctx = instance;
        nd645_engine_init(ctx_645_server.engine, nd645_engine_size(), &bind);
    }
    if (stategrid_wiring_metering_regions(ctx) != 0)
    {
        return -1;
    }

    if (stategrid_wiring_comm_bus(ctx) != 0)
    {
        return -1;
    }

    if (stategrid_wiring_metering_apps(ctx) != 0)
    {
        return -1;
    }

    if (stategrid_wiring_storage_resources(ctx) != 0)
    {
        return -1;
    }
#ifdef WIN32
    init_timer(instance);
#endif
    if (stategrid_wiring_storage_restore(ctx) != 0)
    {
        return -1;
    }
    return 0;
}

int baremetal_instance_entry_main(stategrid_context_t * instance, int argc, char** argv)
{
    stategrid_context_t *ctx = instance;

    (void)argc;
    (void)argv;
    if (stategrid_wiring_all(ctx) != 0)
    {
        return -1;
    }

    ctx->ac_power_status = AC_POWER_OFF; // 初始化为停电模式


    for (;;)
    {
#ifdef ND_FIRMWARE_SIM
        if (nd_sim_should_stop(instance))
        {
            break;
        }
#endif
        (void)app_poll_once(&ctx->core);
        app_core_tick(&ctx->core);
        io_poll(instance);
        event_tick(instance);
        meter_base_tick(instance);
        resource_tick(instance);
        lowpower_tick(instance);
        /* The event record pass posts its report commit; drain one id per
         * pass so the commit never nests under the record write. */
        (void)nd_event_report_commit_step(instance);
        report_poll(instance);
        sleep_tick(instance);
#ifdef ND_FIRMWARE_SIM
        nd_sim_after_run(instance);
#endif
    }
    return 0;
}




int main(int argc, char** argv)
{
    stategrid_context_t * instance = NULL;

#ifndef WIN32
    mcu_init(NULL);

    ndv_timer_init(&ndv_time_link_instance);

    stategrid_board_init(&stategrid_board);
    instance = stategrid_context_create(RES_DEV_RAM, (uint32_t)&nd_memory, STG_RAM_ARENA_SIZE, STG_RAM_METADATA_SIZE, resource_block_name);
    if (instance == NULL)
    {
        return -1;
    }

    //初始化硬件
    dev_init(instance, AC_POWER_OFF);

    //初始化固件
    board_irq_bind(instance->board);
#endif // !WIN32

    baremetal_instance_entry_main(instance, argc, argv);
}
