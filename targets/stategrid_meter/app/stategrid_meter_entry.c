#include "targets/stategrid_meter/board/uart_driver.h"
#include "targets/stategrid_meter/app/meter_flags.h"
#include "targets/stategrid_meter/app/resource_ids.h"
#include "targets/stategrid_meter/app/port.h"
#include "targets/stategrid_meter/board/board_io.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_frame.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"
#include "targets/stategrid_meter/app/dl698_connect_security_port.h"
#include "targets/stategrid_meter/security/dl698_esam_port.h"
#include "components/core/ports/pipeline_view.h"
#include "components/core/types/utils.h"
#include "components/core/bus/nd_bus.h"
#include "targets/stategrid_meter/app/events/gs_record.h"
#include "targets/stategrid_meter/board/meter_config.h"
#include "targets/stategrid_meter/board/meter_status.h"
#include "targets/stategrid_meter/mapper_698/factory_cfg.h"
#include "targets/stategrid_meter/app/dl698_parameter_adapter.h"
#include "targets/stategrid_meter/app/display/display_data_port.h"
#include "targets/stategrid_meter/app/freeze/freeze_data_port.h"
#include "targets/stategrid_meter/app/events/event_data_port.h"
#include "targets/stategrid_meter/app/dl698_object_port.h"
#include "targets/stategrid_meter/app/dl698_record_port.h"
#include "targets/stategrid_meter/app/dl698_report_port.h"
#include "targets/stategrid_meter/app/dl698_security_port.h"
#include "targets/stategrid_meter/app/dl645_object_port.h"
#include "targets/stategrid_meter/app/platform_adapter.h"
#include "targets/stategrid_meter/app/meter_base_port.h"
#include "targets/stategrid_meter/app/backlight_adapter.h"
#include "targets/stategrid_meter/app/record_storage_adapter.h"
#include "targets/stategrid_meter/app/relay_status_adapter.h"
#include "targets/stategrid_meter/app/metering_input_adapter.h"
#include "targets/stategrid_meter/app/timer_adapter.h"
#include "resource_tool.h"
#include "cpu_surport.h"
#include "targets/stategrid_meter/app/app_entry.h"
#include "targets/stategrid_meter/app/pids.h"
#include "targets/stategrid_meter/app/stategrid_context.h"
#include "targets/stategrid_meter/app/ram_budget.h"
#include "targets/stategrid_meter/app/app_config.h"
#include "targets/stategrid_meter/board/board_flash.h"
#include "targets/stategrid_meter/app/resource_blocks.h"
#include "targets/stategrid_meter/persistence/legacy_control_block.h"
#include "targets/stategrid_meter/persistence/legacy_energy_layout.h"
#include "targets/stategrid_meter/persistence/meter_record.h"
#include "targets/stategrid_meter/app/driver_entry.h"
#include "targets/stategrid_meter/app/iar_linker_symbols.h"
#include "targets/stategrid_meter/mapper_698/resource_map.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "targets/stategrid_meter/app/key_config.h"
#include "targets/stategrid_meter/app/uart_timeout.h"
#include "components/protocol/dl645/nd645_engine.h"
#include "targets/stategrid_meter/app/adapters/fr_645_report.h"
#include "targets/stategrid_meter/persistence/meter_base_view.h"
#include "infra/memory/arena.h"
#include "domain/load_control/load_control.h"
#include "targets/stategrid_meter/app/metering/demand_adapter.h"
#include "targets/stategrid_meter/app/metering_energy_adapter.h"
#include "targets/stategrid_meter/board/board_eeprom.h"
#include "infra/drivers/storage/block/block_ops.h"
#include "infra/storage/pulse_snapshot.h"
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


struct mbase_control_block_t* mbase_cb_do_not_operation;//只用于仿真调试监控

/* What the pipeline container used to hold: one 698 engine and the inbound
 * and outbound FIFO pair for a serial channel. */
typedef struct
{
    uint8_t id;
    uint8_t channel;
    void *engine;
    nd_meter_base_port_t meter;
    struct fifo_t *in;
    struct fifo_t *out;
    nd_dl698_record_ctx_t record_ctx;
    nd_dl698_report_ctx_t report_ctx;
    nd_dl698_security_ctx_t security_ctx;
    nd_dl698_esam_ctx_t esam_ctx;
    nd_dl698_connect_ctx_t connect_ctx;
    nd698_rx_frame_t shadow;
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
    nd_meter_base_port_t meter;
    nd645_effect_t effects[4];
} stategrid_645_link_t;

static stategrid_645_link_t ctx_645_server;


void csstack_base_init(void)
{
#ifdef ND_FIRMWARE_SIM
    return;
#else
    uint8_t *p = (uint8_t *)&CSTACK$$Base;

    char *stack_check = "stack overflow\n";

    ndv_memcopy(p,stack_check,15);
#endif
}



int update_instance_rtc(stategrid_context_t * instance)
{
    uint32_t ts;
    struct tm *time = &((stategrid_context_t *)instance)->time;

    ts = rtc_mktime(time);
    ts += 1;
    rtc_localtime(ts, time);
    return 0;
}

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

static void stategrid_698_apply_effect(stategrid_context_t *instance,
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
        ND_RECORD_STORAGE_DISCARD(nd_record_storage_clear_program_list(
            &instance->record_storage, NULL, NULL));
        break;
    case ND698_EFFECT_TERM_AUTH_CLEAR:
        nd_mb_set_term_auth_timeout(instance, 0);
        break;
    case ND698_EFFECT_CLIENT_ADDR_SET:
        nd_mb_set_clientaddr(instance, channel, (int32_t)effect->value);
        break;
    default:
        break;
    }
}

static void stategrid_698_apply_effects(stategrid_context_t *instance,
                                        stategrid_698_link_t *link)
{
    nd698_effect_t effects[8];
    uint8_t count;
    uint8_t i;

    while ((count = nd698_engine_take_effects(link->engine, effects, 8)) > 0) {
        for (i = 0; i < count; i++) {
            stategrid_698_apply_effect(instance, &effects[i]);
        }
    }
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
    stategrid_698_apply_effects(instance, link);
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
    stategrid_698_apply_effects(instance, link);
    return 1;
}

int stategrid_dl698_disconnect_all_channel(void *instance, uint8_t client)
{
    uint8_t channel;

    for (channel = 0; channel < ND698_CHL_NUM; channel++) {
        (void)stategrid_dl698_disconnect(instance, client, channel);
    }
    return 1;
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

    if ((ctx->dl698_scratch == NULL) || (ctx->dl698_tx == NULL)) {
        return false;
    }

    /* Engine storage is a user allocation from the 698 resource block. */
    link->engine = nd_malloc(p_instance, control_block_698_name,
                             nd698_engine_size());
    if (link->engine == NULL) {
        return false;
    }

    link->record_ctx.instance = ctx;
    link->record_ctx.record_storage = &ctx->record_storage;
    link->record_ctx.resource = &ctx->resource;
    link->record_ctx.platform = &ctx->platform;
    link->record_ctx.apdu_cache = ctx->apdu_cache;
    link->record_ctx.channel = channel;
    link->record_ctx.object_size = nd_size;

    link->report_ctx.instance = ctx;
    link->report_ctx.platform = &ctx->platform;
    link->report_ctx.resource = &ctx->resource;
    link->report_ctx.rtc_cnt = &ctx->fr698_report.rtc_cnt;
    link->report_ctx.ac_power_off_sec_cnt = &ctx->ac_power_off_sec_cnt;
    link->report_ctx.reset_flag = &ctx->reset_flag;
    link->report_ctx.report_flag = &ctx->fr698_report.report_flag;

    link->security_ctx.instance = ctx;
    link->security_ctx.parameter = &ctx->parameter;

    link->esam_ctx.instance = ctx;
    link->connect_ctx.instance = ctx;
    link->connect_ctx.parameter = &ctx->parameter;
    link->channel = channel;

    link->in = nd_malloc(p_instance, control_block_698_name, sizeof(struct fifo_t));
    buffer = nd_malloc(p_instance, control_block_698_name, STG_698_WIRE_FRAME_MAX);
    link->out = nd_malloc(p_instance, control_block_698_name, sizeof(struct fifo_t));
    fifo = link->out;
    out_buf = nd_malloc(p_instance, control_block_698_name,
                        STG_698_TX_SIZE);
    if ((link->in == NULL) || (buffer == NULL) || (link->out == NULL)
        || (out_buf == NULL)) {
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

    link->meter = *nd_meter_base_get(ctx);
    link->meter.ctx = ctx;
    bind.scratch = (nd_mut_span_t){ ctx->dl698_scratch, STG_698_SCRATCH_SIZE, 0 };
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
    bind.meter = &link->meter;
    bind.tsa = nd_mb_tsa(ctx);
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

static stategrid_board_state_t stategrid_board;

void stategrid_board_init(stategrid_board_state_t *state)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
}

stategrid_board_state_t *stategrid_board_root(void)
{
    return &stategrid_board;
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

static void publish_event(stategrid_context_t *instance, nd_event_topic_t topic)
{
    nd_event_t event = { 0 };

    event.topic = topic;
    event.timestamp_ms = ((stategrid_context_t *)instance)->ms;
    nd_bus_publish(&event);
}

static void publish_power_event(stategrid_context_t *instance, uint8_t on)
{
    nd_event_t event = { 0 };

    event.topic = ND_EVENT_POWER_CHANGE;
    event.timestamp_ms = ((stategrid_context_t *)instance)->ms;
    event.data.power.on = on;
    nd_bus_publish(&event);
}

static void power_tick(stategrid_context_t *instance)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);

#ifndef WIN32
    uint32_t addr = 0;
    int ret = 0;
    uint16_t metertype = 0;
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);

    if (ctx->ac_power_status == AC_POWER_ON)
    {
        if (ac_power_off_monitor())
        {
            device_power_close(instance);
            PowerOff_Save_data(instance);

            ringbuffer_clear(ctx->meter_events);
            push_meter_event(instance, MSG_POWEROFF);
            ctx->ac_power_status = AC_POWER_OFF;
            publish_power_event(instance, 0);
        }
    }
    else if (ac_power_on_monitor())
    {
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
        publish_power_event(instance, 1);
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
            publish_event(instance, ND_EVENT_TICK_SECOND);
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

static void event_tick(stategrid_context_t *instance)
{
#ifndef WIN32
    mcu_clear_watchdog();
    irq_transform_to_instance(instance);
#endif
    power_tick(instance);
    second_tick(instance);
    key_tick(instance);
}

static void meter_base_tick(stategrid_context_t *instance)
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

static void resource_tick(stategrid_context_t *instance)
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

static void lowpower_tick(stategrid_context_t *instance)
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
static void report_poll(stategrid_context_t *instance)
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

static void sleep_tick(stategrid_context_t *instance)
{
    if (((stategrid_context_t *)instance)->ac_power_status != AC_POWER_ON)
    {
        cpu_sleep_manage(instance, NULL);
    }
}

/* The snapshot region starts at STG_ENERGY_SNAPSHOT_OFFSET. A high water mark
 * equal to the region start means the next block would land on it, so the
 * guard rejects >=, not just >. */
static int energy_region_free(stategrid_context_t *instance, uint32_t *out_used)
{
    uint32_t eeprom_used = 0;

    if (get_device_used(instance, RES_DEV_EEPROM, &eeprom_used) != 1
        || eeprom_used >= STG_ENERGY_SNAPSHOT_OFFSET)
    {
        return 0;
    }
    if (out_used != NULL)
    {
        *out_used = eeprom_used;
    }
    return 1;
}

int baremetal_instance_entry_main(stategrid_context_t * instance, int argc, char** argv)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);

    stategrid_context_t *ctx = instance;

    stategrid_context_init(ctx);
    ctx->display_data = nd_display_data_port();
    ctx->freeze_data = nd_freeze_data_port();
    ctx->event_data = nd_event_data_port();

    resource_tool_attach(ctx);


    csstack_base_init();

    //初始化时间
    ctx->ms = 0;
    /*struct tm time =
    {
        .tm_year = 2021 - 1900,  
        .tm_mon = 3,                     
        .tm_mday = 30,
        .tm_hour = 23,
        .tm_min = 59,
        .tm_sec = 57
    };
    memcpy(&ctx->time, &time, sizeof(struct tm));*/
    read_mcu_rtc(0x00, &ctx->time);
    ///////////////////////////////申请一个cache的BLOCK = 02/////////////////////////////////////////////
    if (NULL == add_block(instance, RES_DEV_RAM, control_block_cache,
                          STG_RAM_CACHE_BLOCK_SIZE))
    {
        return -1;
    }
    

    ctx->reset_flag = 0x5A; //复位标志
    ctx->need_data_recovery = 0x5A;

    uint8_t* buf = nd_malloc(instance, control_block_cache, 4);
    if (buf == NULL)
    {
        return -1;
    }
    fifoBuf_init(&ctx->pipe_rtc, buf, 4);

    buf = nd_malloc(instance, control_block_cache, 8);
    if (buf == NULL)
    {
        return -1;
    }
    fifoBuf_init(&ctx->pipe_key, buf, 8);

    ctx->apdu_cache = nd_malloc(instance, control_block_cache, STG_698_APDU_CACHE_SIZE);
    if (ctx->apdu_cache == NULL)
    {
        return -1;
    }
        
    /////////////////////////////////////申请一个698应用的BLOCK = 03/////////////////////////////////////////////////
    if (NULL == add_block(instance, RES_DEV_RAM, control_block_698_name,
                          STG_698_BLOCK_SIZE))
    {
        return -1;
    }
    /* One scratch and one frame buffer serve all 698 links; the poll call is
     * serial, so no two engines use them at once. */
    ctx->dl698_scratch = nd_malloc(instance, control_block_698_name,
                                   STG_698_SCRATCH_SIZE);
    ctx->dl698_tx = nd_malloc(instance, control_block_698_name,
                              STG_698_TX_SIZE);
    if ((ctx->dl698_scratch == NULL) || (ctx->dl698_tx == NULL))
    {
        return -1;
    }

    if (NULL == add_block(instance, RES_DEV_RAM, control_block_645,
                          STG_645_BLOCK_SIZE))
    {
        return -1;
    }

    ////////////////////////////申请一个mbase应用的BLOCK = 04/////////////////////////////////////////////
    if (NULL == add_block(instance, RES_DEV_RAM, mbase_control_block_name, STG_RAM_MBASE_BLOCK_SIZE))
    {
        return -1;
    }
    uint32_t mbase_addr = 0;
    if (1 != get_block_frist_addr(instance, RES_DEV_RAM, mbase_control_block_name, &mbase_addr))
    {
        return -1;
    }
    mbase_cb_do_not_operation = (struct mbase_control_block_t*)mbase_addr;
    stategrid_context_set_mbase(ctx, mbase_cb_do_not_operation);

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
        ctx_645_server.meter = *nd_meter_base_get(instance);
        ctx_645_server.meter.ctx = instance;
        bind.scratch = (nd_mut_span_t){ product->dl698_scratch,
                                        STG_698_SCRATCH_SIZE, 0 };
        bind.object_port = dl645_object_port();
        bind.object_ctx = product;
        bind.meter = &ctx_645_server.meter;
        bind.tsa = nd_mb_tsa(product);
        bind.channel = ND645_CHL_RS485_1;
        bind.follow_report = stategrid_645_follow_report;
        bind.follow_ctx = instance;
        nd645_engine_init(ctx_645_server.engine, nd645_engine_size(), &bind);
    }
    //mbase分三个区
    //mbase_block_static
    size_t mbase_block_static_size = STG_RAM_MBASE_STATIC_SIZE;
    struct resource_block_t* static_block = add_inside_block(instance, RES_DEV_RAM, mbase_control_block_name, mbase_block_static, mbase_block_static_size, 0x00);
    if (NULL == static_block)
    {
        return -1;
    }
    memset((uint8_t*)static_block->first_addr, 0x00, mbase_block_static_size);
    //mbase_block_cache
    size_t mbase_block_cache_size = STG_RAM_MBASE_CACHE_SIZE;
    struct resource_block_t* cache_block = add_inside_block(instance, RES_DEV_RAM, mbase_control_block_name, mbase_block_cache, mbase_block_cache_size, mbase_block_static_size);
    if (NULL == cache_block)
    {
        return -1;
    }
    memset((uint8_t*)cache_block->first_addr, 0x00, mbase_block_cache_size);
    //mbase_block_persistent
    size_t mbase_block_persistent_size = STG_RAM_MBASE_PERSISTENT_SIZE;
    struct resource_block_t* persistent_block = add_inside_block(instance, RES_DEV_RAM, mbase_control_block_name, mbase_block_persistent, mbase_block_persistent_size, mbase_block_static_size + mbase_block_cache_size);
    if (NULL == persistent_block)
    {
        return -1;
    }

    /* Demand owns a fixed arena in the instance instead of a resource block so
     * the metadata budget counts stay unchanged. */
    nd_arena_init(&ctx->demand_arena, ctx->demand_arena_buffer,
                  sizeof(ctx->demand_arena_buffer));
    ctx->demand = nd_demand_adapter_create(nd_arena_allocator(&ctx->demand_arena),
                                           nd_mb_active_power_ptr(instance));
    if (ctx->demand == NULL)
    {
        return -1;
    }

    /* Relay load control owns a fixed arena in the instance like demand. */
    nd_arena_init(&ctx->relay_state_arena, ctx->relay_state_buffer,
                  sizeof(ctx->relay_state_buffer));
    ctx->relay_control = load_control_create(nd_arena_allocator(&ctx->relay_state_arena));
    if (ctx->relay_control == NULL)
    {
        return -1;
    }

    //注册EPROM
    if (1 != add_device(instance, RES_DEV_EEPROM, 0x00))
    {
        return -1;
    }
    //注册FLASH
    if (1 != add_device(instance, RES_DEV_FLASH, BOARD_FLASH_SECTOR))
    {
        return -1;
    }


    //注册参数区1 及其备份区
    if (NULL == register_parameter(instance, RES_DEV_EEPROM, mbase_block_parameter_1, 1 * 1024, (resource_supply_fn)supply_parameter_1_info))
    {
        return -1;
    }
    if (NULL == register_parameter(instance, RES_DEV_EEPROM, mbase_block_parameter_1_bp, 1 * 1024, (resource_supply_fn)supply_parameter_1_info))
    {
        return -1;
    }

    //注册事件的管理区/参数区
    if (NULL == register_parameter(instance, RES_DEV_EEPROM, mbase_block_parameter, 15 * 1024, (resource_supply_fn)supply_parameter_info))
    {
        return -1;
    }


    //申请一块参数保存区的EPROM区域 及备份区
    if (NULL == add_block(instance, RES_DEV_EEPROM, mbase_block_static_eprom, mbase_block_static_size))//主区
    {
        return -1;
    }
    if (NULL == add_block(instance, RES_DEV_EEPROM, mbase_block_static_eprom_bp, mbase_block_static_size))//备份
    {
        return -1;
    }

    //申请一块掉电保存的EPROM区域
    if (NULL == add_block(instance, RES_DEV_EEPROM, mbase_block_persistent_eprom, mbase_block_persistent_size))
    {
        return -1;
    }


    //注册事件
    if (NULL == register_log(instance, RES_DEV_EEPROM, mbase_block_event, RES_DEV_EEPROM, mbase_block_parameter, 26 * 1024, (resource_supply_fn)supply_event_info))
    {
        return -1;
    }

    /* Bind the energy snapshot after every EEPROM block is registered. The
     * guard reads the allocator high water mark, so a future add_block that
     * crosses 0xC000 fails boot instead of silently sharing the region. The
     * legacy record offset is also pinned: adoption reads exactly the bytes
     * the old firmware wrote. */
    {
        uint32_t eeprom_used = 0;
        uint32_t persistent_addr = 0;
        nd_pulse_snapshot_config_t energy_config;

        if (!energy_region_free(instance, &eeprom_used)
            || get_block_frist_addr(instance, RES_DEV_EEPROM,
                                    mbase_block_persistent_eprom,
                                    &persistent_addr) != 1
            || persistent_addr + 3u != STG_ENERGY_LEGACY_RECORD_OFFSET)
        {
            return -1;
        }
        nd_eeprom_block_init(&ctx->energy_block, board_eeprom(ctx->board),
                             BOARD_EEPROM_SIZE);
        energy_config.block = nd_eeprom_block_port(&ctx->energy_block);
        energy_config.offset = STG_ENERGY_SNAPSHOT_OFFSET;
        energy_config.blob_bytes = STG_ENERGY_SNAPSHOT_BLOB_BYTES;
        if (nd_pulse_snapshot_init(&ctx->energy_store_storage,
                                   &energy_config) != 0)
        {
            return -1;
        }
        ctx->energy_store = nd_pulse_snapshot_port(&ctx->energy_store_storage);
        ctx->legacy_energy_offset = persistent_addr + 3u;
        ctx->legacy_energy_flag_offset =
            persistent_addr + legacy_energy_ec_offset();
        ctx->legacy_energy_ec2_energy_index =
            ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter_1 << 16) + Energy_block;
        ctx->legacy_energy_ec2_month_index =
            ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter_1 << 16) + UseEnergy_block;
        /* Bind the singleton ledger once, before any read path can build a
         * handle from mbase alone and miss the store. */
        (void)metering_energy_ledger_from_instance(ctx);
#ifdef ND_FIRMWARE_SIM
        nd_sim_storage_layout(eeprom_used, STG_ENERGY_SNAPSHOT_OFFSET);
#endif
    }

    //注册冻结1-flash
    //必须为flash 首个块，和升级文件缓存 共用
    if (NULL == register_log(instance, RES_DEV_FLASH, mbase_block_event_flash1, RES_DEV_EEPROM, mbase_block_parameter, (MinuteFreeze_SECTION_SIZE) * 4 * 1024, (resource_supply_fn)supply_event_flash_1_info))
    {
        return -1;
    }

    //注册一个698的MAP
    if (NULL == register_map(instance, res_map_698,
                             (resource_map_fn)resource_map_698))
    {
        return -1;
    }

    //注册冻结2-flash
    if (NULL == register_log(instance, RES_DEV_FLASH, mbase_block_event_flash2, RES_DEV_EEPROM, mbase_block_parameter, (HourFreeze_SECTION_SIZE + DayFreeze_SECTION_SIZE + MonthFreeze_SECTION_SIZE) * 4 * 1024, (resource_supply_fn)supply_event_flash_2_info))
    {
        return -1;
    }
    //申请一块-flash
    if (NULL == add_block(instance, RES_DEV_FLASH, public_block_flash, 4096*2))
    {
        return -1;
    }
    /* Re-check after the last registration: a future EEPROM allocation added
     * below this point must not silently land on the snapshot region. */
    if (!energy_region_free(instance, NULL))
    {
        return -1;
    }
#ifdef WIN32
    init_timer(instance);
#endif
    uint32_t addr = 0;  
    get_block_frist_addr(instance, RES_DEV_RAM, mbase_block_static, &addr);//RAM对应的地址
    uint32_t res = get_res(RES_DEV_EEPROM, mbase_block_static_eprom);
    nd_get_block(instance, res, (uint8_t*)addr, mbase_block_static_size); //将EPROM中的数据恢复到RAM;  

    //复位次数
    uint32_t count = 0;
    addr = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + ResetCount);
    nd_get_index_port(port, addr, (uint8_t*)&count, sizeof(count));
    count++;
    nd_set_index_port(port, addr, (uint8_t*)&count, sizeof(count));

    ctx->ac_power_status = AC_POWER_OFF; // 初始化为停电模式
    
    
    for (;;)
    {
#ifdef ND_FIRMWARE_SIM
        if (nd_sim_should_stop(instance))
        {
            break;
        }
#endif
        io_poll(instance);
        event_tick(instance);
        meter_base_tick(instance);
        resource_tick(instance);
        lowpower_tick(instance);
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
    
    ndv_timer_init();
    
    stategrid_board_init(&stategrid_board);
    instance = stategrid_context_create(RES_DEV_RAM, (uint32_t)&nd_memory, STG_RAM_ARENA_SIZE, STG_RAM_METADATA_SIZE, resource_block_name);
    if (instance == NULL)
    {
        return -1;
    }
    dl698_parameter_attach(instance);
    stategrid_platform_attach(instance);
    stategrid_record_storage_attach(instance);
    stategrid_meter_base_attach(instance);
    stategrid_backlight_attach(instance);
    stategrid_relay_status_attach(instance);
    stategrid_metering_input_attach(instance);
    stategrid_timer_attach(instance);

    //初始化硬件
    dev_init(instance, AC_POWER_OFF);

    //初始化固件
    board_irq_bind(instance->board);
#endif // !WIN32

    baremetal_instance_entry_main(instance, argc, argv);
}

